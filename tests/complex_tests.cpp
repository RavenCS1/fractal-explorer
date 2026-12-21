#include "TestUtil.hpp"
#include "complex/ComplexView.hpp"
#include "complex/Escape.hpp"
#include "complex/JuliaRenderer.hpp"
#include "complex/MandelbrotRenderer.hpp"
#include "complex/MultibrotRenderer.hpp"
#include "complex/NewtonRenderer.hpp"
#include "complex/Palette.hpp"
#include "complex/ZoomAnimation.hpp"
#include "core/Image.hpp"
#include "core/ParseError.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

// --- iteration (known results from the project plan) ---

void testKnownMandelbrotPoints() {
    // c = 0: z stays 0 forever -> in the set.
    CHECK(!iterateQuadratic(0, 0, 0, 0, 1000, 4.0).escaped);
    // c = -1: z cycles 0, -1, 0, -1 ... -> in the set.
    CHECK(!iterateQuadratic(0, 0, -1, 0, 1000, 4.0).escaped);
    // c = 1: z = 0, 1, 2, 5 -> |5|^2 = 25 > 4, detected after 3 steps.
    const EscapeResult r = iterateQuadratic(0, 0, 1, 0, 1000, 4.0);
    CHECK(r.escaped);
    CHECK(r.iterations == 3);
    CHECK_NEAR(r.magnitudeSq, 25.0, 1e-12);
    // c = i: z = 0, i, -1+i, -i, -1+i, ... -> bounded.
    CHECK(!iterateQuadratic(0, 0, 0, 1, 1000, 4.0).escaped);
}

void testCardioidShortcutAgreesWithIteration() {
    for (int i = 0; i <= 50; ++i) {
        for (int k = 0; k <= 48; ++k) {
            const double x = -2.0 + (i * 0.05);
            const double y = -1.2 + (k * 0.05);
            if (insideMainCardioidOrBulb(x, y)) {
                CHECK(!iterateQuadratic(0, 0, x, y, 2000, 4.0).escaped);
            }
        }
    }
    CHECK(insideMainCardioidOrBulb(0, 0));
    CHECK(insideMainCardioidOrBulb(-1, 0));
    CHECK(!insideMainCardioidOrBulb(1, 0));
}

void testSmoothCountIsContinuous() {
    // Walk along the real axis outside the set; integer counts jump, smooth values must not.
    double previous = -1.0;
    for (int i = 0; i < 2400; ++i) {
        const double x = 0.26 + (i * 1e-4);
        const EscapeResult r = iterateQuadratic(0, 0, x, 0, 10000, kSmoothBailoutSq);
        CHECK(r.escaped);
        const double nu = smoothIterationCount(r);
        if (previous >= 0.0)
            CHECK(std::abs(nu - previous) < 0.5);
        previous = nu;
    }
}

// --- view: pixel <-> complex plane, zoom, pan ---

void testViewMapping() {
    ComplexView v;
    v.centerX = -0.5;
    v.centerY = 0.25;
    v.scale = 0.01;
    CHECK_NEAR(v.toRe(50, 100), -0.5, 1e-12); // image center -> view center
    CHECK_NEAR(v.toIm(40, 80), 0.25, 1e-12);
    CHECK_NEAR(v.toRe(60, 100), -0.4, 1e-12); // 10 px right = +0.1
    CHECK_NEAR(v.toIm(30, 80), 0.35, 1e-12);  // 10 px up = +0.1 (y axis flipped)
}

void testZoomKeepsPointUnderCursor() {
    ComplexView v;
    v.scale = 0.01;
    const int w = 200;
    const int h = 100;
    const double beforeRe = v.toRe(30, w);
    const double beforeIm = v.toIm(70, h);
    CHECK(v.zoomAt(2.0, 30, 70, w, h));
    CHECK_NEAR(v.scale, 0.005, 1e-15);
    CHECK_NEAR(v.toRe(30, w), beforeRe, 1e-12);
    CHECK_NEAR(v.toIm(70, h), beforeIm, 1e-12);

    // Zoom limit: a huge factor clamps to kMinScale, and then nothing changes any more.
    v.zoomAt(1e30, 0, 0, w, h);
    CHECK_NEAR(v.scale, ComplexView::kMinScale, 1e-20);
    CHECK(!v.zoomAt(2.0, 0, 0, w, h));
}

