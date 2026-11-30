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
// \brief svg renderer fuzzer (libFuzzer)
// The input is rendered as document. The first two bytes select the size of the
// RAM buffer and how the document is placed, so the fuzzer explores them, too.
// The rendering has to end without an access outside of the document, of the RAM
// buffer or of the clipping: build with -fsanitize=fuzzer,address,undefined
//
// usage: svg_fuzz -max_total_time=60 -max_len=4096 <corpus directory> [seed directories]
//
///////////////////////////////////////////////////////////////////////////////

#include <cstdlib>
#include <cstring>

#include "../../svg.h"


namespace {

// output which checks that every pixel is inside of the clipping
class checker : public svg::output
{
public:
  svg::rect_type clip;

  void inside(std::int32_t x, std::int32_t y) const
  {
    if ((x < clip.left) || (x >= clip.right) || (y < clip.top) || (y >= clip.bottom)) {
      std::abort();
    }
  }

  virtual void pixel(std::int16_t x, std::int16_t y, svg::color_type color) override
  {
    (void)color;
    inside(x, y);
  }

  virtual void span(std::int16_t x0, std::int16_t x1, std::int16_t y, svg::color_type color) override
  {
    (void)color;
    if (x1 < x0) {
      std::abort();
    }
    inside(x0, y);
    inside(x1, y);
  }

  virtual void box(const svg::rect_type& rect, svg::color_type color) override
  {
    (void)color;
    if ((rect.right <= rect.left) || (rect.bottom <= rect.top)) {
      std::abort();
    }
    inside(rect.left, rect.top);
    inside(rect.right - 1, rect.bottom - 1);
  }
};

} // namespace


extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
  if (size < 2U) {
    return 0;
  }
  // sizes of the RAM buffer from nothing to plenty, at any alignment
  static const std::size_t sizes[8] = { 0U, 24U, 100U, 300U, 700U, 1500U, 4096U, 20000U };
  const std::size_t ram  = sizes[data[0] & 7U];
  const std::size_t skew = (data[0] >> 3U) & 7U;
  const unsigned    mode = data[1];
  // own buffers of the exact size, so every access outside is found
  std::uint8_t* memory = static_cast<std::uint8_t*>(std::malloc(ram + skew + 1U));
  char*         doc    = static_cast<char*>(std::malloc(size - 2U + 1U));
  if (!memory || !doc) {
    std::abort();
  }
  std::memcpy(doc, data + 2U, size - 2U);

  checker out;
  const svg::rect_type area = { 0, 0, 160, 120 };
  out.clip = area;
  svg::renderer renderer(out, ram ? memory + skew : nullptr, ram);
  svg::info_type info;
  (void)renderer.info(doc, size - 2U, info);
  if (mode & 1U) {
    // into a rectangle, clipped
    const svg::rect_type target = { static_cast<std::int16_t>(-20 + static_cast<int>(mode & 0x1EU)), -10, 200, 150 };
    (void)renderer.render(doc, size - 2U, target, &area);
  }
  else {
    // at a position with a scale, clipped
    renderer.native_shapes((mode & 2U) != 0U);
    (void)renderer.render(doc, size - 2U, static_cast<std::int16_t>(static_cast<int>(mode >> 4U) * 8 - 40), 3,
                          static_cast<svg::scale_type>(1U << (10U + ((mode >> 2U) & 3U) * 4U)), &area);
  }
  std::free(doc);
  std::free(memory);
  return 0;
}
