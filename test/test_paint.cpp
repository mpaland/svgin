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
// \brief svg test suite, paint: colors, opacity, gradients and solid colors
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cstdlib>

using test::svg_doc;


namespace {

const svg::color_type RED   = 0xFFFF0000U;
const svg::color_type BLUE  = 0xFF0000FFU;
const svg::color_type LIME  = 0xFF00FF00U;
const svg::color_type BLACK = 0xFF000000U;

// render the content of a document of 100 x 40 units on a canvas of 100 x 40 pixel
struct picture : public test::canvas
{
  svg::result_type result;

  explicit picture(const std::string& content, std::size_t ram = 65536U)
    : test::canvas(100, 40)
    , result(test::draw(*this, svg_doc(100, 40, content), ram))
  { }

  // channels of a pixel
  int a(int x, int y) const { return static_cast<int>(at(x, y) >> 24U); }
  int r(int x, int y) const { return static_cast<int>((at(x, y) >> 16U) & 0xFFU); }
  int g(int x, int y) const { return static_cast<int>((at(x, y) >> 8U) & 0xFFU); }
  int b(int x, int y) const { return static_cast<int>(at(x, y) & 0xFFU); }
};

// check a channel: the gradient is taken at the center of a pixel and has the steps of the color table
#define CHECK_NEAR(value, expected)  CHECK(std::abs((value) - (expected)) <= 14)

// a rectangle on the whole area with a paint
std::string area(const std::string& fill)
{
  return "<rect width='100' height='40' fill='" + fill + "'/>";
}

} // namespace


TEST_CASE("colors and opacity", "[paint]")
{
  picture p("<rect x='0' width='10' height='10' fill='#f00'/><rect x='10' width='10' height='10' fill='rgb(0,0,255)'/>"
            "<rect x='20' width='10' height='10' fill='lime' fill-opacity='0.5'/><rect x='30' width='10' height='10' fill='none' stroke='red'/>"
            "<rect x='42' y='2' width='6' height='6' fill='red' stroke='blue' stroke-width='4' stroke-opacity='0.25'/>"
            "<rect x='50' width='10' height='10' fill='notacolor'/><rect x='60' width='10' height='10' fill='red' fill-opacity='0'/>"
            "<rect x='70' width='10' height='10' fill='red' fill-opacity='2'/><rect x='80' width='10' height='10' fill='red' fill-opacity='-1'/>"
            "<rect x='90' width='10' height='10' fill='red' fill-opacity='50%'/>");
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == RED);
  CHECK(p.at(15, 5) == BLUE);
  CHECK(p.at(25, 5) == 0x8000FF00U);
  CHECK(p.at(35, 5) == 0U);
  // a stroke is painted over the fill
  CHECK(p.at(45, 5) == RED);
  CHECK(p.a(41, 5) == 64);
  // an invalid paint is the inherited one: black
  CHECK(p.at(55, 5) == BLACK);
  CHECK(p.at(65, 5) == 0U);
  CHECK(p.at(75, 5) == RED);
  CHECK(p.at(85, 5) == 0U);
  CHECK(p.at(95, 5) == 0x80FF0000U);

  // the opacity of a group is given to its content
  picture g("<g opacity='0.5'><rect width='10' height='10' fill='red'/><g opacity='0.5'><rect x='10' width='10' height='10' fill='red'/>"
            "<rect x='20' width='10' height='10' fill='red' fill-opacity='0.5'/></g></g><rect x='30' width='10' height='10' fill='red' opacity='0.25'/>"
            "<rect x='40' width='10' height='10' fill='red'/>");
  CHECK(g.at(5, 5) == 0x80FF0000U);
  CHECK(g.a(15, 5) == 64);
  CHECK(g.a(25, 5) == 32);
  CHECK(g.a(35, 5) == 64);
  CHECK(g.at(45, 5) == RED);
}


#ifdef SVG_SUPPORT_GRADIENT