void testPanFollowsCursor() {
    ComplexView v;
    v.scale = 0.01;
    const double re = v.toRe(10, 100);
    const double im = v.toIm(10, 100);
    v.pan(15, -5); // drag the image 15 px right and 5 px up
    CHECK_NEAR(v.toRe(25, 100), re, 1e-12);
    CHECK_NEAR(v.toIm(5, 100), im, 1e-12);
}

void testFitShowsWholeArea() {
    const ComplexView v = ComplexView::fit(-0.75, 0, 3.0, 2.6, 800, 400); // wide image: height decides
    CHECK_NEAR(v.scale, 2.6 / 400, 1e-12);
    CHECK(v.toRe(0, 800) <= -0.75 - 1.5);
    CHECK(v.toRe(800, 800) >= -0.75 + 1.5);
}

// --- palette ---

void testPaletteWrapsAround() {
    const Palette p("test", {{0.0, Color(0, 0, 0)}, {0.5, Color(200, 100, 50)}});
    CHECK(p.sample(0.0) == Color(0, 0, 0));
    CHECK(p.sample(0.5) == Color(200, 100, 50));
    CHECK(p.sample(0.25) == Color(100, 50, 25));
    CHECK(p.sample(0.75) == Color(100, 50, 25)); // blends back towards the first stop
    CHECK(p.sample(1.25) == p.sample(0.25));     // only the fractional part matters
    CHECK(p.sample(-0.75) == p.sample(0.25));
    CHECK(Palette::builtins().size() >= 3);
}

// --- renderers (headless: render() must not need a window) ---

void testMandelbrotRender() {
    MandelbrotRenderer m;
    Image img(120, 80);
    m.render(img);
    // Start view is centered at -0.75: the center pixel lies in the set (black),
    // the top-left corner (-2.25 + 1.3i) is far outside (colored).
    CHECK(img.get(60, 40) == Color(0, 0, 0));
    CHECK(img.get(0, 0) != Color(0, 0, 0));
}

void testRightClickPicksC() {
    MandelbrotRenderer m;
    Image img(100, 100);
    m.render(img);
    double re = 99;
    double im = 99;
    m.onPickC = [&](double r, double i) {
        re = r;
        im = i;
    };
    m.onClick(MouseButton::Right, 50, 50);
    CHECK_NEAR(re, -0.75, 1e-12);
    CHECK_NEAR(im, 0.0, 1e-12);
}

void testJuliaDependsOnC() {
    JuliaRenderer j;
    Image a(60, 40);
    Image b(60, 40);
    j.render(a);
    j.setC(0.4, 0.4); // outside the Mandelbrot set -> disconnected "dust"
    j.render(b);
    int different = 0;
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 60; ++x)
            different += a.get(x, y) != b.get(x, y) ? 1 : 0;
    CHECK(different > 100);
}

// --- Multibrot: z -> z^d + c ---

void testMultibrotKnownPoints() {
    // c = 0: z stays 0 for every power.
    for (int d = 2; d <= 8; ++d)
        CHECK(!MultibrotRenderer::iterate(0, 0, d, 1000, 4.0).escaped);
    // d = 3, c = 1: z = 0, 1, 2, 9 -> |9|^2 = 81 > 4, detected after 3 steps.
    const EscapeResult r = MultibrotRenderer::iterate(1, 0, 3, 1000, 4.0);
    CHECK(r.escaped);
    CHECK(r.iterations == 3);
    CHECK_NEAR(r.magnitudeSq, 81.0, 1e-12);
    // d = 3, c = i: z = 0, i, i^3 + i = 0, i, 0, ... -> bounded.
    CHECK(!MultibrotRenderer::iterate(0, 1, 3, 1000, 4.0).escaped);
}

void testMultibrotPower2IsMandelbrot() {
    for (int i = 0; i <= 25; ++i) {
        for (int k = 0; k <= 24; ++k) {
            const double x = -2.0 + (i * 0.1);
            const double y = -1.2 + (k * 0.1);
            const EscapeResult a = MultibrotRenderer::iterate(x, y, 2, 500, kSmoothBailoutSq);
            const EscapeResult b = iterateQuadratic(0, 0, x, y, 500, kSmoothBailoutSq);
            CHECK(a.escaped == b.escaped);
            CHECK(a.iterations == b.iterations);
        }
    }
}

