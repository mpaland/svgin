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
// \brief svg test suite, proof of the constraints of the renderer
// This is the renderer as it is used on an embedded system: nothing but svg.h,
// an output and static buffers. It is compiled without exceptions and RTTI and,
// where the compiler has the option, without the floating point registers, so
// any use of float or double is a compiler error. The symbols of the object file
// are checked by tools/check_symbols.cmake: it must not refer to the heap, to the
// math library or to any other library function.
//
///////////////////////////////////////////////////////////////////////////////

#include "../svg.h"


namespace {

// frame buffer of a small display
std::uint16_t frame[64U * 64U];

class display : public svg::output
{
public:
  // RGB565 without blending
  virtual void pixel(std::int16_t x, std::int16_t y, svg::color_type color) override
  {
    if ((x >= 0) && (x < 64) && (y >= 0) && (y < 64) && (color >> 31U)) {
      frame[static_cast<std::uint32_t>(y) * 64U + static_cast<std::uint32_t>(x)] =
        static_cast<std::uint16_t>(((color >> 8U) & 0xF800U) | ((color >> 5U) & 0x07E0U) | ((color >> 3U) & 0x001FU));
    }
  }
};

std::uint8_t ram[1024];

} // namespace


/**
 * Render a document to the frame buffer in all ways of the public interface
 * \param doc Document
 * \param len Length of the document in bytes
 * \return Result of the renderings and the size of the document
 */
unsigned svg_freestanding(const char* doc, std::size_t len)
{
  display out;
  svg::renderer renderer(out, ram, sizeof(ram));
  svg::info_type info;
  unsigned result = renderer.info(doc, len, info);
  const svg::rect_type target = { 0, 0, 64, 64 };
  result |= renderer.render(doc, len, target);
  result |= renderer.render(doc, len, 4, 4, svg::scale(1U, 2U), &target);
  renderer.native_shapes();
  result |= renderer.render(doc, len, 0, 0);
  return result | (static_cast<unsigned>(info.width) << 8U) | (static_cast<unsigned>(info.height) << 20U) | renderer.skipped();
}
