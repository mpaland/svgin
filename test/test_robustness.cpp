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
// \brief svg test suite, robustness: hostile, truncated and mutated documents, limits of work and memory
// Any input must end the rendering without an access outside of the document, of the RAM buffer or of the canvas.
// The tests with the tag [w3c] use the files of the W3C test suite as input, see test_w3c.cpp
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

#ifndef SVG_W3C_DIR
#define SVG_W3C_DIR       "test/w3c/suite"
#endif
#ifndef SVG_W3C_MANIFEST
#define SVG_W3C_MANIFEST  "test/w3c/manifest.txt"
#endif

using test::svg_doc;


namespace {

// repeat a text
std::string times(const std::string& text, int count)
{
  std::string s;
  for (int i = 0; i < count; ++i) {
    s += text;
  }
  return s;
}


// render a document on a small canvas: the result is of no interest, but the rendering has to end inside of all bounds
svg::result_type survive(const std::string& doc, std::size_t ram = 4096U, int width = 64, int height = 48)
{
  test::canvas_native cv(width, height);
  const svg::result_type result = test::draw(cv, doc, ram);
  REQUIRE(cv.outside == 0U);
  // the same with a position, a scale and a clipping
  std::vector<std::uint8_t> mem(ram + 1U);
  const std::vector<char>   text(doc.begin(), doc.end());
  svg::renderer renderer(cv, mem.data(), ram);
  const svg::rect_type clip = { 0, 0, static_cast<std::int16_t>(width), static_cast<std::int16_t>(height) };
  (void)renderer.render(text.data(), text.size(), -7, 5, svg::scale(3U, 2U), &clip);
  svg::info_type info;
  (void)renderer.info(text.data(), text.size(), info);
  REQUIRE(cv.outside == 0U);
  return result;
}


// names and CRCs of the tests of the W3C suite
struct suite_file
{
  std::string name;
  std::string crc;
};

std::vector<suite_file> suite()
{
  std::vector<suite_file> list;
  std::ifstream file(SVG_W3C_MANIFEST);
  std::string line;
  while (std::getline(file, line)) {
    if (!line.empty() && (line[0] != '#')) {
      std::istringstream in(line);
      suite_file f;
      std::string kind;
      in >> f.name >> kind >> f.crc;
      list.push_back(f);
    }
  }
  REQUIRE(list.size() == 496U);
  std::string probe;
  if (!test::read_file(std::string(SVG_W3C_DIR) + "/svggen/" + list[0].name + ".svg", probe)) {
    FAIL("the W3C test suite is not found in " SVG_W3C_DIR ", fetch it with: python -I tools/w3c_fetch.py");
  }
  return list;
}


std::string load(const std::string& name)
{
  std::string doc;
  REQUIRE(test::read_file(std::string(SVG_W3C_DIR) + "/svggen/" + name + ".svg", doc));
  return doc;
}

} // namespace


