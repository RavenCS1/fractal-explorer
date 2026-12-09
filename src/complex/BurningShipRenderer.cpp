#include "complex/BurningShipRenderer.hpp"

#include <cmath>

// Start view: with the imaginary axis mirrored (see escapeAt()) the set lies in Re in [-2, 1],
// Im in [-0.45, 1.53]; add a small margin.
BurningShipRenderer::BurningShipRenderer() : ComplexRenderer(-0.5, 0.5, 3.2, 2.2) {}

EscapeResult BurningShipRenderer::escapeAt(double re, double im) const {
    // The imaginary part is mirrored, otherwise the ship is drawn upside down.
    const double cr = re;
    const double ci = -im;
    double zr = 0.0;
    double zi = 0.0;
    for (int n = 0; n < maxIterations(); ++n) {
        const double zr2 = zr * zr;
        const double zi2 = zi * zi;
        if (zr2 + zi2 > kSmoothBailoutSq)
            return {n, zr2 + zi2, true};
        // (|zr| + i*|zi|)^2 = (zr^2 - zi^2) + i*(2*|zr*zi|)
        zi = (2.0 * std::abs(zr * zi)) + ci;
        zr = zr2 - zi2 + cr;
    }
    return {maxIterations(), (zr * zr) + (zi * zi), false};
}
