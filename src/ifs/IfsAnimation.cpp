#include "ifs/IfsAnimation.hpp"

#include "core/ImageIO.hpp"
#include "core/LineReader.hpp"

#include <ImGuiFileDialog.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iomanip>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace {

const char* const kDlgMorphFile = "MorphFile";
constexpr int kPickScenario = -1;  // selectedFile_ value: the dialog loads a scenario
constexpr int kPickOutputDir = -2; // selectedFile_ value: the dialog picks the output directory
constexpr int kDefaultFrames = 100;
constexpr int kMaxFrames = 1000000;
constexpr int kMaxSize = 4096;
constexpr int kMaxPoints = 2000000;

void nextLine(LineReader& in) {
    if (!in.next())
        in.fail("Unexpected end of animation scenario");
}

int setting(const LineReader& in, double value, int minimum, int maximum) {
    if (value != std::floor(value) || value < minimum || value > maximum)
        in.fail("Expected an integer between " + std::to_string(minimum) + " and " + std::to_string(maximum));
    return static_cast<int>(value);
}

// Pads `rows` to `size` transforms by splitting the most probable one in two equal halves:
// the attractor stays the same, but both fractals now have the same number of transforms.
void pad(std::vector<AffineTransform>& rows, std::size_t size) {
    while (rows.size() < size) {
        const auto largest =
            std::max_element(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.p < b.p; });
        largest->p *= 0.5;
        const AffineTransform copy = *largest;
        rows.push_back(copy);
    }
}

void openMorphDialog(const char* title, const char* filter) {
    IGFD::FileDialogConfig config;
    config.path = ".";
    config.flags = ImGuiFileDialogFlags_Modal;
    ImGuiFileDialog::Instance()->OpenDialog(kDlgMorphFile, title, filter, config);
}

AffineTransform interpolate(const AffineTransform& a, const AffineTransform& b, double t) {
    const auto mix = [t](double x, double y) { return ((1 - t) * x) + (t * y); };
    return {mix(a.a, b.a), mix(a.b, b.b), mix(a.c, b.c), mix(a.d, b.d), mix(a.e, b.e), mix(a.f, b.f), mix(a.p, b.p)};
}

} // namespace

IfsAnimation::IfsAnimation() {
    // Ready to run without any files: Sierpinski triangle -> Barnsley fern (presets 0 and 1).
    shapes_.resize(2);
    labels_.resize(2);
    durations_.assign(1, kDefaultFrames);
    setPreset(0, 0);
    setPreset(1, 1);
}

void IfsAnimation::setPreset(std::size_t slot, int preset) {
    const IfsPreset& p = IfsRenderer::presets()[static_cast<std::size_t>(preset)];
    shapes_[slot] = p.transforms;
    labels_[slot] = std::string(p.name) + " (built-in)";
    previewIsFrame_ = false;
}

void IfsAnimation::addFractal() {
    shapes_.push_back(shapes_.front()); // back to the start: a looping animation by default
    labels_.push_back(labels_.front());
    durations_.push_back(kDefaultFrames);
}

void IfsAnimation::removeFractal(std::size_t slot) {
    if (shapes_.size() <= 2)
        return;
    shapes_.erase(shapes_.begin() + static_cast<std::ptrdiff_t>(slot));
    labels_.erase(labels_.begin() + static_cast<std::ptrdiff_t>(slot));
    // Drop the transition into the removed fractal (or out of it, for the first one).
    durations_.erase(durations_.begin() + static_cast<std::ptrdiff_t>(slot == 0 ? 0 : slot - 1));
    previewIsFrame_ = false;
}

