#include "core/Image.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

Image::Image(int width, int height, Color fill) {
    resize(width, height, fill);
}

void Image::resize(int width, int height, Color fill) {
    width_ = std::max(0, width);
    height_ = std::max(0, height);
    pixels_.assign(static_cast<std::size_t>(width_) * height_, fill);
}

void Image::fill(Color c) {
    std::fill(pixels_.begin(), pixels_.end(), c);
}

void Image::drawLine(int x0, int y0, int x1, int y1, Color c) {
    const int dx = std::abs(x1 - x0);
    const int dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    while (true) {
        set(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

Image downsample(const Image& source, int factor) {
    if (factor < 2)
        return source;
    const int w = source.width() / factor;
    const int h = source.height() / factor;
    Image result(w, h);
    const int samples = factor * factor;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int r = 0, g = 0, b = 0, a = 0;
            for (int sy = 0; sy < factor; ++sy) {
                for (int sx = 0; sx < factor; ++sx) {
                    const Color c = source.get((x * factor) + sx, (y * factor) + sy);
                    r += c.r;
                    g += c.g;
                    b += c.b;
                    a += c.a;
                }
            }
            // + samples / 2: round to nearest instead of truncating.
            const auto avg = [samples](int sum) { return static_cast<std::uint8_t>((sum + (samples / 2)) / samples); };
            result.set(x, y, Color(avg(r), avg(g), avg(b), avg(a)));
        }
    }
    return result;
}

void drawFitted(const Image& source, Image& target) {
    target.fill(Color(0, 0, 0));
    if (source.empty() || target.empty())
        return;
    const double scale = std::min(static_cast<double>(target.width()) / source.width(),
                                  static_cast<double>(target.height()) / source.height());
    const int w = std::max(1, static_cast<int>(source.width() * scale));
    const int h = std::max(1, static_cast<int>(source.height() * scale));
    const int left = (target.width() - w) / 2;
    const int top = (target.height() - h) / 2;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            target.set(left + x, top + y, source.get(x * source.width() / w, y * source.height() / h));
}
