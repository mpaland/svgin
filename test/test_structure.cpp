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
// \brief svg test suite, structure of a document: groups, inheritance, use, switch and limits
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

using test::svg_doc;


namespace {

const svg::color_type RED   = 0xFFFF0000U;
const svg::color_type BLUE  = 0xFF0000FFU;
const svg::color_type LIME  = 0xFF00FF00U;
const svg::color_type BLACK = 0xFF000000U;

// render the content of a document of 40 x 40 units on a canvas of 40 x 40 pixel
struct picture : public test::canvas
{
  svg::result_type result;

  explicit picture(const std::string& content, std::size_t ram = 65536U, const std::string& attributes = "")
    : test::canvas(40, 40)
    , result(test::draw(*this, svg_doc(40, 40, content, attributes), ram))
  { }
};

// a square of 10 units at a position
std::string square(int x, int y, const std::string& attributes = "")
{
  return "<rect x='" + std::to_string(x) + "' y='" + std::to_string(y) + "' width='10' height='10' " + attributes + "/>";
}

} // namespace


TEST_CASE("shapes of a document", "[structure]")
{
  // every shape with its attributes
  picture p("<rect x='2' y='2' width='10' height='6' fill='red'/>"
            "<circle cx='20' cy='6' r='4' fill='blue'/>"
            "<ellipse cx='32' cy='6' rx='6' ry='3' fill='lime'/>"
            "<line x1='2' y1='14' x2='38' y2='14' stroke='red' stroke-width='2'/>"
            "<polyline points='2,20 12,20 12,26' fill='none' stroke='blue' stroke-width='2'/>"
            "<polygon points='20,18 30,18 30,28 20,28' fill='lime'/>"
            "<path d='M2 30 H12 V38 H2 Z' fill='red'/>");
  CHECK(p.result == svg::complete);
  CHECK(p.at(2, 2) == RED);
  CHECK(p.at(11, 7) == RED);
  CHECK(p.at(12, 7) == 0U);
  CHECK(p.at(20, 6) == BLUE);
  CHECK(p.at(32, 6) == LIME);
  CHECK(p.at(27, 6) == LIME);
  CHECK(p.at(20, 14) == RED);
  CHECK(p.at(20, 12) == 0U);
  CHECK(p.at(6, 20) == BLUE);
  CHECK(p.at(12, 24) == BLUE);
  CHECK(p.at(6, 24) == 0U);
  CHECK(p.at(25, 23) == LIME);
  CHECK(p.at(6, 34) == RED);

  // defaults: black fill, no stroke, missing values are 0
  picture d("<rect width='10' height='10'/><circle r='5' cx='30'/><line x2='40' y1='20' y2='20'/><path d='M0 30 H10 V40 H0'/>");
  CHECK(d.at(5, 5) == BLACK);
  CHECK(d.at(30, 2) == BLACK);
  CHECK(d.at(20, 20) == 0U);
  CHECK(d.at(5, 35) == BLACK);

  // shapes without a size, with negative or invalid values are not rendered
  picture n("<rect x='2' y='2' width='0' height='10'/><rect width='10' height='-5'/><rect width='10'/><circle cx='20' cy='20' r='0'/>"
            "<circle cx='20' cy='20' r='-5'/><ellipse cx='20' cy='20' rx='5'/><ellipse cx='20' cy='20' rx='5' ry='-1'/>"
            "<polygon points=''/><polygon/><path/><path d=''/><polyline points='5,5'/><rect width='abc' height='10'/>"
            "<polygon points='0,0 30,0 30,30 0'/><polygon points='0,0 30,0 30,30 x'/><polyline points='0,0 30,0 30,30,5' stroke='red'/>");
  CHECK(n.result == svg::complete);
  CHECK(n.pixels == 0U);

  // round corners: one radius is given, radii are limited
  picture r("<rect x='0' y='0' width='20' height='20' rx='5' fill='red'/><rect x='20' y='20' width='20' height='10' ry='50' fill='blue'/>");
  CHECK(r.at(0, 0) == 0U);
  CHECK(r.at(2, 2) == RED);
  CHECK(r.at(10, 0) == RED);
  CHECK(r.at(19, 19) == 0U);
  CHECK(r.at(20, 20) == 0U);
  CHECK(r.at(30, 25) == BLUE);
  CHECK(r.at(21, 25) == BLUE);
}


