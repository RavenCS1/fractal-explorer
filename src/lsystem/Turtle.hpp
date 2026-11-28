#pragma once
#include "core/Color.hpp"
// #include "core/Image.hpp"

#include <functional>
#include <stack>
#include <string>

class Image;

using SegmentFn = std::function<void(double x0, double y0, double x1, double y1)>;

struct TurtleState {
    double x = 0.0, y = 0.0, heading = 0.0;
};

struct Bounds {
    double minX, minY, maxX, maxY;
    bool empty = true;
    void add(double x, double y);
};

class Turtle {
public:
    /// Called for every drawn segment, from (x0, y0) to (x1, y1).
    using SegmentFn = std::function<void(double x0, double y0, double x1, double y1)>;

    static constexpr double kMargin = 0.05; ///< Empty border on each side, as a fraction of the image size.

    /// @p angleDeg is the turn for '+' and '-'; @p startHeadingDeg is the initial direction (0 = right).
    explicit Turtle(double angleDeg, double startHeadingDeg = 0.0);

    /// Pass 1: walks @p commands and returns the bounding box of all drawn segments (step length 1).
    [[nodiscard]] Bounds measure(const std::string& commands) const;

    /// Pass 2: draws @p commands into @p image, scaled and centered to fit with a margin.
    void draw(const std::string& commands, Image& image, Color color) const;

    /// Walks @p commands and calls @p onSegment for every drawn segment. Used by measure() and draw().
    void walk(const std::string& commands, const SegmentFn& onSegment) const;

private:
    double turn_;
    double startHeading_;
};
