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
// \brief svg test suite, feature switches
// This file is compiled with different sets of feature switches: all features, the
// icon profile and the smallest renderer. An icon which uses only the features of
// a set is rendered with exactly the same pixels by all sets, and a feature which
// is switched off is left out without an error.
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <fstream>

using test::svg_doc;

#ifndef SVG_W3C_DIR
#define SVG_W3C_DIR       "test/w3c/suite"
#endif
#ifndef SVG_W3C_MANIFEST
#define SVG_W3C_MANIFEST  "test/w3c/manifest.txt"
#endif


namespace {

const svg::color_type BLACK = 0xFF000000U;
const svg::color_type RED   = 0xFFFF0000U;
const svg::color_type LIME  = 0xFF00FF00U;
const svg::color_type BLUE  = 0xFF0000FFU;

// render an icon of 24 x 24 units with 48 x 48 pixel and get the checksum of the pixels
std::uint32_t icon(const std::string& content, std::size_t ram = 2048U)
{
  test::canvas cv(48, 48);
  CHECK(test::draw(cv, svg_doc(24, 24, content), ram) == svg::complete);
  CHECK(cv.outside == 0U);
  CHECK(cv.alpha_sum() > 0U);
  return cv.crc();
}

// render a document of 20 x 20 units, one unit is one pixel
void show(test::canvas& cv, const std::string& content)
{
  CHECK(test::draw(cv, svg_doc(20, 20, content)) == svg::complete);
  CHECK(cv.outside == 0U);
}

} // namespace


TEST_CASE("icons are the same with all feature switches", "[profile]")
{
  // paths with lines and curves, fill rule, opacity and currentColor: the core which can't be switched off
  CHECK(icon("<path fill='#2060c0' fill-rule='evenodd' d='M2 12 L12 2 L22 12 V22 H2 Z M9 14 h6 v8 h-6 z'/>") == 0xE1162AD8U);
  CHECK(icon("<path fill='#c02040' fill-opacity='0.8' d='M12 20 C4 14 3 9 6 7 C9 5 11 7 12 9 C13 7 15 5 18 7 C21 9 20 14 12 20 Z'/>") == 0x0865FB09U);
  CHECK(icon("<g color='#208040' opacity='0.5'><path fill='currentColor' d='M3 3 Q12 -2 21 3 T21 21 q-9 5 -18 0 t0 -18 z'/></g>"
             "<path fill='rgb(255, 128, 0)' d='M8 8 h8 v8 h-8 z m2 2 v4 h4 v-4 z'/>") == 0x5D672651U);
#ifdef SVG_SUPPORT_ARC
  CHECK(icon("<path fill='#404040' d='M12 2 A10 10 0 1 0 22 12 L12 12 Z M17 3 a4 2 30 1 1 4 4 z'/>") == 0x5DFDEAA2U);
#endif
#ifdef SVG_SUPPORT_SHAPES
  CHECK(icon("<rect x='2' y='3' width='20' height='8' rx='3' fill='#806020'/><circle cx='7' cy='17' r='4.5' fill='#208060'/>"
             "<ellipse cx='17' cy='17' rx='5' ry='3' fill='#602080'/><polygon points='12,12 14,16 10,16' fill='red'/>"
             "<rect x='10' y='20' width='4' height='2'/>") == 0x4FFD7FDEU);
#endif
#ifdef SVG_SUPPORT_STROKE
  CHECK(icon("<path fill='none' stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round' d='M4 12 l5 5 L20 6'/>"
             "<path fill='#ff0' stroke='#008' stroke-width='1.5' stroke-linejoin='bevel' stroke-opacity='0.5' d='M3 20 L8 14 L13 20 Z'/>"
             "<path fill='none' stroke='red' stroke-linecap='square' stroke-miterlimit='2' d='M15 22 V15 H22 M16 3 C18 0 22 2 21 5'/>") == 0x3C532A84U);
#endif
#ifdef SVG_SUPPORT_TRANSFORM
  CHECK(icon("<g transform='translate(12 12) rotate(30) scale(0.5, 0.75)'><path d='M-8 -8 H8 V8 H-8 Z'/>"
             "<path fill='blue' transform='matrix(1 0 0.5 1 0 0) skewY(10)' d='M-4 -4 H4 V4 H-4 Z'/></g>") == 0x7A356205U);
#endif
}