TEST_CASE("groups and inheritance", "[structure]")
{
  picture p("<g fill='red'>" + square(0, 0) + "<g fill='blue'>" + square(10, 0) + square(20, 0, "fill='lime'") + "</g>" + square(30, 0) + "</g>" + square(0, 10));
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == RED);
  CHECK(p.at(15, 5) == BLUE);
  CHECK(p.at(25, 5) == LIME);
  CHECK(p.at(35, 5) == RED);
  CHECK(p.at(5, 15) == BLACK);

  // transformations are nested
  picture t("<g transform='translate(10,10)'><g transform='scale(2)'>" + square(0, 0, "fill='red'") + "<g transform='translate(5,5)'>" +
            square(0, 0, "fill='blue' transform='scale(0.5)'") + "</g></g></g>");
  CHECK(t.at(10, 10) == RED);
  CHECK(t.at(19, 19) == RED);
  CHECK(t.at(9, 9) == 0U);
  CHECK(t.at(20, 20) == BLUE);
  CHECK(t.at(29, 29) == BLUE);
  CHECK(t.at(30, 30) == 0U);

  // an invalid transformation is none
  picture i(square(0, 0, "fill='red' transform='rotate(45'") + square(10, 10, "fill='blue' transform='foo'"));
  CHECK(i.at(5, 5) == RED);
  CHECK(i.at(15, 15) == BLUE);

  // a matrix without area renders nothing
  picture s(square(0, 0, "transform='scale(0)'") + square(10, 10, "transform='matrix(1 1 1 1 0 0)'") + "<g transform='scale(1,0)'>" + square(0, 0) + "</g>");
  CHECK(s.pixels == 0U);

  // stroke properties are inherited
  picture w("<g stroke='red' stroke-width='4' fill='none'><path d='M0 10 H40'/><g stroke-width='8'><path d='M0 30 H40' stroke='blue'/></g></g>");
  CHECK(w.at(20, 8) == RED);
  CHECK(w.at(20, 11) == RED);
  CHECK(w.at(20, 7) == 0U);
  CHECK(w.at(20, 26) == BLUE);
  CHECK(w.at(20, 33) == BLUE);
  CHECK(w.at(20, 25) == 0U);

  // the inherit value keeps the value of the parent
  picture h("<g fill='red' stroke='blue' stroke-width='4'>" + square(5, 5, "fill='inherit' stroke='inherit' stroke-width='inherit'") + "</g>");
  CHECK(h.at(10, 10) == RED);
  CHECK(h.at(4, 10) == BLUE);

  // groups without content and empty groups
  picture e("<g/><g></g><g fill='red'/><a>" + square(0, 0, "fill='red'") + "</a><svg>" + square(10, 0, "fill='blue'") + "</svg>");
  CHECK(e.result == svg::complete);
  CHECK(e.at(5, 5) == RED);
  CHECK(e.at(15, 5) == BLUE);
}


TEST_CASE("currentColor", "[structure]")
{
  picture p("<g color='red'>" + square(0, 0, "fill='currentColor'") + "<g fill='currentColor'>" + square(10, 0) +
            square(20, 0, "color='blue'") + "</g></g>" + square(30, 0, "fill='currentColor'") + square(0, 10, "color='lime' fill='currentColor'") +
            square(10, 10, "fill='currentColor' color='lime'"));
  CHECK(p.at(5, 5) == RED);
  CHECK(p.at(15, 5) == RED);
  // the color is inherited, not the keyword: the color of the element where the fill was set is used
  CHECK(p.at(25, 5) == RED);
  CHECK(p.at(35, 5) == BLACK);
  CHECK(p.at(5, 15) == LIME);
  CHECK(p.at(15, 15) == LIME);
}


