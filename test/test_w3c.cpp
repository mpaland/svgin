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
// \brief svg test suite, conformance with the W3C SVG Tiny 1.2 test suite
// Every test of the suite is listed in test/w3c/manifest.txt:
//   <name> <class> <crc> <limit> [note]
// class   render: the test is in the scope of the renderer, the rendering is compared with the reference image
//         robust: the test needs features out of scope (text, animation, script ...), it is rendered without an error
// crc     CRC of the rendering, it is the same with every compiler
// limit   maximum percentage of pixels which differ from the reference image, - for none
//
// The suite itself is fetched by tools/w3c_fetch.py. Environment:
//   SVG_W3C_UPDATE=1     write the manifest with the actual CRCs
//   SVG_W3C_OUT=<dir>    write the renderings as PNG files and the report conformance.md
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#ifndef SVG_W3C_DIR
#define SVG_W3C_DIR       "test/w3c/suite"
#endif
#ifndef SVG_W3C_MANIFEST
#define SVG_W3C_MANIFEST  "test/w3c/manifest.txt"
#endif

using namespace svg::detail;


namespace {

const int WIDTH  = 480;
const int HEIGHT = 360;

// entry of the manifest
struct entry
{
  std::string   name;
  std::string   kind;
  std::string   crc;
  std::string   limit;
  std::string   note;
};


std::vector<entry> read_manifest()
{
  std::vector<entry> list;
  std::ifstream file(SVG_W3C_MANIFEST);
  std::string line;
  while (std::getline(file, line)) {
    if (line.empty() || (line[0] == '#')) {
      continue;
    }
    std::istringstream in(line);
    entry e;
    in >> e.name >> e.kind >> e.crc >> e.limit;
    std::getline(in, e.note);
    const std::size_t first = e.note.find_first_not_of(" \t\r");
    e.note = first == std::string::npos ? "" : e.note.substr(first, e.note.find_last_not_of(" \t\r") - first + 1U);
    list.push_back(e);
  }
  return list;
}


std::string hex(std::uint32_t value)
{
  char text[12];
  std::snprintf(text, sizeof(text), "%08X", static_cast<unsigned>(value));
  return text;
}


// state of an element for the text mask
struct text_state
{
  matrix_type matrix;
  double      size;       // font size
  int         anchor;     // 0 start, 1 middle, 2 end
};


// get a number of an attribute
double value_of(const slice_type& s, double other)
{
  const char* p = s.begin;
  fix_type v;
  parse::space(p, s.end);
  return parse::number(p, s.end, v) ? v / 65536.0 : other;
}


// mark a box of the user space in the mask
void mark(std::vector<std::uint8_t>& mask, const matrix_type& m, double x0, double y0, double x1, double y1)
{
  double l = 1e9, t = 1e9, r = -1e9, b = -1e9;
  for (int i = 0; i < 4; ++i) {
    const double x = (i & 1) ? x1 : x0, y = (i & 2) ? y1 : y0;
    const point_type p = matrix::map(m, static_cast<fix_type>(std::lround(std::max(-32000.0, std::min(32000.0, x)) * 65536.0)),
                                       static_cast<fix_type>(std::lround(std::max(-32000.0, std::min(32000.0, y)) * 65536.0)));
    l = std::min(l, p.x / 64.0); r = std::max(r, p.x / 64.0);
    t = std::min(t, p.y / 64.0); b = std::max(b, p.y / 64.0);
  }
  for (int y = std::max(0, static_cast<int>(t) - 3); y < std::min(HEIGHT, static_cast<int>(b) + 4); ++y) {
    for (int x = std::max(0, static_cast<int>(l) - 3); x < std::min(WIDTH, static_cast<int>(r) + 4); ++x) {
      mask[static_cast<std::size_t>(y * WIDTH + x)] = 1U;
    }
  }
}


// The renderer draws no text, but the reference images have text. The areas of all text elements of a test are
// taken out of the comparison: the box of a text is estimated out of its position, font size and length
std::vector<std::uint8_t> text_mask(const std::string& doc)
{
  std::vector<std::uint8_t> mask(static_cast<std::size_t>(WIDTH * HEIGHT), 0U);
  budget work;
  work.set(0xFFFFFFFFU);
  xml x(work);
  x.set(doc.data(), doc.data() + doc.size());
  std::vector<text_state> stack(1U);
  matrix::identity(stack[0].matrix);
  stack[0].size   = 10.0;
  stack[0].anchor = 0;
  slice_type name, attr, value;
  bool root = true;
  for (;;) {
    const int token = x.next(name);
    if (token == xml::tag_end) {
      break;
    }
    if (token == xml::tag_close) {
      if (stack.size() > 1U) {
        stack.pop_back();
      }
      continue;
    }
    text_state st = stack.back();
    const std::string tag(name.begin, name.end);
    double px = 0.0, py = 0.0, pw = -1.0, ph = -1.0, box[4] = { 0, 0, 0, 0 };
    bool has_x = false, has_y = false, has_box = false;
    while (x.attr(attr, value)) {
      const std::string a(attr.begin, attr.end);
      const std::string v(trim(value).begin, trim(value).end);
      if (a == "transform") {
        (void)parse::transform(value, st.matrix);
      }
      else if (a == "font-size") {
        st.size = value_of(value, st.size);
      }
      else if (a == "text-anchor") {
        st.anchor = v == "middle" ? 1 : (v == "end" ? 2 : 0);
      }
      else if (a == "x") {
        px = value_of(value, 0.0);
        has_x = true;
      }
      else if (a == "y") {
        py = value_of(value, 0.0);
        has_y = true;
      }
      else if (a == "width") {
        pw = value_of(value, -1.0);
      }
      else if (a == "height") {
        ph = value_of(value, -1.0);
      }
      else if (a == "viewBox") {
        const char* p = value.begin;
        fix_type b[4];
        if (parse::numbers(p, value.end, b, 4U) == 4U) {
          for (int i = 0; i < 4; ++i) {
            box[i] = b[i] / 65536.0;
          }
          has_box = (box[2] > 0) && (box[3] > 0);
        }
      }
    }
    if (root) {
      // the viewBox is fitted into the picture
      root = false;
      if (has_box) {
        const double s = std::min(WIDTH / box[2], HEIGHT / box[3]);
        matrix::translate(st.matrix, static_cast<fix_type>(std::lround((WIDTH - box[2] * s) / 2.0 * 65536.0)), static_cast<fix_type>(std::lround((HEIGHT - box[3] * s) / 2.0 * 65536.0)));
        matrix::scale(st.matrix, static_cast<fix_type>(std::lround(s * 65536.0)), static_cast<fix_type>(std::lround(s * 65536.0)));
        matrix::translate(st.matrix, static_cast<fix_type>(std::lround(-box[0] * 65536.0)), static_cast<fix_type>(std::lround(-box[1] * 65536.0)));
      }
    }
    const bool empty = x.empty();
    if ((tag == "text") || ((tag == "tspan") && (has_x || has_y))) {
      // number of characters up to the end tag
      const char* p   = x.tell();
      const char* end = doc.data() + doc.size();
      std::size_t len = 0U;
      for (int depth = 1; (p < end) && depth && !empty; ++p) {
        if (*p == '<') {
          depth += ((p + 1 < end) && (p[1] == '/')) ? -1 : 1;
          while ((p < end) && (*p != '>')) {
            if ((*p == '/') && (p + 1 < end) && (p[1] == '>')) {
              --depth;
            }
            ++p;
          }
        }
        else {
          ++len;
        }
      }
      const double w = static_cast<double>(len) * st.size * 0.75 + st.size;
      const double x0 = px - (st.anchor == 1 ? w / 2.0 : (st.anchor == 2 ? w : 0.0)) - st.size * 0.3;
      mark(mask, st.matrix, x0, py - st.size * 1.1, x0 + w, py + st.size * 0.45);
    }
    else if (tag == "textArea") {
      mark(mask, st.matrix, px, py - st.size * 0.3, pw > 0 ? px + pw : 32000.0, ph > 0 ? py + ph + st.size * 0.5 : 32000.0);
    }
    if (!empty) {
      stack.push_back(st);
    }
  }
  return mask;
}


// check if a color is inside of the range of the colors around a pixel of an image, with a tolerance
bool in_range(svg::color_type color, const std::vector<svg::color_type>& image, int x, int y, int tolerance)
{
  for (std::uint32_t shift = 0U; shift < 24U; shift += 8U) {
    int lo = 255, hi = 0;
    for (int dy = -1; dy <= 1; ++dy) {
      for (int dx = -1; dx <= 1; ++dx) {
        const int nx = std::min(WIDTH - 1, std::max(0, x + dx)), ny = std::min(HEIGHT - 1, std::max(0, y + dy));
        const int c = static_cast<int>((image[static_cast<std::size_t>(ny * WIDTH + nx)] >> shift) & 0xFFU);
        lo = std::min(lo, c);
        hi = std::max(hi, c);
      }
    }
    // A thin line is one pixel of full color in one renderer and two pixels of half color in another one:
    // the range is extended by its own width, so the peak of a line may be twice as high
    const int c = static_cast<int>((color >> shift) & 0xFFU);
    if ((c < lo - (hi - lo) - tolerance) || (c > hi + (hi - lo) + tolerance)) {
      return false;
    }
  }
  return true;
}


// Compare a rendering with a reference image, masked pixels are not compared.
// Two renderers never have exactly the same edges: a pixel is equal if its color is inside of the range of the colors
// of the 3 x 3 pixels around it in the other image, in both directions. So an edge may be moved by one pixel and a
// thin line may be sharp or smooth, but everything which is missing, added or of another color is found.
// \return Percentage of the pixels which differ
double compare(const test::canvas& ours, const test::image& ref, const std::vector<std::uint8_t>& mask, std::vector<std::uint8_t>* differ = nullptr)
{
  std::size_t total = 0U, bad = 0U;
  for (int y = 0; y < HEIGHT; ++y) {
    for (int x = 0; x < WIDTH; ++x) {
      const std::size_t i = static_cast<std::size_t>(y * WIDTH + x);
      if (mask[i] || (x == 0) || (y == 0) || (x == WIDTH - 1) || (y == HEIGHT - 1)) {
        // text, and the border of the picture which has no pixels around it
        continue;
      }
      ++total;
      const bool same = in_range(ours.data[i], ref.data, x, y, 40) && in_range(ref.data[i], ours.data, x, y, 40);
      bad += same ? 0U : 1U;
      if (differ) {
        (*differ)[i] = same ? 0U : 1U;
      }
    }
  }
  return total ? 100.0 * static_cast<double>(bad) / static_cast<double>(total) : 0.0;
}

} // namespace


