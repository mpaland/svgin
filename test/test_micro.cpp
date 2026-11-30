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
// \brief svg test suite, renderer of the micro profile
// The micro renderer is an own small renderer for filled paths. It is tested
// against the document renderer, which has to give the same picture for all
// what the micro renderer supports, and for the properties of its own design:
// the bands of rows, the clipping and its limits.
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cstdlib>
#include <fstream>

#ifndef SVG_W3C_DIR
#define SVG_W3C_DIR       "test/w3c/suite"
#endif
#ifndef SVG_W3C_MANIFEST
#define SVG_W3C_MANIFEST  "test/w3c/manifest.txt"
#endif


namespace {

const svg::color_type RED  = 0xFFFF0000U;
const svg::color_type BLUE = 0xFF0000FFU;

// a document of 24 x 24 units
std::string icon(const std::string& content, const std::string& attributes = "")
{
  return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' " + attributes + ">" + content + "</svg>";
}

// render a document with the micro renderer into the whole canvas
svg::result_type micro(test::canvas& cv, const std::string& doc, std::size_t ram = 4096U, const svg::rect_type* clip = nullptr,
                       std::uint16_t* skipped = nullptr)
{
  // guards around the RAM buffer, the document has no terminating zero
  std::vector<std::uint8_t> mem(ram + 32U, 0x5AU);
  const std::vector<char>   text(doc.begin(), doc.end());
  svg::detail::micro renderer(cv, ram ? mem.data() + 16U : nullptr, ram, false);
  const svg::rect_type target = { 0, 0, static_cast<std::int16_t>(cv.width), static_cast<std::int16_t>(cv.height) };
  if (renderer.open(text.data(), text.size())) {
    renderer.render(target, clip);
  }
  for (std::size_t i = 0U; i < 16U; ++i) {
    REQUIRE(mem[i] == 0x5AU);
    REQUIRE(mem[ram + 16U + i] == 0x5AU);
  }
  CHECK(cv.outside == 0U);
  if (skipped) {
    *skipped = renderer.skipped();
  }
  return renderer.result();
}

// render a document with the document renderer into the whole canvas
void full(test::canvas& cv, const std::string& doc)
{
  std::vector<std::uint8_t> mem(65536U);
  svg::detail::document renderer(cv, mem.data(), mem.size(), false);
  const svg::rect_type target = { 0, 0, static_cast<std::int16_t>(cv.width), static_cast<std::int16_t>(cv.height) };
  REQUIRE(renderer.open(doc.data(), doc.size()));
  renderer.render(target, nullptr);
  REQUIRE(renderer.result() == svg::complete);
}

// difference of two pictures: the biggest difference of a channel of a pixel and the mean difference of all channels
struct difference
{
  int    worst;
  double mean;
};

difference compare(const test::canvas& a, const test::canvas& b)
{
  difference d = { 0, 0.0 };
  for (std::size_t i = 0U; i < a.data.size(); ++i) {
    for (unsigned shift = 0U; shift < 32U; shift += 8U) {
      const int diff = std::abs(static_cast<int>((a.data[i] >> shift) & 0xFFU) - static_cast<int>((b.data[i] >> shift) & 0xFFU));
      d.worst = diff > d.worst ? diff : d.worst;
      d.mean += diff;
    }
  }
  d.mean /= static_cast<double>(a.data.size()) * 4.0;
  return d;
}

// Both renderers give the same picture on a white canvas. Lines are the same up to the rounding of 1/64 pixel,
// curves differ at their edges: both renderers flatten them in their own way with a distance of 1/4 pixel at most
void same(const std::string& doc, int size = 48, int worst = 80, double mean = 2.5)
{
  INFO(doc << " with " << size << " pixel");
  test::canvas a(size, size, 0xFFFFFFFFU), b(size, size, 0xFFFFFFFFU);
  CHECK(micro(a, doc) == svg::complete);
  full(b, doc);
  CHECK(a.crc() != test::canvas(size, size, 0xFFFFFFFFU).crc());
  const difference d = compare(a, b);
  CHECK(d.worst <= worst);
  CHECK(d.mean <= mean);
}

} // namespace


