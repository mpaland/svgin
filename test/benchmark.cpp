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
// \brief svg benchmark
// Renders a set of icons and, if it is found, the W3C test suite into a frame
// buffer and prints the time of a rendering. The times are the ones of the host,
// they show the effect of a change and of the size of the RAM buffer.
//
// usage: svg_bench [size of the RAM buffer in bytes, default 4096]
//
///////////////////////////////////////////////////////////////////////////////

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../svg.h"

#ifndef SVG_W3C_DIR
#define SVG_W3C_DIR       "test/w3c/suite"
#endif
#ifndef SVG_W3C_MANIFEST
#define SVG_W3C_MANIFEST  "test/w3c/manifest.txt"
#endif


namespace {

// frame buffer with blending, spans and boxes of opaque colors are filled
class frame : public svg::output
{
  std::vector<svg::color_type> data_;
  int                          width_;
  int                          height_;

public:
  std::uint64_t pixels;   // number of drawn pixels

  frame(int width, int height)
    : data_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0xFFFFFFFFU)
    , width_(width)
    , height_(height)
    , pixels(0U)
  { }

  virtual ~frame()
  { }

  virtual void pixel(std::int16_t x, std::int16_t y, svg::color_type color) override
  {
    if ((x < 0) || (x >= width_) || (y < 0) || (y >= height_)) {
      std::abort();
    }
    svg::color_type& dst = data_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)];
    const std::uint32_t a = color >> 24U;
    std::uint32_t c = 0xFF000000U;
    for (std::uint32_t shift = 0U; shift < 24U; shift += 8U) {
      const std::uint32_t d = (dst >> shift) & 0xFFU;
      const std::uint32_t s = (color >> shift) & 0xFFU;
      c |= ((d * (255U - a) + s * a + 127U) / 255U) << shift;
    }
    dst = c;
    ++pixels;
  }

  virtual void span(std::int16_t x0, std::int16_t x1, std::int16_t y, svg::color_type color) override
  {
    if ((color >> 24U) != 255U) {
      svg::output::span(x0, x1, y, color);
      return;
    }
    if ((x0 < 0) || (x1 >= width_) || (x1 < x0) || (y < 0) || (y >= height_)) {
      std::abort();
    }
    svg::color_type* dst = &data_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x0)];
    for (int x = x0; x <= x1; ++x) {
      *dst++ = color;
    }
    pixels += static_cast<std::uint64_t>(x1 - x0 + 1);
  }

  virtual void box(const svg::rect_type& rect, svg::color_type color) override
  {
    for (int y = rect.top; y < rect.bottom; ++y) {
      span(rect.left, static_cast<std::int16_t>(rect.right - 1), static_cast<std::int16_t>(y), color);
    }
  }
};


// result of a benchmark
struct timing
{
  double        ms;       // time of one rendering
  std::uint64_t pixels;   // pixels of one rendering
  unsigned      result;   // result of the rendering
};


// render a document into a frame buffer of a size, repeated for 50 ms at least
timing run(const std::string& doc, int width, int height, std::size_t ram_size)
{
  std::vector<std::uint8_t> ram(ram_size + 1U);
  const svg::rect_type target = { 0, 0, static_cast<std::int16_t>(width), static_cast<std::int16_t>(height) };
  timing t = { 0.0, 0U, 0U };
  unsigned count = 0U;
  frame out(width, height);
  const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  double elapsed = 0.0;
  do {
    svg::renderer renderer(out, ram.data(), ram_size);
    out.pixels = 0U;
    t.result = renderer.render(doc.data(), doc.size(), target);
    t.pixels = out.pixels;
    ++count;
    elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  } while (elapsed < 50.0);
  t.ms = elapsed / count;
  return t;
}


// an icon of 24 x 24 units
std::string icon(const char* content)
{
  return std::string("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>") + content + "</svg>";
}

} // namespace


