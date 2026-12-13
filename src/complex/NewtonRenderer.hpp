#pragma once

/**
 * @file
 * The Newton fractal.
 */

#include "complex/ComplexRenderer.hpp"

/**
 * Newton's method for the polynomial p(z) = z^n - 1, colored by the root each starting point converges to.
 *
 * Every pixel z_0 is iterated with
 *
 *     z_{k+1} = z_k - p(z_k) / p'(z_k) = ((n - 1) * z_k^n + 1) / (n * z_k^(n-1))
 *
 * until it is (almost) at one of the n roots e^(2*pi*i*j/n). The basins of the roots share a fractal
 * boundary. The hue comes from the palette at position j/n, the brightness drops with the number of steps.
 * For n = 3 this is the classic fractal of z^3 - 1 from the project plan.
 *
 * Owner: Jakub.
 */
class NewtonRenderer : public ComplexRenderer {
public:
    static constexpr int kMinDegree = 3;
    static constexpr int kMaxDegree = 8;

    /// Result of Newton's method for one starting point.
    struct Result {
        int root = -1;      ///< Index j of the root e^(2*pi*i*j/n) reached, -1 if it did not converge.
        int iterations = 0; ///< Steps taken.
    };

    NewtonRenderer();

    [[nodiscard]] const char* name() const override { return "Newton"; }

    [[nodiscard]] int degree() const { return degree_; }
    void setDegree(int n);

    /// Runs Newton's method for z^@p degree - 1 from (@p re, @p im). Static so tests can call it directly.
    [[nodiscard]] static Result solve(double re, double im, int degree, int maxIterations);

protected:
    /// escaped = converged to a root; iterations = steps taken (magnitudeSq is unused).
    [[nodiscard]] EscapeResult escapeAt(double re, double im) const override;
    [[nodiscard]] Color pixelColor(double re, double im) const override;
    bool drawExtraControls() override;

private:
    int degree_ = kMinDegree;
};