TEST_CASE("micro, exact coverage", "[micro]")
{
  // a rectangle on the pixel grid
  test::canvas cv(24, 24);
  CHECK(micro(cv, icon("<path fill='#f00' d='M4 6 H20 V18 H4 Z'/>")) == svg::complete);
  CHECK(cv.at(4, 6) == RED);
  CHECK(cv.at(19, 17) == RED);
  CHECK(cv.at(3, 6) == 0U);
  CHECK(cv.at(20, 17) == 0U);
  CHECK(cv.at(4, 5) == 0U);
  CHECK(cv.at(19, 18) == 0U);
  CHECK(cv.alpha_sum() == 16U * 12U * 255U);

  // half and quarter pixels at the edges
  cv.clear();
  CHECK(micro(cv, icon("<path d='M4.5 6.25 H19.5 V17.75 H4.5 Z'/>")) == svg::complete);
  CHECK(cv.alpha(10, 10) == 255U);
  CHECK(cv.alpha(4, 10) == 127U);
  CHECK(cv.alpha(19, 10) == 127U);
  CHECK(cv.alpha(10, 6) == 191U);
  CHECK(cv.alpha(10, 17) == 191U);
  CHECK(cv.alpha(4, 6) == 95U);
  CHECK(cv.alpha(3, 10) == 0U);
  CHECK(cv.alpha(20, 10) == 0U);

  // a triangle covers half of its box: 255 / 256 of the area
  cv.clear();
  CHECK(micro(cv, icon("<path d='M0 0 L24 0 L0 24 Z'/>")) == svg::complete);
  CHECK(std::abs(static_cast<long>(cv.alpha_sum()) - 24L * 24L * 255L / 2L) < 300L);

  // both directions of a contour and both fill rules
  cv.clear();
  CHECK(micro(cv, icon("<path d='M2 2 H22 V22 H2 Z M6 6 H18 V18 H6 Z'/><path fill-rule='evenodd' fill='red' d='M8 8 H16 V16 H8 Z M10 10 H14 V14 H10 Z'/>"
                       "<path fill='blue' d='M11 11 V13 H13 V11 Z'/>")) == svg::complete);
  CHECK(cv.at(3, 3) == 0xFF000000U);
  CHECK(cv.at(7, 7) == 0xFF000000U);
  CHECK(cv.at(9, 9) == RED);
  CHECK(cv.at(10, 10) == 0xFF000000U);
  CHECK(cv.at(11, 11) == BLUE);
}


TEST_CASE("micro, same picture as the document renderer", "[micro]")
{
  // lines: both renderers are exact
  same(icon("<path fill='#2060c0' fill-rule='evenodd' d='M2 12 L12 2 L22 12 V22 H2 Z M9 14 h6 v8 h-6 z'/>"), 48, 6, 0.06);
  same(icon("<path d='M3.3 2.1 l17.4 3.3 -5.2 16.1 -9.9 -1.7 z m4 4 l2 9 6 -1 z'/>"), 37, 6, 0.06);
  same(icon("<path d='M12,2 22,22 2,22z M5 5 4 4-3 4zm15,0 2,2-2,2-2-2'/>"), 48, 6, 0.06);
  // curves
  same(icon("<path fill='#c02040' fill-opacity='0.8' d='M12 20 C4 14 3 9 6 7 C9 5 11 7 12 9 C13 7 15 5 18 7 C21 9 20 14 12 20 Z'/>"));
  same(icon("<g color='#208040' opacity='0.5'><path fill='currentColor' d='M3 3 Q12 -2 21 3 T21 21 q-9 5 -18 0 t0 -18 z'/></g>"
            "<path fill='#ff8000' d='M8 8 h8 v8 h-8 z m2 2 v4 h4 v-4 z'/>"));
  same(icon("<path d='M2 12 c0 -8 20 -8 20 0 s-20 8 -20 0 M7 12 S9 9 12 12 15 15 17 12 15 9 12 12 9 15 7 12'/>"), 96);
  same(icon("<path d='M2 2 C30 2 -6 22 22 22 L22 2 C22 30 2 -6 2 22 Z' fill-rule='evenodd'/>"), 200);
  // numbers
  same(icon("<path d='M.5.5l23 0 0 23-23 0zM1.2e1 4 2e+0 12 120e-1 20 22 1.2E1'/>"), 48, 6, 0.06);
  // structure
  same(icon("<!-- comment <path d='M0 0h24v24H0z'/> --><defs><path id='p' d='M0 0h24v24H0z'/></defs><title>t</title>"
            "<g fill='red'><g opacity='.5'><path d='M2 2h9v9h-9z'/><path fill='blue' d='M13 2h9v9h-9z'/></g><path d='M2 13h9v9h-9z' fill='none'/>"
            "<path d='M13 13h9v9h-9z'><desc>d</desc></path></g><g display='none'><path d='M0 0h24v24H0z'/></g><path fill='lime' d='M11 11h2v2h-2z'/>"), 48, 6, 0.06);
  same("<?xml version='1.0'?><!DOCTYPE svg><svg xmlns='http://www.w3.org/2000/svg' width='10' height='20' viewBox='0 0 10 20' fill='#123456'>"
       "<path d='M0 0L10 10 0 20z'/></svg>", 60, 6, 0.06);
  same("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox = \"-12 -12 24 24\" fill = \"white\" ><path fill=\"black\" d=\"M-12-12h24v24h-24z\"/>"
       "<path d = 'M-6 -6 H6 V6 H-6 Z' /></svg>", 48, 6, 0.06);
}