TEST_CASE("style attribute", "[structure]")
{
#ifdef SVG_SUPPORT_STYLE_ATTR
  picture p(square(0, 0, "style='fill:red'") + square(10, 0, "style=' fill : blue ; stroke:lime;stroke-width:2 '") +
            square(20, 0, "fill='red' style='fill:blue'") + square(30, 0, "style='fill:blue' fill='red'") +
            square(0, 20, "style='fill:red;;bogus;x:20;fill-opacity:0.5;unknown:1'") + square(20, 20, "style=''") +
            "<g style='fill:lime'>" + square(30, 20) + "</g>" + square(10, 30, "style='display:none'") + square(20, 30, "style='fill:red;'"));
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == RED);
  CHECK(p.at(15, 5) == BLUE);
  CHECK(p.at(10, 5) == LIME);
  // a style has a higher priority than an attribute
  CHECK(p.at(25, 5) == BLUE);
  CHECK(p.at(35, 5) == BLUE);
  // geometry is no property
  CHECK(p.at(5, 25) == 0x80FF0000U);
  CHECK(p.at(25, 25) == BLACK);
  CHECK(p.at(35, 25) == LIME);
  CHECK(p.at(15, 35) == 0U);
  CHECK(p.at(25, 35) == RED);
#else
  picture p(square(0, 0, "fill='red' style='fill:blue'"));
  CHECK(p.at(5, 5) == RED);
#endif
}


TEST_CASE("display and visibility", "[structure]")
{
  picture p(square(0, 0, "display='none' fill='red'") + "<g display='none'>" + square(10, 0, "display='inline' fill='red'") + "</g>" +
            square(20, 0, "display='inline' fill='blue'") + square(30, 0, "display='block' fill='blue'") +
            square(0, 10, "visibility='hidden' fill='red'") + "<g visibility='hidden'>" + square(10, 10, "fill='red'") +
            square(20, 10, "visibility='visible' fill='blue'") + "<g visibility='inherit'>" + square(30, 10, "fill='red'") + "</g></g>" +
            square(0, 20, "visibility='collapse' fill='red'") + square(10, 20, "visibility='visible' fill='blue'"));
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == 0U);
  // a not displayed group has no displayed content
  CHECK(p.at(15, 5) == 0U);
  CHECK(p.at(25, 5) == BLUE);
  CHECK(p.at(35, 5) == BLUE);
  CHECK(p.at(5, 15) == 0U);
  CHECK(p.at(15, 15) == 0U);
  // a hidden group may have visible content
  CHECK(p.at(25, 15) == BLUE);
  CHECK(p.at(35, 15) == 0U);
  CHECK(p.at(5, 25) == 0U);
  CHECK(p.at(15, 25) == BLUE);
}


TEST_CASE("elements which are not rendered", "[structure]")
{
  picture p("<title>Title</title><desc>Description <b>bold</b></desc><metadata><rdf:RDF><cc:Work rdf:about=''>" + square(0, 0) + "</cc:Work></rdf:RDF></metadata>"
            "<defs>" + square(0, 0) + "<g>" + square(10, 0) + "</g></defs>"
            "<text x='5' y='20'>Text <tspan>span</tspan></text><textArea>area<tbreak/></textArea>"
            "<linearGradient>" + square(0, 0) + "</linearGradient><solidColor/><stop/>"
            "<image x='0' y='0' width='40' height='40' xlink:href='image.png'/>"
            "<script type='text/ecmascript'>alert(1)</script><handler>code</handler>"
            "<animate attributeName='x'/><set/><animateTransform/><foreignObject>" + square(0, 0) + "</foreignObject>"
            "<font><glyph d='M0 0 H40 V40 H0'/></font><unknown>" + square(0, 0) + "</unknown><x:rect width='40' height='40'/>"
            "<rect x='30' y='30' width='10' height='10' fill='red'><title>shape</title><animate/>" + square(0, 0) + "</rect>" +
            square(20, 20, "fill='blue'"));
  CHECK(p.result == svg::complete);
  CHECK(p.at(35, 35) == RED);
  CHECK(p.at(25, 25) == BLUE);
  CHECK(p.alpha_sum() == 200U * 255U);
}


