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


namespace detail {


///////////////////////////////////////////////////////////////////////////////
// F I X E D   P O I N T
//
// Numbers of the document are in 16.16 format, device coordinates in 26.6 format.
// All functions saturate, there's no overflow and no division by zero

// number in 16.16 fixed point format
typedef std::int32_t fix_type;

static const fix_type FIX_ONE = 65536;
static const fix_type FIX_MAX = 0x7FFFFFFF;

// device point in 26.6 fixed point format
typedef struct tag_point_type {
  std::int32_t x;
  std::int32_t y;
} point_type;

// negative values are shifted right, this is an arithmetic shift on every known compiler
static_assert((-1 >> 1) == -1, "arithmetic shift right is expected");


/**
 * Saturate a value to 32 bit, the range is symmetric so the result can always be negated
 * \param value Value
 * \return Value in the range -FIX_MAX to FIX_MAX
 */
inline std::int32_t sat(std::int64_t value)
{
  return static_cast<std::int32_t>(value > FIX_MAX ? FIX_MAX : (value < -FIX_MAX ? -FIX_MAX : value));
}


/**
 * Shift left of a signed value without undefined behavior
 * \param value Value, may be negative
 * \param shift Shift count, 0 to 63
 * \return value * 2^shift, there's no overflow check
 */
inline std::int64_t shl(std::int64_t value, std::uint32_t shift)
{
  return static_cast<std::int64_t>(static_cast<std::uint64_t>(value) << shift);
}


/**
 * Absolute value
 * \param value Value, not INT32_MIN
 * \return Absolute value
 */
inline std::int32_t abs32(std::int32_t value)
{
  return value < 0 ? -value : value;
}


/**
 * Multiply two numbers
 * \param a Number in 16.16 format
 * \param b Number in 16.16 format
 * \return a * b in 16.16 format
 */
inline fix_type fix_mul(fix_type a, fix_type b)
{
  return sat((static_cast<std::int64_t>(a) * b + 0x8000) >> 16U);
}


/**
 * Divide two numbers
 * \param a Number in 16.16 format
 * \param b Number in 16.16 format
 * \return a / b in 16.16 format, saturated if b is 0
 */
inline fix_type fix_div(fix_type a, fix_type b)
{
  if (b == 0) {
    return a < 0 ? -FIX_MAX : FIX_MAX;
  }
  return sat(shl(a, 16U) / b);
}


/**
 * Number of significant bits
 * \param value Value
 * \return Number of bits, 0 for value 0
 */
inline std::uint32_t bits(std::uint64_t value)
{
  std::uint32_t n = 0U;
  for (; value >= 256U; value >>= 8U) {
    n += 8U;
  }
  for (; value; value >>= 1U) {
    ++n;
  }
  return n;
}


/**
 * Integer square root
 * \param value Value
 * \return Square root, rounded down
 */
inline std::uint32_t isqrt(std::uint32_t value)
{
  std::uint32_t root = 0U;
  std::uint32_t bit  = 1UL << 30U;
  while (bit > value) {
    bit >>= 2U;
  }
  for (; bit; bit >>= 2U) {
    if (value >= root + bit) {
      value -= root + bit;
      root   = (root >> 1U) + bit;
    }
    else {
      root >>= 1U;
    }
  }
  return root;
}


/**
 * floor(n * a / d) in 64 bit
 * \param n Factor
 * \param a Factor
 * \param d Divisor, > 0
 * \return Result, rounded down
 */
inline std::int64_t floor_muldiv(std::int64_t n, std::int64_t a, std::int64_t d)
{
  const std::int64_t p = n * a;
  return (p >= 0 ? p : p - d + 1) / d;
}


///////////////////////////////////////////////////////////////////////////////
// C O R D I C
//
// Angles are binary angles, a full turn is 2^32. Unit vectors are in 2.30 format

static const std::int32_t UNIT = 1L << 30U;


/**
 * Get the binary angle of an angle in degree
 * \param degree Angle in degree, 16.16 format
 * \return Binary angle
 */
inline std::uint32_t angle(fix_type degree)
{
  // 2^32 / 360 / 2^16 in 8.24 format
  return static_cast<std::uint32_t>((static_cast<std::int64_t>(degree) * 3054198966LL) >> 24U);
}


/**
 * CORDIC rotation
 * \param x Vector, is rotated by the angle and scaled by the CORDIC gain 1.6468 (rotate) or to (length * gain, 0) (vector)
 * \param y Vector
 * \param z Angle to rotate in rotation mode, 0 in vectoring mode
 * \param vectoring False to rotate the vector by z, true to rotate the vector to the x axis
 * \return Remaining angle in rotation mode, angle of the vector in vectoring mode
 */
inline std::int32_t cordic(std::int32_t& x, std::int32_t& y, std::int32_t z, bool vectoring)
{
  // atan(2^-i) as binary angle
  static const std::int32_t ATAN[30] = {
    0x20000000, 0x12E4051E, 0x09FB385B, 0x051111D4, 0x028B0D43, 0x0145D7E1, 0x00A2F61E, 0x00517C55,
    0x0028BE53, 0x00145F2F, 0x000A2F98, 0x000517CC, 0x00028BE6, 0x000145F3, 0x0000A2FA, 0x0000517D,
    0x000028BE, 0x0000145F, 0x00000A30, 0x00000518, 0x0000028C, 0x00000146, 0x000000A3, 0x00000051,
    0x00000029, 0x00000014, 0x0000000A, 0x00000005, 0x00000003, 0x00000001
  };
  for (std::uint32_t i = 0U; i < 30U; ++i) {
    const std::int32_t xs = x >> i;
    const std::int32_t ys = y >> i;
    if (vectoring ? (y < 0) : (z >= 0)) {
      x -= ys;
      y += xs;
      z -= ATAN[i];
    }
    else {
      x += ys;
      y -= xs;
      z += ATAN[i];
    }
  }
  return z;
}


/**
 * Sine and cosine
 * \param a Binary angle
 * \param s Sine in 2.30 format
 * \param c Cosine in 2.30 format
 */
inline void sincos(std::uint32_t a, std::int32_t& s, std::int32_t& c)
{
  // the CORDIC covers -90 to 90 degree, the other half is the negative vector
  const bool flip = ((a + 0x40000000U) & 0x80000000U) != 0U;
  c = 0x26DD3B6A;   // 1 / gain
  s = 0;
  (void)cordic(c, s, static_cast<std::int32_t>(flip ? a + 0x80000000U : a), false);
  if (flip) {
    c = -c;
    s = -s;
  }
}


/**
 * Angle of a vector
 * \param y Y component, any scale
 * \param x X component, any scale
 * \return Binary angle, 0 for the null vector
 */
inline std::uint32_t angle_of(std::int64_t y, std::int64_t x)
{
  // scale the vector to 28 bit for the best resolution
  const std::uint32_t n = bits(static_cast<std::uint64_t>((x < 0 ? -x : x) | (y < 0 ? -y : y)));
  if (n == 0U) {
    return 0U;
  }
  std::int32_t vx = static_cast<std::int32_t>(n > 28U ? x >> (n - 28U) : shl(x, 28U - n));
  std::int32_t vy = static_cast<std::int32_t>(n > 28U ? y >> (n - 28U) : shl(y, 28U - n));
  const bool flip = vx < 0;
  if (flip) {
    vx = -vx;
    vy = -vy;
  }
  const std::uint32_t a = static_cast<std::uint32_t>(cordic(vx, vy, 0, true));
  return flip ? a + 0x80000000U : a;
}


/**
 * Number of chords to draw an arc within the flatness
 * \param sweep Sweep of the arc as binary angle, may be more than one turn
 * \param radius Radius of the arc in 26.6 format
 * \return Number of chords, 1 to 255
 */
inline std::uint32_t arc_steps(std::uint64_t sweep, std::int32_t radius)
{
  // the chord angle is sqrt(8 * flatness / radius), q is its reciprocal in 28.4 format, rounded up
  const std::uint32_t q = isqrt((static_cast<std::uint32_t>(radius > 0x00FFFFFF ? 0x00FFFFFF : (radius < 0 ? 0 : radius)) << 5U) / SVG_CFG_FLATNESS) + 1U;
  // sweep * q * 2 pi (25736 in 20.12 format)
  std::uint64_t n = ((sweep >> 8U) * q * 25736U) >> 40U;
  // at least one chord for 90 degree
  const std::uint64_t quarters = (sweep + 0x3FFFFFFFU) >> 30U;
  n = n < quarters ? quarters : n + 1U;
  return n > 255U ? 255U : (n ? static_cast<std::uint32_t>(n) : 1U);
}


///////////////////////////////////////////////////////////////////////////////
// B U D G E T
//
// The work limit of a rendering, see SVG_CFG_WORK_BUDGET

class budget
{
  std::uint32_t left_;    // units left

public:

  budget()
    : left_(0U)
  { }


  /**
   * Set the budget
   * \param units Work units
   */
  inline void set(std::uint32_t units)
  {
    left_ = units;
  }


  /**
   * Spend work units
   * \param units Work units
   * \return True if the budget is not spent
   */
  inline bool spend(std::uint32_t units)
  {
    left_ = left_ > units ? left_ - units : 0U;
    return left_ != 0U;
  }


  /**
   * Check if the budget is spent
   * \return True if spent
   */
  inline bool spent() const
  {
    return left_ == 0U;
  }
};


///////////////////////////////////////////////////////////////////////////////
// P A I N T E R
//
// Colors the pixel runs of the rasterizer and sends them to the output

class painter
{
  output&    out_;      // output
  color_type color_;    // solid color

public:

  /**
   * ctor
   * \param out Output
   */
  explicit painter(output& out)
    : out_(out)
    , color_(0U)
  { }


  /**
   * Set a solid color
   * \param color Color in ARGB format
   */
  inline void solid(color_type color)
  {
    color_ = color;
  }


  /**
   * Check if the paint is visible
   * \return True if anything is painted
   */
  inline bool visible() const
  {
    return (color_ >> 24U) != 0U;
  }


  /**
   * Paint a horizontal run of pixels with the same coverage
   * \param x0 Start X coordinate, included
   * \param x1 End X coordinate, not included
   * \param y Y coordinate
   * \param cover Coverage of the pixels, 1 to 256
   */
  void run(std::int32_t x0, std::int32_t x1, std::int32_t y, std::uint32_t cover)
  {
    const std::uint32_t alpha = ((color_ >> 24U) * cover) >> 8U;
    if (alpha == 0U) {
      return;
    }
    const color_type color = (color_ & 0x00FFFFFFU) | (alpha << 24U);
    if (x1 - x0 == 1) {
      out_.pixel(static_cast<std::int16_t>(x0), static_cast<std::int16_t>(y), color);
    }
    else {
      out_.span(static_cast<std::int16_t>(x0), static_cast<std::int16_t>(x1 - 1), static_cast<std::int16_t>(y), color);
    }
  }
};


///////////////////////////////////////////////////////////////////////////////
// R A S T E R I Z E R
//
// Scanline rasterizer with exact area coverage. The edges of a shape are given
// in any order, each edge adds its signed coverage to a row of cells, where a
// cell is the difference of the coverage of a pixel to its left neighbour: the
// running sum of a row is the winding of the pixels in 1/256 steps.
// A shape is rasterized in bands of as many rows as the memory can hold. The
// edges are cached as long as they fit into the memory, a shape with more
// edges is walked again for every band.

class raster
{
  // cached edge in 26.6 format relative to the clip, from point 0 to point 1
  typedef struct tag_edge_type {
    std::uint16_t x0;
    std::uint16_t y0;
    std::uint16_t x1;
    std::uint16_t y1;
  } edge_type;

