#include "TestUtil.hpp"
#include "core/Image.hpp"
#include "core/ParseError.hpp"
#include "ifs/IfsAnimation.hpp"
#include "ifs/IfsRenderer.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

std::string tempFile(const char* name, const char* text) {
    const std::string path = (std::filesystem::temp_directory_path() / name).string();
    std::ofstream out(path);
    out << text;
    return path;
}

int coloredPixels(const Image& img) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            n += img.get(x, y) != Color(0, 0, 0) ? 1 : 0;
    return n;
}

void testBuiltInsArePresent() {
    const auto& presets = IfsRenderer::presets();
    CHECK(presets.size() >= 2);
    CHECK(std::string(presets[0].name) == "Sierpinski triangle");
    CHECK(std::string(presets[1].name) == "Barnsley fern");
    CHECK(presets[0].transforms.size() == 3);
    CHECK(presets[1].transforms.size() == 4);
}

void testDefaultDrawsSomething() {
    // Without loading a file the IFS mode shows the Sierpinski triangle.
    IfsRenderer r;
    CHECK(r.transforms().size() == 3);
    Image img(200, 150);
    r.render(img);
    CHECK(coloredPixels(img) > 1000);
}

void testLoadAndSaveDefinition() {
    const std::string path = tempFile("fe_test.ifs", "# fern\n"
                                                     " 0.00  0.00  0.00  0.16  0.00  0.00  0.01\n"
                                                     " 0.85  0.04 -0.04  0.85  0.00  1.60  0.85\n");
    IfsRenderer r;
    r.loadDefinition(path);
    CHECK(r.transforms().size() == 2);
    CHECK_NEAR(r.transforms()[1].f, 1.6, 1e-12);

    const std::string out = (std::filesystem::temp_directory_path() / "fe_test_out.ifs").string();
    r.saveDefinition(out);
    IfsRenderer again;
    again.loadDefinition(out);
    CHECK(again.transforms().size() == 2);
    CHECK_NEAR(again.transforms()[1].c, -0.04, 1e-15);
    (void)std::remove(path.c_str());
    (void)std::remove(out.c_str());
}

void testLoadErrorsKeepOldDefinition() {
    IfsRenderer r;
    const std::string bad = tempFile("fe_test_bad.ifs", "0.5 0 0 0.5 0 0 1\n0.5 0 0 0.5 0 0\n");
    CHECK_PARSE_ERROR_LINE(r.loadDefinition(bad), 2);
    CHECK(r.transforms().size() == 3); // still the Sierpinski triangle
    const std::string negative = tempFile("fe_test_neg.ifs", "0.5 0 0 0.5 0 0 -1\n");
    CHECK_PARSE_ERROR_LINE(r.loadDefinition(negative), 1);
    (void)std::remove(bad.c_str());
    (void)std::remove(negative.c_str());
}

void testExportKeepsDensity() {
    IfsRenderer r;
    Image small(100, 100);
    r.render(small);
    Image big(400, 400);
    r.renderExport(big, 4);
    // 16x the pixels and 16x the points: roughly 16x the colored pixels, not the same count spread thin.
    CHECK(coloredPixels(big) > 8 * coloredPixels(small));
}

void testAnimationDefaultsAndScenario() {
    IfsAnimation a;
    CHECK(a.fractalCount() == 2); // Sierpinski -> fern, ready without files
    Image img(160, 120);
    a.render(img);
    CHECK(coloredPixels(img) > 100);

    const std::string path = tempFile("fe_test.anim", "100 80 5000\n"
                                                      "3\n"
                                                      "1\n0.5 0 0 0.5 0 0 1\n"
                                                      "10\n"
                                                      "2\n0.5 0 0 0.5 0 0 1\n0.5 0 0 0.5 0.5 0 1\n"
                                                      "5\n"
                                                      "1\n0.5 0 0 0.5 0 0 1\n");
    a.loadScenario(path);
    CHECK(a.fractalCount() == 3);

    // Export into a temporary directory: 10 + 5 frames.
    const auto dir = std::filesystem::temp_directory_path() / "fe_test_anim";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directory(dir);
    a.start(dir, false);
    int ticks = 0;
    while (a.running() && ticks < 100) {
        (void)a.tick();
        ++ticks;
    }
    CHECK(!a.running());
    int files = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir))
        files += entry.is_regular_file() ? 1 : 0;
    CHECK(files == 15);
    std::filesystem::remove_all(dir);

    const std::string bad = tempFile("fe_test_bad.anim", "100 80 5000\n1\n");
    CHECK_PARSE_ERROR_LINE(a.loadScenario(bad), 2); // fewer than two fractals
    CHECK(a.fractalCount() == 3);                   // the old scenario stays
    (void)std::remove(path.c_str());
    (void)std::remove(bad.c_str());
}

} // namespace

int main() {
    testBuiltInsArePresent();
    testDefaultDrawsSomething();
    testLoadAndSaveDefinition();
    testLoadErrorsKeepOldDefinition();
    testExportKeepsDensity();
    testAnimationDefaultsAndScenario();
    return testResult();
}
