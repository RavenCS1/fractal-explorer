#include "TestUtil.hpp"
#include "core/Image.hpp"
#include "core/LineReader.hpp"

#include <cstddef>

namespace {

void testLineReaderSkipsCommentsAndCountsLines() {
    LineReader in = LineReader::fromString("# comment\n"
                                           "\n"
                                           "3   # number of transforms\n"
                                           "0.5 0 0 0.5 0 0 0.33\r\n"
                                           "0.5,0,0,0.5,0.5,0,0.33\n");

    CHECK(in.next());
    CHECK(in.lineNumber() == 3);
    CHECK(in.integer() == 3);

    CHECK(in.next());
    CHECK(in.lineNumber() == 4);
    const auto a = in.numbers(7);
    CHECK_NEAR(a[0], 0.5, 1e-12);
    CHECK_NEAR(a[6], 0.33, 1e-12);

    CHECK(in.next());
    const auto b = in.numbers(7); // commas are also separators
    CHECK_NEAR(b[4], 0.5, 1e-12);

    CHECK(!in.next());
}

void testLineReaderErrorsHaveLineNumbers() {
    LineReader in = LineReader::fromString("1 2 3\n\n1 2 abc\n1.5\n");
    CHECK(in.next());
    CHECK_PARSE_ERROR_LINE(in.numbers(4), 1); // wrong number of values
    CHECK(in.next());
    CHECK_PARSE_ERROR_LINE(in.numbers(), 3); // invalid number
    CHECK(in.next());
    CHECK_PARSE_ERROR_LINE(in.integer(), 4); // not an integer
}

void testLineReaderMissingFile() {
    CHECK_PARSE_ERROR_LINE(LineReader::fromFile("no_such_file.ifs"), 0);
}

void testLineReaderSignsAndExponents() {
    LineReader in = LineReader::fromString("-0.15 +0.28 1e-3\n");
    CHECK(in.next());
    const auto v = in.numbers(3);
    CHECK_NEAR(v[0], -0.15, 1e-12);
    CHECK_NEAR(v[1], 0.28, 1e-12);
    CHECK_NEAR(v[2], 0.001, 1e-12);
}

void testImageBasics() {
    Image img(4, 3, Color(1, 2, 3));
    CHECK(img.width() == 4);
    CHECK(img.height() == 3);
    CHECK(img.get(3, 2) == Color(1, 2, 3));

    img.set(-1, 0, Color(255, 0, 0)); // outside image — no effect, no crash
    img.set(4, 0, Color(255, 0, 0));
    img.set(2, 1, Color(9, 9, 9));
    CHECK(img.get(2, 1) == Color(9, 9, 9));
    const std::size_t redByteOfPixel21 = ((std::size_t{1} * 4) + 2) * 4; // (row * width + col) * 4 bytes
    CHECK(img.bytes()[redByteOfPixel21] == 9);                           // RGBA layout, row by row
}

void testDrawLine() {
    Image img(10, 10);
    const Color white(255, 255, 255);
    img.drawLine(0, 0, 9, 9, white);
    for (int i = 0; i < 10; ++i)
        CHECK(img.get(i, i) == white);

    Image img2(10, 10);
    img2.drawLine(-50, 5, 50, 5, white); // clipped to image
    for (int x = 0; x < 10; ++x)
        CHECK(img2.get(x, 5) == white);
}

void testDownsampleAverages() {
    Image img(4, 2, Color(0, 0, 0));
    img.set(0, 0, Color(255, 255, 255));
    img.set(1, 0, Color(255, 255, 255)); // left 2x2 block: half white
    img.set(2, 0, Color(40, 80, 120));
    img.set(3, 0, Color(40, 80, 120));
    img.set(2, 1, Color(40, 80, 120));
    img.set(3, 1, Color(40, 80, 120)); // right block: uniform
    const Image small = downsample(img, 2);
    CHECK(small.width() == 2);
    CHECK(small.height() == 1);
    CHECK(small.get(0, 0) == Color(128, 128, 128)); // (255 * 2 + 2) / 4, rounded
    CHECK(small.get(1, 0) == Color(40, 80, 120));
    CHECK(downsample(img, 1).get(3, 1) == img.get(3, 1));
}

void testDrawFittedKeepsAspect() {
    const Image src(2, 1, Color(255, 0, 0));
    Image dst(10, 10, Color(9, 9, 9));
    drawFitted(src, dst);
    // 2:1 into 10x10 -> a 10x5 band in the middle, black above and below.
    CHECK(dst.get(5, 5) == Color(255, 0, 0));
    CHECK(dst.get(0, 0) == Color(0, 0, 0));
    CHECK(dst.get(9, 9) == Color(0, 0, 0));
}

} // namespace

int main() {
    testLineReaderSkipsCommentsAndCountsLines();
    testLineReaderErrorsHaveLineNumbers();
    testLineReaderMissingFile();
    testLineReaderSignsAndExponents();
    testImageBasics();
    testDrawLine();
    testDownsampleAverages();
    testDrawFittedKeepsAspect();
    return testResult();
}
