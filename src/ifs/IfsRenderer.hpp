#pragma once

/**
 * @file
 * IFS fractals drawn with the chaos game.
 */

#include "core/FractalRenderer.hpp"
#include "ifs/AffineTransform.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

/// A built-in IFS definition offered in the panel.
struct IfsPreset {
    const char* name;                        ///< Label in the panel, e.g. "Barnsley fern".
    std::vector<AffineTransform> transforms; ///< The same rows as an .ifs file.
};

/**
 * Iterated function system (IFS) fractals such as the Sierpinski triangle or the Barnsley fern.
 *
 * Drawn with the chaos game: start anywhere, repeatedly apply a randomly chosen affine transform
 * (picked with its probability p) and plot each point, colored by the transform that produced it.
 * The image is scaled automatically to fit the attractor.
 *
 * Starts with the built-in Sierpinski triangle; other built-ins are picked in the panel, and any .ifs file
 * (e.g. from the data/ directory) can be loaded through File > Load definition.
 *
 * Owner: Marcel.
 */
class IfsRenderer : public FractalRenderer {
public:
    IfsRenderer();

    [[nodiscard]] const char* name() const override { return "IFS"; }
    void render(Image& image) override;
    /// Same view, with the point count scaled to the larger image so the attractor looks equally dense.
    void renderExport(Image& image, int supersample) override;
    bool drawControls() override;
    bool onZoom(double factor, int px, int py) override;
    bool onDrag(int dx, int dy) override;
    void resetView() override;

    [[nodiscard]] const char* fileFilter() const override { return ".ifs"; }
    void loadDefinition(const std::string& path) override;
    void saveDefinition(const std::string& path) const override;

    /// Built-in definitions: the Sierpinski triangle (the default), the Barnsley fern and a few more.
    [[nodiscard]] static const std::vector<IfsPreset>& presets();
    /// Replaces the definition with built-in number @p index and resets the view.
    void loadPreset(int index);
    /// The current transforms.
    [[nodiscard]] const std::vector<AffineTransform>& transforms() const { return transforms_; }

private:
    friend class IfsAnimation;
    /**
     * Chaos game into @p image. With @p previousBounds (animation frames) the fitted area follows the
     * previous frame's bounding box smoothly instead of jumping.
     */
    void renderFrame(Image& image, const std::array<double, 4>* previousBounds);
    bool drawTransformList();
    bool drawTransform(std::size_t index);
    void drawTransformButtons(std::size_t index, std::size_t& removeIndex, std::size_t& swapIndex) const;
    [[nodiscard]] bool hasOtherPositiveWeight(std::size_t index) const;

    std::vector<AffineTransform> transforms_; ///< The loaded definition, one entry per line of the .ifs file.
    unsigned int seed_ = 4;
    int pointCount_ = 100000;
    int preset_ = 0;         ///< Index into presets(), -1 = loaded from a file or edited in the panel.
    long long lastArea_ = 0; ///< Pixel count of the last image passed to render().

    std::array<double, 4> lastBounds_{};
    double zoom_ = 1.0;
    double offsetX_ = 0.0; ///< World-space offsets from the fitted center.
    double offsetY_ = 0.0;
    double fitScale_ = 0.0; ///< Pixels per world unit at the fitted zoom.
    double pixelCenterX_ = 0.0;
    double pixelCenterY_ = 0.0;
};