TEST_CASE("hostile documents", "[robust]")
{
  const std::string nan = "NaN inf -inf 1e999 -1e999 1e-999 0x7fffffff 99999999999999999999 -.e5 +-1 1..2 .-. e 1e 1e+ ";
  const std::string docs[] = {
    // structure
    times("<g>", 5000) + "<rect width='10' height='10'/>" + times("</g>", 5000),
    times("<g>", 5000),
    times("</g>", 5000) + "<rect width='10' height='10'/>",
    times("<svg>", 3000),
    times("<switch>", 2000) + "<rect width='10' height='10'/>",
    times("<a><g><switch>", 500) + "<rect width='1' height='1'/>",
    "<g" + times(" a='b'", 20000) + "><rect width='10' height='10'/></g>",
    "<rect width='10' height='10' fill='" + times("x", 100000) + "'/>",
    "<" + times("x", 100000) + ">",
    times("<!--", 10000),
    times("<![CDATA[", 10000),
    times("<?", 10000),
    "<!DOCTYPE svg [" + times("<!ENTITY a \"&a;&a;&a;&a;\">", 2000) + "]><rect width='10' height='10' fill='&a;'/>",
    times("<rect width='10' height='10'", 5000),
    times("<rect width='10' height='10' fill=\"", 500),
    std::string("<rect width='10' \0 height='10'/><g\0>\0<path d='M0\0 0'/>", 54),
    "<rect width='10' height='10' fill='\xff\xfe\x80\x81' stroke='\xc3\x28' id='\xf0\x9f\x98\x80'/>",
    // numbers
    "<rect x='" + nan + "' y='1e999' width='1e999' height='-1e999' rx='1e999' ry='NaN'/>",
    "<circle cx='1e99' cy='-1e99' r='1e99'/><ellipse cx='0' cy='0' rx='1e-99' ry='1e99'/>",
    "<line x1='-1e99' y1='-1e99' x2='1e99' y2='1e99' stroke='red' stroke-width='1e99'/>",
    "<path d='M " + times(nan, 50) + "'/>",
    "<path d='M0 0 " + times("L 32767 32767 -32767 -32767 ", 2000) + "' stroke='red' stroke-width='32767' stroke-linejoin='round'/>",
    "<path d='M0 0 " + times("A 1e9 1e-9 1e9 1 1 32767 32767 a 0 0 0 0 0 1 1 ", 500) + "' stroke='red' stroke-linecap='round'/>",
    "<path d='M0 0 " + times("C 99999 -99999 -99999 99999 1 1 ", 2000) + "' stroke='red' stroke-width='50'/>",
    "<path d='M0 0 " + times("Q 30000 -30000 1 1 T 1 2 S 1 1 30000 30000", 1000) + "' fill='red'/>",
    "<path d='" + times("M1 1Z", 30000) + "' stroke='red' stroke-linecap='round'/>",
    "<path d='" + times("m1 1", 30000) + "' stroke='red'/>",
    "<polygon points='" + times("1,1 30000,-30000 -30000,30000 ", 5000) + "'/>",
    "<polyline points='" + times("1e9 ", 9999) + "' stroke='red'/>",
    // transformations
    "<g transform='" + times("scale(32767) ", 500) + "'><rect width='10' height='10'/></g>",
    "<g transform='" + times("scale(0.0001) ", 500) + "'><rect width='10' height='10'/></g>",
    "<g transform='" + times("rotate(1e9) skewX(90) skewY(-90) translate(1e9,-1e9) matrix(1e9 1e9 1e9 1e9 1e9 1e9) ", 200) + "'><circle r='5'/></g>",
    "<g transform='matrix(0 0 0 0 0 0)'><circle r='5' stroke='red'/></g><g transform='scale(1e-9)'><circle r='1e9' stroke='red'/></g>",
    "<g transform='" + times("rotate(", 5000) + "'><rect width='10' height='10'/></g>",
    times("<g transform='scale(1.7) rotate(13)'>", 12) + "<circle r='30000' stroke='red' stroke-width='30000' stroke-dasharray='1 2 3'/>" + times("</g>", 12),
    // strokes and dashes
    "<path d='M-30000 5 H30000' stroke='red' stroke-dasharray='0.0001 0.0001'/>",
    "<path d='M-30000 5 H30000' stroke='red' stroke-dasharray='0.5 0.5' transform='scale(100)'/>",
    "<path d='M-30000 5 H30000' stroke='red' stroke-width='5' stroke-dasharray='0 1' stroke-linecap='round'/>",
    "<circle r='30000' stroke='red' stroke-width='0.001' stroke-dasharray='" + times("1 ", 5000) + "'/>",
    "<circle r='20' cx='20' cy='20' stroke='red' stroke-dasharray='1e-9' stroke-dashoffset='1e99' stroke-miterlimit='1e99'/>",
    "<path d='M5 5 L5 5 L5.0001 5 Z' stroke='red' stroke-width='1e9' stroke-linejoin='miter' stroke-miterlimit='0'/>",
    "<rect width='10' height='10' stroke='red' vector-effect='non-scaling-stroke' stroke-width='1e9' transform='scale(1e-9)'/>",
    // paint
    "<linearGradient id='g'>" + times("<stop offset='0.5' stop-color='red'/>", 20000) + "</linearGradient><rect width='10' height='10' fill='url(#g)'/>",
    "<linearGradient id='g' x1='1e99' y1='-1e99' x2='1e-99' y2='NaN'><stop/><stop offset='1'/></linearGradient><rect width='9' height='9' fill='url(#g)'/>",
    "<radialGradient id='g' cx='1e99' cy='1e99' r='1e-99'><stop/><stop offset='1' stop-color='red'/></radialGradient><rect width='9' height='9' fill='url(#g)'/>",
    "<radialGradient id='g' gradientUnits='userSpaceOnUse' r='1e99'><stop/><stop offset='1'/></radialGradient><circle r='1e9' fill='url(#g)'/>",
    "<linearGradient id='g'>" + times("<g>", 3000) + "<stop/></linearGradient><rect width='9' height='9' fill='url(#g)'/>",
    times("<rect width='3' height='3' fill='url(#nothing)'/>", 3000),
    "<rect width='9' height='9' fill='url(#" + times("a", 50000) + ")'/><rect width='9' height='9' fill='url(' stroke='url(#'/>",
    "<rect id='r' width='9' height='9' fill='url(#r)' stroke='url(#r)'/>",
    "<linearGradient id='a' fill='url(#a)'><stop stop-color='inherit' stop-opacity='inherit'/><stop stop-color='currentColor'/></linearGradient><rect width='9' height='9' fill='url(#a)'/>",
    // references
    "<use id='a' xlink:href='#a'/><g id='b'><use xlink:href='#b'/><use xlink:href='#c'/></g><g id='c'><use xlink:href='#b'/></g><use xlink:href='#c'/>",
    "<defs><g id='a'><rect width='1' height='1'/></g>" + times("<use xlink:href='#a'/>", 3000) + "</defs>" + times("<use xlink:href='#a'/>", 3000),
    "<use xlink:href='#" + times("b", 50000) + "'/><use xlink:href=''/><use xlink:href='#'/><use x='1e99' y='-1e99' xlink:href='#x'/><rect id='x' width='5' height='5'/>",
  };
  for (std::size_t i = 0U; i < sizeof(docs) / sizeof(docs[0]); ++i) {
    INFO("document " << i);
    // inside of a document, and as the document itself
    (void)survive(svg_doc(64, 48, docs[i]));
    (void)survive(docs[i]);
    (void)survive(svg_doc(64, 48, docs[i]), 0U);
    (void)survive(svg_doc(64, 48, docs[i]), 257U);
  }
  // the root element
  const std::string roots[] = {
    "<svg width='1e99' height='1e99' viewBox='0 0 1e-99 1e-99'><rect width='1' height='1'/></svg>",
    "<svg width='0.0001' height='0.0001' viewBox='-1e99 -1e99 1e99 1e99'><rect width='1' height='1'/></svg>",
    "<svg viewBox='0 0 0 0'><rect width='1' height='1'/></svg>",
    "<svg viewBox='" + nan + "' preserveAspectRatio='" + nan + "' width='" + nan + "'><rect width='1' height='1'/></svg>",
    "<svg viewBox='0 0 1 1e9' preserveAspectRatio='xMaxYMax slice'><rect width='1' height='1e9'/></svg>",
    "<svg viewBox='0 0 1e9 1' preserveAspectRatio='none'><circle r='1e9'/></svg>",
    "<svg preserveAspectRatio='x' viewBox='0 0 10'><circle r='5'/></svg>",
    "<svg width='32767cm' height='32767in' viewBox='0 0 4 4' viewport-fill='red' viewport-fill-opacity='1e99'><circle r='5'/></svg>",
  };
  for (std::size_t i = 0U; i < sizeof(roots) / sizeof(roots[0]); ++i) {
    INFO("root " << i);
    (void)survive(roots[i]);
    (void)survive(roots[i], 0U);
  }
  SUCCEED();
}


