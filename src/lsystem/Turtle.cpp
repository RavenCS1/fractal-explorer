#include "lsystem/Turtle.hpp"

#include "core/Image.hpp"

#include <algorithm>
#include <cmath>
#include <stack>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kEps = 1e-9;

double toRadians(double degrees) {
    return degrees * kPi / 180.0;
}

} // namespace

void Bounds::add(double x, double y) {
    if (empty) {
        minX = maxX = x;
        minY = maxY = y;
        empty = false;
        return;
    }
    minX = std::min(minX, x);
    maxX = std::max(maxX, x);
    minY = std::min(minY, y);
    maxY = std::max(maxY, y);
}

Turtle::Turtle(double angleDeg, double startHeadingDeg)
    : turn_(toRadians(angleDeg)), startHeading_(toRadians(startHeadingDeg)) {}

void Turtle::walk(const std::string& commands, const SegmentFn& onSegment) const {
    TurtleState s;
    s.heading = startHeading_;
    std::stack<TurtleState> saved;

    for (const char c : commands) {
        switch (c) {
        case 'F':
        case 'f': {
            const double nx = s.x + std::cos(s.heading);
            const double ny = s.y + std::sin(s.heading);
            if (c == 'F')
                onSegment(s.x, s.y, nx, ny);
            s.x = nx;
            s.y = ny;
            break;
        }
        case '+':
            s.heading += turn_;
            break;
        case '-':
            s.heading -= turn_;
            break;
        case '[':
            saved.push(s);
            break;
        case ']':
            if (!saved.empty()) { // an unmatched ']' is ignored instead of crashing
                s = saved.top();
                saved.pop();
            }
            break;
        default: // X, Y and other helper symbols: the turtle ignores them
            break;
        }
    }
}

Bounds Turtle::measure(const std::string& commands) const {
    Bounds b;
    walk(commands, [&b](double x0, double y0, double x1, double y1) {
        b.add(x0, y0);
        b.add(x1, y1);
    });
    return b;
}

void Turtle::draw(const std::string& commands, Image& image, Color color, int thickness) const {
    const Bounds b = measure(commands);
    if (b.empty || image.empty())
        return;

    // Scale: how many pixels one turtle step takes, so that the drawing fits inside the margins.
    const double w = b.maxX - b.minX;
    const double h = b.maxY - b.minY;
    const double availW = image.width() * (1.0 - (2.0 * kMargin));
    const double availH = image.height() * (1.0 - (2.0 * kMargin));
    double scale = 1.0;
    if (w > kEps && h > kEps)
        scale = std::min(availW / w, availH / h);
    else if (w > kEps)
        scale = availW / w;
    else if (h > kEps)
        scale = availH / h;

    // Center of the drawing goes to the center of the image. Screen y grows downwards, hence the minus.
    const double centerX = (b.minX + b.maxX) / 2.0;
    const double centerY = (b.minY + b.maxY) / 2.0;
    const double imageCenterX = image.width() / 2.0;
    const double imageCenterY = image.height() / 2.0;
    const auto toPx = [&](double x) { return static_cast<int>(std::lround(imageCenterX + ((x - centerX) * scale))); };
    const auto toPy = [&](double y) { return static_cast<int>(std::lround(imageCenterY - ((y - centerY) * scale))); };

    // A thick line = the 1-pixel line repeated with every offset of a thickness x thickness square.
    thickness = std::max(1, thickness);
    const int lo = -(thickness - 1) / 2;
    const int hi = lo + thickness;
    walk(commands, [&](double x0, double y0, double x1, double y1) {
        const int px0 = toPx(x0), py0 = toPy(y0), px1 = toPx(x1), py1 = toPy(y1);
        for (int oy = lo; oy < hi; ++oy)
            for (int ox = lo; ox < hi; ++ox)
                image.drawLine(px0 + ox, py0 + oy, px1 + ox, py1 + oy, color);
    });
}