void testMultibrotSmoothCountIsContinuous() {
    // d = 3 on the real axis: the set ends near c = 0.385. With the right base (3) the smooth value
    // changes gently; with base 2 it would jump by about 0.585 at every band edge.
    double previous = -1.0;
    for (int i = 0; i < 2000; ++i) {
        const double x = 0.40 + (i * 1e-4);
        const EscapeResult r = MultibrotRenderer::iterate(x, 0, 3, 10000, kSmoothBailoutSq);
        CHECK(r.escaped);
        const double nu = smoothIterationCount(r, 3.0);
        if (previous >= 0.0)
            CHECK(std::abs(nu - previous) < 0.5);
        previous = nu;
    }
}

void testMultibrotRender() {
    MultibrotRenderer m;
    m.setDegree(99); // clamped
    CHECK(m.degree() == MultibrotRenderer::kMaxDegree);
    m.setDegree(4);
    Image img(120, 100);
    m.render(img);
    // The view is centered at -0.25: c = -0.25 is in the set for d = 4 (black); the corner is far outside.
    CHECK(img.get(60, 50) == Color(0, 0, 0));
    CHECK(img.get(0, 0) != Color(0, 0, 0));
}

// --- multithreading: the image must not depend on the number of threads ---

bool sameImage(const Image& a, const Image& b) {
    if (a.width() != b.width() || a.height() != b.height())
        return false;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.get(x, y) != b.get(x, y))
                return false;
    return true;
}

void testThreadCountDoesNotChangeImage() {
    MandelbrotRenderer one;
    MandelbrotRenderer many;
    one.setThreadCount(1);
    many.setThreadCount(7); // odd count, more threads than some row blocks
    Image a(161, 97);
    Image b(161, 97);
    one.render(a);
    many.render(b);
    CHECK(sameImage(a, b));

    NewtonRenderer n1;
    NewtonRenderer n8;
    n1.setThreadCount(1);
    n8.setThreadCount(8);
    n1.render(a);
    n8.render(b);
    CHECK(sameImage(a, b));
}

// --- Newton fractal ---

void testNewtonFindsRoots() {
    // Starting at a root: converged right away to that root.
    CHECK(NewtonRenderer::solve(1.0, 0.0, 3, 50).root == 0);
    // Near each cube root of unity e^(2*pi*i*j/3) -> that root.
    CHECK(NewtonRenderer::solve(-0.5, 0.85, 3, 50).root == 1);
    CHECK(NewtonRenderer::solve(-0.5, -0.85, 3, 50).root == 2);
    // A positive real start always goes to 1.
    CHECK(NewtonRenderer::solve(5.0, 0.0, 3, 100).root == 0);
    // z = 0: derivative is zero, no root.
    CHECK(NewtonRenderer::solve(0.0, 0.0, 3, 50).root < 0);
    // z^4 - 1: roots 1, i, -1, -i.
    CHECK(NewtonRenderer::solve(0.1, 2.0, 4, 100).root == 1);
    CHECK(NewtonRenderer::solve(-3.0, 0.1, 4, 100).root == 2);
}

void testNewtonRenderColorsBasins() {
    NewtonRenderer r;
    Image img(120, 90);
    r.render(img);
    // Start view centered at 0 with span 4: the right edge (x ~ 2) converges to root 1, the
    // upper-left area to e^(2*pi*i/3); different roots get different palette colors.
    const Color right = img.get(119, 45);
    const Color upperLeft = img.get(20, 5);
    CHECK(right != Color(0, 0, 0));
    CHECK(right != upperLeft);
}

// --- palette files ---

void testPaletteSaveLoadRoundTrip() {
    const std::string path = (std::filesystem::temp_directory_path() / "fe_test_palette.pal").string();
    const Palette original("original", {{0.0, Color(1, 2, 3)}, {0.25, Color(250, 128, 0)}, {0.9, Color(9, 9, 9)}});
    original.save(path);
    const Palette loaded = Palette::load(path);
    CHECK(loaded.stops().size() == 3);
    CHECK(loaded.name() == "fe_test_palette");
    for (int i = 0; i < 20; ++i)
        CHECK(loaded.sample(i * 0.05) == original.sample(i * 0.05));
    (void)std::remove(path.c_str());
}

