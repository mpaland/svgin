///////////////////////////////////////////////////////////////////////////////
// \author (c) Marco Paland (info@paland.com)
//             2026, paland consult, Hannover, Germany
//
// \license The MIT License (MIT)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
//
// \brief svg test suite, public interface: size, position, scale, clipping and results
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cstdio>

using test::svg_doc;


namespace {

const svg::color_type RED   = 0xFFFF0000U;
const svg::color_type BLUE  = 0xFF0000FFU;
const svg::color_type GREEN = 0xFF008000U;

// an icon of 24 x 24 units: a frame, a disc and a diagonal
const char* const ICON =
  "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24'>"
  "<rect x='0' y='0' width='24' height='24' fill='blue'/>"
  "<rect x='2' y='2' width='20' height='20' fill='white'/>"
  "<circle cx='12' cy='12' r='7' fill='red'/>"
  "<path d='M4 4 L20 20' stroke='green' stroke-width='2'/>"
  "</svg>";


// size of a document
svg::info_type size(const std::string& doc, svg::result_type* result = nullptr)
{
  test::canvas cv(1, 1);
  svg::renderer renderer(cv, nullptr, 0U);
  svg::info_type info = { 99U, 99U };
  const svg::result_type r = renderer.info(doc.data(), doc.size(), info);
  if (result) {
    *result = r;
  }
  CHECK(cv.pixels == 0U);
  return info;
}


// render a document at a position
svg::result_type draw_at(test::canvas& cv, const std::string& doc, int x, int y, svg::scale_type scale = svg::scale_one,
                         const svg::rect_type* clip = nullptr, std::size_t ram = 65536U)
{
  std::vector<std::uint8_t> mem(ram + 1U);
  svg::renderer renderer(cv, mem.data(), ram);
  return renderer.render(doc.data(), doc.size(), static_cast<std::int16_t>(x), static_cast<std::int16_t>(y), scale, clip);
}

} // namespace


TEST_CASE("scale factor", "[api]")
{
  CHECK(svg::scale_one == 65536U);
  CHECK(svg::scale(1U, 1U) == 65536U);
  CHECK(svg::scale(2U, 1U) == 131072U);
  CHECK(svg::scale(1U, 2U) == 32768U);
  CHECK(svg::scale(3U, 2U) == 98304U);
  CHECK(svg::scale(1U, 3U) == 21845U);
  CHECK(svg::scale(2U, 3U) == 43691U);
  CHECK(svg::scale(65535U, 1U) == 0xFFFF0000U);
  CHECK(svg::scale(0U, 5U) == 0U);
  CHECK(svg::scale(5U, 0U) == svg::scale_one);
}


TEST_CASE("size of a document", "[api]")
{
  svg::result_type result = 0xFFU;
  svg::info_type info = size("<svg width='100' height='50'/>", &result);
  CHECK(result == svg::complete);
  CHECK(info.width == 100U);
  CHECK(info.height == 50U);

  // the viewBox is the size, if width and height are missing or percentages
  info = size("<svg viewBox='0 0 480 360'/>");
  CHECK(info.width == 480U);
  CHECK(info.height == 360U);
  info = size("<svg width='100%' height='100%' viewBox='10 20 48 36'/>");
  CHECK(info.width == 48U);
  CHECK(info.height == 36U);
  info = size("<svg width='200' viewBox='0 0 48 36'/>");
  CHECK(info.width == 200U);
  CHECK(info.height == 36U);

  // units, 96 dpi
  info = size("<svg width='1in' height='2.54cm'/>");
  CHECK(info.width == 96U);
  CHECK(info.height == 96U);
  info = size("<svg width='72pt' height='25.4mm'/>");
  CHECK(info.width == 96U);
  CHECK(info.height == 96U);
  info = size("<svg width='6pc' height='10px'/>");
  CHECK(info.width == 96U);
  CHECK(info.height == 10U);
  info = size("<svg width='10.4' height='10.6'/>");
  CHECK(info.width == 10U);
  CHECK(info.height == 11U);

  // no size
  info = size("<svg/>");
  CHECK(info.width == 0U);
  CHECK(info.height == 0U);
  info = size("<svg width='-5' height='abc' viewBox='0 0 0 10'/>");
  CHECK(info.width == 0U);
  CHECK(info.height == 0U);

  // the root element is found behind the prolog
  info = size("<?xml version='1.0'?>\n<!DOCTYPE svg PUBLIC 'a' 'b'>\n<!-- c -->\n<svg:svg width='7' height='8'></svg:svg>");
  CHECK(info.width == 7U);
  CHECK(info.height == 8U);
}


