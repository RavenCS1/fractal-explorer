#include "ifs/IfsRenderer.hpp"

#include "core/LineReader.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>

namespace {

constexpr Color kCoral(255, 110, 110);
constexpr Color kGreen(100, 220, 140);
constexpr Color kBlue(100, 170, 255);
constexpr Color kGold(255, 210, 100);
constexpr Color kViolet(190, 130, 255);
constexpr Color kCyan(100, 220, 220);

constexpr std::array<Color, 6> kTransformColors{{kCoral, kGreen, kBlue, kGold, kViolet, kCyan}};

constexpr int kBurnInSteps = 20;
constexpr int kBoundsSamples = 5000;

bool coefficientInput(const char* label, double& coefficient) {
    double value = coefficient;
    if (!ImGui::InputDouble(label, &value, 0.01, 0.1, "%.12g") || !std::isfinite(value))
        return false;
    coefficient = value;
    return true;
}

constexpr long long kMaxExportPoints = 50'000'000;

} // namespace

const std::vector<IfsPreset>& IfsRenderer::presets() {
    static const std::vector<IfsPreset> kPresets = {
        {
            "Sierpinski triangle",
            {
                {0.5, 0.0, 0.0, 0.5, 0.0, 0.0, 1.0},
                {0.5, 0.0, 0.0, 0.5, 0.5, 0.0, 1.0},
                {0.5, 0.0, 0.0, 0.5, 0.25, 0.5, 1.0},
            },
        },
        {
            "Barnsley fern",
            {
                {0.00, 0.00, 0.00, 0.16, 0.00, 0.00, 0.01},
                {0.85, 0.04, -0.04, 0.85, 0.00, 1.60, 0.85},
                {0.20, -0.26, 0.23, 0.22, 0.00, 1.60, 0.07},
                {-0.15, 0.28, 0.26, 0.24, 0.00, 0.44, 0.07},
            },
        },
        {
            "Heighway dragon",
            {
                {0.5, -0.5, 0.5, 0.5, 0.0, 0.0, 0.5},
                {-0.5, -0.5, 0.5, -0.5, 1.0, 0.0, 0.5},
            },
        },
        {
            "Fractal tree",
            {
                {0.0, 0.0, 0.0, 0.448, 0.0, 0.0, 0.15},
                {0.55123126, -0.34444752, 0.34444752, 0.55123126, 0.0, 1.0, 0.425},
                {0.55123126, 0.34444752, -0.34444752, 0.55123126, 0.0, 1.0, 0.425},
            },
        },
    };
    return kPresets;
}

IfsRenderer::IfsRenderer() : transforms_(presets().front().transforms) {}

void IfsRenderer::loadPreset(int index) {
    const auto& all = presets();
    preset_ = std::clamp(index, 0, static_cast<int>(all.size()) - 1);
    transforms_ = all[static_cast<std::size_t>(preset_)].transforms;
    fitScale_ = 0.0;
    resetView();
}

void IfsRenderer::render(Image& image) {
    lastArea_ = static_cast<long long>(image.width()) * image.height();
    renderFrame(image, nullptr);
}

void IfsRenderer::renderExport(Image& image, int supersample) {
    (void)supersample; // the point count below already follows the pixel count
    const long long area = static_cast<long long>(image.width()) * image.height();
    const int saved = pointCount_;
    if (lastArea_ > 0 && area > lastArea_)
        pointCount_ = static_cast<int>(std::min(kMaxExportPoints, pointCount_ * area / lastArea_));
    renderFrame(image, nullptr);
    pointCount_ = saved;
}

