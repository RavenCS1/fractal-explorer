#include "complex/ComplexRenderer.hpp"

#include <ImGuiFileDialog.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <system_error>
#include <thread>

namespace {
constexpr int kMinIterations = 16;
constexpr int kMaxIterationsLimit = 10000;
constexpr double kIterationsPerCycle = 32.0; // at density 1, the palette repeats every 32 iterations
constexpr Color kInsideColor(0, 0, 0);
constexpr double kMinStopGap = 0.001; // the editor keeps neighbouring stops at least this far apart

const char* const kDlgLoadPalette = "LoadPalette";
const char* const kDlgSavePalette = "SavePalette";

ImU32 toImColor(Color c) {
    return IM_COL32(c.r, c.g, c.b, 255);
}

// A horizontal strip showing the whole gradient, one rectangle per pixel column.
void drawPalettePreview(const Palette& palette) {
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = ImGui::GetFrameHeight();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const int columns = std::max(1, static_cast<int>(width));
    for (int i = 0; i < columns; ++i) {
        const float x = origin.x + static_cast<float>(i);
        draw->AddRectFilled(ImVec2(x, origin.y), ImVec2(x + 1.F, origin.y + height),
                            toImColor(palette.sample(static_cast<double>(i) / columns)));
    }
    ImGui::Dummy(ImVec2(width, height));
}

void openPaletteDialog(const char* key, const char* title, bool saving) {
    IGFD::FileDialogConfig config;
    config.path = ".";
    config.flags = ImGuiFileDialogFlags_Modal | (saving ? ImGuiFileDialogFlags_ConfirmOverwrite : 0);
    ImGuiFileDialog::Instance()->OpenDialog(key, title, ".pal", config);
}

} // namespace

ComplexRenderer::ComplexRenderer(double homeX, double homeY, double homeSpanX, double homeSpanY)
    : homeX_(homeX), homeY_(homeY), homeSpanX_(homeSpanX), homeSpanY_(homeSpanY) {}