TEST_CASE("use", "[structure]")
{
#ifdef SVG_SUPPORT_USE
  picture p("<defs>" + square(0, 0, "id='a' fill='red'") + "<g id='b'>" + square(0, 0) + "</g><rect xml:id='c' width='5' height='5'/></defs>"
            "<use xlink:href='#a'/><use xlink:href='#a' x='10' y='10'/><use href='#b' x='20' fill='blue'/>"
            "<use xlink:href='#b' transform='translate(30,0) scale(0.5)' fill='lime'/><use xlink:href='#c' x='0' y='30' fill='blue'/>");
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == RED);
  CHECK(p.at(15, 15) == RED);
  // the properties of the use element are inherited by the used element
  CHECK(p.at(25, 5) == BLUE);
  CHECK(p.at(32, 2) == LIME);
  CHECK(p.at(36, 2) == 0U);
  CHECK(p.at(2, 32) == BLUE);
  CHECK(p.at(6, 32) == 0U);

  // an element outside of defs is rendered where it is and where it is used
  picture o(square(0, 0, "id='a' fill='red'") + "<use xlink:href='#a' x='20' y='20'/>");
  CHECK(o.at(5, 5) == RED);
  CHECK(o.at(25, 25) == RED);

  // an element which is defined behind its use
  picture f("<use xlink:href='#a' x='20'/><defs>" + square(0, 0, "id='a' fill='red'") + "</defs>");
  CHECK(f.at(25, 5) == RED);

  // use of a use
  picture n("<defs>" + square(0, 0, "id='a' fill='red'") + "<use id='b' xlink:href='#a' x='10'/><use id='c' xlink:href='#b' y='10'/></defs><use xlink:href='#c' x='10' y='10'/>");
  CHECK(n.result == svg::complete);
  CHECK(n.at(25, 25) == RED);
  CHECK(n.alpha_sum() == 100U * 255U);

  // the rendering goes on behind a use, also inside of groups
  picture g("<defs><g id='a'>" + square(0, 0, "fill='red'") + "</g></defs><g><use xlink:href='#a'/>" + square(10, 0, "fill='blue'") +
            "<g><use xlink:href='#a' y='10'><title>t</title></use>" + square(10, 10, "fill='blue'") + "</g>" + square(20, 0, "fill='lime'") + "</g>" + square(30, 0));
  CHECK(g.at(5, 5) == RED);
  CHECK(g.at(15, 5) == BLUE);
  CHECK(g.at(5, 15) == RED);
  CHECK(g.at(15, 15) == BLUE);
  CHECK(g.at(25, 5) == LIME);
  CHECK(g.at(35, 5) == BLACK);

  // references which are not valid render nothing
  picture m("<use/><use xlink:href=''/><use xlink:href='#'/><use xlink:href='#nothing'/><use xlink:href='a'/><use xlink:href='other.svg#a'/>"
            "<use xlink:href='http://example.com/a.svg#a'/>" + square(0, 0, "id='a' fill='red' display='none'") + square(30, 30, "fill='blue'"));
  CHECK(m.result == svg::complete);
  CHECK(m.at(35, 35) == BLUE);
  CHECK(m.alpha_sum() == 100U * 255U);
#endif
}


