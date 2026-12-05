#include "ifs/IfsRenderer.hpp"

#include "core/LineReader.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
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

} // namespace

void IfsRenderer::render(Image& image) {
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
    std::mt19937 rng{kRngSeed};
    std::discrete_distribution<std::size_t> chooseTransform(weights.begin(), weights.end());
    Point point{};
    constexpr int kBurnIn{20};
    for (int i = 0; i < kBurnIn; ++i) {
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
    constexpr int kBoundsSamples{5000};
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

    constexpr int kPointCount{100000};
    for (int i = 0; i < kPointCount; ++i) {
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
    const double difference = (1.0 / zoom_ - 1.0 / nextZoom) / fitScale_;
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
    ImGui::TextWrapped("Load an .ifs definition using File > Load definition.");
    ImGui::Text("Transforms: %zu", transforms_.size());
    ImGui::TextUnformatted("Chaos game: 100,000 points");
    return false;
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
