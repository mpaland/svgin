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
// \brief svg test suite, common helpers: render targets and image functions
//
///////////////////////////////////////////////////////////////////////////////

#ifndef TEST_COMMON_HPP
#define TEST_COMMON_HPP

#include <catch.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../svg.h"


namespace test {


/**
 * Frame buffer render target which implements only the mandatory pixel function,
 * so all fallback functions of the output are used.
 * Pixels are blended over the frame buffer (source over, colors are not premultiplied)
 */
class canvas : public svg::output
{
public:
  int                          width;
  int                          height;
  std::vector<svg::color_type> data;
  unsigned                     pixels;    // number of pixel calls
  unsigned                     outside;   // number of pixels outside of the canvas

  canvas(int w, int h, svg::color_type background = 0U)
    : width(w)
    , height(h)
    , data(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), background)
    , pixels(0U)
    , outside(0U)
  { }

  virtual ~canvas()
  { }

  virtual void pixel(std::int16_t x, std::int16_t y, svg::color_type color) override;

  // color of a pixel, 0 outside of the canvas
  svg::color_type at(int x, int y) const;

  // alpha of a pixel
  unsigned alpha(int x, int y) const
  {
    return static_cast<unsigned>(at(x, y) >> 24U);
  }

  // sum of the alpha of all pixels
  std::uint64_t alpha_sum() const;

  // CRC32 of the frame buffer
  std::uint32_t crc() const;

  // fill the canvas
  void clear(svg::color_type background = 0U);

  // the alpha of a region as text, one char per pixel: ' ' 0, '.' < 64, ':' < 128, 'o' < 192, 'O' < 255, '#' 255
  std::string art(int x, int y, int w, int h) const;

  // write the canvas as PNG file
  bool save(const std::string& file) const;

  // blend a color over a pixel
  void blend(int x, int y, svg::color_type color);
};


/**
 * Frame buffer render target with native span and box functions
 */
class canvas_native : public canvas
{
public:
  unsigned spans;   // number of span calls
  unsigned boxes;   // number of box calls

  canvas_native(int w, int h, svg::color_type background = 0U)
    : canvas(w, h, background)
    , spans(0U)
    , boxes(0U)
  { }

  virtual void span(std::int16_t x0, std::int16_t x1, std::int16_t y, svg::color_type color) override;
  virtual void box(const svg::rect_type& rect, svg::color_type color) override;
};


/**
 * Image in ARGB format, loaded from a file
 */
struct image
{
  int                          width;
  int                          height;
  std::vector<svg::color_type> data;

  image()
    : width(0)
    , height(0)
  { }

  // load a PNG file, alpha is blended over white
  bool load(const std::string& file);
};


// read a file
bool read_file(const std::string& file, std::string& content);

// render a document into the whole canvas, the document is copied to a buffer without a terminating zero
svg::result_type draw(canvas& cv, const std::string& doc, std::size_t ram = 65536U);

// a document: the svg element with a viewBox of the given size around the content
std::string svg_doc(int width, int height, const std::string& content, const std::string& attributes = "");

// deterministic random numbers (xorshift), the same on every platform
class random
{
  std::uint32_t state_;

public:
  explicit random(std::uint32_t seed)
    : state_(seed ? seed : 1U)
  { }

  std::uint32_t next()
  {
    state_ ^= state_ << 13U;
    state_ ^= state_ >> 17U;
    state_ ^= state_ << 5U;
    return state_;
  }

  // random value in the range lo to hi, both included
  std::int32_t range(std::int32_t lo, std::int32_t hi)
  {
    return lo + static_cast<std::int32_t>(next() % static_cast<std::uint32_t>(hi - lo + 1));
  }
};


} // namespace test

#endif  // TEST_COMMON_HPP