TEST_CASE("linear gradient", "[paint][gradient]")
{
  // from red to blue over the width of the element
  picture p("<linearGradient id='g'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>" + area("url(#g)"));
  CHECK(p.result == svg::complete);
  for (int x = 0; x < 100; x += 9) {
    CAPTURE(x);
    CHECK_NEAR(p.r(x, 20), 255 - (x * 255 + 127) / 100);
    CHECK_NEAR(p.b(x, 20), (x * 255 + 127) / 100);
    CHECK(p.g(x, 20) == 0);
    CHECK(p.a(x, 20) == 255);
    // the same color in every row
    CHECK(p.at(x, 0) == p.at(x, 39));
  }
  CHECK_NEAR(p.r(0, 0), 255);
  CHECK_NEAR(p.b(99, 0), 255);

  // vertical, given in user space
  picture v("<linearGradient id='g' gradientUnits='userSpaceOnUse' x1='0' y1='10' x2='0' y2='30'><stop offset='0' stop-color='red'/>"
            "<stop offset='1' stop-color='blue'/></linearGradient>" + area("url(#g)"));
  // the colors before the start and behind the end of the vector are the colors of the first and the last stop
  CHECK(v.at(50, 0) == RED);
  CHECK(v.at(50, 9) == RED);
  CHECK_NEAR(v.r(50, 20), 127);
  CHECK_NEAR(v.b(50, 20), 127);
  CHECK(v.at(50, 30) == BLUE);
  CHECK(v.at(50, 39) == BLUE);
  CHECK(v.at(0, 20) == v.at(99, 20));

  // a diagonal vector in the bounding box: the same color along the other diagonal
  picture d("<linearGradient id='g' x1='0' y1='0' x2='1' y2='1'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>" + area("url(#g)"));
  CHECK_NEAR(d.r(2, 1), 250);
  CHECK_NEAR(d.b(97, 38), 250);
  CHECK_NEAR(d.r(50, 20), 127);
  CHECK_NEAR(d.r(25, 30), 127);
  CHECK_NEAR(d.r(75, 10), 127);

  // the gradient follows the transformation of the element
  picture t("<linearGradient id='g'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>"
            "<rect width='40' height='100' fill='url(#g)' transform='translate(100,0) rotate(90)'/>");
  CHECK(t.result == svg::complete);
  CHECK_NEAR(t.r(50, 2), 250);
  CHECK_NEAR(t.b(50, 37), 250);
  CHECK(t.at(5, 20) == t.at(95, 20));
}


TEST_CASE("gradient stops", "[paint][gradient]")
{
  // three stops, a stop with opacity, percentages
  picture p("<linearGradient id='g'><stop offset='0%' stop-color='red'/><stop offset='50%' stop-color='lime'/>"
            "<stop offset='100%' stop-color='blue' stop-opacity='0.5'/></linearGradient>" + area("url(#g)"));
  CHECK_NEAR(p.r(1, 5), 252);
  CHECK_NEAR(p.g(50, 5), 250);
  CHECK_NEAR(p.r(50, 5), 5);
  CHECK_NEAR(p.r(25, 5), 127);
  CHECK_NEAR(p.g(25, 5), 127);
  CHECK_NEAR(p.b(75, 5), 127);
  CHECK_NEAR(p.a(75, 5), 191);
  CHECK_NEAR(p.a(99, 5), 128);

  // stops inside: the ends are filled with the first and the last color
  picture i("<linearGradient id='g'><stop offset='0.4' stop-color='red'/><stop offset='0.6' stop-color='blue'/></linearGradient>" + area("url(#g)"));
  CHECK(i.at(0, 5) == RED);
  CHECK(i.at(38, 5) == RED);
  CHECK_NEAR(i.r(50, 5), 127);
  CHECK(i.at(62, 5) == BLUE);
  CHECK(i.at(99, 5) == BLUE);

  // two stops at the same offset are a hard change of the color, offsets never decrease
  picture h("<linearGradient id='g'><stop offset='0.5' stop-color='red'/><stop offset='0.5' stop-color='blue'/><stop offset='0.2' stop-color='lime'/></linearGradient>" + area("url(#g)"));
  CHECK(h.at(45, 5) == RED);
  CHECK(h.at(55, 5) == LIME);
  CHECK(h.at(99, 5) == LIME);

  // offsets out of range are limited
  picture o("<linearGradient id='g'><stop offset='-1' stop-color='red'/><stop offset='5' stop-color='blue'/></linearGradient>" + area("url(#g)"));
  CHECK_NEAR(o.r(1, 5), 252);
  CHECK_NEAR(o.b(98, 5), 252);

  // one stop is a solid color, no stop is no paint
  picture one("<linearGradient id='g'><stop offset='0.3' stop-color='red'/></linearGradient>" + area("url(#g)"));
  CHECK(one.at(0, 5) == RED);
  CHECK(one.at(99, 39) == RED);
  picture none("<linearGradient id='g'/><linearGradient id='h'></linearGradient><rect width='50' height='40' fill='url(#g)'/><rect x='50' width='50' height='40' fill='url(#h)'/>");
  CHECK(none.result == svg::complete);
  CHECK(none.pixels == 0U);

  // other elements between the stops, stops with style and currentColor
  picture s("<g color='red'><linearGradient id='g'><desc>text</desc><stop offset='0' stop-color='currentColor'/><animate/><g><stop offset='0.5' stop-color='lime'/></g>"
            "<stop offset='1' style='stop-color:blue;stop-opacity:0.5'/></linearGradient></g><g color='lime'>" + area("url(#g)") + "</g>");
  CHECK_NEAR(s.r(1, 5), 252);
  CHECK_NEAR(s.g(50, 5), 0);
#ifdef SVG_SUPPORT_STYLE_ATTR
  CHECK_NEAR(s.b(98, 5), 250);
  CHECK_NEAR(s.a(98, 5), 129);
#endif
}


