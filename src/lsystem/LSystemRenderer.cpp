#include "lsystem/LSystemRenderer.hpp"

#include "core/Image.hpp"
#include "core/LineReader.hpp"
#include "lsystem/LSystemRenderer.hpp"
#include "lsystem/Turtle.hpp"

#include <imgui.h>

#include <stdexcept>
#include <utility>

LSystemRenderer::LSystemRenderer() {
    lsystem_.axiom = "F";
    lsystem_.rules['F'] = "F+F-F-F+F";
    lsystem_.angle = 90.0;
    lsystem_.iterations = 4;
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
    Turtle(lsystem_.angle).draw(commands_, image, Color(220, 220, 220));
}

bool LSystemRenderer::drawControls() {
    bool changed = false;
    if (ImGui::SliderInt("Iterations", &lsystem_.iterations, 0, LSystem::kMaxIterations)) {
        needsExpand_ = true; // a different iteration count means a different string
        changed = true;
    }
    auto angle = static_cast<float>(lsystem_.angle);
    if (ImGui::SliderFloat("Angle", &angle, 0.0F, 180.0F, "%.1f deg")) {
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
    needsExpand_ = true;
}

void LSystemRenderer::saveDefinition(const std::string& path) const {
    (void)path;
    throw std::runtime_error("Saving .lsys is not implemented yet");
}
