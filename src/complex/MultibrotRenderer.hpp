#pragma once

/**
 * @file
 * The Multibrot fractal.
 */

#include "complex/ComplexRenderer.hpp"

/**
 * The Multibrot set: the Mandelbrot set generalised to an integer power d:
 *
 *     z_{n+1} = z_n^d + c,  z_0 = 0
 *
 * For d = 2 it is exactly the Mandelbrot set; higher powers give d-1 fold symmetry.
 *
 * Owner: Patryk.
 */
class MultibrotRenderer : public ComplexRenderer {
public:
    static constexpr int kMinDegree = 2;
    static constexpr int kMaxDegree = 8;

    MultibrotRenderer();

    [[nodiscard]] int degree() const { return degree_; }
    void setDegree(int d);

    [[nodiscard]] const char* name() const override { return "Multibrot"; }

    /// Iterates z -> z^degree + c from z = 0. Static so tests can call it without a renderer.
    [[nodiscard]] static EscapeResult iterate(double cr, double ci, int degree, int maxIterations, double bailoutSq);

protected:
    [[nodiscard]] EscapeResult escapeAt(double re, double im) const override;
    bool drawExtraControls() override;
    [[nodiscard]] double escapeDegree() const override { return degree_; }

private:
    int degree_ = 3; ///< The power d, kept in [kMinDegree, kMaxDegree].
};