TEST_CASE("radial gradient", "[paint][gradient]")
{
  // a circle in the bounding box of a square
  picture p("<radialGradient id='g'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></radialGradient>"
            "<rect x='30' y='0' width='40' height='40' fill='url(#g)'/>");
  CHECK(p.result == svg::complete);
  CHECK_NEAR(p.r(50, 20), 248);
  CHECK_NEAR(p.r(60, 20), 127);
  CHECK_NEAR(p.r(40, 20), 127);
  CHECK_NEAR(p.r(50, 10), 127);
  CHECK_NEAR(p.r(50, 30), 127);
  CHECK_NEAR(p.b(69, 20), 250);
  // the color of the last stop outside of the circle
  CHECK(p.at(31, 1) == BLUE);
  CHECK(p.at(68, 38) == BLUE);
  CHECK(p.at(29, 20) == 0U);

  // in user space with center and radius
  picture u("<radialGradient id='g' gradientUnits='userSpaceOnUse' cx='20' cy='20' r='10'><stop offset='0' stop-color='red'/>"
            "<stop offset='1' stop-color='blue'/></radialGradient>" + area("url(#g)"));
  CHECK_NEAR(u.r(20, 20), 245);
  CHECK_NEAR(u.r(25, 20), 127);
  CHECK_NEAR(u.r(20, 15), 127);
  CHECK(u.at(31, 20) == BLUE);
  CHECK(u.at(99, 39) == BLUE);

  // the bounding box of a wide element makes an ellipse
  picture e("<radialGradient id='g'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></radialGradient>" + area("url(#g)"));
  CHECK_NEAR(e.r(50, 20), 250);
  CHECK_NEAR(e.r(75, 20), 127);
  CHECK_NEAR(e.r(50, 30), 127);
  CHECK_NEAR(e.r(25, 20), 127);

  // a radius of 0 is the last color
  picture z("<radialGradient id='g' r='0'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></radialGradient>" + area("url(#g)"));
  CHECK(z.at(50, 20) == BLUE);
}


