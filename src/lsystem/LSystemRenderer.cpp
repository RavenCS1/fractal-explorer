#include "lsystem/LSystemRenderer.hpp"

#include "core/Image.hpp"
#include "core/LineReader.hpp"
#include "core/ParseError.hpp"
#include "lsystem/Turtle.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

struct BuiltIn {
    const char* name;
    const char* text; // the same format as a .lsys file
};

// The same definitions are in data/koch.lsys, data/smok_heighwaya.lsys and data/roslina.lsys.
const std::array<BuiltIn, 3> kBuiltIns = {
    {
        {"Koch curve", "axiom F\nrule F=F+F-F-F+F\nangle 90\niterations 4\n"},
        {"Heighway dragon", "axiom FX\nrule X=X+YF+\nrule Y=-FX-Y\nangle 90\niterations 10\n"},
        {"Plant", "axiom X\nrule X=F+[[X]-X]-F[-FX]+X\nrule F=FF\nangle 25\nheading 90\niterations 5\n"},
    },
};

constexpr Color kBackground(20, 20, 30);
constexpr Color kLineColor(220, 220, 220);

// Copies s into a zero-terminated buffer for ImGui (cut if too long).
template <std::size_t N> void copyToBuffer(const std::string& s, std::array<char, N>& buf) {
    const std::size_t n = std::min(s.size(), N - 1);
    std::copy_n(s.begin(), n, buf.begin());
    buf[n] = '\0';
}

} // namespace

LSystemRenderer::LSystemRenderer() {
    loadBuiltIn(0);
}

void LSystemRenderer::loadBuiltIn(int index) {
    const BuiltIn& b = kBuiltIns[static_cast<std::size_t>(index)];
    LineReader in = LineReader::fromString(b.text);
    lsystem_ = LSystem::parse(in);
    builtIn_ = index;
    needsExpand_ = true;
    syncEditFields();
}

void LSystemRenderer::expandIfNeeded() {
    if (!needsExpand_)
        return;
    LSystem::Expansion e = lsystem_.expand();
    commands_ = std::move(e.text);
    limitReached_ = e.limitReached;
    iterationsDone_ = e.iterationsDone;
    needsExpand_ = false;
}

void LSystemRenderer::render(Image& image) {
    expandIfNeeded();
    image.fill(kBackground);
    Turtle(lsystem_.angle, lsystem_.heading).draw(commands_, image, kLineColor);
}

void LSystemRenderer::renderExport(Image& image, int supersample) {
    expandIfNeeded();
    image.fill(kBackground);
    Turtle(lsystem_.angle, lsystem_.heading).draw(commands_, image, kLineColor, supersample);
}

bool LSystemRenderer::drawControls() {
    bool changed = false;

    const char* preview = builtIn_ >= 0 ? kBuiltIns[static_cast<std::size_t>(builtIn_)].name : "Custom";
    if (ImGui::BeginCombo("Curve", preview)) {
        for (int i = 0; i < static_cast<int>(kBuiltIns.size()); ++i) {
            if (ImGui::Selectable(kBuiltIns[static_cast<std::size_t>(i)].name, i == builtIn_)) {
                loadBuiltIn(i); // picking the same curve again resets its iterations and angle
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::TextDisabled("More in data/*.lsys (File > Load definition)");

    ImGui::SeparatorText("Definition");
    ImGui::InputText("Axiom", axiomBuf_.data(), axiomBuf_.size());
    ImGui::InputTextMultiline("Rules", rulesBuf_.data(), rulesBuf_.size(),
                              ImVec2(0.0F, ImGui::GetTextLineHeight() * 6.0F));
    if (ImGui::Button("Apply") && applyEdit())
        changed = true;
    if (!editError_.empty())
        ImGui::TextColored(ImVec4(1.0F, 0.4F, 0.4F, 1.0F), "%s", editError_.c_str());
    ImGui::Separator();

    if (ImGui::SliderInt("Iterations", &lsystem_.iterations, 0, LSystem::kMaxIterations)) {
        needsExpand_ = true; // a different iteration count means a different string
        changed = true;
    }
    auto angle = static_cast<float>(lsystem_.angle);
    if (ImGui::SliderFloat("Angle", &angle, -180.0F, 180.0F, "%.1f deg")) {
        lsystem_.angle = angle; // only the turtle changes, the string stays the same
        changed = true;
    }
    if (limitReached_)
        ImGui::TextWrapped("Length limit reached: showing %d iterations.", iterationsDone_);
    return changed;
}

void LSystemRenderer::loadDefinition(const std::string& path) {
    LineReader in = LineReader::fromFile(path);
    lsystem_ = LSystem::parse(in); // throws ParseError -> the old L-system stays
    builtIn_ = -1;                 // combo shows "Custom"
    needsExpand_ = true;
    syncEditFields();
}

void LSystemRenderer::saveDefinition(const std::string& path) const {
    std::ofstream out(path);
    if (!out)
        throw std::runtime_error("Cannot open file for writing: " + path);
    out << lsystem_.toText();
    out.close();
    if (!out)
        throw std::runtime_error("Failed to write definition: " + path);
}

void LSystemRenderer::syncEditFields() {
    std::string rules;
    for (const auto& [symbol, replacement] : lsystem_.rules)
        rules += std::string(1, symbol) + "=" + replacement + "\n";
    copyToBuffer(lsystem_.axiom, axiomBuf_);
    copyToBuffer(rules, rulesBuf_);
    editError_.clear();
}

bool LSystemRenderer::applyEdit() {
    // Line 1 = axiom, line k+1 = k-th line of the Rules field (blank lines kept, so numbers match).
    std::string text = "axiom " + std::string(axiomBuf_.data()) + "\n";
    std::istringstream rules(rulesBuf_.data());
    for (std::string line; std::getline(rules, line);) {
        const bool blank = line.find_first_not_of(" \t\r") == std::string::npos;
        text += blank ? "\n" : "rule " + line + "\n";
    }
    text += "angle 0\niterations 0\n"; // required by the parser, ignored below

    try {
        LineReader in = LineReader::fromString(text);
        const LSystem edited = LSystem::parse(in);
        lsystem_.axiom = edited.axiom; // angle, heading and iterations stay as they are
        lsystem_.rules = edited.rules;
    } catch (const ParseError& e) {
        std::string msg = e.what(); // "Line N: ..."
        const std::size_t colon = msg.find(": ");
        if (colon != std::string::npos)
            msg = msg.substr(colon + 2);
        editError_ =
            (e.line() <= 1 ? std::string("Axiom: ") : "Rules, line " + std::to_string(e.line() - 1) + ": ") + msg;
        return false;
    }
    editError_.clear();
    builtIn_ = -1; // combo shows "Custom"
    needsExpand_ = true;
    return true;
}