  // maximum clip size in pixel, the clipped edges need to fit into 16 bit
  static const std::int32_t CLIP_MAX = 1023;

  painter&       paint_;      // painter of the pixel runs
  budget&        work_;       // work limit
  edge_type*     edge_;       // edge cache, starts at the memory
  std::uint16_t* cell_;       // cells of the actual band
  std::size_t    size_;       // size of the memory in bytes
  std::size_t    count_;      // number of cached edges
  std::int32_t   ox_, oy_;    // clip origin in 26.6
  std::int32_t   cw_, ch_;    // clip size in 26.6
  std::int32_t   x0_, y0_;    // bounding box of the shape in 26.6 relative to the clip
  std::int32_t   x1_, y1_;
  std::int32_t   col_, cols_; // left column and number of columns of the shape
  std::int32_t   row_, rows_; // top row and number of rows of the actual band
  std::int32_t   end_;        // row after the last row of the shape
  std::int32_t   band_;       // maximum number of rows of a band
  bool           evenodd_;    // fill rule
  bool           collect_;    // true: first walk, edges are collected, false: edges are added to the band
  bool           overflow_;   // edges don't fit into the cache
  bool           skipped_;    // a shape didn't fit into the memory


  /**
   * Add the coverage of an edge inside of one row to the cells
   * \param cell Cells of the row
   * \param xa X coordinate of one end in 26.6, relative to the first cell
   * \param xb X coordinate of the other end
   * \param dy Height of the edge inside the row, 1 to 64
   * \param sign Direction of the edge, 1 or -1
   */
  static void cover(std::uint16_t* cell, std::int32_t xa, std::int32_t xb, std::int32_t dy, std::int32_t sign)
  {
    const std::int32_t lo = xa < xb ? xa : xb;
    const std::int32_t hi = xa < xb ? xb : xa;
    std::int32_t       i  = lo >> 6U;
    const std::int32_t j  = hi >> 6U;
    const std::int32_t fl = lo & 63;
    const std::int32_t fh = hi & 63;
    if (i == j) {
      // the edge is inside of one pixel, the area right of the edge is a trapezoid
      const std::int32_t c = (dy * (128 - fl - fh) + 16) >> 5U;
      cell[i]      = static_cast<std::uint16_t>(cell[i] + sign * c);
      cell[i + 1]  = static_cast<std::uint16_t>(cell[i + 1] + sign * (4 * dy - c));
      return;
    }
    // the edge crosses pixels, the height is distributed to the pixels by their part of the width
    const std::int32_t dx   = hi - lo;
    const std::int32_t lift = (64 * dy) / dx;
    const std::int32_t rem  = (64 * dy) % dx;
    std::int32_t       d    = ((64 - fl) * dy) / dx;    // height inside the first pixel
    std::int32_t       m    = ((64 - fl) * dy) % dx;
    std::int32_t       used = d;
    std::int32_t       c    = (d * (64 - fl) + 16) >> 5U;
    cell[i]     = static_cast<std::uint16_t>(cell[i] + sign * c);
    cell[i + 1] = static_cast<std::uint16_t>(cell[i + 1] + sign * (4 * d - c));
    for (++i; i < j; ++i) {
      d  = lift;
      m += rem;
      if (m >= dx) {
        m -= dx;
        ++d;
      }
      used += d;
      cell[i]     = static_cast<std::uint16_t>(cell[i] + sign * 2 * d);
      cell[i + 1] = static_cast<std::uint16_t>(cell[i + 1] + sign * 2 * d);
    }
    // the last pixel takes the rest, so the sum is exactly the height
    d = dy - used;
    c = (d * (128 - fh) + 16) >> 5U;
    cell[j]     = static_cast<std::uint16_t>(cell[j] + sign * c);
    cell[j + 1] = static_cast<std::uint16_t>(cell[j + 1] + sign * (4 * d - c));
  }