TEST_CASE("no document", "[api]")
{
  static const char* docs[] = { "", "   ", "text", "<html><svg width='5' height='5'/></html>", "<", "<svg", "</svg>", "<!-- <svg/> -->", "<?xml?>" };
  for (std::size_t i = 0U; i < sizeof(docs) / sizeof(docs[0]); ++i) {
    svg::result_type result = svg::complete;
    const svg::info_type info = size(docs[i], &result);
    CAPTURE(docs[i]);
    // a start tag without an end is a document
    CHECK(result == ((i == 5U) ? svg::complete : svg::no_document));
    CHECK(info.width == 0U);
    test::canvas cv(8, 8);
    CHECK(test::draw(cv, docs[i]) == result);
    CHECK(cv.pixels == 0U);
  }
  // no buffer at all
  test::canvas cv(8, 8);
  svg::renderer renderer(cv, nullptr, 0U);
  svg::info_type info;
  CHECK(renderer.info(nullptr, 0U, info) == svg::no_document);
  CHECK(renderer.render(nullptr, 0U, 0, 0) == svg::no_document);
  const svg::rect_type target = { 0, 0, 8, 8 };
  CHECK(renderer.render(nullptr, 0U, target) == svg::no_document);
  CHECK(cv.pixels == 0U);
}


TEST_CASE("position", "[api]")
{
  // the same pixels at every position
  test::canvas reference(64, 64);
  CHECK(draw_at(reference, ICON, 0, 0) == svg::complete);
  CHECK(reference.at(0, 0) == BLUE);
  CHECK(reference.at(23, 23) == BLUE);
  CHECK(reference.at(24, 24) == 0U);
  CHECK(reference.at(12, 9) == RED);
  CHECK(reference.at(6, 6) == GREEN);
  CHECK(reference.at(3, 12) == 0xFFFFFFFFU);
  static const int offsets[][2] = { { 1, 0 }, { 0, 1 }, { 7, 13 }, { 40, 40 }, { 33, 2 } };
  for (std::size_t i = 0U; i < sizeof(offsets) / sizeof(offsets[0]); ++i) {
    test::canvas cv(64, 64);
    const int ox = offsets[i][0], oy = offsets[i][1];
    CHECK(draw_at(cv, ICON, ox, oy) == svg::complete);
    CHECK(cv.outside == 0U);
    for (int y = 0; y < 64; ++y) {
      for (int x = 0; x < 64; ++x) {
        CAPTURE(ox, oy, x, y);
        REQUIRE(cv.at(x, y) == reference.at(x - ox, y - oy));
      }
    }
  }
}


TEST_CASE("position outside of the output", "[api]")
{
  // the output gets the pixels of the whole document, also if it is not visible
  test::canvas cv(16, 16);
  CHECK(draw_at(cv, ICON, -12, -12) == svg::complete);
  CHECK(cv.at(0, 3) == RED);
  CHECK(cv.at(11, 11) == BLUE);
  CHECK(cv.at(12, 12) == 0U);
  CHECK(cv.outside > 0U);

  // a clipping keeps the pixels inside
  test::canvas clipped(16, 16);
  const svg::rect_type screen = { 0, 0, 16, 16 };
  CHECK(draw_at(clipped, ICON, -12, -12, svg::scale_one, &screen) == svg::complete);
  CHECK(clipped.outside == 0U);
  CHECK(clipped.crc() == cv.crc());

  // far away
  test::canvas none(16, 16);
  CHECK(draw_at(none, ICON, 1000, -3000, svg::scale_one, &screen) == svg::complete);
  CHECK(draw_at(none, ICON, 32767, 32767, svg::scale_one, &screen) == svg::complete);
  CHECK(draw_at(none, ICON, -32768, -32768, svg::scale_one, &screen) == svg::complete);
  CHECK(none.pixels == 0U);
}