TEST_CASE("gradients of shapes", "[paint][gradient]")
{
  const std::string grad = "<linearGradient id='g'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>";
  // the bounding box of a path, a polygon, a circle and a stroke
  picture p(grad + "<path d='M10 5 C 10 -5 40 -5 40 5 V 15 H 10 Z' fill='url(#g)'/><polygon points='60,5 90,5 90,15 60,15' fill='url(#g)'/>"
            "<circle cx='25' cy='30' r='8' fill='url(#g)'/><rect x='60' y='22' width='30' height='16' fill='none' stroke='url(#g)' stroke-width='4'/>");
  CHECK(p.result == svg::complete);
  CHECK_NEAR(p.r(11, 10), 247);
  CHECK_NEAR(p.b(39, 10), 247);
  CHECK_NEAR(p.r(25, 10), 127);
  CHECK_NEAR(p.r(61, 10), 247);
  CHECK_NEAR(p.b(89, 10), 247);
  CHECK_NEAR(p.r(18, 30), 240);
  CHECK_NEAR(p.b(32, 30), 240);
  CHECK_NEAR(p.r(25, 30), 127);
  CHECK_NEAR(p.r(60, 30), 255);
  CHECK_NEAR(p.b(90, 30), 255);
  CHECK_NEAR(p.r(75, 22), 127);
  CHECK(p.at(75, 30) == 0U);

  // an element without width or height has no bounding box: the color behind the reference, or no paint. In user space it has
  picture l(grad + "<line x1='10' y1='10' x2='90' y2='10' stroke='url(#g)' stroke-width='4'/>"
            "<linearGradient id='u' gradientUnits='userSpaceOnUse' x1='10' x2='90'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>"
            "<line x1='10' y1='30' x2='90' y2='30' stroke='url(#u)' stroke-width='4'/>");
  CHECK(l.at(50, 10) == 0U);
  picture lf(grad + "<line x1='10' y1='10' x2='90' y2='10' stroke='url(#g) lime' stroke-width='4'/>");
  CHECK(lf.at(50, 10) == LIME);
  CHECK_NEAR(l.r(50, 30), 127);
  CHECK_NEAR(l.r(12, 30), 250);

  // the same gradient for many elements, another gradient in between
  picture m(grad + "<linearGradient id='h'><stop offset='0' stop-color='lime'/><stop offset='1' stop-color='black'/></linearGradient>"
            "<rect width='50' height='10' fill='url(#g)'/><rect y='10' width='50' height='10' fill='url(#h)'/><rect y='20' width='50' height='10' fill='url(#g)'/>"
            "<g color='lime'><rect y='30' width='50' height='10' fill='url(#g)'/></g>");
  CHECK_NEAR(m.r(1, 5), 250);
  CHECK_NEAR(m.g(1, 15), 250);
  CHECK_NEAR(m.r(1, 25), 250);
  CHECK_NEAR(m.r(1, 35), 250);
  CHECK(m.at(25, 5) == m.at(25, 25));

  // opacity of the element with a gradient
  picture o(grad + "<rect width='100' height='40' fill='url(#g)' fill-opacity='0.5'/>");
  CHECK_NEAR(o.a(50, 20), 127);
  CHECK_NEAR(o.r(1, 20), 252);
}


TEST_CASE("gradient without memory", "[paint][gradient][ram]")
{
  // the color table does not fit: the last color is used and the limit is reported
  const std::string doc = "<linearGradient id='g'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>" + area("url(#g)");
  const std::size_t table = SVG_CFG_GRADIENT_LUT_SIZE * sizeof(svg::color_type);
  picture small(doc, table + 200U);
  CHECK(small.result == svg::limit_ram);
  CHECK(small.at(0, 0) == BLUE);
  CHECK(small.at(99, 39) == BLUE);
  picture enough(doc, 2U * table + 500U);
  CHECK(enough.result == svg::complete);
  CHECK_NEAR(enough.r(1, 0), 252);
}

#endif  // SVG_SUPPORT_GRADIENT


#ifdef SVG_SUPPORT_GRADIENT

TEST_CASE("properties of gradient stops", "[paint][gradient]")
{
  // inherit and currentColor of a stop refer to the gradient and its parents, not to the painted element
  picture p("<g stop-color='red' stop-opacity='0.5' color='yellow'>"
            "<linearGradient id='a' stop-color='inherit'><stop offset='0' stop-color='green'/><stop offset='1' stop-color='inherit'/></linearGradient>"
            "<linearGradient id='b' stop-opacity='inherit'><stop offset='0' stop-color='green'/><stop offset='1' stop-color='green' stop-opacity='inherit'/></linearGradient>"
            "<linearGradient id='c'><stop offset='0' stop-color='green'/><stop offset='1'/></linearGradient>"
            "<linearGradient id='d'><stop offset='0' stop-color='green'/><stop offset='1' stop-color='currentColor'/></linearGradient>"
            "<linearGradient id='e'><stop offset='0' stop-color='green'/><stop offset='1' color='blue' stop-color='currentColor'/></linearGradient></g>"
            "<g stop-color='blue' stop-opacity='1' color='blue'><rect y='0' width='100' height='8' fill='url(#a)'/><rect y='8' width='100' height='8' fill='url(#b)'/>"
            "<rect y='16' width='100' height='8' fill='url(#c)'/><rect y='24' width='100' height='8' fill='url(#d)'/><rect y='32' width='100' height='8' fill='url(#e)'/></g>");
  CHECK(p.result == svg::complete);
  CHECK_NEAR(p.r(99, 4), 252);
  CHECK_NEAR(p.b(99, 4), 0);
  CHECK_NEAR(p.g(99, 12), 128);
  CHECK_NEAR(p.a(99, 12), 129);
  CHECK_NEAR(p.g(99, 20), 2);
  CHECK_NEAR(p.r(99, 20), 0);
  CHECK_NEAR(p.r(99, 28), 252);
  CHECK_NEAR(p.g(99, 28), 252);
  CHECK_NEAR(p.b(99, 36), 252);
  CHECK_NEAR(p.r(99, 36), 0);
}