#ifdef SVG_SUPPORT_ARC

TEST_CASE("micro, arcs", "[micro]")
{
  // the area of a circle, of a ring, of an ellipse and of a rectangle with round corners: 20 pixel per unit
  static const struct {
    const char* d;
    double      area;
  } SHAPES[] = {
    { "M12 2a10 10 0 100 20 10 10 0 000-20z", 314.159 },
    { "M12 2a10 10 0 100 20 10 10 0 000-20zm0 4a6 6 0 110 12 6 6 0 010-12z", 201.062 },
    { "M2 12 A10 6 0 0 1 22 12 A10 6 0 0 1 2 12 Z", 188.496 },
    { "M6 3h12a3 3 0 0 1 3 3v12a3 3 0 0 1-3 3H6a3 3 0 0 1-3-3V6a3 3 0 0 1 3-3z", 316.274 },
    { "M12 12 L12 4 A8 8 0 1 1 4 12 Z", 150.796 }
  };
  for (std::size_t i = 0U; i < sizeof(SHAPES) / sizeof(SHAPES[0]); ++i) {
    INFO(SHAPES[i].d);
    test::canvas cv(480, 480);
    CHECK(micro(cv, icon(std::string("<path d='") + SHAPES[i].d + "'/>"), 65536U) == svg::complete);
    const double area = static_cast<double>(cv.alpha_sum()) / 255.0 / 400.0;
    CHECK(area > SHAPES[i].area * 0.998);
    CHECK(area < SHAPES[i].area * 1.001);
  }
  // all four arcs of two points
  const char* const flags[4] = { "0 0", "0 1", "1 0", "1 1" };
  for (int i = 0; i < 4; ++i) {
    same(icon(std::string("<path d='M8 12 A5 5 0 ") + flags[i] + " 16 10 Z'/>"), 96);
    same(icon(std::string("<path d='M9 9 a7 4 0 ") + flags[i] + " 5 6 z'/>"), 96);
    same(icon(std::string("<path d='M15 14 a3 8 0 ") + flags[i] + " -6 -5 z'/>"), 96);
  }
  // circles and half circles, the flags without separators
  same(icon("<path d='M12 2a10 10 0 100 20 10 10 0 000-20zm0 4a6 6 0 110 12 6 6 0 010-12z'/>"), 48);
  same(icon("<path d='M2 12 A10 10 0 0 1 22 12 Z M22 14 A10 6 0 0 1 2 14 Z'/>"), 200);
  // radii which are a bit too small give a half turn, no radius is a line
  same(icon("<path d='M4 12 A7.99 7.99 0 0 1 20 12 Z'/>"), 96);
  same(icon("<path d='M4 4 A0 5 0 0 1 20 8 L12 20 Z'/>"), 48, 6, 0.06);
  same(icon("<path d='M4 4 A5 0 0 0 1 20 8 L12 20 Z M4 12 A5 5 0 1 1 4 12 L12 2 Z'/>"), 48, 6, 0.06);
  // rounded rectangle
  same(icon("<path d='M6 3h12a3 3 0 0 1 3 3v12a3 3 0 0 1-3 3H6a3 3 0 0 1-3-3V6a3 3 0 0 1 3-3z'/>"), 64);
}