TEST_CASE("scale", "[api]")
{
  // twice the size
  test::canvas twice(64, 64);
  CHECK(draw_at(twice, ICON, 4, 4, svg::scale(2U, 1U)) == svg::complete);
  CHECK(twice.at(4, 4) == BLUE);
  CHECK(twice.at(51, 51) == BLUE);
  CHECK(twice.at(52, 52) == 0U);
  CHECK(twice.at(8, 8) == 0xFFFFFFFFU);
  CHECK(twice.at(7, 7) == BLUE);
  CHECK(twice.at(28, 20) == RED);
  CHECK(twice.outside == 0U);

  // half the size
  test::canvas half(64, 64);
  CHECK(draw_at(half, ICON, 10, 20, svg::scale(1U, 2U)) == svg::complete);
  CHECK(half.at(10, 20) == BLUE);
  CHECK(half.at(21, 31) == BLUE);
  CHECK(half.at(22, 32) == 0U);
  CHECK(half.at(11, 21) == 0xFFFFFFFFU);
  CHECK(half.at(16, 24) == RED);

  // any size: 24 * 1.5 = 36, 24 / 3 = 8, 24 * 2.5 = 60 pixel
  static const unsigned ratios[][3] = { { 3U, 2U, 36U }, { 1U, 3U, 8U }, { 5U, 2U, 60U }, { 1U, 1U, 24U }, { 1U, 24U, 1U } };
  for (std::size_t i = 0U; i < sizeof(ratios) / sizeof(ratios[0]); ++i) {
    test::canvas cv(64, 64);
    CHECK(draw_at(cv, ICON, 1, 2, svg::scale(static_cast<std::uint16_t>(ratios[i][0]), static_cast<std::uint16_t>(ratios[i][1]))) == svg::complete);
    const int n = static_cast<int>(ratios[i][2]);
    CAPTURE(n);
    CHECK(cv.alpha(1, 2) == 255U);
    CHECK(cv.alpha(n, n + 1) == 255U);
    CHECK(cv.alpha(n + 1, n + 1) == 0U);
    CHECK(cv.alpha(n, n + 2) == 0U);
    CHECK(cv.alpha(0, 2) == 0U);
    CHECK(cv.alpha(1, 1) == 0U);
  }

  // a scale of nothing
  test::canvas none(64, 64);
  CHECK(draw_at(none, ICON, 1, 2, 0U) == svg::complete);
  CHECK(draw_at(none, ICON, 1, 2, 1U) == svg::complete);
  CHECK(none.pixels == 0U);

  // a huge scale is limited to the size of the output coordinates
  test::canvas huge(64, 64);
  const svg::rect_type screen = { 0, 0, 64, 64 };
  CHECK(draw_at(huge, ICON, 0, 0, 0xFFFFFFFFU, &screen) == svg::complete);
  CHECK(huge.at(0, 0) == BLUE);
  CHECK(huge.at(63, 63) == BLUE);
  CHECK(huge.outside == 0U);
}


TEST_CASE("document without viewBox", "[api]")
{
  // user units are pixel, multiplied by the scale
  const std::string doc = "<svg width='20' height='10'><rect x='5' y='2' width='10' height='6' fill='red'/></svg>";
  test::canvas one(64, 64), three(64, 64);
  CHECK(draw_at(one, doc, 3, 3) == svg::complete);
  CHECK(one.at(8, 5) == RED);
  CHECK(one.at(17, 10) == RED);
  CHECK(one.at(7, 5) == 0U);
  CHECK(one.at(18, 10) == 0U);
  CHECK(draw_at(three, doc, 0, 0, svg::scale(3U, 1U)) == svg::complete);
  CHECK(three.at(15, 6) == RED);
  CHECK(three.at(44, 23) == RED);
  CHECK(three.at(14, 6) == 0U);
  CHECK(three.at(45, 23) == 0U);

  // the size clips the content
  const std::string big = "<svg width='20' height='10'><rect x='-50' y='-50' width='500' height='500' fill='red'/></svg>";
  test::canvas cut(64, 64);
  CHECK(draw_at(cut, big, 4, 4) == svg::complete);
  CHECK(cut.alpha_sum() == 200U * 255U);
  CHECK(cut.at(4, 4) == RED);
  CHECK(cut.at(23, 13) == RED);

  // without any size the clipping is the viewport
  const std::string free = "<svg><rect x='2' y='2' width='500' height='500' fill='red'/></svg>";
  test::canvas no_clip(64, 64), with_clip(64, 64);
  CHECK(draw_at(no_clip, free, 0, 0) == svg::no_document);
  CHECK(no_clip.pixels == 0U);
  const svg::rect_type clip = { 0, 0, 32, 16 };
  CHECK(draw_at(with_clip, free, 4, 0, svg::scale(2U, 1U), &clip) == svg::complete);
  CHECK(with_clip.at(8, 4) == RED);
  CHECK(with_clip.at(31, 15) == RED);
  CHECK(with_clip.at(7, 4) == 0U);
  CHECK(with_clip.at(32, 15) == 0U);
  CHECK(with_clip.at(31, 16) == 0U);
}