  /**
   * Add the coverage of an edge to the cells of the actual band
   * \param x0 Start of the edge in 26.6, relative to the clip
   * \param y0 Start of the edge
   * \param x1 End of the edge
   * \param y1 End of the edge, not equal y0
   */
  void accumulate(std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1)
  {
    // an edge and its reverse are processed in the same direction, so they cancel each other exactly
    std::int32_t sign = 1;
    if (y0 > y1) {
      std::int32_t t = x0; x0 = x1; x1 = t;
      t = y0; y0 = y1; y1 = t;
      sign = -1;
    }
    const std::int32_t top    = row_ * 64;
    const std::int32_t bottom = top + rows_ * 64;
    if ((y1 <= top) || (y0 >= bottom)) {
      return;
    }
    const std::uint32_t dy   = static_cast<std::uint32_t>(y1 - y0);
    const std::uint32_t dx   = static_cast<std::uint32_t>(x1 < x0 ? x0 - x1 : x1 - x0);
    const std::int32_t  left = col_ * 64;
    const std::int32_t  ye   = y1 > bottom ? bottom : y1;
    std::int32_t        y    = y0 < top ? top : y0;
    std::int32_t        x    = cross(x0, x1, dx, dy, static_cast<std::uint32_t>(y - y0));
    std::uint16_t*      cell = cell_ + ((y - top) >> 6U) * (cols_ + 1);
    while (y < ye) {
      // the part of the edge inside of the row
      std::int32_t yn = (y | 63) + 1;
      if (yn > ye) {
        yn = ye;
      }
      const std::int32_t xn = cross(x0, x1, dx, dy, static_cast<std::uint32_t>(yn - y0));
      cover(cell, x - left, xn - left, yn - y, sign);
      x     = xn;
      y     = yn;
      cell += cols_ + 1;
    }
  }