void IfsAnimation::loadScenario(const std::string& path) {
    auto in = LineReader::fromFile(path);
    nextLine(in);
    const auto header = in.numbers();
    const bool withType = header.size() == 4; // optional 4th value: scenario type, only 0 (2D) is supported
    if (header.size() != 3 && !withType)
        in.fail("Expected width, height, point count and optional type");
    const int w = setting(in, header[0], 2, kMaxSize);
    const int h = setting(in, header[1], 2, kMaxSize);
    const int points = setting(in, header[2], 1, kMaxPoints);
    if (withType) {
        if (header[3] != 0)
            in.fail("Expected 2D scenario type 0");
        nextLine(in);
        (void)in.numbers(3); // observer position, only meaningful for 3D scenarios
    }
    nextLine(in);
    const int count = in.integer();
    if (count < 2)
        in.fail("Expected at least two fractals");
    std::vector<Definition> shapes;
    std::vector<int> durations;
    for (int i = 0; i < count; ++i) {
        if (i > 0) {
            nextLine(in);
            durations.push_back(setting(in, in.integer(), 2, kMaxFrames));
        }
        nextLine(in);
        const int n = in.integer();
        if (n < 1)
            in.fail("Expected at least one transformation");
        Definition rows;
        bool positive = false;
        for (int j = 0; j < n; ++j) {
            nextLine(in);
            auto v = in.numbers();
            if (withType && v.size() == 6)
                v.push_back(1);
            if (v.size() != 7 || v[6] < 0)
                in.fail("Invalid affine transformation or weight");
            rows.push_back({v[0], v[1], v[2], v[3], v[4], v[5], v[6]});
            positive |= v[6] > 0;
        }
        if (!positive)
            in.fail("At least one transform needs positive weight");
        shapes.push_back(std::move(rows));
    }
    if (in.next())
        in.fail("Unexpected extra scenario data");

    const std::string file = std::filesystem::path(path).filename().string();
    labels_.clear();
    for (std::size_t i = 0; i < shapes.size(); ++i)
        labels_.push_back(file + " #" + std::to_string(i + 1));
    shapes_ = std::move(shapes);
    durations_ = std::move(durations);
    width_ = w;
    height_ = h;
    points_ = points;
    previewIsFrame_ = false;
}

void IfsAnimation::start(const std::filesystem::path& directory, bool bmp) {
    for (const auto& shape : shapes_)
        if (shape.empty())
            throw std::runtime_error("Every fractal of the sequence needs a definition.");
    if (!std::filesystem::is_directory(directory))
        throw std::runtime_error("Choose an existing output directory.");
    // Reserve a fresh directory, also when retrying an interrupted export.
    for (int n = 1;; ++n) {
        output_ = directory / ("ifs-animation-" + std::to_string(n));
        if (std::filesystem::create_directory(output_))
            break;
    }
    preview_.resize(width_, height_);
    renderer_.pointCount_ = points_;
    bmp_ = bmp;
    frame_ = 0;
    segment_ = 0;
    written_ = 0;
    total_ = std::accumulate(durations_.begin(), durations_.end(), 0LL);
    running_ = true;
    message_.clear();
}

bool IfsAnimation::tick() {
    if (!running_)
        return false;
    try {
        const int length = durations_[segment_];
        if (frame_ == 0) {
            from_ = shapes_[segment_];
            to_ = shapes_[segment_ + 1];
            pad(from_, to_.size());
            pad(to_, from_.size());
            renderer_.transforms_ = shapes_[segment_];
        } else if (frame_ == length - 1) {
            renderer_.transforms_ = shapes_[segment_ + 1];
        } else {
            const double t = static_cast<double>(frame_) / (length - 1);
            renderer_.transforms_.resize(from_.size());
            std::transform(from_.begin(), from_.end(), to_.begin(), renderer_.transforms_.begin(),
                           [t](const auto& a, const auto& b) { return interpolate(a, b, t); });
        }
        renderer_.renderFrame(preview_, frame_ > 0 && frame_ < length - 1 ? &renderer_.lastBounds_ : nullptr);
        previewIsFrame_ = true;
        if (!(renderer_.fitScale_ > 0))
            throw std::runtime_error("Could not fit the interpolated fractal.");
        std::ostringstream filename;
        filename << "klatka_" << std::setfill('0')
                 << std::setw(std::max(4, static_cast<int>(std::to_string(total_ - 1).size()))) << written_
                 << (bmp_ ? ".bmp" : ".png");
        saveImage(preview_, (output_ / filename.str()).string());
        ++written_;
        if (++frame_ == length) {
            frame_ = 0;
            if (++segment_ == durations_.size()) {
                running_ = false;
                message_ = "Export complete.";
            }
        }
    } catch (const std::exception& e) {
        running_ = false;
        message_ = e.what();
    }
    return true;
}

void IfsAnimation::render(Image& image) {
    if (previewIsFrame_) {
        drawFitted(preview_, image);
        return;
    }
    // Nothing generated yet: show the first fractal of the sequence.
    renderer_.transforms_ = shapes_.front();
    renderer_.pointCount_ = points_;
    renderer_.renderFrame(image, nullptr);
}