TEST_CASE("fit into a rectangle", "[api]")
{
  // a document of 20 x 10 units with a rectangle on its whole area
  const auto fit = [](const std::string& aspect, const svg::rect_type& target, test::canvas& cv) {
    const std::string doc = "<svg viewBox='0 0 20 10' " + aspect + "><rect width='20' height='10' fill='red'/></svg>";
    std::vector<std::uint8_t> mem(16384U);
    svg::renderer renderer(cv, mem.data(), mem.size());
    return renderer.render(doc.data(), doc.size(), target);
  };
  // the box of the red pixels as text
  const auto box = [](const test::canvas& cv) {
    int x0 = 999, y0 = 999, x1 = -1, y1 = -1;
    for (int y = 0; y < cv.height; ++y) {
      for (int x = 0; x < cv.width; ++x) {
        if (cv.alpha(x, y) == 255U) {
          x0 = x < x0 ? x : x0; x1 = x > x1 ? x : x1;
          y0 = y < y0 ? y : y0; y1 = y > y1 ? y : y1;
        }
      }
    }
    return std::to_string(x0) + "," + std::to_string(y0) + "-" + std::to_string(x1 + 1) + "," + std::to_string(y1 + 1);
  };
  const svg::rect_type square = { 10, 10, 50, 50 };
  const svg::rect_type wide   = { 10, 10, 90, 30 };

  struct { const char* aspect; const svg::rect_type* target; const char* expected; } cases[] = {
    // default is xMidYMid meet
    { "",                                           &square, "10,20-50,40" },
    { "preserveAspectRatio='xMidYMid meet'",        &square, "10,20-50,40" },
    { "preserveAspectRatio='xMidYMid'",             &square, "10,20-50,40" },
    { "preserveAspectRatio='xMinYMin meet'",        &square, "10,10-50,30" },
    { "preserveAspectRatio='xMaxYMax meet'",        &square, "10,30-50,50" },
    { "preserveAspectRatio='xMidYMin'",             &square, "10,10-50,30" },
    { "preserveAspectRatio='defer xMinYMax meet'",  &square, "10,30-50,50" },
    // the document is clipped to the rectangle
    { "preserveAspectRatio='xMidYMid slice'",       &square, "10,10-50,50" },
    { "preserveAspectRatio='none'",                 &square, "10,10-50,50" },
    { "",                                           &wide,   "30,10-70,30" },
    { "preserveAspectRatio='xMinYMid'",             &wide,   "10,10-50,30" },
    { "preserveAspectRatio='xMaxYMid meet'",        &wide,   "50,10-90,30" },
    { "preserveAspectRatio='none'",                 &wide,   "10,10-90,30" },
    { "preserveAspectRatio='xMidYMid slice'",       &wide,   "10,10-90,30" },
  };
  for (std::size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); ++i) {
    test::canvas cv(100, 60);
    CHECK(fit(cases[i].aspect, *cases[i].target, cv) == svg::complete);
    CAPTURE(cases[i].aspect);
    CHECK(box(cv) == cases[i].expected);
    CHECK(cv.outside == 0U);
  }

  // the fit and the scale to the same size are the same rendering
  test::canvas fitted(64, 64), scaled(64, 64);
  const svg::rect_type target = { 5, 7, 41, 43 };
  std::vector<std::uint8_t> mem(16384U);
  svg::renderer renderer(fitted, mem.data(), mem.size());
  CHECK(renderer.render(ICON, std::strlen(ICON), target) == svg::complete);
  CHECK(draw_at(scaled, ICON, 5, 7, svg::scale(3U, 2U)) == svg::complete);
  CHECK(fitted.crc() == scaled.crc());

  // an empty rectangle is nothing
  test::canvas none(16, 16);
  const svg::rect_type empty = { 5, 5, 5, 9 };
  CHECK(test::draw(none, ICON) == svg::complete);
  none.clear();
  svg::renderer r2(none, mem.data(), mem.size());
  CHECK(r2.render(ICON, std::strlen(ICON), empty) == svg::complete);
  CHECK(none.pixels == 0U);
}


