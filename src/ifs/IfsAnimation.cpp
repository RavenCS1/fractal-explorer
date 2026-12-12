#include "ifs/IfsAnimation.hpp"

#include "core/ImageIO.hpp"
#include "core/LineReader.hpp"

#include <ImGuiFileDialog.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace {
void nextLine(LineReader& in) {
    if (!in.next())
        in.fail("Unexpected end of animation scenario");
}

int setting(LineReader& in, double value, int minimum, int maximum) {
    if (value != std::floor(value) || value < minimum || value > maximum)
        in.fail("Expected an integer between " + std::to_string(minimum) + " and " + std::to_string(maximum));
    return static_cast<int>(value);
}

void pad(std::vector<AffineTransform>& rows, std::size_t size) {
    while (rows.size() < size) {
        auto largest =
            std::max_element(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.p < b.p; });
        largest->p *= 0.5;
        auto copy = *largest;
        rows.push_back(copy);
    }
}

AffineTransform interpolate(const AffineTransform& a, const AffineTransform& b, double t) {
    auto mix = [t](double x, double y) { return (1 - t) * x + t * y; };
    return {mix(a.a, b.a), mix(a.b, b.b), mix(a.c, b.c), mix(a.d, b.d), mix(a.e, b.e), mix(a.f, b.f), mix(a.p, b.p)};
}
} // namespace

void IfsAnimation::loadScenario(const std::string& path) {
    auto in = LineReader::fromFile(path);
    nextLine(in);
    auto header = in.numbers();
    const bool assignment = header.size() == 4;
    if (header.size() != 3 && !assignment)
        in.fail("Expected width, height, point count and optional type");
    int w = setting(in, header[0], 2, 4096), h = setting(in, header[1], 2, 4096),
        points = setting(in, header[2], 1, 2000000);
    if (assignment) {
        if (header[3] != 0)
            in.fail("Expected 2D scenario type 0");
        nextLine(in);
        (void)in.numbers(3); // Observer is ignored for 2D.
    }
    nextLine(in);
    int count = in.integer();
    if (count < 2)
        in.fail("Expected at least two fractals");
    std::vector<Definition> shapes;
    std::vector<int> durations;
    for (int i = 0; i < count; ++i) {
        if (i) {
            nextLine(in);
            durations.push_back(setting(in, in.integer(), 2, 1000000));
        }
        nextLine(in);
        int n = in.integer();
        if (n < 1)
            in.fail("Expected at least one transformation");
        Definition rows;
        bool positive = false;
        for (int j = 0; j < n; ++j) {
            nextLine(in);
            auto v = in.numbers();
            if (assignment && v.size() == 6)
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
    shapes_ = std::move(shapes);
    durations_ = std::move(durations);
    labels_.assign(shapes_.size(), std::filesystem::path(path).filename().string());
    width_ = w;
    height_ = h;
    points_ = points;
}

void IfsAnimation::start(const std::filesystem::path& directory, bool bmp) {
    for (const auto& shape : shapes_)
        if (shape.empty())
            throw std::runtime_error("Choose both IFS definitions.");
    if (!std::filesystem::is_directory(directory))
        throw std::runtime_error("Choose an existing output directory.");
    Image image(width_, height_);
    // Reserve a fresh directory, also when retrying an interrupted export.
    for (int n = 1;; ++n) {
        output_ = directory / ("ifs-animation-" + std::to_string(n));
        if (std::filesystem::create_directory(output_))
            break;
    }
    preview_ = std::move(image);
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
    image.fill(Color(0, 0, 0));
    if (preview_.empty() || image.empty())
        return;
    double scale = std::min(double(image.width()) / preview_.width(), double(image.height()) / preview_.height());
    int w = std::max(1, int(preview_.width() * scale)), h = std::max(1, int(preview_.height() * scale));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            image.set(x + (image.width() - w) / 2, y + (image.height() - h) / 2,
                      preview_.get(x * preview_.width() / w, y * preview_.height() / h));
}

bool IfsAnimation::drawControls() {
    auto* dialog = ImGuiFileDialog::Instance();
    auto open = [&](int selection, const char* title, const char* filter) {
        selectedFile_ = selection;
        IGFD::FileDialogConfig config;
        config.path = ".";
        config.flags = ImGuiFileDialogFlags_Modal;
        dialog->OpenDialog("MorphFile", title, filter, config);
    };
    ImGui::BeginDisabled(running_);
    if (ImGui::Button("Load scenario"))
        open(-1, "Load animation scenario", ".anim,.txt");
    if (shapes_.size() > 2 && ImGui::Button("New two-fractal morph")) {
        shapes_.assign(2, {});
        labels_.assign(2, "");
        durations_.assign(1, 100);
    }
    for (std::size_t i = 0; i < shapes_.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Button(("Choose fractal " + std::to_string(i + 1)).c_str()))
            open(static_cast<int>(i), "Choose IFS definition", ".ifs");
        ImGui::SameLine();
        ImGui::TextUnformatted(labels_[i].c_str());
        if (i > 0 && ImGui::InputInt("Transition frames", &durations_[i - 1]))
            durations_[i - 1] = std::clamp(durations_[i - 1], 2, 1000000);
        ImGui::PopID();
    }
    if (ImGui::InputInt("Width", &width_))
        width_ = std::clamp(width_, 2, 4096);
    if (ImGui::InputInt("Height", &height_))
        height_ = std::clamp(height_, 2, 4096);
    if (ImGui::InputInt("Points per frame", &points_, 1000))
        points_ = std::clamp(points_, 1, 2000000);
    ImGui::Combo("Format", &format_, "PNG\0BMP\0");
    ImGui::BeginDisabled(std::any_of(shapes_.begin(), shapes_.end(), [](const auto& shape) { return shape.empty(); }));
    if (ImGui::Button("Generate frames..."))
        open(-2, "Choose output directory", nullptr);
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    if (dialog->Display("MorphFile", ImGuiWindowFlags_NoCollapse, ImVec2(600, 400))) {
        if (dialog->IsOk()) {
            try {
                if (selectedFile_ == -2)
                    start(dialog->GetCurrentPath(), format_ == 1);
                else if (selectedFile_ == -1)
                    loadScenario(dialog->GetFilePathName());
                else {
                    IfsRenderer loaded;
                    loaded.loadDefinition(dialog->GetFilePathName());
                    shapes_[selectedFile_] = std::move(loaded.transforms_);
                    labels_[selectedFile_] = std::filesystem::path(dialog->GetFilePathName()).filename().string();
                }
            } catch (const std::exception& e) {
                message_ = e.what();
            }
        }
        dialog->Close();
    }
    if (total_ > 0) {
        const auto label = std::to_string(written_) + " / " + std::to_string(total_);
        ImGui::ProgressBar(static_cast<float>(double(written_) / total_), ImVec2(-1, 0), label.c_str());
        ImGui::TextWrapped("%s", output_.string().c_str());
    }
    if (running_ && ImGui::Button("Stop")) {
        running_ = false;
        message_ = "Export stopped.";
    }
    if (!message_.empty())
        ImGui::TextWrapped("%s", message_.c_str());
    return false;
}
