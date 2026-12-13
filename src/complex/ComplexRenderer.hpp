#pragma once

/**
 * @file
 * Shared base for the complex-plane fractals (Mandelbrot, Julia, Burning Ship, Multibrot, Newton).
 */

#include "complex/ComplexView.hpp"
#include "complex/Escape.hpp"
#include "complex/Palette.hpp"
#include "complex/ZoomAnimation.hpp"
#include "core/FractalRenderer.hpp"

#include <cstddef>
#include <string>
#include <vector>

/**
 * Everything the complex fractals have in common: the view (zoom/pan), iteration limit, palettes and the
 * palette editor, coloring, the multithreaded per-pixel render loop, the zoom animation and the shared
 * panel widgets.
 *
 * A concrete fractal only says how one point of the plane is iterated (escapeAt()); fractals that are not
 * colored by escape time (Newton) override pixelColor() instead.
 *
 * Rendering splits the rows between std::thread::hardware_concurrency() threads. Every pixel depends only
 * on its own coordinates and the parameters (which do not change during render()), so the threads share
 * nothing but a row counter and the result is identical to a single-threaded render.
 */
class ComplexRenderer : public FractalRenderer {
public:
    void render(Image& image) override;
    void renderExport(Image& image, int supersample) override;
    bool drawControls() override;
    bool tick() override;
    bool onZoom(double factor, int px, int py) override;
    bool onDrag(int dx, int dy) override;
    void resetView() override;
    [[nodiscard]] std::string statusText(int px, int py) const override;

    [[nodiscard]] const ComplexView& view() const { return view_; }
    [[nodiscard]] int maxIterations() const { return maxIterations_; }
    void setMaxIterations(int n);

    /// Number of render threads; 0 (the default) = one per hardware thread. Mainly for tests.
    void setThreadCount(int n) { threadCount_ = n; }

    /// Renders @p view into @p image (any size), using all render threads. Does not change any state.
    void renderView(Image& image, const ComplexView& view) const;
    /// The start view fitted to a @p width x @p height image.
    [[nodiscard]] ComplexView homeView(int width, int height) const;
    /// The current view adapted to a @p width x @p height image: same center, the same area stays visible.
    [[nodiscard]] ComplexView currentViewFor(int width, int height) const;

    /// The palettes offered in the panel: the built-ins followed by loaded ones.
    [[nodiscard]] const std::vector<Palette>& palettes() const { return palettes_; }
    /// Index of the selected palette in palettes().
    [[nodiscard]] int paletteIndex() const { return palette_; }

protected:
    /**
     * @param homeX,homeY  Center of the start view.
     * @param homeSpanX,homeSpanY  Area (in complex units) the start view must show.
     */
    ComplexRenderer(double homeX, double homeY, double homeSpanX, double homeSpanY);

    /// Iterates the point (@p re, @p im) of the plane. This is the only fractal-specific part.
    [[nodiscard]] virtual EscapeResult escapeAt(double re, double im) const = 0;

    /// Color of the point (@p re, @p im). The default colors escapeAt() by smooth escape time.
    [[nodiscard]] virtual Color pixelColor(double re, double im) const { return colorFor(escapeAt(re, im)); }

    /// Extra widgets drawn above the shared ones; returns true when the image must be recalculated.
    virtual bool drawExtraControls() { return false; }

    /// Power d of the iteration z -> z^d + c; used to smooth the coloring. Mandelbrot/Julia: 2.
    [[nodiscard]] virtual double escapeDegree() const { return 2.0; }

    /// The selected palette.
    [[nodiscard]] const Palette& palette() const { return palettes_[static_cast<std::size_t>(palette_)]; }
    /// Palette cycles per 32 iterations, set by the "Color density" slider.
    [[nodiscard]] double colorDensity() const { return colorDensity_; }

    /// Complex coordinates of a pixel in the last rendered image.
    [[nodiscard]] double pixelRe(int px) const { return view_.toRe(px, width_); }
    [[nodiscard]] double pixelIm(int py) const { return view_.toIm(py, height_); }

private:
    [[nodiscard]] Color colorFor(const EscapeResult& r) const;
    bool drawPaletteControls();
    bool drawPaletteEditor();
    bool drawPaletteFileDialogs();

    double homeX_, homeY_, homeSpanX_, homeSpanY_;
    ComplexView view_;
    bool needsFit_ = true; ///< Fit the start view on the next render (size is unknown until then).
    int width_ = 1;        ///< Size of the last rendered image, needed to map mouse pixels.
    int height_ = 1;
    int threadCount_ = 0;

    int maxIterations_ = 256;
    std::vector<Palette> palettes_ = Palette::builtins();
    int palette_ = 0;           ///< Index into palettes_.
    float colorDensity_ = 1.0F; ///< Palette cycles per 32 iterations.
    std::string paletteMessage_;

    ZoomAnimation zoomAnimation_;
};