TEST_CASE("use of itself", "[structure]")
{
#ifdef SVG_SUPPORT_USE
  // an element can't use itself or its parents, the rendering ends
  picture a("<use id='a' xlink:href='#a'/>" + square(30, 30, "fill='blue'"));
  CHECK(a.at(35, 35) == BLUE);
  picture b("<g id='a'>" + square(0, 0, "fill='red'") + "<use xlink:href='#a' x='10'/></g>" + square(30, 30, "fill='blue'"));
  CHECK(b.at(5, 5) == RED);
  CHECK(b.at(35, 35) == BLUE);
  CHECK(b.alpha_sum() == 200U * 255U);
  picture c("<defs><use id='a' xlink:href='#b'/><g id='b'><use xlink:href='#a'/>" + square(0, 0, "fill='red'") + "</g></defs><use xlink:href='#a'/>" + square(30, 30, "fill='blue'"));
  CHECK(c.at(35, 35) == BLUE);
  picture d("<svg id='r'><use xlink:href='#r'/></svg>" + square(30, 30, "fill='blue'"));
  CHECK(d.at(35, 35) == BLUE);

  // a document which doubles its work with every level: the work limit ends it
  std::string bomb = "<defs>" + square(0, 0, "id='u0' fill='red' fill-opacity='0.01'");
  for (int i = 1; i <= 40; ++i) {
    const std::string n = std::to_string(i), m = std::to_string(i - 1);
    bomb += "<g id='u" + n + "'><use xlink:href='#u" + m + "'/><use xlink:href='#u" + m + "'/></g>";
  }
  bomb += "</defs><use xlink:href='#u40'/>";
  picture e(bomb);
  // the nesting is too deep, or the work is too much
  CHECK((e.result & (svg::limit_depth | svg::limit_work)) != 0U);
  // 10 levels are 1024 squares
  std::string many = "<defs>" + square(0, 0, "id='u0' fill='red'");
  for (int i = 1; i <= 5; ++i) {
    const std::string n = std::to_string(i), m = std::to_string(i - 1);
    many += "<g id='u" + n + "'><use xlink:href='#u" + m + "'/><use xlink:href='#u" + m + "' x='1'/></g>";
  }
  many += "</defs><use xlink:href='#u5'/>";
  picture f(many);
  CHECK(f.result == svg::complete);
  CHECK(f.at(5, 5) == RED);
#endif
}


TEST_CASE("switch and conditions", "[structure]")
{
  // the first child with valid conditions is rendered
  picture p("<switch>" + square(0, 0, "fill='red' requiredExtensions='http://example.com/ext'") + square(0, 0, "fill='blue'") + square(0, 0, "fill='lime'") + "</switch>"
            "<switch>" + square(10, 0, "fill='red' systemLanguage='de, fr'") + "<g systemLanguage='en'>" + square(10, 0, "fill='blue'") + "</g>" + square(10, 0, "fill='lime'") + "</switch>"
            "<switch><g>" + square(20, 0, "fill='blue'") + square(20, 10, "fill='blue'") + "</g>" + square(20, 0, "fill='red'") + "</switch>"
            "<switch>" + square(30, 0, "fill='red' requiredFonts='a'") + square(30, 0, "fill='red' requiredFormats='image/png'") +
            square(30, 0, "fill='red' requiredFeatures=''") + square(30, 0, "fill='red' systemLanguage=''") + "</switch>" + square(30, 30));
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == BLUE);
  CHECK(p.at(15, 5) == BLUE);
  CHECK(p.at(25, 5) == BLUE);
  CHECK(p.at(25, 15) == BLUE);
  CHECK(p.at(35, 5) == 0U);
  CHECK(p.at(35, 35) == BLACK);

  // conditions outside of a switch
  picture c(square(0, 0, "fill='red' systemLanguage='de'") + square(10, 0, "fill='blue' systemLanguage='en-US'") + square(20, 0, "fill='blue' systemLanguage='fr,en'") +
            square(30, 0, "fill='red' systemLanguage='english'") + "<g requiredExtensions='x'>" + square(0, 10, "fill='red'") + "</g>" +
            square(10, 10, "fill='blue' requiredFeatures='http://www.w3.org/Graphics/SVG/feature/1.2/#Shape'") +
            square(20, 10, "fill='red' requiredFeatures='http://www.w3.org/Graphics/SVG/feature/1.2/#Shape http://www.w3.org/Graphics/SVG/feature/1.2/#Font'") +
            square(30, 10, "fill='red' requiredFeatures='nonsense'") +
            square(0, 20, "fill='blue' requiredFeatures='http://www.w3.org/Graphics/SVG/feature/1.2/#Gradient  http://www.w3.org/Graphics/SVG/feature/1.2/#Structure'"));
  CHECK(c.at(5, 5) == 0U);
  CHECK(c.at(15, 5) == BLUE);
  CHECK(c.at(25, 5) == BLUE);
  CHECK(c.at(35, 5) == 0U);
  CHECK(c.at(5, 15) == 0U);
  CHECK(c.at(15, 15) == BLUE);
  CHECK(c.at(25, 15) == 0U);
  CHECK(c.at(35, 15) == 0U);
  CHECK(c.at(5, 25) == BLUE);

  // an element which is not displayed or not visible is still the choice of a switch
  picture d("<switch>" + square(0, 0, "fill='red' display='none'") + square(0, 0, "fill='red'") + "</switch>"
            "<switch>" + square(10, 0, "fill='red' visibility='hidden'") + square(10, 0, "fill='red'") + "</switch>"
            "<switch><g display='none'>" + square(20, 0, "fill='red'") + "</g>" + square(20, 0, "fill='red'") + "</switch>" + square(30, 30));
  CHECK(d.result == svg::complete);
  CHECK(d.alpha_sum() == 100U * 255U);
  CHECK(d.at(35, 35) == BLACK);

  // a switch inside of a switch, a switch without a valid child
  picture n("<switch><switch>" + square(0, 0, "fill='red' systemLanguage='xx'") + "</switch>" + square(0, 0, "fill='blue'") + "</switch>" + square(30, 30));
  CHECK(n.at(5, 5) == 0U);
  CHECK(n.at(35, 35) == BLACK);
}