  /**
   * Get the X coordinate of an edge at a distance to its start, the coordinates are below 2^16, so 32 bit do
   * \param x0 Start of the edge
   * \param x1 End of the edge
   * \param dx Absolute width of the edge
   * \param dy Height of the edge, > 0
   * \param n Vertical distance to the start, 0 to dy
   * \return X coordinate, rounded down
   */
  static inline std::int32_t cross(std::int32_t x0, std::int32_t x1, std::uint32_t dx, std::uint32_t dy, std::uint32_t n)
  {
    if (n == dy) {
      return x1;
    }
    return x1 < x0 ? x0 - static_cast<std::int32_t>((n * dx + dy - 1U) / dy) : x0 + static_cast<std::int32_t>((n * dx) / dy);
  }


  /**
   * Take a clipped edge: collect it in the first walk, add it to the band after
   * \param xa Start of the edge in 26.6, relative to the clip and inside of the clip
   * \param ya Start of the edge
   * \param xb End of the edge
   * \param yb End of the edge
   */
  void put(std::int32_t xa, std::int32_t ya, std::int32_t xb, std::int32_t yb)
  {
    if (ya == yb) {
      // horizontal edges have no coverage
      return;
    }
    if (!collect_) {
      accumulate(xa, ya, xb, yb);
      return;
    }
    x0_ = xa < x0_ ? xa : x0_;
    x0_ = xb < x0_ ? xb : x0_;
    x1_ = xa > x1_ ? xa : x1_;
    x1_ = xb > x1_ ? xb : x1_;
    y0_ = ya < y0_ ? ya : y0_;
    y0_ = yb < y0_ ? yb : y0_;
    y1_ = ya > y1_ ? ya : y1_;
    y1_ = yb > y1_ ? yb : y1_;
    if (!overflow_) {
      if ((count_ + 1U) * sizeof(edge_type) <= size_) {
        edge_type& e = edge_[count_++];
        e.x0 = static_cast<std::uint16_t>(xa);
        e.y0 = static_cast<std::uint16_t>(ya);
        e.x1 = static_cast<std::uint16_t>(xb);
        e.y1 = static_cast<std::uint16_t>(yb);
      }
      else {
        overflow_ = true;
      }
    }
  }


  /**
   * Take a clipped piece of an edge in its original direction
   * \param xa Upper end of the piece
   * \param ya Upper end of the piece
   * \param xb Lower end of the piece
   * \param yb Lower end of the piece
   * \param up True if the edge runs from the lower to the upper end
   */
  inline void piece(std::int32_t xa, std::int32_t ya, std::int32_t xb, std::int32_t yb, bool up)
  {
    if (up) {
      put(xb, yb, xa, ya);
    }
    else {
      put(xa, ya, xb, yb);
    }
  }


  /**
   * An edge is right of the clip: the shape reaches the right border
   */
  inline void right()
  {
    if (collect_) {
      x1_ = cw_;
    }
  }


  /**
   * Get the coverage of a pixel out of its winding
   * \param sum Running sum of the cells, the winding in 1/256
   * \return Coverage, 0 to 256
   */
  inline std::uint32_t coverage(std::uint16_t sum) const
  {
    std::uint32_t c;
    if (evenodd_) {
      c = sum & 511U;
      c = c > 256U ? 512U - c : c;
    }
    else {
      c = (sum & 0x8000U) ? 0x10000U - sum : sum;
      c = c > 256U ? 256U : c;
    }
#ifdef SVG_SUPPORT_ANTIALIASING
    return c;
#else
    return c >= 128U ? 256U : 0U;
#endif
  }


