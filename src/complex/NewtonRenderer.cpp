#include "complex/NewtonRenderer.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kConvergedSq = 1e-12;  // |step|^2 below this = at a root
constexpr double kShadePerStep = 0.08;  // brightness falls by this fraction per step (at density 1)
constexpr double kMinBrightness = 0.15; // the slowest points still show their root's color
} // namespace

// All roots of z^n - 1 lie on the unit circle; a 4 x 3 window around 0 shows them with their basins.
NewtonRenderer::NewtonRenderer() : ComplexRenderer(0.0, 0.0, 4.0, 3.0) {}

void NewtonRenderer::setDegree(int n) {
    degree_ = std::clamp(n, kMinDegree, kMaxDegree);
}

NewtonRenderer::Result NewtonRenderer::solve(double re, double im, int degree, int maxIterations) {
    double zr = re;
    double zi = im;
    for (int k = 0; k < maxIterations; ++k) {
        // w = z^(n-1) by repeated multiplication, then z^n = w * z.
        double wr = 1.0;
        double wi = 0.0;
        for (int j = 1; j < degree; ++j) {
            const double t = (wr * zr) - (wi * zi);
            wi = (wr * zi) + (wi * zr);
            wr = t;
        }
        const double denominator = degree * ((wr * wr) + (wi * wi)); // |n * w|^2 / n
        if (denominator == 0.0)
            return {-1, k}; // z = 0: the derivative vanishes, Newton's method is undefined
        // step = p(z) / p'(z) = (z^n - 1) / (n * w)
        const double pr = ((wr * zr) - (wi * zi)) - 1.0;
        const double pi = (wr * zi) + (wi * zr);
        // (pr + i*pi) / (n * (wr + i*wi)) = (pr + i*pi) * (wr - i*wi) / (n * |w|^2)
        const double stepRe = ((pr * wr) + (pi * wi)) / denominator;
        const double stepIm = ((pi * wr) - (pr * wi)) / denominator;
        zr -= stepRe;
        zi -= stepIm;
        if ((stepRe * stepRe) + (stepIm * stepIm) < kConvergedSq) {
            // The roots are e^(2*pi*i*j/n): the nearest one follows from the angle of z.
            const double turns = std::atan2(zi, zr) / (2.0 * kPi); // in (-0.5, 0.5]
            const auto j = static_cast<int>(std::lround(turns * degree));
            return {((j % degree) + degree) % degree, k + 1};
        }
    }
    return {-1, maxIterations};
}

EscapeResult NewtonRenderer::escapeAt(double re, double im) const {
    const Result r = solve(re, im, degree_, maxIterations());
    return {r.iterations, 0.0, r.root >= 0};
}

Color NewtonRenderer::pixelColor(double re, double im) const {
    const Result r = solve(re, im, degree_, maxIterations());
    if (r.root < 0)
        return {0, 0, 0};
    const Color base = palette().sample(static_cast<double>(r.root) / degree_);
    const double brightness = std::max(kMinBrightness, 1.0 - (kShadePerStep * colorDensity() * (r.iterations - 1)));
    const auto shade = [brightness](std::uint8_t c) { return static_cast<std::uint8_t>(std::lround(c * brightness)); };
    return {shade(base.r), shade(base.g), shade(base.b)};
}

bool NewtonRenderer::drawExtraControls() {
    bool changed = false;
    int n = degree_;
    if (ImGui::SliderInt("Power n (z^n - 1)", &n, kMinDegree, kMaxDegree)) {
        setDegree(n);
        changed = true;
    }
    ImGui::TextWrapped("Color = root the point converges to, brightness = number of steps.");
    ImGui::Separator();
    return changed;
}