#endif


TEST_CASE("micro, placement", "[micro]")
{
  const std::string doc = "<svg xmlns='http://www.w3.org/2000/svg' width='20' height='10' viewBox='0 0 40 20'><path fill='red' d='M0 0H40V20H0z'/>"
                          "<path fill='blue' d='M0 0H20V10H0z'/></svg>";
  const std::vector<char> text(doc.begin(), doc.end());
  std::vector<std::uint8_t> ram(1024U);
  svg::info_type info = { 0U, 0U };

  SECTION("size") {
    test::canvas cv(1, 1);
    svg::detail::micro renderer(cv, nullptr, 0U, false);
    REQUIRE(renderer.open(text.data(), text.size()));
    renderer.info(info);
    CHECK(info.width == 20U);
    CHECK(info.height == 10U);
  }

  SECTION("position and scale") {
    test::canvas cv(100, 60);
    svg::detail::micro renderer(cv, ram.data(), ram.size(), false);
    REQUIRE(renderer.open(text.data(), text.size()));
    renderer.render(static_cast<std::int16_t>(10), static_cast<std::int16_t>(20), svg::scale(3U, 1U), nullptr);
    CHECK(renderer.result() == svg::complete);
    // 60 x 30 pixel at 10, 20
    CHECK(cv.at(10, 20) == BLUE);
    CHECK(cv.at(39, 34) == BLUE);
    CHECK(cv.at(40, 34) == RED);
    CHECK(cv.at(39, 35) == RED);
    CHECK(cv.at(69, 49) == RED);
    CHECK(cv.at(9, 20) == 0U);
    CHECK(cv.at(70, 49) == 0U);
    CHECK(cv.at(69, 50) == 0U);
    CHECK(cv.alpha_sum() == 60U * 30U * 255U);
  }

  SECTION("fitted and centered") {
    // 40 x 20 units into 100 x 60 pixel: 100 x 50 pixel, 5 pixel free at the top and at the bottom
    test::canvas cv(100, 60);
    CHECK(micro(cv, doc) == svg::complete);
    CHECK(cv.at(0, 5) == BLUE);
    CHECK(cv.at(99, 54) == RED);
    CHECK(cv.at(0, 4) == 0U);
    CHECK(cv.at(99, 55) == 0U);
    CHECK(cv.alpha_sum() == 100U * 50U * 255U);
  }

  SECTION("the viewBox clips") {
    test::canvas cv(48, 48);
    const svg::rect_type target = { 12, 12, 36, 36 };
    const std::string big = icon("<path d='M-100 -100 H100 V100 H-100 Z'/>");
    svg::detail::micro renderer(cv, ram.data(), ram.size(), false);
    REQUIRE(renderer.open(big.data(), big.size()));
    renderer.render(target, nullptr);
    // the path is 200 pixel wide: it needs more memory than a row has
    CHECK(renderer.result() == svg::complete);
    CHECK(cv.alpha_sum() == 24U * 24U * 255U);
    CHECK(cv.at(12, 12) == 0xFF000000U);
    CHECK(cv.at(11, 12) == 0U);
    CHECK(cv.at(36, 35) == 0U);
  }

  SECTION("no size") {
    test::canvas cv(20, 20);
    CHECK(micro(cv, "<svg xmlns='http://www.w3.org/2000/svg'><path d='M0 0H9V9H0z'/></svg>") == svg::no_document);
    CHECK(micro(cv, "<g><path d='M0 0H9V9H0z'/></g>") == svg::no_document);
    CHECK(micro(cv, "") == svg::no_document);
    CHECK(cv.pixels == 0U);
  }
}