TEST_CASE("clipping of a rendering", "[api]")
{
  test::canvas reference(64, 64);
  CHECK(draw_at(reference, ICON, 8, 8, svg::scale(2U, 1U)) == svg::complete);
  static const svg::rect_type clips[] = { { 0, 0, 64, 64 }, { 8, 8, 56, 56 }, { 20, 10, 40, 50 }, { 30, 30, 31, 31 }, { -100, 20, 200, 25 }, { 50, 50, 300, 300 } };
  for (std::size_t i = 0U; i < sizeof(clips) / sizeof(clips[0]); ++i) {
    const svg::rect_type& c = clips[i];
    test::canvas cv(64, 64);
    CHECK(draw_at(cv, ICON, 8, 8, svg::scale(2U, 1U), &c) == svg::complete);
    CHECK(cv.outside == 0U);
    for (int y = 0; y < 64; ++y) {
      for (int x = 0; x < 64; ++x) {
        const bool inside = (x >= c.left) && (x < c.right) && (y >= c.top) && (y < c.bottom);
        CAPTURE(i, x, y);
        if (inside) {
          // the edges of a shape are cut with a resolution of 1/64 pixel
          REQUIRE(std::abs(static_cast<int>(cv.alpha(x, y)) - static_cast<int>(reference.alpha(x, y))) <= 8);
        }
        else {
          REQUIRE(cv.at(x, y) == 0U);
        }
      }
    }
  }
  // an empty clipping
  test::canvas none(64, 64);
  const svg::rect_type empty = { 20, 20, 20, 40 }, inverse = { 40, 40, 20, 20 }, away = { 200, 200, 300, 300 };
  CHECK(draw_at(none, ICON, 8, 8, svg::scale_one, &empty) == svg::complete);
  CHECK(draw_at(none, ICON, 8, 8, svg::scale_one, &inverse) == svg::complete);
  CHECK(draw_at(none, ICON, 8, 8, svg::scale_one, &away) == svg::complete);
  CHECK(none.pixels == 0U);
}


TEST_CASE("big output", "[api]")
{
  // more than 1023 pixel are rendered in tiles, there's no seam
  const std::string doc =
    "<svg viewBox='0 0 300 200'>"
    "<rect width='300' height='200' fill='blue'/>"
    "<circle cx='150' cy='100' r='90' fill='red'/>"
    "<path d='M0 0 L300 200 M300 0 L0 200' stroke='white' stroke-width='10' fill='none'/>"
    "</svg>";
  test::canvas_native big(2400, 1600);
  CHECK(test::draw(big, doc, 16384U) == svg::complete);
  CHECK(big.outside == 0U);
  CHECK(big.at(0, 800) == BLUE);
  CHECK(big.at(2399, 800) == BLUE);
  CHECK(big.at(1200, 300) == RED);
  CHECK(big.at(1200, 800) == 0xFFFFFFFFU);
  // around the borders of the tiles: every pixel is opaque
  for (int i = 0; i < 2400; ++i) {
    for (int d = -2; d <= 2; ++d) {
      REQUIRE(big.alpha(i, 1023 + d) == 255U);
      if (i < 1600) {
        REQUIRE(big.alpha(1023 + d, i) == 255U);
        REQUIRE(big.alpha(2046 + d, i) == 255U);
      }
    }
  }
  // the same picture as a rendering of the half size, in the middle of the pixels
  test::canvas_native small(1200, 800);
  CHECK(test::draw(small, doc, 16384U) == svg::complete);
  int differ = 0;
  for (int y = 0; y < 800; ++y) {
    for (int x = 0; x < 1200; ++x) {
      differ += (small.alpha(x, y) == 255U) && (small.at(x, y) != big.at(2 * x, 2 * y)) && (small.at(x, y) != big.at(2 * x + 1, 2 * y + 1)) ? 1 : 0;
    }
  }
  // the outlines only
  CHECK(differ < 12000);
}