void IfsRenderer::renderFrame(Image& image, const std::array<double, 4>* previousBounds) {
    fitScale_ = 0.0;
    image.fill(Color(0, 0, 0));
    if (transforms_.empty() || image.empty()) {
        return;
    }

    std::vector<double> weights;
    weights.reserve(transforms_.size());
    double maximumWeight{0.0};
    for (const auto& transform : transforms_) {
        weights.push_back(transform.p);
        maximumWeight = std::max(maximumWeight, transform.p);
    }
    // normalize weights to prevent an overflowing sum
    for (auto& weight : weights) {
        weight /= maximumWeight;
    }

    // chaos game
    std::mt19937 rng{seed_};
    std::discrete_distribution<std::size_t> chooseTransform(weights.begin(), weights.end());
    Point point{};
    for (int i = 0; i < kBurnInSteps; ++i) {
        const auto index = chooseTransform(rng);
        point = transforms_[index].apply(point);
        if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
            return;
        }
    }
    double minX = point.x;
    double maxX = point.x;
    double minY = point.y;
    double maxY = point.y;
    for (int i = 0; i < kBoundsSamples; ++i) {
        const auto index = chooseTransform(rng);
        point = transforms_[index].apply(point);
        if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
            return;
        }
        minX = std::min(minX, point.x);
        maxX = std::max(maxX, point.x);
        minY = std::min(minY, point.y);
        maxY = std::max(maxY, point.y);
    }

    if (previousBounds != nullptr) {
        std::array<double, 4> bounds{minX, maxX, minY, maxY};
        for (std::size_t i = 0; i < bounds.size(); ++i)
            bounds[i] = (0.75 * (*previousBounds)[i]) + (0.25 * bounds[i]);
        // Expand immediately to include new extrema, ease inward as the shape shrinks.
        minX = std::min(minX, bounds[0]);
        maxX = std::max(maxX, bounds[1]);
        minY = std::min(minY, bounds[2]);
        maxY = std::max(maxY, bounds[3]);
    }
    lastBounds_ = {minX, maxX, minY, maxY};
    const double spanX = maxX - minX;
    const double spanY = maxY - minY;
    if (!std::isfinite(spanX) || !std::isfinite(spanY)) {
        return;
    }
    const double centerX = minX + (spanX / 2.0);
    const double centerY = minY + (spanY / 2.0);

    // avoid division by zero
    constexpr double kMinimumSpan = 1e-12;
    const double scaleX = (image.width() - 1) / std::max(spanX, kMinimumSpan);
    const double scaleY = (image.height() - 1) / std::max(spanY, kMinimumSpan);
    fitScale_ = 0.9 * std::min(scaleX, scaleY);
    pixelCenterX_ = (image.width() - 1) / 2.0;
    pixelCenterY_ = (image.height() - 1) / 2.0;

    const double scale = fitScale_ * zoom_;
    const double viewX = centerX + offsetX_;
    const double viewY = centerY + offsetY_;

    for (int i = 0; i < pointCount_; ++i) {
        const auto index = chooseTransform(rng);
        point = transforms_[index].apply(point);
        if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
            image.fill(Color(0, 0, 0));
            return;
        }

        const double px = pixelCenterX_ + ((point.x - viewX) * scale);
        const double py = pixelCenterY_ - ((point.y - viewY) * scale);
        if (std::isfinite(px) && std::isfinite(py) && px >= 0.0 && py >= 0.0 && px <= image.width() - 1 &&
            py <= image.height() - 1) {
            image.set(static_cast<int>(std::lround(px)), static_cast<int>(std::lround(py)),
                      kTransformColors[index % kTransformColors.size()]);
        }
    }
}

bool IfsRenderer::onDrag(int dx, int dy) {
    if (fitScale_ <= 0.0 || (dx == 0 && dy == 0))
        return false;

    const double pixelsPerUnit = fitScale_ * zoom_;
    offsetX_ -= dx / pixelsPerUnit;
    offsetY_ += dy / pixelsPerUnit;
    return true;
}

bool IfsRenderer::onZoom(double factor, int px, int py) {
    if (fitScale_ <= 0.0 || !std::isfinite(factor) || factor <= 0.0)
        return false;

    const double nextZoom = std::clamp(zoom_ * factor, 0.05, 100.0);
    if (nextZoom == zoom_)
        return false;

    // Compensate for the scale change to keep the cursor over the same world point.
    const double difference = ((1.0 / zoom_) - (1.0 / nextZoom)) / fitScale_;
    offsetX_ += (px - pixelCenterX_) * difference;
    offsetY_ -= (py - pixelCenterY_) * difference;
    zoom_ = nextZoom;
    return true;
}

void IfsRenderer::resetView() {
    zoom_ = 1.0;
    offsetX_ = 0.0;
    offsetY_ = 0.0;
}