TEST_CASE("work limit", "[robust]")
{
  // Documents with little size and much work: every element paints the whole canvas with a pattern of many edges.
  // The work is limited by the size of the document and of the canvas, the rendering ends with a report
  const std::string doc = svg_doc(200, 150,
    "<defs><path id='p' d='M0 0" + times(" l200 1 l-200 1", 75) + "' fill='none' stroke='red' stroke-width='0.5' stroke-opacity='0.01'/></defs>" +
    times("<use xlink:href='#p'/>", 4000));
  test::canvas_native cv(200, 150);
  const svg::result_type result = test::draw(cv, doc, 16384U);
  CHECK(result == svg::limit_work);
  CHECK(cv.outside == 0U);
  // the limit is some hundred times the canvas
  const std::uint64_t painted = static_cast<std::uint64_t>(cv.pixels) + cv.spans * 100ULL;
  CHECK(painted < 200U * 150U * 2000ULL);
  CHECK(cv.spans + cv.pixels > 1000U);

  // a document which is rendered completely is not limited
  const std::string normal = svg_doc(200, 150, times("<circle cx='100' cy='75' r='70' fill='blue' stroke='red' stroke-dasharray='5 3'/>", 20));
  test::canvas_native ok(200, 150);
  CHECK(test::draw(ok, normal, 16384U) == svg::complete);
}