TEST_CASE("micro, clipping is exact", "[micro]")
{
  const std::string doc = icon("<path fill='#c02040' d='M12 20 C4 14 3 9 6 7 C9 5 11 7 12 9 C13 7 15 5 18 7 C21 9 20 14 12 20 Z'/>"
                               "<path fill='#2060c0' fill-opacity='.5' d='M1 1 L23 5 L5 23 Z'/>");
  test::canvas all(64, 64);
  CHECK(micro(all, doc) == svg::complete);
  // every pixel inside of a clipping is the pixel of the complete picture
  test::random rnd(4711U);
  for (int i = 0; i < 40; ++i) {
    const int l = rnd.range(-5, 60), t = rnd.range(-5, 60);
    const svg::rect_type clip = { static_cast<std::int16_t>(l), static_cast<std::int16_t>(t),
                                  static_cast<std::int16_t>(l + rnd.range(1, 40)), static_cast<std::int16_t>(t + rnd.range(1, 40)) };
    test::canvas part(64, 64);
    CHECK(micro(part, doc, 4096U, &clip) == svg::complete);
    bool equal = true;
    for (int y = 0; y < 64; ++y) {
      for (int x = 0; x < 64; ++x) {
        const bool inside = (x >= clip.left) && (x < clip.right) && (y >= clip.top) && (y < clip.bottom);
        equal = equal && (part.at(x, y) == (inside ? all.at(x, y) : 0U));
      }
    }
    CHECK(equal);
  }
}


TEST_CASE("micro, size of the RAM buffer", "[micro]")
{
  const std::string doc = icon("<path fill='#c02040' d='M12 20 C4 14 3 9 6 7 C9 5 11 7 12 9 C13 7 15 5 18 7 C21 9 20 14 12 20 Z'/>"
                               "<path fill='#2060c0' fill-opacity='.5' d='M1 1 L23 5 L5 23 Z'/><path d='M10 2h4v20h-4z'/>");
  test::canvas all(48, 48);
  CHECK(micro(all, doc, 65536U) == svg::complete);
  // any number of rows of a band gives the same pixels: a row of the widest path has 44 pixel, this is 92 byte
  static const std::size_t sizes[] = { 92U, 93U, 100U, 183U, 184U, 300U, 512U, 1000U, 4416U, 4417U };
  for (std::size_t i = 0U; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
    INFO(sizes[i] << " byte");
    test::canvas cv(48, 48);
    CHECK(micro(cv, doc, sizes[i]) == svg::complete);
    CHECK(cv.crc() == all.crc());
  }
  // a path which doesn't fit is left out, the others are rendered
  std::uint16_t skipped = 0U;
  test::canvas some(48, 48);
  CHECK(micro(some, doc, 91U, nullptr, &skipped) == svg::limit_ram);
  CHECK(skipped == 1U);
  CHECK(some.alpha_sum() > 0U);
  CHECK(some.at(24, 6) == 0xFF000000U);
  // no memory at all
  static const std::size_t none[] = { 0U, 1U, 2U, 3U, 19U };
  for (std::size_t i = 0U; i < sizeof(none) / sizeof(none[0]); ++i) {
    test::canvas cv(48, 48);
    CHECK(micro(cv, doc, none[i], nullptr, &skipped) == svg::limit_ram);
    CHECK(skipped == 3U);
    CHECK(cv.pixels == 0U);
  }
}


TEST_CASE("micro, what is not supported is left out", "[micro]")
{
  test::canvas cv(24, 24);
  // other elements with their content, strokes, transformations and the style attribute
  CHECK(micro(cv, icon("<rect width='24' height='24'/><circle cx='12' cy='12' r='9'/><clipPath id='c'><path d='M0 0h24v24H0z'/></clipPath>"
                       "<symbol><g><path d='M0 0h24v24H0z'/></g></symbol><text>t</text><path fill='none' stroke='red' d='M0 0h24v24H0z'/>")) == svg::complete);
  CHECK(cv.pixels == 0U);
  CHECK(micro(cv, icon("<g transform='translate(12 0)'><path style='fill:red' d='M0 0h12v24H0z'/></g>")) == svg::complete);
  CHECK(cv.at(6, 12) == 0xFF000000U);
  CHECK(cv.at(18, 12) == 0U);
  // a path which is not valid is rendered up to the error
  cv.clear();
  CHECK(micro(cv, icon("<path fill='red' d='M0 0h12v24H0z M12 0 h12 v24 x'/><path fill='blue' d='L0 0h24v24H0z'/><path d='M0 0h24v24H0zZ 5 5'/>")) == svg::complete);
  CHECK(cv.at(6, 12) == 0xFF000000U);
  CHECK(cv.at(20, 12) == 0xFF000000U);
  // elements which are nested too deep
  std::string deep;
  for (int i = 0; i < 40; ++i) {
    deep += "<g>";
  }
  deep += "<path d='M0 0h24v24H0z'/>";
  for (int i = 0; i < 40; ++i) {
    deep += "</g>";
  }
  cv.clear();
  CHECK(micro(cv, icon(deep + "<path fill='red' d='M0 0h24v24H0z'/>")) == svg::limit_depth);
  CHECK(cv.at(12, 12) == RED);
}