TEST_CASE("output functions of a rendering", "[api]")
{
  // an output with the pixel function only gets the same picture
  const std::string doc = svg_doc(96, 96,
    "<rect x='4' y='4' width='88' height='88' rx='10' fill='navy'/><circle cx='48' cy='48' r='30' fill='yellow' fill-opacity='0.5'/>"
    "<path d='M10 80 Q48 0 86 80' fill='none' stroke='red' stroke-width='5' stroke-dasharray='8 4'/>");
  test::canvas        pixels(96, 96);
  test::canvas_native native(96, 96);
  CHECK(test::draw(pixels, doc) == svg::complete);
  CHECK(test::draw(native, doc) == svg::complete);
  CHECK(pixels.crc() == native.crc());
  CHECK(native.spans > 100U);
  CHECK(native.pixels < pixels.pixels / 4U);
}


namespace {

// output which stops the rendering
class stopper : public test::canvas
{
public:
  int calls;
  int limit;

  stopper(int w, int h, int stop_at)
    : test::canvas(w, h)
    , calls(0)
    , limit(stop_at)
  { }

  virtual bool progress() override
  {
    return ++calls < limit;
  }
};

} // namespace


TEST_CASE("abort of a rendering", "[api]")
{
  const std::string doc = svg_doc(40, 10,
    "<rect x='0' width='10' height='10' fill='red'/><rect x='10' width='10' height='10' fill='red'/>"
    "<g><rect x='20' width='10' height='10' fill='red'/></g><rect x='30' width='10' height='10' fill='red'/>");
  // the progress function is called for every element
  stopper all(40, 10, 1000);
  CHECK(test::draw(all, doc) == svg::complete);
  CHECK(all.calls == 5);
  CHECK(all.alpha_sum() == 400U * 255U);
  for (int n = 1; n <= 5; ++n) {
    stopper cv(40, 10, n);
    CHECK(test::draw(cv, doc) == svg::aborted);
    // the elements before the stop are rendered
    CAPTURE(n);
    CHECK(cv.alpha_sum() == static_cast<unsigned>(n < 4 ? n - 1 : n - 2) * 100U * 255U);
  }
}


namespace {

// output with native shapes, the calls are recorded
class native : public test::canvas_native
{
public:
  std::string log;
  bool        accept;

  native(int w, int h)
    : test::canvas_native(w, h)
    , accept(true)
  { }

  static std::string hex(svg::color_type color)
  {
    char text[12];
    std::snprintf(text, sizeof(text), "%08X", static_cast<unsigned>(color));
    return text;
  }

  virtual bool line(std::int16_t x0, std::int16_t y0, std::int16_t x1, std::int16_t y1, svg::color_type color) override
  {
    log += "line " + std::to_string(x0) + "," + std::to_string(y0) + " " + std::to_string(x1) + "," + std::to_string(y1) + " " + hex(color) + ";";
    return accept;
  }

  virtual bool circle(std::int16_t x, std::int16_t y, std::uint16_t radius, svg::color_type color) override
  {
    log += "circle " + std::to_string(x) + "," + std::to_string(y) + " " + std::to_string(radius) + " " + hex(color) + ";";
    return accept;
  }

  virtual bool disc(std::int16_t x, std::int16_t y, std::uint16_t radius, svg::color_type color) override
  {
    log += "disc " + std::to_string(x) + "," + std::to_string(y) + " " + std::to_string(radius) + " " + hex(color) + ";";
    return accept;
  }
};


// render a document into the whole output with or without native shapes
svg::result_type draw_native(native& out, const std::string& doc, bool enable, svg::scale_type scale = svg::scale_one, const svg::rect_type* clip = nullptr)
{
  std::vector<std::uint8_t> mem(65536U);
  svg::renderer renderer(out, mem.data(), mem.size());
  renderer.native_shapes(enable);
  return renderer.render(doc.data(), doc.size(), 0, 0, scale, clip);
}

} // namespace