  /**
   * Paint the actual band and clear its cells
   */
  void sweep()
  {
    const std::int32_t width   = cols_ + 1;
    const std::int32_t inside  = (cw_ >> 6U) - col_;                  // columns inside of the clip
    const std::int32_t visible = cols_ < inside ? cols_ : inside;
    const std::int32_t x       = (ox_ >> 6U) + col_;
    const std::int32_t y       = (oy_ >> 6U) + row_;
    std::uint16_t*     cell    = cell_;
    for (std::int32_t r = 0; r < rows_; ++r, cell += width) {
      std::uint16_t sum = 0U;
      std::int32_t  i   = 0;
      while (i < visible) {
        sum     = static_cast<std::uint16_t>(sum + cell[i]);
        cell[i] = 0U;
        // pixels without a cell value have the coverage of their left neighbour
        std::int32_t j = i + 1;
        while ((j < visible) && (cell[j] == 0U)) {
          ++j;
        }
        const std::uint32_t c = coverage(sum);
        if (c) {
          paint_.run(x + i, x + j, y + r, c);
        }
        i = j;
      }
      for (; i < width; ++i) {
        cell[i] = 0U;
      }
    }
    (void)work_.spend(static_cast<std::uint32_t>(rows_ * width));
  }


  /**
   * Set the next band
   * \return True if there's a band, false if the shape is done
   */
  inline bool next()
  {
    row_ += rows_;
    rows_ = end_ - row_ < band_ ? end_ - row_ : band_;
    return (rows_ > 0) && !work_.spent();
  }

public:

  /**
   * ctor
   * \param paint Painter of the pixel runs
   * \param work Work limit
   */
  raster(painter& paint, budget& work)
    : paint_(paint)
    , work_(work)
    , edge_(nullptr)
    , cell_(nullptr)
    , size_(0U)
    , count_(0U)
    , ox_(0), oy_(0)
    , cw_(0), ch_(0)
    , x0_(0), y0_(0)
    , x1_(0), y1_(0)
    , col_(0), cols_(0)
    , row_(0), rows_(0)
    , end_(0)
    , band_(0)
    , evenodd_(false)
    , collect_(true)
    , overflow_(false)
    , skipped_(false)
  { }


  /**
   * Set the working memory
   * \param memory Memory, may be nullptr
   * \param size Size of the memory in bytes
   */
  void memory(void* memory, std::size_t size)
  {
    // the edges and the cells are 16 bit values
    std::uint8_t* m = static_cast<std::uint8_t*>(memory);
    if ((reinterpret_cast<std::uintptr_t>(m) & 1U) && size) {
      ++m;
      --size;
    }
    edge_ = reinterpret_cast<edge_type*>(m);
    size_ = m ? size : 0U;
  }


  /**
   * Set the clipping
   * \param clip Clipping in pixel, the size is limited to 1023 x 1023 pixel
   */
  void clip(const rect_type& clip)
  {
    const std::int32_t w = clip.right  - clip.left;
    const std::int32_t h = clip.bottom - clip.top;
    ox_ = clip.left * 64;
    oy_ = clip.top  * 64;
    cw_ = (w < 0 ? 0 : (w > CLIP_MAX ? CLIP_MAX : w)) * 64;
    ch_ = (h < 0 ? 0 : (h > CLIP_MAX ? CLIP_MAX : h)) * 64;
  }


  /**
   * Check if a shape was left out because it didn't fit into the memory, the state is cleared
   * \return True if a shape was left out
   */
  inline bool skipped()
  {
    const bool s = skipped_;
    skipped_ = false;
    return s;
  }


  /**
   * Begin a shape
   * \param evenodd Fill rule, true for even-odd, false for nonzero
   */
  void begin(bool evenodd)
  {
    evenodd_  = evenodd;
    collect_  = true;
    overflow_ = false;
    count_    = 0U;
    x0_ = y0_ = FIX_MAX;
    x1_ = y1_ = -FIX_MAX;
  }