bool IfsAnimation::drawControls() {
    const auto open = [this](int selection, const char* title, const char* filter) {
        selectedFile_ = selection;
        openMorphDialog(title, filter);
    };

    bool changed = false;
    ImGui::BeginDisabled(running_);
    if (ImGui::Button("Load scenario..."))
        open(kPickScenario, "Load animation scenario", ".anim,.txt");
    ImGui::SameLine();
    ImGui::TextDisabled("(e.g. data/*.anim)");
    changed |= drawSequence();

    if (ImGui::InputInt("Width", &width_))
        width_ = std::clamp(width_, 2, kMaxSize);
    if (ImGui::InputInt("Height", &height_))
        height_ = std::clamp(height_, 2, kMaxSize);
    if (ImGui::InputInt("Points per frame", &points_, 1000)) {
        points_ = std::clamp(points_, 1, kMaxPoints);
        changed = true;
    }
    ImGui::Combo("Format", &format_, "PNG\0BMP\0");
    if (ImGui::Button("Generate frames..."))
        open(kPickOutputDir, "Choose output directory", nullptr);
    ImGui::EndDisabled();

    changed |= drawFileDialog();

    if (total_ > 0) {
        const auto label = std::to_string(written_) + " / " + std::to_string(total_);
        ImGui::ProgressBar(static_cast<float>(static_cast<double>(written_) / static_cast<double>(total_)),
                           ImVec2(-1, 0), label.c_str());
        ImGui::TextWrapped("%s", output_.string().c_str());
    }
    if (running_ && ImGui::Button("Stop")) {
        running_ = false;
        message_ = "Export stopped.";
    }
    if (!message_.empty())
        ImGui::TextWrapped("%s", message_.c_str());
    return changed;
}

bool IfsAnimation::drawSequence() {
    bool changed = false;
    const auto& presets = IfsRenderer::presets();
    std::size_t removeIndex = shapes_.size();
    for (std::size_t i = 0; i < shapes_.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (i > 0 && ImGui::InputInt("Transition frames", &durations_[i - 1]))
            durations_[i - 1] = std::clamp(durations_[i - 1], 2, kMaxFrames);
        ImGui::SeparatorText(("Fractal " + std::to_string(i + 1)).c_str());
        ImGui::TextUnformatted(labels_[i].c_str());
        if (ImGui::BeginCombo("##preset", "Built-in...", ImGuiComboFlags_WidthFitPreview)) {
            for (int p = 0; p < static_cast<int>(presets.size()); ++p) {
                if (ImGui::Selectable(presets[static_cast<std::size_t>(p)].name)) {
                    setPreset(i, p);
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("File...")) {
            selectedFile_ = static_cast<int>(i);
            openMorphDialog("Choose IFS definition", ".ifs");
        }
        if (shapes_.size() > 2) {
            ImGui::SameLine();
            if (ImGui::Button("Remove"))
                removeIndex = i;
        }
        ImGui::PopID();
    }
    if (removeIndex < shapes_.size()) {
        removeFractal(removeIndex);
        changed = true;
    }
    if (ImGui::Button("Add fractal"))
        addFractal();
    ImGui::Separator();
    return changed;
}

bool IfsAnimation::drawFileDialog() {
    auto* dialog = ImGuiFileDialog::Instance();
    if (!dialog->Display(kDlgMorphFile, ImGuiWindowFlags_NoCollapse, ImVec2(600, 400)))
        return false;
    if (dialog->IsOk()) {
        try {
            if (selectedFile_ == kPickOutputDir) {
                start(dialog->GetCurrentPath(), format_ == 1);
            } else if (selectedFile_ == kPickScenario) {
                loadScenario(dialog->GetFilePathName());
            } else {
                IfsRenderer loaded;
                loaded.loadDefinition(dialog->GetFilePathName());
                const auto slot = static_cast<std::size_t>(selectedFile_);
                shapes_[slot] = loaded.transforms();
                labels_[slot] = std::filesystem::path(dialog->GetFilePathName()).filename().string();
                previewIsFrame_ = false;
            }
            if (selectedFile_ != kPickOutputDir)
                message_.clear();
        } catch (const std::exception& e) {
            message_ = e.what();
        }
    }
    dialog->Close();
    return true; // a new sequence or a started export: show it
}
