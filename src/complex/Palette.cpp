#include "complex/Palette.hpp"

#include "core/LineReader.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {

std::uint8_t lerpChannel(std::uint8_t a, std::uint8_t b, double t) {
    return static_cast<std::uint8_t>(std::lround(a + ((b - a) * t)));
}

Color lerp(Color a, Color b, double t) {
    return {lerpChannel(a.r, b.r, t), lerpChannel(a.g, b.g, t), lerpChannel(a.b, b.b, t)};
}

} // namespace

Palette::Palette(std::string name, std::vector<Stop> stops) : name_(std::move(name)), stops_(std::move(stops)) {}

Color Palette::sample(double t) const {
    if (stops_.empty())
        return {};
    t -= std::floor(t); // keep only the fractional part: [0, 1)

    // Find the first stop after t; we blend between the one before it and that one.
    std::size_t next = 0;
    while (next < stops_.size() && stops_[next].position <= t)
        ++next;

    // Wrap around: before the first stop we come from the last one, after the last we go to the first.
    const Stop& from = stops_[(next + stops_.size() - 1) % stops_.size()];
    const Stop& to = stops_[next % stops_.size()];
    double span = to.position - from.position;
    double offset = t - from.position;
    if (span <= 0.0)
        span += 1.0;
    if (offset < 0.0)
        offset += 1.0;
    return lerp(from.color, to.color, offset / span);
}

const std::vector<Palette>& Palette::builtins() {
    static const std::vector<Palette> kPalettes = {
        {
            "Classic",
            {
                {0.0, {0, 7, 100}},
                {0.16, {32, 107, 203}},
                {0.42, {237, 255, 255}},
                {0.6425, {255, 170, 0}},
                {0.8575, {0, 2, 0}},
            },
        },
        {
            "Fire",
            {
                {0.0, {10, 0, 0}},
                {0.3, {180, 20, 0}},
                {0.55, {255, 140, 0}},
                {0.75, {255, 240, 120}},
            },
        },
        {
            "Ocean",
            {
                {0.0, {0, 10, 40}},
                {0.35, {0, 90, 140}},
                {0.6, {60, 200, 190}},
                {0.8, {230, 255, 250}},
            },
        },
        {
            "Grayscale",
            {
                {0.0, {0, 0, 0}},
                {0.5, {255, 255, 255}},
            },
        },
    };
    return kPalettes;
}

Palette Palette::load(const std::string& path) {
    LineReader in = LineReader::fromFile(path);
    std::vector<Stop> stops;
    while (in.next()) {
        const std::vector<double> v = in.numbers(4); // position r g b
        if (v[0] < 0.0 || v[0] >= 1.0)
            in.fail("Position must be in [0, 1)");
        if (!stops.empty() && v[0] <= stops.back().position)
            in.fail("Positions must increase from line to line");
        Color c;
        for (int i = 1; i <= 3; ++i) {
            if (v[i] != std::floor(v[i]) || v[i] < 0.0 || v[i] > 255.0)
                in.fail("Color components must be integers 0..255");
        }
        c.r = static_cast<std::uint8_t>(v[1]);
        c.g = static_cast<std::uint8_t>(v[2]);
        c.b = static_cast<std::uint8_t>(v[3]);
        stops.push_back({v[0], c});
    }
    if (stops.size() < kMinStops)
        in.fail("A palette needs at least " + std::to_string(kMinStops) + " stops");
    return {std::filesystem::path(path).stem().string(), std::move(stops)};
}

void Palette::save(const std::string& path) const {
    std::ofstream out(path);
    if (!out)
        throw std::runtime_error("Cannot open file for writing: " + path);
    out << "# " << name_ << "\n# position r g b\n";
    out.precision(std::numeric_limits<double>::max_digits10);
    for (const Stop& s : stops_)
        out << s.position << ' ' << int{s.color.r} << ' ' << int{s.color.g} << ' ' << int{s.color.b} << '\n';
    out.close();
    if (!out)
        throw std::runtime_error("Failed to write palette: " + path);
}