TEST_CASE("micro, hostile documents", "[micro][robust]")
{
  static const char* const DOCS[] = {
    "<", "<svg", "<svg ", "<svg viewBox", "<svg viewBox=", "<svg viewBox='", "<svg viewBox='0 0 24 24'", "<svg viewBox='0 0 24 24'><path d='M0 0",
    "<svg viewBox='0 0 24 24'><path d='M0 0h24v24H0z'", "<svg viewBox='0 0 24 24'><path d=M0 0h24/>", "<svg viewBox='0 0 24 24'><!--", "<!-->", "<!---", "<?",
    "</svg>", "<svg/>", "<svg viewBox='0 0 0 0'><path d='M0 0h24v24H0z'/></svg>", "<svg viewBox='0 0 -5 5'><path d='M0 0h24v24H0z'/></svg>",
    "<svg viewBox='0 0 1e-9 1e-9'><path d='M0 0h24v24H0z'/></svg>", "<svg viewBox='0 0 1e9 1e9'><path d='M0 0h1e9v1e9H0z'/></svg>",
    "<svg viewBox='-1e9 -1e9 2e9 2e9'><path d='M-1e9 -1e9h2e9v2e9H-1e9z'/></svg>",
    "<svg viewBox='0 0 24 24'><path d='M99999999999999999999 -99999999999999999999 L1e99 1e-99 1e999999999 0 C1e30 0 0 1e30 5 5 Z'/></svg>",
    "<svg viewBox='0 0 24 24'><path d='M0 0 A1e9 1e-9 0 1 1 24 24 A1e-9 1e9 0 0 0 0 0 A0.0001 0.0001 0 1 1 24 0 a1e9 1e9 0 1 1 0.0001 0z'/></svg>",
    "<svg viewBox='0 0 24 24'><path d='M0 0 C-32768 -32768 32767 32767 -32768 32767 S32767 -32768 0 0 Q1e9 -1e9 12 12 T-1e9 1e9 Z'/></svg>",
    "<svg viewBox='0 0 24 24'><path d='M 0 0 Z Z Z Z M M M 1 1 1 L L H V C S Q T A a a 1 1 1 2 2 . - + e E .e1 -.e 1e 1e- 5'/></svg>",
    "<svg viewBox='0 0 24 24'><path d='M12 12 A5 5 0 0 0 12 12 A5 5 0 2 0 1 1 A 5 5 0 01 1 1 A5 5 0 0'/></svg>",
    "<svg viewBox='0 0 24 24' fill='#' color='#12345' opacity='x' fill-opacity='-5'><path fill='#ggg' d='M0 0h24v24H0z'/><path fill='#1234567' d='M0 0h1'/></svg>",
    "<svg viewBox='0 0 24 24'><g><g><g></g></g></g></g></g></svg><path d='M0 0h24v24H0z'/>",
    "<svg viewBox='0 0 24 24'><a<b<c<d d='M0 0h24v24H0z'<path d='M0 0h24v24H0z'/>>>>",
    "<svg viewBox='0 0 24 24' width='1000000' height='1000000'><path d='M0 0h24v24H0z'/></svg>"
  };
  for (std::size_t i = 0U; i < sizeof(DOCS) / sizeof(DOCS[0]); ++i) {
    INFO(DOCS[i]);
    static const std::size_t rams[] = { 0U, 64U, 2048U };
    for (std::size_t r = 0U; r < 3U; ++r) {
      test::canvas cv(40, 30);
      const svg::result_type result = micro(cv, DOCS[i], rams[r]);
      CHECK((result & ~(svg::limit_ram | svg::limit_depth | svg::no_document)) == 0U);
      // at a position with any scale
      static const svg::scale_type scales[] = { 0U, 1U, 65536U, 0x7FFFFFFFU, 0xFFFFFFFFU };
      for (std::size_t s = 0U; s < sizeof(scales) / sizeof(scales[0]); ++s) {
        std::vector<std::uint8_t> ram(rams[r] + 1U);
        const std::string doc = DOCS[i];
        const svg::rect_type clip = { 0, 0, 40, 30 };
        svg::detail::micro renderer(cv, ram.data(), rams[r], false);
        if (renderer.open(doc.data(), doc.size())) {
          renderer.render(static_cast<std::int16_t>(-5), static_cast<std::int16_t>(32000), scales[s], &clip);
          renderer.render(static_cast<std::int16_t>(-32768), static_cast<std::int16_t>(3), scales[s], &clip);
          CHECK(cv.outside == 0U);
          // without a clipping the pixels are anywhere, but they are pixels
          renderer.render(static_cast<std::int16_t>(32767), static_cast<std::int16_t>(-32768), scales[s], nullptr);
        }
      }
    }
  }
}