TEST_CASE("W3C SVG Tiny 1.2 test suite", "[w3c]")
{
  const std::vector<entry> manifest = read_manifest();
  REQUIRE(manifest.size() == 496U);
  std::string probe;
  if (!test::read_file(std::string(SVG_W3C_DIR) + "/svggen/" + manifest[0].name + ".svg", probe)) {
    FAIL("the W3C test suite is not found in " SVG_W3C_DIR ", fetch it with: python -I tools/w3c_fetch.py");
  }
  const char* out_dir = std::getenv("SVG_W3C_OUT");
  const bool  update  = std::getenv("SVG_W3C_UPDATE") != nullptr;
  std::ostringstream report, updated;
  std::size_t rendered = 0U, passed = 0U;

  for (std::size_t n = 0U; n < manifest.size(); ++n) {
    const entry& e = manifest[n];
    std::string doc;
    REQUIRE(test::read_file(std::string(SVG_W3C_DIR) + "/svggen/" + e.name + ".svg", doc));
    test::canvas_native cv(WIDTH, HEIGHT, 0xFFFFFFFFU);
    const svg::result_type result = test::draw(cv, doc);
    const std::string crc = hex(cv.crc());
    INFO(e.name);
    // every file of the suite is rendered inside of the canvas, without a limit but the length of a dash array
    CHECK(cv.outside == 0U);
    CHECK((result & ~(svg::limit_dash | svg::no_document)) == 0U);

    double score = -1.0;
    if (e.kind == "render") {
      ++rendered;
      test::image ref;
      REQUIRE(ref.load(std::string(SVG_W3C_DIR) + "/png/" + e.name + ".png"));
      REQUIRE(ref.width == WIDTH);
      REQUIRE(ref.height == HEIGHT);
      std::vector<std::uint8_t> differ(static_cast<std::size_t>(WIDTH * HEIGHT), 0U);
      score = compare(cv, ref, text_mask(doc), &differ);
      const double limit = std::atof(e.limit.c_str());
      CHECK(score <= limit);
      passed += score <= limit ? 1U : 0U;
      if (out_dir && (score > limit)) {
        // the pixels which differ in red on the gray reference
        test::canvas diff(WIDTH, HEIGHT);
        for (std::size_t i = 0U; i < diff.data.size(); ++i) {
          const std::uint32_t g = (((ref.data[i] >> 16U) & 0xFFU) + ((ref.data[i] >> 8U) & 0xFFU) + (ref.data[i] & 0xFFU)) / 6U + 128U;
          diff.data[i] = differ[i] ? 0xFFFF0000U : (0xFF000000U | (g << 16U) | (g << 8U) | g);
        }
        (void)diff.save(std::string(out_dir) + "/" + e.name + ".diff.png");
      }
    }
    if (!update) {
      // the rendering is the same on every platform
      CHECK(crc == e.crc);
    }
    if (out_dir) {
      (void)cv.save(std::string(out_dir) + "/" + e.name + ".png");
    }
    char text[64];
    std::snprintf(text, sizeof(text), "%.2f", score);
    report << "| " << e.name << " | " << e.kind << " | " << (score < 0.0 ? std::string("") : std::string(text) + " %") << " | " << e.note << " |\n";
    updated << e.name << " " << e.kind << " " << crc << " " << e.limit << (e.note.empty() ? "" : " ") << e.note << "\n";
  }
  CHECK(passed == rendered);

  if (update) {
    std::string head, line;
    std::ifstream in(SVG_W3C_MANIFEST);
    while (std::getline(in, line) && !line.empty() && (line[0] == '#')) {
      head += line + "\n";
    }
    in.close();
    std::ofstream out(SVG_W3C_MANIFEST, std::ios::binary);
    out << head << updated.str();
  }
  if (out_dir) {
    std::ofstream out(std::string(out_dir) + "/conformance.md", std::ios::binary);
    out << "| Test | Class | Difference | Note |\n|---|---|---:|---|\n" << report.str();
    out << "\n" << rendered << " of " << manifest.size() << " tests are in the scope of the renderer, " << passed << " of them pass.\n";
  }
}
