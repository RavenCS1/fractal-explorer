#pragma once

/**
 * @file
 * L-system mode (turtle graphics).
 */

#include "core/FractalRenderer.hpp"
#include "lsystem/LSystem.hpp"

#include <array>
#include <string>

/**
 * Draws an LSystem with turtle graphics.
 *
 * Starts with the built-in Koch curve; the Heighway dragon and a plant are built in too, and any .lsys file
 * (e.g. from the data/ directory) can be loaded through File > Load definition.
 *
 * Owner: Patryk.
 */
class LSystemRenderer : public FractalRenderer {
public:
    LSystemRenderer();

    [[nodiscard]] const char* name() const override { return "L-system"; }
    void render(Image& image) override;
    /// Same picture with lines @p supersample pixels thick, so they keep their weight after downsampling.
    void renderExport(Image& image, int supersample) override;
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
    void expandIfNeeded();
    void syncEditFields(); // copies axiom and rules from lsystem_ into the text fields
    bool applyEdit();      // parses the text fields; on error keeps the old L-system

    std::array<char, 256> axiomBuf_{};
    std::array<char, 2048> rulesBuf_{};
    std::string editError_; // last error from Apply, empty = OK

    int builtIn_ = 0; // index in kBuiltIns, -1 = loaded from a file or edited in the panel
};