TEST_CASE("native shapes", "[api]")
{
  const std::string doc = svg_doc(100, 100,
    "<line x1='10.5' y1='20.5' x2='80.5' y2='30.5' stroke='red'/>"
    "<circle cx='50.5' cy='50.5' r='20' fill='blue'/>"
    "<circle cx='30.5' cy='70.5' r='10' fill='none' stroke='lime'/>"
    "<ellipse cx='70.5' cy='70.5' rx='8' ry='8' fill='red' fill-opacity='0.5'/>"
    "<g transform='translate(20,0)'><circle cx='10.5' cy='10.5' r='4' fill='black' stroke='white' stroke-width='0.5'/></g>");
  const char* const expected =
    "line 10,20 80,30 FFFF0000;disc 50,50 20 FF0000FF;circle 30,70 10 FF00FF00;disc 70,70 8 80FF0000;disc 30,10 4 FF000000;circle 30,10 4 FFFFFFFF;";

  // not used by default: every output gets the same pixels
  native off(100, 100);
  CHECK(draw_native(off, doc, false) == svg::complete);
  CHECK(off.log.empty());
  CHECK(off.alpha(50, 50) == 255U);

  // the shapes are drawn by the output
  native on(100, 100);
  CHECK(draw_native(on, doc, true) == svg::complete);
  CHECK(on.log == expected);
  CHECK(on.pixels == 0U);
  CHECK(on.spans == 0U);

  // an output which does not draw them: the renderer does, with the same pixels as without native shapes
  native refuse(100, 100);
  refuse.accept = false;
  CHECK(draw_native(refuse, doc, true) == svg::complete);
  CHECK(refuse.log == expected);
  CHECK(refuse.crc() == off.crc());

  // the scale is applied to position and radius
  native twice(200, 200);
  CHECK(draw_native(twice, doc, true, svg::scale(2U, 1U)) == svg::complete);
  CHECK(twice.log.find("disc 101,101 40 FF0000FF;") != std::string::npos);
  // the line is two pixel wide now, this is no native line
  CHECK(twice.log.find("line") == std::string::npos);

  // not a native shape: wide or dashed strokes, gradients, ellipses, a skew, a not uniform scale
  const std::string other = svg_doc(100, 100,
    "<linearGradient id='g'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>"
    "<line x1='10' y1='20' x2='80' y2='30' stroke='red' stroke-width='3'/>"
    "<line x1='10' y1='40' x2='80' y2='40' stroke='red' stroke-dasharray='4 2'/>"
    "<line x1='10' y1='50' x2='80' y2='50' stroke='url(#g)'/>"
    "<circle cx='50' cy='50' r='20' fill='url(#g)'/>"
    "<ellipse cx='50' cy='50' rx='20' ry='10' fill='blue'/>"
    "<circle cx='50' cy='50' r='10' fill='blue' transform='skewX(20)'/>"
    "<circle cx='20' cy='20' r='10' fill='blue' transform='scale(2,1)'/>"
    "<circle cx='50' cy='50' r='10' fill='none' stroke='blue' stroke-width='4'/>"
    "<polyline points='10,10 20,20' stroke='red'/><path d='M10 10 L20 20' stroke='red'/>");
  native none(100, 100);
  CHECK(draw_native(none, other, true) == svg::complete);
  CHECK(none.log.empty());
  CHECK(none.spans > 0U);

  // a native shape is not clipped by the output: it is used only if it is inside of the clipping completely
  const svg::rect_type clip = { 0, 0, 60, 60 };
  native clipped(100, 100);
  CHECK(draw_native(clipped, doc, true, svg::scale_one, &clip) == svg::complete);
  CHECK(clipped.log == "disc 30,10 4 FF000000;circle 30,10 4 FFFFFFFF;");
  CHECK(clipped.outside == 0U);
  CHECK(clipped.alpha(50, 50) == 255U);
  CHECK(clipped.alpha(60, 50) == 0U);

  // a rotation keeps a circle
  native rotated(100, 100);
  CHECK(draw_native(rotated, svg_doc(100, 100, "<circle cx='20.5' cy='0.5' r='10' fill='red' transform='translate(50,50) rotate(90)'/>"), true) == svg::complete);
  CHECK(rotated.log == "disc 49,70 10 FFFF0000;");
}


