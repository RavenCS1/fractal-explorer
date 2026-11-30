#include "lsystem/LSystemRenderer.hpp"

#include "core/Image.hpp"
#include "core/LineReader.hpp"
#include "lsystem/Turtle.hpp"

#include <imgui.h>

#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace {

struct BuiltIn {
    const char* name;
    const char* text; // the same format as a .lsys file
};

const BuiltIn kBuiltIns[] = {
    {"Koch curve", "axiom F\nrule F=F+F-F-F+F\nangle 90\niterations 4\n"},
    {"Heighway dragon", "axiom FX\nrule X=X+YF+\nrule Y=-FX-Y\nangle 90\niterations 10\n"},
    {"Plant", "axiom X\nrule X=F+[[X]-X]-F[-FX]+X\nrule F=FF\nangle 25\nheading 90\niterations 5\n"},
};

} // namespace

LSystemRenderer::LSystemRenderer() {
    loadBuiltIn(0);
}

void LSystemRenderer::loadBuiltIn(int index) {
    const BuiltIn& b = kBuiltIns[index];
    LineReader in = LineReader::fromString(b.text);
    lsystem_ = LSystem::parse(in);
    builtIn_ = index;
    needsExpand_ = true;
}

void LSystemRenderer::render(Image& image) {
    if (needsExpand_) {
        LSystem::Expansion e = lsystem_.expand();
        commands_ = std::move(e.text);
        limitReached_ = e.limitReached;
        iterationsDone_ = e.iterationsDone;
        needsExpand_ = false;
    }
    image.fill(Color(20, 20, 30));
    Turtle(lsystem_.angle, lsystem_.heading).draw(commands_, image, Color(220, 220, 220));
}

bool LSystemRenderer::drawControls() {
    bool changed = false;

    const char* preview = builtIn_ >= 0 ? kBuiltIns[builtIn_].name : "Custom (file)";
    if (ImGui::BeginCombo("Curve", preview)) {
        for (int i = 0; i < static_cast<int>(std::size(kBuiltIns)); ++i) {
            if (ImGui::Selectable(kBuiltIns[i].name, i == builtIn_)) {
                loadBuiltIn(i); // picking the same curve again resets its iterations and angle
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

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
    builtIn_ = -1;                 // combo shows "Custom (file)"
    startHeading_ = 0.0;
    needsExpand_ = true;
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
