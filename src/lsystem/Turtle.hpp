#pragma once

/**
 * @file
 * Turtle graphics for L-systems.
 */

#include "core/Color.hpp"

#include <functional>
#include <string>

class Image;

/// Position and direction of the turtle; '[' saves it on a stack, ']' restores it.
struct TurtleState {
    double x = 0.0, y = 0.0, heading = 0.0; ///< Position in turtle steps, heading in radians (0 = right).
};

/// Axis-aligned bounding box of the drawn segments.
struct Bounds {
    double minX = 0.0, minY = 0.0, maxX = 0.0, maxY = 0.0;
    bool empty = true; ///< True until the first point is added.
    /// Grows the box to contain (@p x, @p y).
    void add(double x, double y);
};

/**
 * Interprets an expanded L-system string as turtle commands:
 *  - `F` move one step forward drawing a line, `f` move without drawing,
 *  - `+` / `-` turn left / right by the angle,
 *  - `[` / `]` save / restore the position and heading (branches),
 *  - any other symbol (X, Y, ...) is ignored.
 *
 * Drawing takes two passes: measure() finds the bounding box, draw() then scales and centers the
 * picture so it fits the image.
 *
 * Owner: Patryk.
 */
class Turtle {
public:
    /// Called for every drawn segment, from (x0, y0) to (x1, y1).
    using SegmentFn = std::function<void(double x0, double y0, double x1, double y1)>;

    static constexpr double kMargin = 0.05; ///< Empty border on each side, as a fraction of the image size.

    /// @p angleDeg is the turn for '+' and '-'; @p startHeadingDeg is the initial direction (0 = right).
    explicit Turtle(double angleDeg, double startHeadingDeg = 0.0);

    /// Pass 1: walks @p commands and returns the bounding box of all drawn segments (step length 1).
    [[nodiscard]] Bounds measure(const std::string& commands) const;

    /// Pass 2: draws @p commands into @p image, scaled and centered to fit with a margin,
    /// with lines @p thickness pixels wide.
    void draw(const std::string& commands, Image& image, Color color, int thickness = 1) const;

    /// Walks @p commands and calls @p onSegment for every drawn segment. Used by measure() and draw().
    void walk(const std::string& commands, const SegmentFn& onSegment) const;

private:
    double turn_;
    double startHeading_;
};