TEST_CASE("icons need little memory", "[profile]")
{
  // every element of an icon fits into a few rows of the 48 pixel
  const std::string content = "<g><path fill='#2060c0' fill-rule='evenodd' d='M2 12 L12 2 L22 12 V22 H2 Z M9 14 h6 v8 h-6 z'/>"
                              "<path fill='red' d='M12 20 C4 14 3 9 6 7 C9 5 11 7 12 9 C13 7 15 5 18 7 C21 9 20 14 12 20 Z'/></g>";
  const std::uint32_t crc = icon(content, 65536U);
  CHECK(icon(content, 1024U) == crc);
  CHECK(icon(content, 512U) == crc);
}


TEST_CASE("a feature which is switched off is left out", "[profile]")
{
  SECTION("gradient") {
    // without gradients the color behind the reference is used
    test::canvas cv(20, 20);
    show(cv, "<linearGradient id='g'><stop offset='0' stop-color='blue'/><stop offset='1' stop-color='blue'/></linearGradient>"
             "<path fill='url(#g) red' d='M0 0 H20 V10 H0 Z'/><path fill='url(#g)' d='M0 10 H20 V20 H0 Z'/>");
#ifdef SVG_SUPPORT_GRADIENT
    CHECK(cv.at(10, 5) == BLUE);
    CHECK(cv.at(10, 15) == BLUE);
#else
    CHECK(cv.at(10, 5) == RED);
    CHECK(cv.at(10, 15) == 0U);
#endif
  }

  SECTION("solid color") {
    test::canvas cv(20, 20);
    show(cv, "<solidColor id='s' solid-color='blue'/><path fill='url(#s) red' d='M0 0 H20 V20 H0 Z'/>");
#ifdef SVG_SUPPORT_SOLID_COLOR
    CHECK(cv.at(10, 10) == BLUE);
#else
    CHECK(cv.at(10, 10) == RED);
#endif
  }

  SECTION("stroke") {
    test::canvas cv(20, 20);
    show(cv, "<path fill='red' stroke='blue' stroke-width='4' d='M5 5 H15 V15 H5 Z'/>");
    CHECK(cv.at(10, 10) == RED);
#ifdef SVG_SUPPORT_STROKE
    CHECK(cv.at(4, 10) == BLUE);
#else
    CHECK(cv.at(4, 10) == 0U);
    CHECK(cv.at(5, 10) == RED);
#endif
  }

#ifdef SVG_SUPPORT_STROKE
  SECTION("dash") {
    // without dashes the stroke is solid
    test::canvas cv(20, 20);
    show(cv, "<path stroke='blue' stroke-width='2' stroke-dasharray='4' d='M0 10 H20'/>");
    CHECK(cv.at(2, 10) == BLUE);
#ifdef SVG_SUPPORT_DASH
    CHECK(cv.at(6, 10) == 0U);
#else
    CHECK(cv.at(6, 10) == BLUE);
#endif
  }
#endif

  SECTION("arc") {
    // without arcs an arc is a line to its end point
    test::canvas cv(20, 20);
    show(cv, "<path fill='red' d='M0 10 A10 10 0 0 1 20 10 Z'/>");
#ifdef SVG_SUPPORT_ARC
    CHECK(cv.at(10, 5) == RED);
#else
    CHECK(cv.alpha_sum() == 0U);
#endif
  }

  SECTION("basic shapes") {
    test::canvas cv(20, 20);
    show(cv, "<rect width='20' height='10' fill='blue'/><circle cx='10' cy='15' r='4' fill='blue'/><path fill='red' d='M0 0 H4 V4 H0 Z'/>");
    CHECK(cv.at(2, 2) == RED);
#ifdef SVG_SUPPORT_SHAPES
    CHECK(cv.at(10, 5) == BLUE);
    CHECK(cv.at(10, 15) == BLUE);
#else
    CHECK(cv.at(10, 5) == 0U);
    CHECK(cv.at(10, 15) == 0U);
#endif
  }

  SECTION("transform") {
    test::canvas cv(20, 20);
    show(cv, "<g transform='translate(10 0)'><path fill='red' d='M0 0 H10 V20 H0 Z'/></g>");
#ifdef SVG_SUPPORT_TRANSFORM
    CHECK(cv.at(5, 10) == 0U);
    CHECK(cv.at(15, 10) == RED);
#else
    CHECK(cv.at(5, 10) == RED);
    CHECK(cv.at(15, 10) == 0U);
#endif
  }

  SECTION("style attribute") {
    test::canvas cv(20, 20);
    show(cv, "<path style='fill:red' d='M0 0 H20 V10 H0 Z'/><path d='M0 10 H20 V20 H0 Z'/>");
    CHECK(cv.at(10, 15) == BLACK);
#ifdef SVG_SUPPORT_STYLE_ATTR
    CHECK(cv.at(10, 5) == RED);
#else
    CHECK(cv.at(10, 5) == BLACK);
#endif
  }

  SECTION("color names") {
    // the basic keywords are always known
    test::canvas cv(20, 20);
    show(cv, "<path fill='lime' d='M0 0 H20 V10 H0 Z'/><path fill='orange' d='M0 10 H20 V20 H0 Z'/>");
    CHECK(cv.at(10, 5) == LIME);
#ifdef SVG_SUPPORT_COLOR_NAMES
    CHECK(cv.at(10, 15) == 0xFFFFA500U);
#else
    CHECK(cv.at(10, 15) == BLACK);
#endif
  }

  SECTION("use") {
    test::canvas cv(20, 20);
    show(cv, "<defs><path id='p' fill='red' d='M0 0 H10 V10 H0 Z'/></defs><use xlink:href='#p' x='10' y='10'/>");
#ifdef SVG_SUPPORT_USE
    CHECK(cv.at(15, 15) == RED);
#else
    CHECK(cv.alpha_sum() == 0U);
#endif
  }

  SECTION("conditional processing") {
    // without the conditions a switch renders its first child
    test::canvas cv(20, 20);
    show(cv, "<switch><path requiredExtensions='http://example.org/none' fill='blue' d='M0 0 H20 V20 H0 Z'/>"
             "<path fill='red' d='M0 0 H20 V20 H0 Z'/></switch>");
#ifdef SVG_SUPPORT_CONDITIONAL
    CHECK(cv.at(10, 10) == RED);
#else
    CHECK(cv.at(10, 10) == BLUE);
#endif
  }

  SECTION("units") {
    const std::string doc = "<svg xmlns='http://www.w3.org/2000/svg' width='1in' height='0.5in'/>";
    test::canvas cv(1, 1);
    svg::renderer renderer(cv, nullptr, 0U);
    svg::info_type info;
    CHECK(renderer.info(doc.data(), doc.size(), info) == svg::complete);
#ifdef SVG_SUPPORT_UNITS
    CHECK(info.width == 96U);
    CHECK(info.height == 48U);
#else
    CHECK(info.width == 1U);
    CHECK(info.height == 1U);
#endif
  }

  SECTION("aspect ratio") {
    // without the attribute the viewBox is fitted and centered
    test::canvas cv(40, 20);
    CHECK(test::draw(cv, svg_doc(20, 20, "<path fill='red' d='M0 0 H20 V20 H0 Z'/>", "preserveAspectRatio='none'")) == svg::complete);
#ifdef SVG_SUPPORT_ASPECT_RATIO
    CHECK(cv.at(2, 10) == RED);
    CHECK(cv.at(37, 10) == RED);
#else
    CHECK(cv.at(2, 10) == 0U);
    CHECK(cv.at(20, 10) == RED);
    CHECK(cv.at(37, 10) == 0U);
#endif
  }
}


#ifdef SVG_PROFILE_ICON

TEST_CASE("the W3C test suite is rendered with the feature switches", "[profile]")
{
  // the features of most documents are switched off, they have to be rendered without an error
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
    const svg::result_type result = test::draw(cv, doc, 1024U);
    CHECK((result & svg::aborted) == 0U);
    CHECK(cv.outside == 0U);
    ++count;
  }
  CHECK(count > 400U);
}

#endif
