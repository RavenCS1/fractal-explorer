#pragma once

/**
 * @file
 * Morphing animation through a sequence of IFS fractals.
 */

#include "core/FractalRenderer.hpp"
#include "ifs/AffineTransform.hpp"
#include "ifs/IfsRenderer.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

/**
 * Smooth transition ("morphing") through two or more IFS fractals, saved as numbered PNG/BMP frames.
 *
 * Every coefficient is interpolated linearly, w(t) = (1 - t) * w_A + t * w_B. When the two fractals have a
 * different number of transforms, the smaller set is padded with copies of its most probable transform
 * (each copy takes half of the original's weight, so the attractor does not change).
 *
 * The sequence starts as Sierpinski triangle -> Barnsley fern. Each fractal can be a built-in or an .ifs file,
 * more fractals are added in the panel, or a whole sequence is loaded from an .anim scenario file:
 * @code
 *     800 600 200000     # frame width, height, points per frame
 *     2                  # number of fractals
 *     3                  # fractal 1: number of transforms, then that many "a b c d e f p" rows
 *     ...
 *     100                # frames of the transition to the next fractal
 *     4                  # fractal 2
 *     ...
 * @endcode
 *
 * One frame is generated and saved per tick(), so the window keeps showing the frames as they are made and
 * the export can be stopped at any time.
 *
 * Owner: Marcel.
 */
class IfsAnimation : public FractalRenderer {
public:
    IfsAnimation();

    [[nodiscard]] const char* name() const override { return "IFS animation"; }
    bool drawControls() override;
    bool tick() override;
    /// Shows the last generated frame, or the first fractal of the sequence before the export starts.
    void render(Image& image) override;

    /// Loads an .anim scenario. @throws ParseError with the line number; the current sequence stays on error.
    void loadScenario(const std::string& path);
    /// Starts exporting into a fresh subdirectory of @p directory. @throws std::runtime_error.
    void start(const std::filesystem::path& directory, bool bmp);

    /// Number of fractals in the sequence.
    [[nodiscard]] std::size_t fractalCount() const { return shapes_.size(); }
    [[nodiscard]] bool running() const { return running_; }

private:
    using Definition = std::vector<AffineTransform>;

    void setPreset(std::size_t slot, int preset);
    void addFractal();
    void removeFractal(std::size_t slot);
    bool drawSequence();
    bool drawFileDialog();

    std::vector<Definition> shapes_;  ///< The fractals of the sequence, in order.
    std::vector<int> durations_;      ///< durations_[i] = frames of the transition shapes_[i] -> shapes_[i + 1].
    std::vector<std::string> labels_; ///< Name shown for each fractal (built-in name or file name).
    int width_ = 800, height_ = 600, points_ = 100000;
    int format_ = 0;       ///< 0 = PNG, 1 = BMP.
    int selectedFile_ = 0; ///< What the open file dialog is for: fractal slot, or a kPick* constant (.cpp).
    bool running_ = false, bmp_ = false;
    bool previewIsFrame_ = false; ///< preview_ holds an exported frame (otherwise the first fractal is shown).
    std::size_t segment_ = 0;
    int frame_ = 0;
    long long written_ = 0, total_ = 0;
    Definition from_, to_;
    IfsRenderer renderer_;
    Image preview_;
    std::filesystem::path output_;
    std::string message_;
};