TEST_CASE("micro, truncated and mutated documents", "[micro][robust]")
{
  const std::string doc = "<?xml version='1.0'?><!-- icon --><svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' fill='currentColor'>"
                          "<g fill-rule='evenodd' opacity='.9'><path fill='#c02040' d='M12 20 C4 14 3 9 6 7 C9 5 11 7 12 9 S15 5 18 7 Q21 9 20 14 T12 20 Z'/>"
                          "<path d='M12 2a10 10 0 100 20 10 10 0 000-20zm0 4a6 6 0 110 12 6 6 0 010-12z' fill-opacity='0.5'/></g><defs><path d='M0 0h1e3'/></defs></svg>";
  // every start of the document
  for (std::size_t len = 0U; len <= doc.size(); ++len) {
    test::canvas cv(32, 32);
    (void)micro(cv, doc.substr(0U, len), 512U);
  }
  // random changes
  test::random rnd(815U);
  for (int i = 0; i < 3000; ++i) {
    std::string changed = doc;
    for (int n = rnd.range(1, 4); n; --n) {
      static const char CHARS[] = "<>/='\" MmZzAaCcSsQqTtLlHhVv0123456789.-+eE,#!?-";
      changed[static_cast<std::size_t>(rnd.range(0, static_cast<std::int32_t>(changed.size()) - 1))] = CHARS[rnd.range(0, static_cast<std::int32_t>(sizeof(CHARS)) - 2)];
    }
    test::canvas cv(32, 32);
    (void)micro(cv, changed, static_cast<std::size_t>(rnd.range(0, 600)));
  }
  SUCCEED();
}


TEST_CASE("micro, W3C test suite", "[micro][w3c]")
{
  // nearly nothing of the test suite is supported, every document has to be rendered without an error
  std::ifstream manifest(SVG_W3C_MANIFEST);
  std::string   name, rest, doc;
  unsigned      count = 0U;
  while (manifest >> name) {
    std::getline(manifest, rest);
    if (name[0] == '#') {
      continue;
    }
    if (!test::read_file(std::string(SVG_W3C_DIR) + "/svggen/" + name + ".svg", doc)) {
      FAIL("the W3C test suite is not found in " SVG_W3C_DIR ", fetch it with: python -I tools/w3c_fetch.py");
    }
    test::canvas cv(120, 90);
    (void)micro(cv, doc, 1024U);
    ++count;
  }
  CHECK(count > 400U);
}


#ifdef SVG_PROFILE_MICRO

TEST_CASE("micro, the renderer of the profile", "[micro]")
{
  // svg::renderer is the micro renderer: a rectangle element is not rendered, a path is
  const std::string doc = icon("<rect width='24' height='24' fill='blue'/><path fill='red' d='M0 0h12v24H0z'/>");
  test::canvas cv(24, 24);
  CHECK(test::draw(cv, doc, 256U) == svg::complete);
  CHECK(cv.at(6, 12) == RED);
  CHECK(cv.at(18, 12) == 0U);
  std::uint8_t ram[256];
  svg::renderer renderer(cv, ram, sizeof(ram));
  svg::info_type info = { 0U, 0U };
  CHECK(renderer.info(doc.data(), doc.size(), info) == svg::complete);
  CHECK(info.width == 24U);
  CHECK(info.height == 24U);
  cv.clear();
  CHECK(renderer.render(doc.data(), doc.size(), 6, 0, svg::scale(1U, 2U)) == svg::complete);
  CHECK(cv.at(8, 6) == RED);
  CHECK(cv.at(12, 6) == 0U);
  CHECK(cv.at(8, 12) == 0U);
}

#endif
