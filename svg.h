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
// \brief svg renderer
// This is a renderer for the static and secure subset of SVG Tiny 1.2, designed
// for embedded systems. It uses no heap, no floating point and no library
// function. The document is a constant memory buffer which is rendered in
// document order without building a tree, all working memory is one buffer
// given by the caller. The drawing is done by an output interface, where only
// the pixel function is mandatory.
//
// usage:
// #include "svg.h"
// class display : public svg::output { void pixel(std::int16_t x, std::int16_t y, svg::color_type color) { ... } };
// static std::uint8_t ram[2048];
// svg::renderer renderer(display, ram, sizeof(ram));
// renderer.render(document, document_size, 10, 20, svg::scale(3U, 2U));
//
///////////////////////////////////////////////////////////////////////////////

#ifndef _SVG_H_
#define _SVG_H_

#include <cstddef>
#include <cstdint>


// define this globally (e.g. gcc -DSVG_INCLUDE_CONFIG_H ...) to include the
// svg_config.h header file
// default: undefined
#ifdef SVG_INCLUDE_CONFIG_H
#include "svg_config.h"
#endif


// maximum nesting depth of rendered elements, deeper elements are left out
// default: 12
#ifndef SVG_CFG_MAX_DEPTH
#define SVG_CFG_MAX_DEPTH             12U
#endif

// number of colors of a gradient, every color takes 4 byte of the RAM buffer
// default: 64
#ifndef SVG_CFG_GRADIENT_LUT_SIZE
#define SVG_CFG_GRADIENT_LUT_SIZE     64U
#endif

// number of cached element ids, every id takes 8 byte of the RAM buffer, 0 for no cache
// default: 8
#ifndef SVG_CFG_ID_CACHE_SIZE
#define SVG_CFG_ID_CACHE_SIZE         8U
#endif

// maximum number of values of a dash array, longer arrays are drawn as solid stroke
// default: 8
#ifndef SVG_CFG_MAX_DASHES
#define SVG_CFG_MAX_DASHES            8U
#endif

// work limit of a rendering: how many times every byte of the document may be
// parsed and every pixel of the target may be covered, rendering stops beyond
// default: 256
#ifndef SVG_CFG_WORK_BUDGET
#define SVG_CFG_WORK_BUDGET           256U
#endif

// maximum distance of a flattened curve to the true curve in 1/64 pixel
// default: 16 (1/4 pixel)
#ifndef SVG_CFG_FLATNESS
#define SVG_CFG_FLATNESS              16
#endif

// resolution for the unit conversion of the document size in dots per inch
// default: 96
#ifndef SVG_CFG_DPI
#define SVG_CFG_DPI                   96
#endif


// support for gradients
// default: activated
#ifndef SVG_DISABLE_SUPPORT_GRADIENT
#define SVG_SUPPORT_GRADIENT
#endif

// support for strokes
// default: activated
#ifndef SVG_DISABLE_SUPPORT_STROKE
#define SVG_SUPPORT_STROKE
#endif

// support for dashed strokes
// default: activated
#if !defined(SVG_DISABLE_SUPPORT_DASH) && defined(SVG_SUPPORT_STROKE)
#define SVG_SUPPORT_DASH
#endif

// support for the elliptical arc path command
// default: activated
#ifndef SVG_DISABLE_SUPPORT_ARC
#define SVG_SUPPORT_ARC
#endif

// support for anti aliasing
// default: activated
#ifndef SVG_DISABLE_SUPPORT_ANTIALIASING
#define SVG_SUPPORT_ANTIALIASING
#endif

// support for the style attribute
// default: activated
#ifndef SVG_DISABLE_SUPPORT_STYLE_ATTR
#define SVG_SUPPORT_STYLE_ATTR
#endif

// support for the extended color keywords
// default: activated
#ifndef SVG_DISABLE_SUPPORT_COLOR_NAMES
#define SVG_SUPPORT_COLOR_NAMES
#endif