TEST_CASE("root element", "[structure]")
{
  // properties of the root element are inherited, its viewport fill is the background
  picture p(square(0, 0) + square(20, 20, "fill='blue'"), 65536U, "fill='red' viewport-fill='lime'");
  CHECK(p.result == svg::complete);
  CHECK(p.at(5, 5) == RED);
  CHECK(p.at(25, 25) == BLUE);
  CHECK(p.at(15, 15) == LIME);
  CHECK(p.at(39, 39) == LIME);

  picture o("", 65536U, "viewport-fill='#00f' viewport-fill-opacity='0.5'");
  CHECK(o.at(0, 0) == 0x800000FFU);
  CHECK(o.at(39, 39) == 0x800000FFU);
  picture n(square(0, 0), 65536U, "viewport-fill='none'");
  CHECK(n.at(20, 20) == 0U);
  picture d(square(0, 0), 65536U, "display='none' viewport-fill='red'");
  CHECK(d.at(5, 5) == RED);
  CHECK(d.at(20, 20) == RED);
  picture s(square(0, 0), 65536U, "style='fill:blue'");
#ifdef SVG_SUPPORT_STYLE_ATTR
  CHECK(s.at(5, 5) == BLUE);
#endif

  // content behind the root element and end tags without start tags are ignored
  test::canvas cv(40, 40);
  CHECK(test::draw(cv, svg_doc(40, 40, square(0, 0, "fill='red'")) + square(20, 20) + "<svg>" + square(10, 10) + "</svg>") == svg::complete);
  CHECK(cv.alpha_sum() == 100U * 255U);
  picture e("</g></g>" + square(0, 0, "fill='red'") + "</rect></svg>" + square(20, 20));
  CHECK(e.at(5, 5) == RED);
  CHECK(e.at(25, 25) == 0U);
  // a document which is not closed
  test::canvas open(40, 40);
  CHECK(test::draw(open, "<svg viewBox='0 0 40 40'><g fill='red'><rect width='10' height='10'/><g><rect x='20' width='10' height='10'") == svg::complete);
  CHECK(open.at(5, 5) == RED);
  CHECK(open.at(25, 5) == RED);
}