TEST_CASE("boxes", "[api]")
{
  // rectangles on the pixel grid are boxes of the output
  const std::string doc = svg_doc(64, 64,
    "<rect x='0' y='0' width='64' height='64' fill='white'/>"
    "<rect x='4' y='4' width='20' height='10' fill='red'/>"
    "<g transform='translate(30,4) scale(2)'><rect x='0' y='0' width='10' height='5' fill='blue' fill-opacity='0.5'/></g>"
    "<rect x='-10' y='40' width='200' height='8' fill='green'/>");
  test::canvas_native out(64, 64);
  test::canvas        pixels(64, 64);
  CHECK(test::draw(out, doc) == svg::complete);
  CHECK(test::draw(pixels, doc) == svg::complete);
  CHECK(out.boxes == 4U);
  CHECK(out.spans == 0U);
  CHECK(out.pixels == 0U);
  CHECK(out.outside == 0U);
  CHECK(out.crc() == pixels.crc());
  CHECK(out.at(4, 4) == RED);
  CHECK(out.at(23, 13) == RED);
  CHECK(out.at(24, 14) == 0xFFFFFFFFU);
  CHECK(out.at(63, 47) == GREEN);

  // they need no memory at all, but the group needs memory for its state
  test::canvas_native none(64, 64);
  CHECK(test::draw(none, doc, 0U) == svg::limit_ram);
  CHECK(none.boxes == 3U);
  CHECK(none.at(4, 4) == RED);
  CHECK(none.at(63, 47) == GREEN);
  test::canvas_native some(64, 64);
  CHECK(test::draw(some, doc, 256U) == svg::complete);
  CHECK(some.crc() == out.crc());

  // rectangles which are not on the pixel grid, rotated or round are rasterized: the same pixels with every output
  const std::string other = svg_doc(64, 64,
    "<rect x='4.5' y='4' width='20' height='10' fill='red'/><rect x='4' y='20' width='20' height='10.25' fill='red'/>"
    "<rect x='30' y='4' width='20' height='10' rx='2' fill='blue'/><rect x='40' y='30' width='10' height='10' fill='blue' transform='rotate(10)'/>"
    "<rect x='4' y='40' width='20' height='10' fill='none' stroke='green' stroke-width='2'/>");
  test::canvas_native raster(64, 64);
  test::canvas        reference(64, 64);
  CHECK(test::draw(raster, other) == svg::complete);
  CHECK(test::draw(reference, other) == svg::complete);
  CHECK(raster.boxes == 0U);
  CHECK(raster.crc() == reference.crc());
  CHECK(raster.alpha(4, 8) == 127U);
  CHECK(raster.alpha(10, 30) == 63U);

  // boxes far outside of the clipping at a huge scale: nothing is drawn, the coordinates stay inside of 16 bit
  const std::string far_away = "<svg width='100' height='100'><rect x='30000' y='1' width='10' height='10' fill='red'/>"
                               "<rect x='-30000' y='-30000' width='10' height='10' fill='red'/><rect x='1' y='30000' width='1' height='1' fill='red'/></svg>";
  static const svg::scale_type scales[] = { 65536U, 1U << 22U, 1U << 26U, 0x7FFFFFFFU, 0xFFFFFFFFU };
  for (std::size_t i = 0U; i < sizeof(scales) / sizeof(scales[0]); ++i) {
    test::canvas_native far(64, 64);
    const svg::rect_type clip = { 0, 0, 64, 64 };
    CHECK(draw_at(far, far_away, -16, 3, scales[i], &clip) == svg::complete);
    CHECK(far.outside == 0U);
    CHECK(far.boxes == 0U);
    CHECK(far.pixels + far.spans == 0U);
  }

  // a box is the same as the rasterized rectangle: shifted by a quarter pixel and back
  const std::string shifted = svg_doc(64, 64, "<g transform='translate(0.25,0)'><rect x='3.75' y='4' width='20' height='10' fill='red'/></g>");
  const std::string direct  = svg_doc(64, 64, "<rect x='4' y='4' width='20' height='10' fill='red'/>");
  test::canvas_native a(64, 64), b(64, 64);
  CHECK(test::draw(a, shifted) == svg::complete);
  CHECK(test::draw(b, direct) == svg::complete);
  CHECK(a.crc() == b.crc());
}
