#pragma once

/**
 * @file
 * L-system mode (turtle graphics).
 */

#include "core/FractalRenderer.hpp"
#include "lsystem/LSystem.hpp"

#include <string>

/**
 * Draws an LSystem with turtle graphics.
 *
 * Owner: Patryk.
 * @todo Saving (.lsys) and built-in curves are not implemented yet.
 */
class LSystemRenderer : public FractalRenderer {
public:
    LSystemRenderer();

    [[nodiscard]] const char* name() const override { return "L-system"; }
    void render(Image& image) override;
    bool drawControls() override;

    [[nodiscard]] const char* fileFilter() const override { return ".lsys"; }
    void loadDefinition(const std::string& path) override;
    void saveDefinition(const std::string& path) const override;

private:
    LSystem lsystem_;
    std::string commands_;    // expanded string, kept between frames
    bool needsExpand_ = true; // axiom, rules or iterations changed -> expand again
    bool limitReached_ = false;
    int iterationsDone_ = 0;

    void loadBuiltIn(int index);

    int builtIn_ = 0;           // index in kBuiltIns, -1 = loaded from a file
    double startHeading_ = 0.0; // initial turtle direction (90 = up, for plants)
};
