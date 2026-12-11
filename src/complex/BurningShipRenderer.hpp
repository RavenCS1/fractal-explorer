#pragma once

/**
 * @file
 * The Burning Ship fractal.
 */

#include "complex/ComplexRenderer.hpp"

/**
 * The Burning Ship: like the Mandelbrot set, but the real and imaginary parts of z are replaced by their
 * absolute values before squaring:
 *
 *     z_{n+1} = (|Re z_n| + i*|Im z_n|)^2 + c,  z_0 = 0
 *
 * Owner: Patryk.
 */
class BurningShipRenderer : public ComplexRenderer {
public:
    BurningShipRenderer();

    [[nodiscard]] const char* name() const override { return "Burning Ship"; }

protected:
    [[nodiscard]] EscapeResult escapeAt(double re, double im) const override;
};