#endif


TEST_CASE("solid color", "[paint]")
{
  picture p("<solidColor id='a' solid-color='red'/><solidColor xml:id='b' solid-color='blue' solid-opacity='0.5'/><solidColor id='c'/>"
            "<g color='lime'><solidColor id='d' solid-color='currentColor'/></g>"
            "<rect x='0' width='10' height='10' fill='url(#a)'/><rect x='10' width='10' height='10' fill='url(#b)'/>"
            "<rect x='20' width='10' height='10' fill='url(#c)'/><rect x='30' width='10' height='10' fill='url(#b)' fill-opacity='0.5'/>"
            "<rect x='42' y='2' width='6' height='6' fill='none' stroke='url(#a)' stroke-width='4'/>"
            "<rect x='50' width='10' height='10' fill='url(#d)' color='red'/>");
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == RED);
  CHECK(p.at(15, 5) == 0x800000FFU);
  CHECK(p.at(25, 5) == BLACK);
  CHECK(std::abs(p.a(35, 5) - 64) <= 1);
  CHECK(p.at(41, 5) == RED);
  CHECK(p.at(45, 5) == 0U);
  CHECK(p.at(55, 5) == LIME);
}


TEST_CASE("paint references", "[paint]")
{
  // a reference which is not valid: the color behind it, or none
  picture p("<rect id='r' width='1' height='1' fill='none'/>"
            "<rect x='0' width='10' height='10' fill='url(#nothing) red'/><rect x='10' width='10' height='10' fill='url(#nothing)'/>"
            "<rect x='20' width='10' height='10' fill='url(#nothing) none'/><rect x='30' width='10' height='10' fill='url(#r) blue'/>"
            "<rect x='40' width='10' height='10' fill='url(#nothing) currentColor' color='lime'/><rect x='50' width='10' height='10' fill='url()'/>"
            "<rect x='60' width='10' height='10' fill='url(#'/><rect x='70' width='10' height='10' fill='url( #nothing ) #00f'/>"
            "<rect x='80' width='10' height='10' fill='url(other.svg#g) red'/>");
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == RED);
  CHECK(p.at(15, 5) == 0U);
  CHECK(p.at(25, 5) == 0U);
  CHECK(p.at(35, 5) == BLUE);
  CHECK(p.at(45, 5) == LIME);
  CHECK(p.at(55, 5) == 0U);
  CHECK(p.at(65, 5) == 0U);
  CHECK(p.at(75, 5) == BLUE);
  CHECK(p.at(85, 5) == RED);

  // a paint server which is defined behind its use, more ids than the cache holds
  std::string doc;
  for (int i = 0; i < 30; ++i) {
    doc += "<rect x='" + std::to_string(i * 3) + "' width='3' height='10' fill='url(#c" + std::to_string(i) + ")'/>";
  }
  for (int i = 0; i < 30; ++i) {
    doc += "<solidColor id='c" + std::to_string(i) + "' solid-color='" + (i % 2 ? "red" : "blue") + "'/>";
  }
  // every id is used twice
  for (int i = 0; i < 30; ++i) {
    doc += "<rect x='" + std::to_string(i * 3) + "' y='10' width='3' height='10' fill='url(#c" + std::to_string(i) + ")'/>";
  }
  picture m(doc);
  CHECK(m.result == svg::complete);
  for (int i = 0; i < 30; ++i) {
    CAPTURE(i);
    CHECK(m.at(i * 3 + 1, 5) == (i % 2 ? RED : BLUE));
    CHECK(m.at(i * 3 + 1, 15) == (i % 2 ? RED : BLUE));
  }
  // without memory for the cache the result is the same
  picture tiny(doc, 300U);
  CHECK(tiny.crc() == m.crc());
}
