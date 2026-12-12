#pragma once

/**
 * @file
 * IFS fractals drawn with the chaos game.
 */

#include "core/FractalRenderer.hpp"
#include "ifs/AffineTransform.hpp"

#include <array>
#include <vector>

/**
 * Iterated function system (IFS) fractals such as the Sierpinski triangle or the Barnsley fern.
 *
 * Drawn with the chaos game: start anywhere, repeatedly apply a randomly chosen affine transform
 * (picked with its probability p) and plot each point, colored by the transform that produced it.
 * The image is scaled automatically to fit the attractor.
 *
 * Owner: Marcel.
 */
class IfsRenderer : public FractalRenderer {
public:
    [[nodiscard]] const char* name() const override { return "IFS"; }
    void render(Image& image) override;
    bool drawControls() override;
    bool onZoom(double factor, int px, int py) override;
    bool onDrag(int dx, int dy) override;
    void resetView() override;

    [[nodiscard]] const char* fileFilter() const override { return ".ifs"; }
    void loadDefinition(const std::string& path) override;
    void saveDefinition(const std::string& path) const override;

private:
    friend class IfsAnimation;
    void renderFrame(Image& image, const std::array<double, 4>* previousBounds);
    std::vector<AffineTransform> transforms_; ///< The loaded definition, one entry per line of the .ifs file.
    unsigned int seed_ = 4;
    int pointCount_ = 100000;

    std::array<double, 4> lastBounds_{};
    double zoom_ = 1.0;
    double offsetX_ = 0.0; ///< World-space offsets from the fitted center.
    double offsetY_ = 0.0;
    double fitScale_ = 0.0; ///< Pixels per world unit at the fitted zoom.
    double pixelCenterX_ = 0.0;
    double pixelCenterY_ = 0.0;
};