TEST_CASE("nesting depth", "[structure]")
{
  // groups up to the maximum depth are rendered, deeper groups are left out
  for (unsigned depth = 1U; depth <= SVG_CFG_MAX_DEPTH + 3U; ++depth) {
    std::string doc = square(0, 0, "fill='blue'");
    for (unsigned i = 0U; i < depth; ++i) {
      doc += "<g>";
    }
    doc += square(10, 10, "fill='red'");
    for (unsigned i = 0U; i < depth; ++i) {
      doc += "</g>";
    }
    doc += square(30, 30, "fill='blue'");
    picture p(doc);
    CAPTURE(depth);
    CHECK(p.at(5, 5) == BLUE);
    CHECK(p.at(35, 35) == BLUE);
    CHECK(p.at(15, 15) == (depth <= SVG_CFG_MAX_DEPTH ? RED : 0U));
    CHECK(p.result == (depth <= SVG_CFG_MAX_DEPTH ? svg::complete : svg::limit_depth));
    CHECK(p.outside == 0U);
  }
}


TEST_CASE("size of the RAM buffer", "[structure][ram]")
{
  const std::string doc =
    "<defs><linearGradient id='g'><stop offset='0' stop-color='red'/><stop offset='1' stop-color='blue'/></linearGradient>" + square(0, 0, "id='s' fill='lime'") + "</defs>"
    "<rect x='2' y='2' width='36' height='36' rx='6' fill='url(#g)' stroke='black' stroke-width='2'/>"
    "<g transform='translate(4,4)'><g opacity='0.8'><circle cx='16' cy='16' r='10' fill='white' stroke='red' stroke-dasharray='3 2'/>"
    "<use xlink:href='#s' x='11' y='11'/></g></g>"
    "<path d='M4 36 C 14 20 26 44 36 30' fill='none' stroke='navy' stroke-width='3' stroke-linecap='round'/>";
  picture reference(doc, 1U << 20U);
  CHECK(reference.result == svg::complete);
  CHECK(reference.outside == 0U);

  // with any size of the buffer the rendering ends without an access outside of the buffer.
  // As long as no limit is reported, the picture is the same
  bool complete = false;
  for (std::size_t ram = 0U; ram <= 4096U; ram += (ram < 64U ? 1U : (ram < 1024U ? 13U : 257U))) {
    picture p(doc, ram);
    CAPTURE(ram, static_cast<unsigned>(p.result));
    CHECK((p.result & ~svg::limit_ram) == 0U);
    CHECK(p.outside == 0U);
    if (p.result == svg::complete) {
      CHECK(p.crc() == reference.crc());
      complete = true;
    }
    else {
      // no way back: more memory never renders less
      CHECK_FALSE(complete);
    }
  }
  CHECK(complete);

  // no buffer: nothing is rendered, but reported
  test::canvas cv(40, 40);
  svg::renderer renderer(cv, nullptr, 0U);
  const std::string full = svg_doc(40, 40, doc);
  const svg::rect_type target = { 0, 0, 40, 40 };
  CHECK(renderer.render(full.data(), full.size(), target) == svg::limit_ram);
  CHECK(renderer.skipped() > 0U);
  CHECK(cv.pixels == 0U);

  // the number of left out elements
  std::vector<std::uint8_t> mem(1U << 16U);
  svg::renderer enough(cv, mem.data(), mem.size());
  CHECK(enough.render(full.data(), full.size(), target) == svg::complete);
  CHECK(enough.skipped() == 0U);

  // a buffer at an odd address
  std::vector<std::uint8_t> odd(4099U, 0xEEU);
  for (std::size_t skew = 1U; skew < 9U; ++skew) {
    test::canvas c2(40, 40);
    svg::renderer r(c2, odd.data() + skew, 4080U);
    CHECK(r.render(full.data(), full.size(), target) == svg::complete);
    CHECK(c2.crc() == reference.crc());
    CHECK(odd[skew - 1U] == 0xEEU);
    CHECK(odd[skew + 4080U] == 0xEEU);
  }
}
