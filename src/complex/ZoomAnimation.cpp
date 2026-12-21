#include "complex/ZoomAnimation.hpp"

#include "complex/ComplexRenderer.hpp"
#include "core/ImageIO.hpp"

#include <ImGuiFileDialog.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
const char* const kDlgOutputDir = "ZoomAnimationDir";
constexpr int kMaxFrames = 100000;
constexpr int kMaxSize = 4096;
} // namespace

ComplexView ZoomAnimation::viewAt(const ComplexView& from, const ComplexView& to, double t) {
    t = std::clamp(t, 0.0, 1.0);
    ComplexView v;
    // Geometric: log(scale) changes linearly, so every frame zooms by the same ratio.
    v.scale = from.scale * std::pow(to.scale / from.scale, t);

    // A point P stays under the same pixel when center(t) = P - u * scale(t) for a fixed offset u.
    // Solving for the two end views gives center(t) linear in scale(t):
    //   center(t) = to.center + (from.center - to.center) * (scale(t) - to.scale) / (from.scale - to.scale)
    const double ds = from.scale - to.scale;
    const double k = std::abs(ds) > 1e-300 ? (v.scale - to.scale) / ds : 1.0 - t;
    v.centerX = to.centerX + ((from.centerX - to.centerX) * k);
    v.centerY = to.centerY + ((from.centerY - to.centerY) * k);
    return v;
}

void ZoomAnimation::start(const std::filesystem::path& directory, const ComplexView& from, const ComplexView& to) {
    if (!std::filesystem::is_directory(directory))
        throw std::runtime_error("Choose an existing output directory.");
    // A fresh subdirectory, so an interrupted export is never mixed with a new one.
    for (int n = 1;; ++n) {
        output_ = directory / ("zoom-animation-" + std::to_string(n));
        if (std::filesystem::create_directory(output_))
            break;
    }
    from_ = from;
    to_ = to;
    frame_.resize(width_, height_);
    written_ = 0;
    running_ = true;
    message_.clear();
}

void ZoomAnimation::stop() {
    if (!running_)
        return;
    running_ = false;
    message_ = "Export stopped.";
}

bool ZoomAnimation::tick(const ComplexRenderer& renderer) {
    if (!running_)
        return false;
    try {
        const double t = frames_ > 1 ? static_cast<double>(written_) / (frames_ - 1) : 1.0;
        renderer.renderView(frame_, viewAt(from_, to_, t));

        std::ostringstream name;
        const int digits = std::max(4, static_cast<int>(std::to_string(frames_ - 1).size()));
        name << "klatka_" << std::setfill('0') << std::setw(digits) << written_ << (format_ == 1 ? ".bmp" : ".png");
        saveImage(frame_, (output_ / name.str()).string());

        if (++written_ == frames_) {
            running_ = false;
            message_ = "Export complete.";
        }
    } catch (const std::exception& e) {
        running_ = false;
        message_ = e.what();
    }
    return true;
}

bool ZoomAnimation::drawControls(const ComplexRenderer& renderer) {
    bool stopped = false;
    ImGui::TextWrapped("Zooms from the start view into the current view. Zoom in first, then generate.");
    ImGui::BeginDisabled(running_);
    if (ImGui::InputInt("Frames", &frames_, 10))
        frames_ = std::clamp(frames_, 2, kMaxFrames);
    if (ImGui::InputInt("Frame width", &width_, 16))
        width_ = std::clamp(width_, 16, kMaxSize);
    if (ImGui::InputInt("Frame height", &height_, 16))
        height_ = std::clamp(height_, 16, kMaxSize);
    ImGui::Combo("Frame format", &format_, "PNG\0BMP\0");
    if (ImGui::Button("Generate zoom frames...")) {
        IGFD::FileDialogConfig config;
        config.path = ".";
        config.flags = ImGuiFileDialogFlags_Modal;
        ImGuiFileDialog::Instance()->OpenDialog(kDlgOutputDir, "Choose output directory", nullptr, config);
    }
    ImGui::EndDisabled();

    ImGuiFileDialog* dlg = ImGuiFileDialog::Instance();
    if (dlg->Display(kDlgOutputDir, ImGuiWindowFlags_NoCollapse, ImVec2(600.F, 400.F))) {
        if (dlg->IsOk()) {
            try {
                start(dlg->GetCurrentPath(), renderer.homeView(width_, height_),
                      renderer.currentViewFor(width_, height_));
            } catch (const std::exception& e) {
                message_ = e.what();
            }
        }
        dlg->Close();
    }

    if (running_ || written_ > 0) {
        const std::string label = std::to_string(written_) + " / " + std::to_string(frames_);
        ImGui::ProgressBar(static_cast<float>(written_) / static_cast<float>(frames_), ImVec2(-1.F, 0.F),
                           label.c_str());
        ImGui::TextWrapped("%s", output_.string().c_str());
    }
    if (running_ && ImGui::Button("Stop")) {
        stop();
        stopped = true;
    }
    if (!message_.empty())
        ImGui::TextWrapped("%s", message_.c_str());
    return stopped;
}