void ComplexRenderer::setMaxIterations(int n) {
    maxIterations_ = std::clamp(n, kMinIterations, kMaxIterationsLimit);
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

void ComplexRenderer::render(Image& image) {
    width_ = std::max(1, image.width());
    height_ = std::max(1, image.height());
    if (needsFit_) {
        view_ = homeView(width_, height_);
        needsFit_ = false;
    }
    if (zoomAnimation_.running()) {
        drawFitted(zoomAnimation_.frame(), image); // show the animation frames while they are generated
        return;
    }
    renderView(image, view_);
}

void ComplexRenderer::renderExport(Image& image, int supersample) {
    (void)supersample; // every pixel is computed exactly, nothing to thicken
    renderView(image, currentViewFor(image.width(), image.height()));
}

void ComplexRenderer::renderView(Image& image, const ComplexView& view) const {
    const int width = image.width();
    const int height = image.height();
    Color* pixels = image.pixels();

    // Threads take rows one by one from a shared counter, so a slow region (deep inside the set) does not
    // leave the other threads idle, as fixed bands would.
    std::atomic<int> nextRow{0};
    const auto work = [&] {
        for (int py = nextRow.fetch_add(1); py < height; py = nextRow.fetch_add(1)) {
            const double im = view.toIm(py, height);
            Color* row = pixels + (static_cast<std::size_t>(py) * width);
            for (int px = 0; px < width; ++px)
                row[px] = pixelColor(view.toRe(px, width), im);
        }
    };

    int threads = threadCount_ > 0 ? threadCount_ : static_cast<int>(std::thread::hardware_concurrency());
    threads = std::clamp(threads, 1, std::max(1, height));
    std::vector<std::thread> helpers;
    helpers.reserve(static_cast<std::size_t>(threads - 1));
    try {
        for (int i = 1; i < threads; ++i)
            helpers.emplace_back(work);
    } catch (const std::system_error&) { // NOLINT(bugprone-empty-catch): falling back is the handling
        // Could not start another thread: carry on with the ones already running (and this one);
        // they take the remaining rows from the counter, so the image is still complete.
    }
    work();
    for (std::thread& t : helpers)
        t.join();
}

ComplexView ComplexRenderer::homeView(int width, int height) const {
    return ComplexView::fit(homeX_, homeY_, homeSpanX_, homeSpanY_, width, height);
}

ComplexView ComplexRenderer::currentViewFor(int width, int height) const {
    ComplexView v = view_;
    // The area visible in the window must stay visible: the larger ratio guarantees both spans fit.
    // No clamping to kMinScale here: a larger export of a maximal zoom legitimately has smaller pixels.
    v.scale = std::max(view_.scale * width_ / std::max(1, width), view_.scale * height_ / std::max(1, height));
    return v;
}

Color ComplexRenderer::colorFor(const EscapeResult& r) const {
    if (!r.escaped)
        return kInsideColor;
    const double nu = smoothIterationCount(r, escapeDegree());
    return palette().sample(nu * colorDensity_ / kIterationsPerCycle);
}

bool ComplexRenderer::tick() {
    return zoomAnimation_.tick(*this);
}

// ---------------------------------------------------------------------------
// Navigation
// ---------------------------------------------------------------------------

bool ComplexRenderer::onZoom(double factor, int px, int py) {
    if (zoomAnimation_.running())
        return false;
    return view_.zoomAt(factor, px, py, width_, height_);
}

bool ComplexRenderer::onDrag(int dx, int dy) {
    if (zoomAnimation_.running())
        return false;
    view_.pan(dx, dy);
    return true;
}

void ComplexRenderer::resetView() {
    needsFit_ = true;
}

std::string ComplexRenderer::statusText(int px, int py) const {
    std::array<char, 128> buf{};
    (void)std::snprintf(buf.data(), buf.size(), "x = %.10g, y = %.10g    scale: %.2e", pixelRe(px), pixelIm(py),
                        view_.scale);
    return buf.data();
}

// ---------------------------------------------------------------------------
// Panel
// ---------------------------------------------------------------------------

bool ComplexRenderer::drawControls() {
    bool changed = drawExtraControls();

    int iterations = maxIterations_;
    if (ImGui::SliderInt("Iterations", &iterations, kMinIterations, kMaxIterationsLimit, "%d",
                         ImGuiSliderFlags_Logarithmic)) {
        setMaxIterations(iterations);
        changed = true;
    }

    changed |= drawPaletteControls();

    if (ImGui::Button("Reset view")) {
        resetView();
        changed = true;
    }
    if (view_.scale <= ComplexView::kMinScale)
        ImGui::TextColored(ImVec4(1.F, 0.7F, 0.3F, 1.F), "Zoom limit of double precision reached.");
    ImGui::TextDisabled("Wheel or +/-: zoom  |  Drag or arrows: pan  |  R: reset");

    if (ImGui::CollapsingHeader("Zoom animation"))
        changed |= zoomAnimation_.drawControls(*this);
    return changed;
}

bool ComplexRenderer::drawPaletteControls() {
    bool changed = false;
    if (ImGui::BeginCombo("Palette", palette().name().c_str())) {
        for (int i = 0; i < static_cast<int>(palettes_.size()); ++i) {
            ImGui::PushID(i);
            if (ImGui::Selectable(palettes_[static_cast<std::size_t>(i)].name().c_str(), i == palette_)) {
                changed |= (i != palette_);
                palette_ = i;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    drawPalettePreview(palette());
    changed |= ImGui::SliderFloat("Color density", &colorDensity_, 0.1F, 8.0F, "%.2f", ImGuiSliderFlags_Logarithmic);

    if (ImGui::CollapsingHeader("Palette editor"))
        changed |= drawPaletteEditor();
    changed |= drawPaletteFileDialogs();
    if (!paletteMessage_.empty())
        ImGui::TextWrapped("%s", paletteMessage_.c_str());
    return changed;
}

bool ComplexRenderer::drawPaletteEditor() {
    bool changed = false;
    auto& stops = palettes_[static_cast<std::size_t>(palette_)].stops();
    std::size_t removeIndex = stops.size();

    for (std::size_t i = 0; i < stops.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        Palette::Stop& stop = stops[i];

        const auto toFloat = [](std::uint8_t c) { return static_cast<float>(c) / 255.F; };
        std::array<float, 3> rgb = {toFloat(stop.color.r), toFloat(stop.color.g), toFloat(stop.color.b)};
        if (ImGui::ColorEdit3("##color", rgb.data(), ImGuiColorEditFlags_NoInputs)) {
            const auto channel = [](float v) {
                return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.F, 1.F) * 255.F));
            };
            stop.color = Color(channel(rgb[0]), channel(rgb[1]), channel(rgb[2]));
            changed = true;
        }
        ImGui::SameLine();
        // Each stop may only move between its neighbours, so the stops stay sorted.
        const double low = i == 0 ? 0.0 : stops[i - 1].position + kMinStopGap;
        const double high = i + 1 == stops.size() ? 1.0 - kMinStopGap : stops[i + 1].position - kMinStopGap;
        auto position = static_cast<float>(stop.position);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 80.F);
        if (low <= high && ImGui::SliderFloat("##pos", &position, static_cast<float>(low), static_cast<float>(high),
                                              "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
            stop.position = std::clamp(static_cast<double>(position), low, high);
            changed = true;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(stops.size() <= Palette::kMinStops);
        if (ImGui::Button("Remove"))
            removeIndex = i;
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    if (removeIndex < stops.size()) {
        stops.erase(stops.begin() + static_cast<std::ptrdiff_t>(removeIndex));
        changed = true;
    }

    if (ImGui::Button("Add stop")) {
        // Put the new stop in the middle of the widest gap (cyclic), with the color already there.
        std::size_t widest = 0;
        double widestGap = -1.0;
        for (std::size_t i = 0; i < stops.size(); ++i) {
            const double next = i + 1 < stops.size() ? stops[i + 1].position : stops[0].position + 1.0;
            if (next - stops[i].position > widestGap) {
                widestGap = next - stops[i].position;
                widest = i;
            }
        }
        double position = stops[widest].position + (widestGap / 2.0);
        position -= std::floor(position);
        const Palette::Stop stop{position, palette().sample(position)};
        stops.insert(std::upper_bound(stops.begin(), stops.end(), position,
                                      [](double p, const Palette::Stop& s) { return p < s.position; }),
                     stop);
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Load..."))
        openPaletteDialog(kDlgLoadPalette, "Load palette", false);
    ImGui::SameLine();
    if (ImGui::Button("Save..."))
        openPaletteDialog(kDlgSavePalette, "Save palette", true);
    return changed;
}

bool ComplexRenderer::drawPaletteFileDialogs() {
    bool loaded = false;
    ImGuiFileDialog* dlg = ImGuiFileDialog::Instance();
    const ImVec2 minSize(600.F, 400.F);
    if (dlg->Display(kDlgLoadPalette, ImGuiWindowFlags_NoCollapse, minSize)) {
        if (dlg->IsOk()) {
            try {
                palettes_.push_back(Palette::load(dlg->GetFilePathName()));
                palette_ = static_cast<int>(palettes_.size()) - 1;
                paletteMessage_.clear();
                loaded = true;
            } catch (const std::exception& e) {
                paletteMessage_ = e.what();
            }
        }
        dlg->Close();
    }
    if (dlg->Display(kDlgSavePalette, ImGuiWindowFlags_NoCollapse, minSize)) {
        if (dlg->IsOk()) {
            try {
                palette().save(dlg->GetFilePathName());
                paletteMessage_ = "Palette saved.";
            } catch (const std::exception& e) {
                paletteMessage_ = e.what();
            }
        }
        dlg->Close();
    }
    return loaded;
}
