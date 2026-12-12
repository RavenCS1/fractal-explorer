#include "complex/MultibrotRenderer.hpp"

#include <imgui.h>

#include <algorithm>
// Start view: for powers 2..8 the set fits in Re in [-1.5, 1.0], Im in [-1.4, 1.4]; add a small margin.
MultibrotRenderer::MultibrotRenderer() : ComplexRenderer(-0.25, 0.0, 3.6, 3.0) {}

EscapeResult MultibrotRenderer::iterate(double cr, double ci, int degree, int maxIterations, double bailoutSq) {
    double zr = 0.0;
    double zi = 0.0;
    for (int n = 0; n < maxIterations; ++n) {
        const double magnitudeSq = (zr * zr) + (zi * zi);
        if (magnitudeSq > bailoutSq)
            return {n, magnitudeSq, true};
        // z^degree by repeated multiplication: pow = pow * z, (degree - 1) times.
        double powRe = zr;
        double powIm = zi;
        for (int k = 1; k < degree; ++k) {
            const double nextRe = (powRe * zr) - (powIm * zi);
            powIm = (powRe * zi) + (powIm * zr);
            powRe = nextRe;
        }
        zr = powRe + cr;
        zi = powIm + ci;
    }
    return {maxIterations, (zr * zr) + (zi * zi), false};
}

EscapeResult MultibrotRenderer::escapeAt(double re, double im) const {
    return iterate(re, im, degree_, maxIterations(), kSmoothBailoutSq);
}

void MultibrotRenderer::setDegree(int d) {
    degree_ = std::clamp(d, kMinDegree, kMaxDegree);
}

bool MultibrotRenderer::drawExtraControls() {
    bool changed = false;
    int d = degree_;
    if (ImGui::SliderInt("Power", &d, kMinDegree, kMaxDegree)) {
        setDegree(d);
        changed = true;
    }
    ImGui::Separator();
    return changed;
}