bool IfsRenderer::drawControls() {
    bool changed = false;
    const auto& all = presets();
    if (ImGui::BeginCombo("Fractal", preset_ >= 0 ? all[static_cast<std::size_t>(preset_)].name : "Custom")) {
        for (int i = 0; i < static_cast<int>(all.size()); ++i) {
            if (ImGui::Selectable(all[static_cast<std::size_t>(i)].name, i == preset_)) {
                loadPreset(i); // picking the same one again restores its coefficients
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::TextDisabled("More in data/*.ifs (File > Load definition)");
    ImGui::Separator();

    changed |= ImGui::SliderInt("Points", &pointCount_, 1, 2000000, "%d",
                                ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);

    if (ImGui::Button("New seed")) {
        const unsigned int next = std::random_device{}();
        seed_ = (next == seed_) ? seed_ + 1U : next;
        changed = true;
    }
    ImGui::SameLine();
    ImGui::Text("Seed: %u", seed_);

    changed |= drawTransformList();
    return changed;
}

bool IfsRenderer::drawTransformList() {
    bool changed = false;
    if (ImGui::Button("Add transform")) {
        transforms_.push_back({0.5, 0.0, 0.0, 0.5, 0.0, 0.0, 1.0});
        if (transforms_.size() == 1)
            resetView();
        changed = true;
    }
    const auto count = transforms_.size();
    auto removeIndex = count;
    auto swapIndex = count;
    for (std::size_t i = 0; i < count; ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::TreeNode("transform", "Transform %zu", i + 1)) {
            changed |= drawTransform(i);
            drawTransformButtons(i, removeIndex, swapIndex);
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    if (removeIndex < count) {
        transforms_.erase(transforms_.begin() + static_cast<std::ptrdiff_t>(removeIndex));
        changed = true;
    } else if (swapIndex < count) {
        std::swap(transforms_[swapIndex], transforms_[swapIndex + 1]);
        changed = true;
    }
    if (changed)
        preset_ = -1; // the combo shows "Custom"
    return changed;
}

bool IfsRenderer::hasOtherPositiveWeight(std::size_t index) const {
    for (std::size_t i = 0; i < transforms_.size(); ++i) {
        if (i != index && transforms_[i].p > 0.0)
            return true;
    }
    return false;
}

bool IfsRenderer::drawTransform(std::size_t index) {
    bool changed = false;
    auto& t = transforms_[index];
    ImGui::TextUnformatted("x' = a*x + b*y + e");
    changed |= coefficientInput("a", t.a);
    changed |= coefficientInput("b", t.b);
    changed |= coefficientInput("e", t.e);
    ImGui::TextUnformatted("y' = c*x + d*y + f");
    changed |= coefficientInput("c", t.c);
    changed |= coefficientInput("d", t.d);
    changed |= coefficientInput("f", t.f);
    double weight = t.p;
    // At least one transform must keep a positive weight, otherwise the chaos game has nothing to pick.
    if (coefficientInput("Weight (p)", weight) && weight >= 0.0 && (weight > 0.0 || hasOtherPositiveWeight(index))) {
        t.p = weight;
        changed = true;
    }
    return changed;
}

void IfsRenderer::drawTransformButtons(std::size_t index, std::size_t& removeIndex, std::size_t& swapIndex) const {
    const auto count = transforms_.size();
    const bool canRemove = count == 1 || transforms_[index].p == 0.0 || hasOtherPositiveWeight(index);
    ImGui::BeginDisabled(!canRemove);
    if (ImGui::Button("Remove"))
        removeIndex = index;
    ImGui::EndDisabled();
    if (!canRemove && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Give another transform a positive weight before removing this one.");
    ImGui::SameLine();
    ImGui::BeginDisabled(index == 0);
    if (ImGui::Button("Move up"))
        swapIndex = index - 1;
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(index + 1 == count);
    if (ImGui::Button("Move down"))
        swapIndex = index;
    ImGui::EndDisabled();
}

void IfsRenderer::loadDefinition(const std::string& path) {
    LineReader in = LineReader::fromFile(path);
    std::vector<AffineTransform> loaded;
    bool hasPositiveProbability{false};

    while (in.next()) {
        auto values = in.numbers(7);
        if (values[6] < 0) {
            in.fail("Parameter p (probability) must not be negative");
        }
        if (values[6] > 0) {
            hasPositiveProbability = true;
        }
        loaded.push_back({values[0], values[1], values[2], values[3], values[4], values[5], values[6]});
    }
    if (loaded.empty()) {
        in.fail("Definition must contain at least one transformation");
    }
    if (!hasPositiveProbability) {
        in.fail("At least one probability must be positive");
    }

    transforms_ = std::move(loaded);
    preset_ = -1;
    fitScale_ = 0.0;
    resetView();
}

void IfsRenderer::saveDefinition(const std::string& path) const {
    if (transforms_.empty()) {
        throw std::runtime_error("No IFS definition to save");
    }

    std::ofstream out(path);
    if (!out) {
        throw std::runtime_error("Cannot open file for writing: " + path);
    }

    out << std::setprecision(std::numeric_limits<double>::max_digits10);
    for (const auto& transform : transforms_) {
        out << transform.a << ' ' << transform.b << ' ' << transform.c << ' ' << transform.d << ' ' << transform.e
            << ' ' << transform.f << ' ' << transform.p << '\n';
    }
    out.close();
    if (!out) {
        throw std::runtime_error("Failed to write definition: " + path);
    }
}