  /**
   * Add an edge of the shape, the edges of a shape are closed contours in any order
   * \param p0 Start of the edge in 26.6 format, within +-2^28
   * \param p1 End of the edge
   */
  void edge(const point_type& p0, const point_type& p1)
  {
    std::int32_t xa = p0.x - ox_, ya = p0.y - oy_;
    std::int32_t xb = p1.x - ox_, yb = p1.y - oy_;
    const bool up = ya > yb;
    if (up) {
      std::int32_t t = xa; xa = xb; xb = t;
      t = ya; ya = yb; yb = t;
    }
    if ((ya == yb) || (yb <= 0) || (ya >= ch_)) {
      // horizontal or not inside of the clip
      return;
    }
    // clip the edge to the top and the bottom
    const std::int32_t x0 = xa, y0 = ya;
    const std::int32_t dx = xb - xa, dy = yb - ya;
    if (ya < 0) {
      xa = x0 + static_cast<std::int32_t>(floor_muldiv(-y0, dx, dy));
      ya = 0;
    }
    if (yb > ch_) {
      xb = x0 + static_cast<std::int32_t>(floor_muldiv(ch_ - y0, dx, dy));
      yb = ch_;
    }
    // the part left of the clip becomes a vertical edge at the left border to keep the winding,
    // the part right of the clip has no effect on the pixels inside
    if ((xa <= 0) && (xb <= 0)) {
      piece(0, ya, 0, yb, up);
      return;
    }
    if ((xa >= cw_) && (xb >= cw_)) {
      right();
      return;
    }
    // the edge crosses a border, dx is not 0
    const std::int32_t adx = dx < 0 ? -dx : dx;
    std::int32_t yl = ya, yr = yb;
    if ((xa < 0) != (xb < 0)) {
      yl = y0 + static_cast<std::int32_t>(floor_muldiv(dx < 0 ? x0 : -x0, dy, adx));
      yl = yl < ya ? ya : (yl > yb ? yb : yl);
    }
    if ((xa > cw_) != (xb > cw_)) {
      yr = y0 + static_cast<std::int32_t>(floor_muldiv(dx < 0 ? x0 - cw_ : cw_ - x0, dy, adx));
      yr = yr < ya ? ya : (yr > yb ? yb : yr);
    }
    if (xa < 0) {
      piece(0, ya, 0, yl, up);
      ya = yl;
      xa = 0;
    }
    else if (xa > cw_) {
      right();
      ya = yr;
      xa = cw_;
    }
    if (xb < 0) {
      piece(0, yl, 0, yb, up);
      yb = yl;
      xb = 0;
    }
    else if (xb > cw_) {
      right();
      yb = yr;
      xb = cw_;
    }
    piece(xa, ya, xb, yb, up);
  }


  /**
   * End the walk of the shape and paint it
   * \return True if the shape needs to be walked again: begin() is not called again, only the edges are given again
   */
  bool end()
  {
    if (!collect_) {
      // edges of the band are given by the walk
      sweep();
      return next();
    }
    collect_ = false;
    if ((x1_ < x0_) || (y1_ <= y0_) || work_.spent()) {
      return false;
    }
    col_  = x0_ >> 6U;
    cols_ = (x1_ >> 6U) - col_ + 1;
    row_  = y0_ >> 6U;
    end_  = (y1_ + 63) >> 6U;
    // the cells are placed behind the cached edges, without a cache the shape is walked for every band
    const std::size_t width = static_cast<std::size_t>(cols_ + 1) * sizeof(std::uint16_t);
    std::size_t       used  = count_ * sizeof(edge_type);
    if (overflow_ || (size_ - used < width)) {
      overflow_ = true;
      used      = 0U;
    }
    const std::size_t rows = (size_ - used) / width;
    if (rows == 0U) {
      skipped_ = true;
      return false;
    }
    cell_ = reinterpret_cast<std::uint16_t*>(edge_) + used / sizeof(std::uint16_t);
    band_ = rows > static_cast<std::size_t>(CLIP_MAX) ? CLIP_MAX : static_cast<std::int32_t>(rows);
    rows_ = 0;
    (void)next();
    for (std::int32_t i = 0; i < rows_ * (cols_ + 1); ++i) {
      cell_[i] = 0U;
    }
    if (overflow_) {
      return true;
    }
    do {
      for (std::size_t i = 0U; i < count_; ++i) {
        const edge_type& e = edge_[i];
        accumulate(e.x0, e.y0, e.x1, e.y1);
      }
      (void)work_.spend(static_cast<std::uint32_t>(count_));
      sweep();
    } while (next());
    return false;
  }
};


} // namespace detail


} // namespace svg

#endif  // _SVG_H_