int main(int argc, char* argv[])
{
  const std::size_t ram = argc > 1 ? static_cast<std::size_t>(std::strtoul(argv[1], nullptr, 10)) : 4096U;
  std::printf("svg benchmark, RAM buffer of %u bytes\n\n", static_cast<unsigned>(ram));

  static const struct {
    const char* name;
    const char* content;
  } ICONS[] = {
    { "house, lines",     "<path fill='#2060c0' fill-rule='evenodd' d='M2 12 L12 2 L22 12 V22 H2 Z M9 14 h6 v8 h-6 z'/>" },
    { "heart, curves",    "<path fill='#c02040' d='M12 20 C4 14 3 9 6 7 C9 5 11 7 12 9 C13 7 15 5 18 7 C21 9 20 14 12 20 Z'/>" },
    { "pie, arcs",        "<path fill='#404040' d='M12 2 A10 10 0 1 0 22 12 L12 12 Z M17 3 a4 2 30 1 1 4 4 z'/>" },
    { "shapes",           "<rect x='2' y='3' width='20' height='8' rx='3' fill='#806020'/><circle cx='7' cy='17' r='4.5' fill='#208060'/>"
                          "<ellipse cx='17' cy='17' rx='5' ry='3' fill='#602080'/><polygon points='12,12 14,16 10,16' fill='red'/>" },
    { "check, stroke",    "<path fill='none' stroke='#000' stroke-width='2' stroke-linecap='round' stroke-linejoin='round' d='M4 12 l5 5 L20 6'/>" },
    { "ring, dashes",     "<circle cx='12' cy='12' r='9' fill='none' stroke='#008' stroke-width='2' stroke-dasharray='3 2'/>" },
    { "disc, gradient",   "<radialGradient id='g'><stop offset='0' stop-color='#fff'/><stop offset='1' stop-color='#06c'/></radialGradient>"
                          "<circle cx='12' cy='12' r='10' fill='url(#g)'/>" }
  };
  static const int SIZES[] = { 24, 48, 128 };
  std::printf("%-18s", "icon");
  for (std::size_t s = 0U; s < sizeof(SIZES) / sizeof(SIZES[0]); ++s) {
    std::printf("  %4d x %-4d ", SIZES[s], SIZES[s]);
  }
  std::printf("\n");
  for (std::size_t i = 0U; i < sizeof(ICONS) / sizeof(ICONS[0]); ++i) {
    std::printf("%-18s", ICONS[i].name);
    for (std::size_t s = 0U; s < sizeof(SIZES) / sizeof(SIZES[0]); ++s) {
      const timing t = run(icon(ICONS[i].content), SIZES[s], SIZES[s], ram);
      std::printf("  %8.1f us%s", t.ms * 1000.0, t.result ? " !" : "  ");
    }
    std::printf("\n");
  }

  // the tests of the W3C test suite which are in the scope of the renderer
  std::ifstream manifest(SVG_W3C_MANIFEST);
  std::string   name, kind, rest;
  double        sum = 0.0;
  std::uint64_t pixels = 0U;
  unsigned      count = 0U, limited = 0U;
  while (manifest >> name >> kind) {
    std::getline(manifest, rest);
    if (kind != "render") {
      continue;
    }
    std::ifstream file((std::string(SVG_W3C_DIR) + "/svggen/" + name + ".svg").c_str(), std::ios::binary);
    if (!file) {
      continue;
    }
    const std::string doc((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const timing t = run(doc, 480, 360, ram);
    sum     += t.ms;
    pixels  += t.pixels;
    limited += t.result ? 1U : 0U;
    ++count;
  }
  if (count) {
    std::printf("\nW3C test suite, %u documents with 480 x 360 pixel: %.2f ms per document, %.1f million pixels per second\n",
                count, sum / count, static_cast<double>(pixels) / sum / 1000.0);
    if (limited) {
      std::printf("%u documents are not complete, the RAM buffer is too small\n", limited);
    }
  }
  else {
    std::printf("\nthe W3C test suite is not found in " SVG_W3C_DIR "\n");
  }
  return 0;
}