void testPaletteLoadErrors() {
    const std::string path = (std::filesystem::temp_directory_path() / "fe_test_bad.pal").string();
    const auto write = [&path](const char* text) {
        std::ofstream out(path);
        out << text;
    };
    write("0.0 0 0 0\n0.5 255 255\n"); // missing component
    CHECK_PARSE_ERROR_LINE(Palette::load(path), 2);
    write("0.5 0 0 0\n0.2 1 1 1\n"); // positions not increasing
    CHECK_PARSE_ERROR_LINE(Palette::load(path), 2);
    write("# comment\n0.0 0 0 300\n0.5 1 1 1\n"); // component out of range
    CHECK_PARSE_ERROR_LINE(Palette::load(path), 2);
    write("0.0 0 0 0\n"); // only one stop
    CHECK_PARSE_ERROR_LINE(Palette::load(path), 1);
    (void)std::remove(path.c_str());
}

// --- zoom animation ---

void testZoomAnimationViews() {
    ComplexView from;
    from.centerX = -0.75;
    from.centerY = 0.0;
    from.scale = 0.01;
    ComplexView to;
    to.centerX = -0.743;
    to.centerY = 0.131;
    to.scale = 1e-6;

    const ComplexView v0 = ZoomAnimation::viewAt(from, to, 0.0);
    const ComplexView v1 = ZoomAnimation::viewAt(from, to, 1.0);
    CHECK_NEAR(v0.scale, from.scale, 1e-15);
    CHECK_NEAR(v0.centerX, from.centerX, 1e-12);
    CHECK_NEAR(v1.scale, to.scale, 1e-18);
    CHECK_NEAR(v1.centerY, to.centerY, 1e-12);

    // Geometric zoom: every step shrinks the scale by the same ratio.
    const double r1 = ZoomAnimation::viewAt(from, to, 0.25).scale / v0.scale;
    const double r2 = ZoomAnimation::viewAt(from, to, 0.5).scale / ZoomAnimation::viewAt(from, to, 0.25).scale;
    CHECK_NEAR(r1, r2, 1e-9);

    // One point of the plane keeps its pixel in every frame (here: a 400 x 300 image).
    const auto pixelOf = [](const ComplexView& v, double re) { return ((re - v.centerX) / v.scale) + 200.0; };
    const double fixedRe = to.centerX + ((to.centerX - from.centerX) / (from.scale - to.scale) * to.scale);
    const double p0 = pixelOf(v0, fixedRe);
    for (int i = 1; i <= 10; ++i)
        CHECK_NEAR(pixelOf(ZoomAnimation::viewAt(from, to, i * 0.1), fixedRe), p0, 1e-6);
}

void testExportShowsSameArea() {
    MandelbrotRenderer m;
    Image small(100, 80);
    m.render(small);
    m.onZoom(4.0, 30, 20);
    m.render(small);
    // A 3x larger export renders the same view: its pixel (3x, 3y) is the window's pixel (x, y).
    const ComplexView big = m.currentViewFor(300, 240);
    CHECK_NEAR(big.scale * 3.0, m.view().scale, 1e-15);
    CHECK_NEAR(big.centerX, m.view().centerX, 1e-15);
    Image exported(300, 240);
    m.renderExport(exported, 3);
    CHECK(exported.get(150, 120) == small.get(50, 40));
}

} // namespace

int main() {
    testKnownMandelbrotPoints();
    testCardioidShortcutAgreesWithIteration();
    testSmoothCountIsContinuous();
    testViewMapping();
    testZoomKeepsPointUnderCursor();
    testPanFollowsCursor();
    testFitShowsWholeArea();
    testPaletteWrapsAround();
    testMandelbrotRender();
    testRightClickPicksC();
    testJuliaDependsOnC();
    testMultibrotKnownPoints();
    testMultibrotPower2IsMandelbrot();
    testMultibrotSmoothCountIsContinuous();
    testMultibrotRender();
    testThreadCountDoesNotChangeImage();
    testNewtonFindsRoots();
    testNewtonRenderColorsBasins();
    testPaletteSaveLoadRoundTrip();
    testPaletteLoadErrors();
    testZoomAnimationViews();
    testExportShowsSameArea();
    return testResult();
}
