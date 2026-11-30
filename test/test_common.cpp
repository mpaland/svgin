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

#include "test_common.hpp"

#include <cstdio>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>


namespace test {


void canvas::blend(int x, int y, svg::color_type color)
{
  if ((x < 0) || (y < 0) || (x >= width) || (y >= height)) {
    ++outside;
    return;
  }
  svg::color_type& dst = data[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
  const std::uint32_t sa = color >> 24U;
  const std::uint32_t da = dst >> 24U;
  if ((sa == 255U) || (da == 0U)) {
    dst = color;
    return;
  }
  // source over, not premultiplied, all in integer so the result is the same on every platform
  const std::uint32_t ra = sa * 255U + da * (255U - sa);    // result alpha * 255
  std::uint32_t result = ((ra + 127U) / 255U) << 24U;
  for (std::uint32_t shift = 0U; shift < 24U; shift += 8U) {
    const std::uint32_t s = (color >> shift) & 0xFFU;
    const std::uint32_t d = (dst   >> shift) & 0xFFU;
    result |= ((s * sa * 255U + d * da * (255U - sa) + ra / 2U) / ra) << shift;
  }
  dst = result;
}


void canvas::pixel(std::int16_t x, std::int16_t y, svg::color_type color)
{
  ++pixels;
  blend(x, y, color);
}


svg::color_type canvas::at(int x, int y) const
{
  if ((x < 0) || (y < 0) || (x >= width) || (y >= height)) {
    return 0U;
  }
  return data[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
}


std::uint64_t canvas::alpha_sum() const
{
  std::uint64_t sum = 0U;
  for (std::size_t i = 0U; i < data.size(); ++i) {
    sum += data[i] >> 24U;
  }
  return sum;
}


std::uint32_t canvas::crc() const
{
  std::uint32_t crc = 0xFFFFFFFFU;
  for (std::size_t i = 0U; i < data.size(); ++i) {
    for (std::uint32_t shift = 0U; shift < 32U; shift += 8U) {
      crc ^= (data[i] >> shift) & 0xFFU;
      for (int bit = 0; bit < 8; ++bit) {
        crc = (crc >> 1U) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
      }
    }
  }
  return ~crc;
}


void canvas::clear(svg::color_type background)
{
  for (std::size_t i = 0U; i < data.size(); ++i) {
    data[i] = background;
  }
  pixels  = 0U;
  outside = 0U;
}


std::string canvas::art(int x, int y, int w, int h) const
{
  std::string text;
  for (int row = y; row < y + h; ++row) {
    for (int col = x; col < x + w; ++col) {
      const unsigned a = alpha(col, row);
      text += a == 0U ? ' ' : (a < 64U ? '.' : (a < 128U ? ':' : (a < 192U ? 'o' : (a < 255U ? 'O' : '#'))));
    }
    text += '\n';
  }
  return text;
}


bool canvas::save(const std::string& file) const
{
  std::vector<unsigned char> rgba(data.size() * 4U);
  for (std::size_t i = 0U; i < data.size(); ++i) {
    rgba[i * 4U + 0U] = static_cast<unsigned char>(data[i] >> 16U);
    rgba[i * 4U + 1U] = static_cast<unsigned char>(data[i] >> 8U);
    rgba[i * 4U + 2U] = static_cast<unsigned char>(data[i]);
    rgba[i * 4U + 3U] = static_cast<unsigned char>(data[i] >> 24U);
  }
  return stbi_write_png(file.c_str(), width, height, 4, rgba.data(), width * 4) != 0;
}


void canvas_native::span(std::int16_t x0, std::int16_t x1, std::int16_t y, svg::color_type color)
{
  ++spans;
  for (int x = x0; x <= x1; ++x) {
    blend(x, y, color);
  }
}


void canvas_native::box(const svg::rect_type& rect, svg::color_type color)
{
  ++boxes;
  for (int y = rect.top; y < rect.bottom; ++y) {
    for (int x = rect.left; x < rect.right; ++x) {
      blend(x, y, color);
    }
  }
}


bool image::load(const std::string& file)
{
  int channels = 0;
  unsigned char* rgba = stbi_load(file.c_str(), &width, &height, &channels, 4);
  if (!rgba) {
    width = height = 0;
    return false;
  }
  data.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
  for (std::size_t i = 0U; i < data.size(); ++i) {
    const std::uint32_t a = rgba[i * 4U + 3U];
    std::uint32_t color = 0xFF000000U;
    for (std::uint32_t c = 0U; c < 3U; ++c) {
      // blend over white
      const std::uint32_t v = (rgba[i * 4U + c] * a + 255U * (255U - a) + 127U) / 255U;
      color |= v << (16U - c * 8U);
    }
    data[i] = color;
  }
  stbi_image_free(rgba);
  return true;
}


bool read_file(const std::string& file, std::string& content)
{
  std::FILE* f = std::fopen(file.c_str(), "rb");
  if (!f) {
    return false;
  }
  content.clear();
  char buffer[4096];
  std::size_t n;
  while ((n = std::fread(buffer, 1U, sizeof(buffer), f)) > 0U) {
    content.append(buffer, n);
  }
  std::fclose(f);
  return true;
}


svg::result_type draw(canvas& cv, const std::string& doc, std::size_t ram)
{
  // guards around the RAM buffer
  std::vector<std::uint8_t> mem(ram + 32U, 0x5AU);
  const std::vector<char>   text(doc.begin(), doc.end());
  svg::renderer renderer(cv, ram ? mem.data() + 16U : nullptr, ram);
  const svg::rect_type target = { 0, 0, static_cast<std::int16_t>(cv.width), static_cast<std::int16_t>(cv.height) };
  const svg::result_type result = renderer.render(text.data(), text.size(), target);
  for (std::size_t i = 0U; i < 16U; ++i) {
    REQUIRE(mem[i] == 0x5AU);
    REQUIRE(mem[ram + 16U + i] == 0x5AU);
  }
  return result;
}


std::string svg_doc(int width, int height, const std::string& content, const std::string& attributes)
{
  return "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" viewBox=\"0 0 " +
         std::to_string(width) + " " + std::to_string(height) + "\" " + attributes + ">" + content + "</svg>";
}


} // namespace test