TEST_CASE("truncated documents", "[robust][w3c]")
{
  // every fifth file of the suite, cut at up to 200 positions
  const std::vector<suite_file> files = suite();
  std::size_t count = 0U;
  for (std::size_t i = 0U; i < files.size(); i += 5U) {
    const std::string doc = load(files[i].name);
    const std::size_t step = doc.size() / 200U + 1U;
    for (std::size_t len = 0U; len < doc.size(); len += step) {
      INFO(files[i].name << " cut at " << len);
      (void)survive(doc.substr(0U, len), 2048U, 48, 36);
      ++count;
    }
  }
  CHECK(count > 15000U);
}


TEST_CASE("mutated documents", "[robust][w3c]")
{
  // every file of the suite with random changes: bytes are changed, removed, doubled and moved
  const std::vector<suite_file> files = suite();
  test::random rnd(4711U);
  static const char alphabet[] = "<>/='\" #()-.,;:0123456789eE%MmLlCcAaZz\n\tgurlxy";
  for (std::size_t i = 0U; i < files.size(); ++i) {
    const std::string original = load(files[i].name);
    for (int n = 0; n < 12; ++n) {
      std::string doc = original;
      const int changes = rnd.range(1, 24);
      for (int c = 0; (c < changes) && !doc.empty(); ++c) {
        const std::size_t pos = static_cast<std::size_t>(rnd.next()) % doc.size();
        switch (rnd.range(0, 4)) {
          case 0 : doc[pos] = alphabet[static_cast<std::size_t>(rnd.next()) % (sizeof(alphabet) - 1U)]; break;
          case 1 : doc[pos] = static_cast<char>(rnd.next()); break;
          case 2 : doc.erase(pos, static_cast<std::size_t>(rnd.range(1, 40))); break;
          case 3 : doc.insert(pos, doc.substr(pos, static_cast<std::size_t>(rnd.range(1, 80)))); break;
          default : {
            // a part of the document at another place
            const std::size_t from = static_cast<std::size_t>(rnd.next()) % doc.size();
            doc.insert(pos, doc.substr(from, static_cast<std::size_t>(rnd.range(1, 200))));
            break;
          }
        }
      }
      INFO(files[i].name << " mutation " << n);
      (void)survive(doc, 3000U, 48, 36);
    }
  }
  SUCCEED();
}


TEST_CASE("size of the RAM buffer with the test suite", "[robust][w3c][ram]")
{
  const std::vector<suite_file> files = suite();
  std::size_t complete[3] = { 0U, 0U, 0U };
  for (std::size_t i = 0U; i < files.size(); ++i) {
    const std::string doc = load(files[i].name);
    // with any size the rendering ends inside of the buffer: guards around it are checked
    static const std::size_t tiny[] = { 0U, 1U, 16U, 64U, 128U, 512U };
    for (std::size_t s = 0U; s < sizeof(tiny) / sizeof(tiny[0]); ++s) {
      test::canvas_native cv(120, 90);
      INFO(files[i].name << " with " << tiny[s] << " bytes");
      const svg::result_type result = test::draw(cv, doc, tiny[s]);
      REQUIRE(cv.outside == 0U);
      REQUIRE((result & ~(svg::limit_ram | svg::limit_dash | svg::no_document)) == 0U);
    }
    // in the size of the reference: as long as no limit is reported, the rendering is exactly the reference
    static const std::size_t sizes[] = { 256U, 1024U, 4096U };
    for (std::size_t s = 0U; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
      test::canvas_native cv(480, 360, 0xFFFFFFFFU);
      INFO(files[i].name << " with " << sizes[s] << " bytes");
      const svg::result_type result = test::draw(cv, doc, sizes[s]);
      REQUIRE(cv.outside == 0U);
      if (!(result & svg::limit_ram)) {
        char crc[12];
        std::snprintf(crc, sizeof(crc), "%08X", static_cast<unsigned>(cv.crc()));
        CHECK(files[i].crc == crc);
        ++complete[s];
      }
    }
  }
  // a row of the 480 pixel wide tests needs 1 kB: nothing but empty tests is complete below, nearly all with 4 kB
  CAPTURE(complete[0], complete[1], complete[2]);
  CHECK(complete[0] <= complete[1]);
  CHECK(complete[1] <= complete[2]);
  CHECK(complete[2] >= 400U);
  WARN("complete tests of 496 with 256, 1024 and 4096 bytes: " << complete[0] << ", " << complete[1] << ", " << complete[2]);
}
