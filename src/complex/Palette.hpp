#pragma once

/**
 * @file
 * Color gradients for the complex fractals.
 */

#include "core/Color.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

/**
 * A cyclic color gradient defined by control points ("stops").
 *
 * sample(t) blends linearly between neighbouring stops. The gradient wraps around: after the last stop it
 * blends back into the first one, so sample(0.999) is close to sample(0.0). That matters because the
 * smooth iteration count keeps growing, and we map it onto the palette repeatedly (modulo 1); a seam
 * at t = 1 would show up as a hard edge in the image.
 *
 * Palettes can be saved to and loaded from `.pal` text files, one stop per line:
 * @code
 *     # position r g b
 *     0.0   0   7 100
 *     0.5 255 170   0
 * @endcode
 * Positions lie in [0, 1) and must increase; r, g, b are integers 0..255.
 */
class Palette {
public:
    /// One control point of the gradient.
    struct Stop {
        double position = 0.0; ///< Where this color sits, in [0, 1).
        Color color;           ///< The color at that position.
    };

    /// Smallest number of stops a palette may have (the editor does not remove below this).
    static constexpr std::size_t kMinStops = 2;

    /// @param name  Label shown in the panel.
    /// @param stops Control points sorted by position; must not be empty.
    Palette(std::string name, std::vector<Stop> stops);

    /// Color at position @p t; any real number is accepted, only its fractional part matters.
    [[nodiscard]] Color sample(double t) const;

    [[nodiscard]] const std::string& name() const { return name_; }
    void setName(std::string name) { name_ = std::move(name); }

    /// The control points, sorted by position.
    [[nodiscard]] const std::vector<Stop>& stops() const { return stops_; }
    /// Mutable access for the palette editor; the caller keeps the positions sorted.
    std::vector<Stop>& stops() { return stops_; }

    /// The built-in palettes offered in the panel (at least three, per the requirements).
    [[nodiscard]] static const std::vector<Palette>& builtins();

    /**
     * Reads a `.pal` file; the palette is named after the file.
     * @throws ParseError with the line number on invalid content, line 0 if the file cannot be opened.
     */
    [[nodiscard]] static Palette load(const std::string& path);
    /// Writes the palette in `.pal` format. @throws std::runtime_error on write failure.
    void save(const std::string& path) const;

private:
    std::string name_;
    std::vector<Stop> stops_;
};
