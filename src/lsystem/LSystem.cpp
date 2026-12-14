#include "lsystem/LSystem.hpp"

#include "core/LineReader.hpp"
#include "core/ParseError.hpp"

#include <array>
#include <charconv>
#include <cmath>

namespace {

bool isSpace(char c) {
    return c == ' ' || c == '\t';
}

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && isSpace(s[b]))
        ++b;
    while (e > b && isSpace(s[e - 1]))
        --e;
    return s.substr(b, e - b);
}

std::string removeSpaces(const std::string& s) {
    std::string out;
    for (const char c : s)
        if (!isSpace(c))
            out += c;
    return out;
}

// Parses the whole string as a real number, e.g. "90" or "22.5".
double parseNumber(const LineReader& in, const std::string& s) {
    const char* first = s.data();
    const char* last = s.data() + s.size();
    if (first != last && *first == '+') // from_chars does not accept a leading '+'
        ++first;

    double value = 0.0;
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (s.empty() || ec != std::errc() || ptr != last || !std::isfinite(value))
        in.fail("Invalid number: \"" + s + "\"");
    return value;
}

// Parses the whole string as an integer, e.g. "4" (but not "4.5").
int parseInteger(const LineReader& in, const std::string& s) {
    const char* first = s.data();
    const char* last = s.data() + s.size();
    if (first != last && *first == '+')
        ++first;

    int value = 0;
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (s.empty() || ec != std::errc() || ptr != last)
        in.fail("Expected an integer: \"" + s + "\"");
    return value;
}

// Fails on the second occurrence of a keyword that may appear only once.
void markSeen(const LineReader& in, bool& seen, const std::string& key) {
    if (seen)
        in.fail("Duplicate '" + key + "'");
    seen = true;
}

// "F=F+F-F-F+F" -> rules['F'] = "F+F-F-F+F"
void parseRule(const LineReader& in, const std::string& value, std::map<char, std::string>& rules) {
    const std::size_t eq = value.find('=');
    if (eq == std::string::npos)
        in.fail("Expected rule in form X=...");
    const std::string lhs = trim(value.substr(0, eq));          // "F"
    const std::string rhs = removeSpaces(value.substr(eq + 1)); // "F+F-F-F+F" (may be empty!)
    if (lhs.size() != 1)
        in.fail("Rule must replace exactly one symbol");
    if (!rules.emplace(lhs[0], rhs).second)
        in.fail(std::string("Duplicate rule for '") + lhs[0] + "'");
}

} // namespace

LSystem LSystem::parse(LineReader& in) {
    LSystem result;
    bool hasAxiom = false, hasAngle = false, hasIterations = false, hasHeading = false;

    while (in.next()) {
        const std::string& line = in.line(); // e.g. "rule F=F+F-F-F+F"
        const std::size_t space = line.find_first_of(" \t");
        const std::string key = line.substr(0, space);                                        // "rule"
        std::string value = (space == std::string::npos) ? "" : trim(line.substr(space + 1)); // "F=F+F-F-F+F"

        if (key == "axiom") {
            markSeen(in, hasAxiom, key);
            value = removeSpaces(value); // "F + F" -> "F+F"
            if (value.empty())
                in.fail("Empty axiom");
            result.axiom = value;
        } else if (key == "rule") {
            parseRule(in, value, result.rules);
        } else if (key == "angle") {
            markSeen(in, hasAngle, key);
            result.angle = parseNumber(in, value); // from_chars + in.fail on error
        } else if (key == "heading") {
            markSeen(in, hasHeading, key);
            result.heading = parseNumber(in, value);
        } else if (key == "iterations") {
            markSeen(in, hasIterations, key);
            const int n = parseInteger(in, value);
            if (n < 0 || n > kMaxIterations)
                in.fail("Iterations must be between 0 and " + std::to_string(kMaxIterations));
            result.iterations = n;
        } else {
            in.fail("Unknown keyword '" + key + "'");
        }
    }

    if (!hasAxiom)
        throw ParseError(0, "Missing 'axiom'");
    if (!hasAngle)
        throw ParseError(0, "Missing 'angle'");
    if (!hasIterations)
        throw ParseError(0, "Missing 'iterations'");
    return result;
}

LSystem::Expansion LSystem::expand(std::size_t maxLength) const {
    Expansion result;
    std::string cur = axiom;

    for (int i = 0; i < iterations; i++) {
        std::size_t nextLen = 0;

        for (const char c : cur) {
            const auto it = rules.find(c);
            nextLen += (it != rules.end()) ? it->second.size() : 1;
        }

        if (nextLen > maxLength) {
            result.limitReached = true;
            break;
        }

        std::string next;
        next.reserve(nextLen);

        for (const char c : cur) {
            const auto it = rules.find(c);
            if (it != rules.end())
                next += it->second;
            else
                next += c;
        }
        cur = std::move(next);
        ++result.iterationsDone;
    }

    result.text = std::move(cur);
    return result;
}

std::string LSystem::toText() const {
    std::string text = "axiom " + axiom + "\n";
    for (const auto& [symbol, replacement] : rules)
        text += std::string("rule ") + symbol + "=" + replacement + "\n";

    std::array<char, 32> buf{};
    const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), angle);
    text += "angle " + std::string(buf.data(), res.ptr) + "\n";
    if (heading != 0.0) {
        const auto h = std::to_chars(buf.data(), buf.data() + buf.size(), heading);
        text += "heading " + std::string(buf.data(), h.ptr) + "\n";
    }

    text += "iterations " + std::to_string(iterations) + "\n";
    return text;
}