// support for the use element
// default: activated
#ifndef SVG_DISABLE_SUPPORT_USE
#define SVG_SUPPORT_USE
#endif


namespace svg {


///////////////////////////////////////////////////////////////////////////////
// T Y P E S

// color in ARGB format, alpha 255 is opaque
typedef std::uint32_t color_type;

// scale factor in 16.16 fixed point format
typedef std::uint32_t scale_type;

// scale factor 1:1
static const scale_type scale_one = 65536U;

// result of a rendering, a bit mask of the result values, 0 if the document is rendered completely
typedef std::uint8_t result_type;

enum {
  complete     = 0x00U,   // document is rendered completely
  limit_ram    = 0x01U,   // elements are left out, the RAM buffer is too small for them
  limit_depth  = 0x02U,   // elements are left out, they are nested too deep
  limit_dash   = 0x04U,   // strokes are drawn solid, their dash array is too long
  limit_work   = 0x08U,   // rendering is stopped, the work budget is spent
  aborted      = 0x10U,   // rendering is stopped by the progress function of the output
  no_document  = 0x80U    // nothing is rendered, the buffer has no svg element
};

// rectangle, right and bottom are outside of the rectangle
typedef struct tag_rect_type {
  std::int16_t left;
  std::int16_t top;
  std::int16_t right;
  std::int16_t bottom;
} rect_type;

// document information
typedef struct tag_info_type {
  std::uint16_t width;    // width  in pixel at a scale of 1:1, 0 if the document has no size
  std::uint16_t height;   // height in pixel at a scale of 1:1, 0 if the document has no size
} info_type;


/**
 * Get a scale factor from a ratio
 * \param num Numerator
 * \param den Denominator
 * \return Scale factor num / den, 1:1 if the denominator is 0
 */
inline scale_type scale(std::uint16_t num, std::uint16_t den)
{
  return den ? (((static_cast<std::uint32_t>(num) << 16U) + den / 2U) / den) : scale_one;
}


///////////////////////////////////////////////////////////////////////////////
// O U T P U T
//
// The drawing interface of the renderer. Only pixel() is mandatory, all other
// functions are fallbacks which should be overridden by faster implementations

class output
{
public:

  /**
   * Set a pixel
   * \param x X coordinate
   * \param y Y coordinate
   * \param color Color of the pixel in ARGB format, the alpha channel is the coverage of the pixel and
   *              needs to be blended with the background if it is not opaque
   */
  virtual void pixel(std::int16_t x, std::int16_t y, color_type color) = 0;


  /**
   * Draw a horizontal line, the width is one pixel
   * \param x0 Start X coordinate, included in the line
   * \param x1 End X coordinate, included in the line, x1 >= x0
   * \param y Y coordinate
   * \param color Color of the line in ARGB format
   */
  virtual void span(std::int16_t x0, std::int16_t x1, std::int16_t y, color_type color)
  {
    for (std::int32_t x = x0; x <= x1; ++x) {
      pixel(static_cast<std::int16_t>(x), y, color);
    }
  }


  /**
   * Draw a box (filled rectangle)
   * \param rect Box bounding, right and bottom are outside of the box
   * \param color Color of the box in ARGB format
   */
  virtual void box(const rect_type& rect, color_type color)
  {
    for (std::int32_t y = rect.top; y < rect.bottom; ++y) {
      span(rect.left, static_cast<std::int16_t>(rect.right - 1), static_cast<std::int16_t>(y), color);
    }
  }


  /**
   * Progress of the rendering, called before every element is rendered
   * This is the place to trigger a watchdog or to limit the rendering time
   * \return True to continue, false to abort the rendering
   */
  virtual bool progress()
  {
    return true;
  }

protected:

  // an output is never destroyed by the renderer
  ~output()
  { }
};


} // namespace svg

#endif  // _SVG_H_
