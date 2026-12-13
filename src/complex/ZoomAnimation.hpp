#pragma once

/**
 * @file
 * Zoom animation of a complex fractal: frames from the start view down to the current view.
 */

#include "complex/ComplexView.hpp"
#include "core/Image.hpp"

#include <filesystem>
#include <string>

class ComplexRenderer;

/**
 * Generates a zoom animation into the current view of a ComplexRenderer and saves it as numbered
 * PNG/BMP frames, one frame per tick() so the window stays responsive and shows the frames as they appear.
 *
 * The zoom is geometric (the scale shrinks by the same ratio every frame, so the motion looks steady)
 * and keeps one point of the plane fixed on screen, see viewAt().
 */
class ZoomAnimation {
public:
    /**
     * Panel widgets (settings, Generate/Stop buttons, progress bar). Only draws, does not render.
     * @return true when the export was stopped, so the normal view must be shown again.
     */
    bool drawControls(const ComplexRenderer& renderer);

    /**
     * Starts the export into a fresh subdirectory of @p directory.
     * @param directory  Existing directory; the frames go to a new "zoom-animation-N" folder inside it.
     * @param from,to  First and last view, both for the output size width() x height().
     * @throws std::runtime_error if the directory does not exist.
     */
    void start(const std::filesystem::path& directory, const ComplexView& from, const ComplexView& to);

    /// Renders and saves the next frame. @return true when a new frame is ready to show.
    bool tick(const ComplexRenderer& renderer);

    /// Stops after the current frame.
    void stop();

    [[nodiscard]] bool running() const { return running_; }
    /// The last generated frame (empty before the first one).
    [[nodiscard]] const Image& frame() const { return frame_; }
    [[nodiscard]] int width() const { return width_; }
    [[nodiscard]] int height() const { return height_; }
    [[nodiscard]] int frameCount() const { return frames_; }

    /**
     * View of frame @p t in [0, 1] between @p from and @p to: the scale is interpolated geometrically
     * and the center so that one point of the plane keeps its position in the image (a true "zoom into
     * a point" instead of zooming and panning at the same time).
     */
    [[nodiscard]] static ComplexView viewAt(const ComplexView& from, const ComplexView& to, double t);

private:
    int frames_ = 120;
    int width_ = 800;
    int height_ = 600;
    int format_ = 0; ///< 0 = PNG, 1 = BMP.

    bool running_ = false;
    int written_ = 0;
    ComplexView from_, to_;
    Image frame_;
    std::filesystem::path output_;
    std::string message_;
};
