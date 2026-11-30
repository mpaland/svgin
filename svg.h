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
 * Add two numbers
 * \param a Number in 16.16 format
 * \param b Number in 16.16 format
 * \return a + b in 16.16 format
 */
inline fix_type fix_add(fix_type a, fix_type b)
{
  return sat(static_cast<std::int64_t>(a) + b);
}


/**
 * Subtract two numbers
 * \param a Number in 16.16 format
 * \param b Number in 16.16 format
 * \return a - b in 16.16 format
 */
inline fix_type fix_sub(fix_type a, fix_type b)
{
  return sat(static_cast<std::int64_t>(a) - b);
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
 * Integer square root of a 64 bit value
 * \param value Value
 * \return Square root, may be one too low
 */
inline std::uint32_t isqrt64(std::uint64_t value)
{
  if (value <= 0xFFFFFFFFU) {
    return isqrt(static_cast<std::uint32_t>(value));
  }
  // the root of the upper 32 bit is an estimation with 16 bit, every Newton step doubles the precision
  const std::uint32_t shift = (bits(value) - 31U) & ~1U;
  std::uint64_t root = static_cast<std::uint64_t>(isqrt(static_cast<std::uint32_t>(value >> shift))) << (shift / 2U);
  root = (root + value / root) >> 1U;
  root = (root + value / root) >> 1U;
  return root > 0xFFFFFFFFU ? 0xFFFFFFFFU : static_cast<std::uint32_t>(root);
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
 * Angle and length of a vector
 * \param x X component, any scale
 * \param y Y component, any scale
 * \param length Length of the vector in the scale of the components, nullptr if not needed
 * \return Binary angle, 0 for the null vector
 */
inline std::uint32_t polar(std::int64_t x, std::int64_t y, std::int64_t* length)
{
  // scale the vector to 28 bit for the best resolution
  const std::uint32_t n = bits(static_cast<std::uint64_t>((x < 0 ? -x : x) | (y < 0 ? -y : y)));
  if (n == 0U) {
    if (length) {
      *length = 0;
    }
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
  if (length) {
    // the vector is rotated to the x axis and scaled by the CORDIC gain
    const std::int64_t len = (static_cast<std::int64_t>(vx) * 0x26DD3B6A) >> 30U;
    *length = n > 28U ? shl(len, n - 28U) : len >> (28U - n);
  }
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
   * Check if a box is hidden: nothing inside of it has an effect on the pixels of the clip, except its winding,
   * so any geometry inside of the box can be replaced by a line between its ends
   * \param x0 Left of the box in 26.6 format
   * \param y0 Top of the box
   * \param x1 Right of the box
   * \param y1 Bottom of the box
   * \return True if the box is hidden
   */
  inline bool hidden(std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1) const
  {
    return (x1 <= ox_) || (x0 >= ox_ + cw_) || (y1 <= oy_) || (y0 >= oy_ + ch_);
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


///////////////////////////////////////////////////////////////////////////////
// M A T R I X
//
// Transformation of the user space (16.16) to the device space (26.6):
//   x' = a * x + c * y + e
//   y' = b * x + d * y + f
// The linear part has 30 significant bits with a common exponent, so small
// and big scale factors keep their precision

typedef struct tag_matrix_type {
  std::int32_t a, b, c, d;    // linear part, the values are a * 2^-shift
  std::int32_t e, f;          // translation in device space, 26.6 format
  std::int32_t shift;         // exponent of the linear part, 0 to 52
} matrix_type;

// device coordinates are limited to this range, so their differences and products are safe
static const std::int32_t DEVICE_MAX = 1L << 27U;


/**
 * Limit a device coordinate
 * \param value Coordinate in 26.6 format
 * \return Coordinate in the range -DEVICE_MAX to DEVICE_MAX
 */
inline std::int32_t device(std::int64_t value)
{
  return static_cast<std::int32_t>(value > DEVICE_MAX ? DEVICE_MAX : (value < -DEVICE_MAX ? -DEVICE_MAX : value));
}


/**
 * Set the identity: one user unit is one pixel
 * \param m Matrix
 */
inline void matrix_identity(matrix_type& m)
{
  m.a = m.d = UNIT;
  m.b = m.c = 0;
  m.e = m.f = 0;
  m.shift = 30;
}


/**
 * Transform a vector by the linear part
 * \param m Matrix
 * \param x X component in 16.16 format
 * \param y Y component in 16.16 format
 * \param ox X component in device space, 26.6 format, not limited
 * \param oy Y component in device space
 */
inline void matrix_linear(const matrix_type& m, fix_type x, fix_type y, std::int64_t& ox, std::int64_t& oy)
{
  // 16.16 to 26.6 are 10 bits
  const std::uint32_t s = static_cast<std::uint32_t>(m.shift) + 10U;
  const std::int64_t  h = 1LL << (s - 1U);
  ox = (static_cast<std::int64_t>(m.a) * x + static_cast<std::int64_t>(m.c) * y + h) >> s;
  oy = (static_cast<std::int64_t>(m.b) * x + static_cast<std::int64_t>(m.d) * y + h) >> s;
}


/**
 * Transform a vector, the translation is not applied
 * \param m Matrix
 * \param x X component in 16.16 format
 * \param y Y component in 16.16 format
 * \return Vector in device space, 26.6 format
 */
inline point_type matrix_vector(const matrix_type& m, fix_type x, fix_type y)
{
  std::int64_t ox, oy;
  matrix_linear(m, x, y, ox, oy);
  const point_type p = { device(ox), device(oy) };
  return p;
}


/**
 * Transform a point
 * \param m Matrix
 * \param x X coordinate in 16.16 format
 * \param y Y coordinate in 16.16 format
 * \return Point in device space, 26.6 format
 */
inline point_type matrix_map(const matrix_type& m, fix_type x, fix_type y)
{
  std::int64_t ox, oy;
  matrix_linear(m, x, y, ox, oy);
  const point_type p = { device(ox + m.e), device(oy + m.f) };
  return p;
}


/**
 * Translate: m = m * translate(x, y)
 * \param m Matrix
 * \param x X translation in 16.16 format
 * \param y Y translation in 16.16 format
 */
inline void matrix_translate(matrix_type& m, fix_type x, fix_type y)
{
  std::int64_t ox, oy;
  matrix_linear(m, x, y, ox, oy);
  m.e = sat(m.e + ox);
  m.f = sat(m.f + oy);
}


/**
 * Get the determinant of the linear part
 * \param m Matrix
 * \return Determinant of the mantissas, 0 if the matrix is singular. The sign is negative if the matrix mirrors
 */
inline std::int64_t matrix_det(const matrix_type& m)
{
  return static_cast<std::int64_t>(m.a) * m.d - static_cast<std::int64_t>(m.b) * m.c;
}


/**
 * Multiply a matrix with a transformation: m = m * t, t is applied first
 * \param m Matrix
 * \param a Linear part of t, the values are a * 2^-shift
 * \param b Linear part of t
 * \param c Linear part of t
 * \param d Linear part of t
 * \param shift Exponent of the linear part of t, 0 to 30
 * \param e Translation of t in user space, 16.16 format
 * \param f Translation of t in user space, 16.16 format
 */
inline void matrix_multiply(matrix_type& m, std::int32_t a, std::int32_t b, std::int32_t c, std::int32_t d, std::int32_t shift,
                            fix_type e, fix_type f)
{
  // the translation of t is a vector of the old user space
  matrix_translate(m, e, f);

  std::int64_t v[4] = { static_cast<std::int64_t>(m.a) * a + static_cast<std::int64_t>(m.c) * b,
                        static_cast<std::int64_t>(m.b) * a + static_cast<std::int64_t>(m.d) * b,
                        static_cast<std::int64_t>(m.a) * c + static_cast<std::int64_t>(m.c) * d,
                        static_cast<std::int64_t>(m.b) * c + static_cast<std::int64_t>(m.d) * d };
  std::uint64_t mag = 0U;
  for (std::uint32_t i = 0U; i < 4U; ++i) {
    mag |= static_cast<std::uint64_t>(v[i] < 0 ? -v[i] : v[i]);
  }
  // normalize the mantissas to 30 bit
  const std::int32_t n = static_cast<std::int32_t>(bits(mag));
  std::int32_t sh = n - 30;                   // shift right of the products
  std::int32_t s  = m.shift + shift - sh;     // exponent of the mantissas
  if (s > 52) {
    // tiny values lose their bits
    sh += s - 52;
    s   = 52;
  }
  for (std::uint32_t i = 0U; i < 4U; ++i) {
    if (s < 0) {
      // huge values saturate
      v[i] = v[i] > 0 ? UNIT : (v[i] < 0 ? -UNIT : 0);
    }
    else if (sh >= 0) {
      v[i] = sh < 63 ? v[i] >> static_cast<std::uint32_t>(sh) : 0;
    }
    else {
      v[i] = shl(v[i], static_cast<std::uint32_t>(-sh));
    }
  }
  m.a = static_cast<std::int32_t>(v[0]);
  m.b = static_cast<std::int32_t>(v[1]);
  m.c = static_cast<std::int32_t>(v[2]);
  m.d = static_cast<std::int32_t>(v[3]);
  m.shift = s < 0 ? 0 : (n ? s : 30);
}


/**
 * Scale: m = m * scale(x, y)
 * \param m Matrix
 * \param x X scale in 16.16 format
 * \param y Y scale in 16.16 format
 */
inline void matrix_scale(matrix_type& m, fix_type x, fix_type y)
{
  matrix_multiply(m, x, 0, 0, y, 16, 0, 0);
}


/**
 * Rotate: m = m * rotate(angle)
 * \param m Matrix
 * \param a Binary angle
 */
inline void matrix_rotate(matrix_type& m, std::uint32_t a)
{
  std::int32_t s, c;
  sincos(a, s, c);
  matrix_multiply(m, c, s, -s, c, 30, 0, 0);
}


/**
 * Skew: m = m * skewX(angle) or m * skewY(angle)
 * \param m Matrix
 * \param a Binary angle
 * \param y True for skewY, false for skewX
 */
inline void matrix_skew(matrix_type& m, std::uint32_t a, bool y)
{
  std::int32_t s, c;
  sincos(a, s, c);
  // tangent in 16.16 format, saturated at 90 degree
  const fix_type t = c ? sat(shl(s, 16U) / c) : (s < 0 ? -FIX_MAX : FIX_MAX);
  matrix_multiply(m, FIX_ONE, y ? t : 0, y ? 0 : t, FIX_ONE, 16, 0, 0);
}


///////////////////////////////////////////////////////////////////////////////
// T R A C E R
//
// Traces the geometry of a shape: lines, curves and arcs in user space become
// the edges of the fill or of the stroke outline in device space.
// Curves are flattened by forward differences, arcs by a rotating unit vector,
// both without recursion and with a number of steps out of the device size

class tracer
{
  raster&     ras_;       // rasterizer which takes the edges
  matrix_type m_;         // user space to device space
  point_type  first_;     // first point of the subpath in device space
  point_type  cur_;       // actual point in device space
  point_type  sfirst_;    // first point of the subpath in stroke space
  point_type  scur_;      // actual point in stroke space
  bool        device_;    // the stroke space is the device space: fills and non scaling strokes
  bool        sub_;       // a subpath is open


  /**
   * Get a point of the stroke space
   * \param x X coordinate in user space
   * \param y Y coordinate in user space
   * \return Point in stroke space
   */
  inline point_type space(fix_type x, fix_type y) const
  {
    const point_type p = { x, y };
    return device_ ? matrix_map(m_, x, y) : p;
  }


  /**
   * Get a vector of the stroke space
   * \param x X component in user space
   * \param y Y component in user space
   * \return Vector in stroke space
   */
  inline point_type vector(fix_type x, fix_type y) const
  {
    const point_type p = { x, y };
    return device_ ? matrix_vector(m_, x, y) : p;
  }


  /**
   * Get the size of a vector of the stroke space in device space
   * \param v Vector in stroke space
   * \return Upper bound of the length in 26.6 format
   */
  inline std::int32_t size(const point_type& v) const
  {
    const point_type d = device_ ? v : matrix_vector(m_, v.x, v.y);
    return abs32(d.x) + abs32(d.y);
  }


  /**
   * Take the next vertex of the subpath
   * \param s Vertex in stroke space
   * \param dx Direction of the segment to the vertex in stroke space, any scale
   * \param dy Direction of the segment
   * \param smooth True if the vertex is inside of a curve, false if it is a corner of the path
   */
  void vertex(const point_type& s, std::int64_t dx, std::int64_t dy, bool smooth)
  {
    (void)dx; (void)dy; (void)smooth;
    const point_type p = device_ ? s : matrix_map(m_, s.x, s.y);
    sub_ = true;
    ras_.edge(cur_, p);
    cur_  = p;
    scur_ = s;
  }


  /**
   * Finish the subpath
   * \param closed True if the subpath is closed by the path, false if it is open
   */
  void finish(bool closed)
  {
    (void)closed;
    if (sub_) {
      // a fill is always closed
      ras_.edge(cur_, first_);
    }
    // the next subpath starts at the first point, if it has no own
    cur_  = first_;
    scur_ = sfirst_;
    sub_  = false;
  }


  /**
   * Trace a cubic bezier curve from the actual point
   * \param p1 First control point in stroke space
   * \param p2 Second control point in stroke space
   * \param p3 End point in stroke space
   */
  void curve(const point_type& p1, const point_type& p2, const point_type& p3)
  {
    const point_type p0 = scur_;
    // second differences of the control points
    const std::int64_t ax = static_cast<std::int64_t>(p0.x) - 2 * static_cast<std::int64_t>(p1.x) + p2.x;
    const std::int64_t ay = static_cast<std::int64_t>(p0.y) - 2 * static_cast<std::int64_t>(p1.y) + p2.y;
    const std::int64_t bx = static_cast<std::int64_t>(p1.x) - 2 * static_cast<std::int64_t>(p2.x) + p3.x;
    const std::int64_t by = static_cast<std::int64_t>(p1.y) - 2 * static_cast<std::int64_t>(p2.y) + p3.y;

    // n = 2^k steps, the distance of the chords to the curve is 3/4 * dd / n^2 at most
    std::uint32_t k = 0U;
    if (!hidden(p0, p1, p2, p3)) {
      const point_type a = { sat(ax), sat(ay) };
      const point_type b = { sat(bx), sat(by) };
      const std::int32_t da = size(a);
      const std::int32_t db = size(b);
      k = (bits((3ULL * static_cast<std::uint32_t>(da > db ? da : db)) / (4U * SVG_CFG_FLATNESS)) + 1U) / 2U;
      k = k > 10U ? 10U : k;
    }

    // forward differences with 3 * k fraction bits, they are exact and end exactly at the end point
    const std::int64_t c1x = 3 * (static_cast<std::int64_t>(p1.x) - p0.x);
    const std::int64_t c1y = 3 * (static_cast<std::int64_t>(p1.y) - p0.y);
    const std::int64_t c3x = static_cast<std::int64_t>(p3.x) - p0.x - 3 * (static_cast<std::int64_t>(p2.x) - p1.x);
    const std::int64_t c3y = static_cast<std::int64_t>(p3.y) - p0.y - 3 * (static_cast<std::int64_t>(p2.y) - p1.y);
    std::int64_t d1x = shl(c1x, 2U * k) + shl(3 * ax, k) + c3x;
    std::int64_t d1y = shl(c1y, 2U * k) + shl(3 * ay, k) + c3y;
    std::int64_t d2x = shl(6 * ax, k) + 6 * c3x;
    std::int64_t d2y = shl(6 * ay, k) + 6 * c3y;
    std::int64_t x   = shl(p0.x, 3U * k);
    std::int64_t y   = shl(p0.y, 3U * k);
    const std::int64_t half = (1LL << (3U * k)) >> 1U;
    for (std::uint32_t i = (1U << k) - 1U; i; --i) {
      const std::int64_t dx = d1x, dy = d1y;
      x   += d1x;
      y   += d1y;
      d1x += d2x;
      d1y += d2y;
      d2x += 6 * c3x;
      d2y += 6 * c3y;
      const point_type p = { static_cast<std::int32_t>((x + half) >> (3U * k)), static_cast<std::int32_t>((y + half) >> (3U * k)) };
      vertex(p, dx, dy, true);
    }
    vertex(p3, d1x, d1y, false);
  }


  /**
   * Check if a curve is hidden, so it can be replaced by a line
   * \param p0 Control points in stroke space, the curve is inside of their bounding box
   * \param p1 Control point
   * \param p2 Control point
   * \param p3 Control point
   * \return True if the curve is hidden
   */
  inline bool hidden(const point_type& p0, const point_type& p1, const point_type& p2, const point_type& p3) const
  {
    if (!device_) {
      return false;
    }
    const std::int32_t x0 = p0.x < p1.x ? p0.x : p1.x, x1 = p0.x < p1.x ? p1.x : p0.x;
    const std::int32_t x2 = p2.x < p3.x ? p2.x : p3.x, x3 = p2.x < p3.x ? p3.x : p2.x;
    const std::int32_t y0 = p0.y < p1.y ? p0.y : p1.y, y1 = p0.y < p1.y ? p1.y : p0.y;
    const std::int32_t y2 = p2.y < p3.y ? p2.y : p3.y, y3 = p2.y < p3.y ? p3.y : p2.y;
    return ras_.hidden(x0 < x2 ? x0 : x2, y0 < y2 ? y0 : y2, x1 > x3 ? x1 : x3, y1 > y3 ? y1 : y3);
  }


  /**
   * Trace an elliptical arc from the actual point: center + u * cos(angle) + v * sin(angle)
   * \param c Center in stroke space
   * \param u First axis of the ellipse in stroke space
   * \param v Second axis of the ellipse in stroke space
   * \param start Binary angle of the actual point
   * \param sweep Angle of the arc as binary angle, negative for the other direction
   * \param end End point in stroke space, the arc ends exactly here
   */
  void arc(const point_type& c, const point_type& u, const point_type& v, std::uint32_t start, std::int64_t sweep, const point_type& end)
  {
    const std::int32_t  ru = size(u);
    const std::int32_t  rv = size(v);
    const std::int64_t  n  = arc_steps(static_cast<std::uint64_t>(sweep < 0 ? -sweep : sweep), ru > rv ? ru : rv);
    std::int32_t ss, sc, rs, rc;
    sincos(start, ss, sc);
    sincos(static_cast<std::uint32_t>(sweep / n), rs, rc);
    for (std::int64_t i = n; i; --i) {
      // rotate the unit vector by one step
      const std::int32_t nc = static_cast<std::int32_t>((static_cast<std::int64_t>(sc) * rc - static_cast<std::int64_t>(ss) * rs + (UNIT >> 1U)) >> 30U);
      const std::int32_t ns = static_cast<std::int32_t>((static_cast<std::int64_t>(sc) * rs + static_cast<std::int64_t>(ss) * rc + (UNIT >> 1U)) >> 30U);
      // the chord with all its bits is the direction
      const std::int64_t dx = static_cast<std::int64_t>(u.x) * (nc - sc) + static_cast<std::int64_t>(v.x) * (ns - ss);
      const std::int64_t dy = static_cast<std::int64_t>(u.y) * (nc - sc) + static_cast<std::int64_t>(v.y) * (ns - ss);
      sc = nc;
      ss = ns;
      if (i == 1) {
        vertex(end, dx, dy, false);
      }
      else {
        const point_type p = { sat(c.x + ((static_cast<std::int64_t>(u.x) * sc + static_cast<std::int64_t>(v.x) * ss + (UNIT >> 1U)) >> 30U)),
                               sat(c.y + ((static_cast<std::int64_t>(u.y) * sc + static_cast<std::int64_t>(v.y) * ss + (UNIT >> 1U)) >> 30U)) };
        vertex(p, dx, dy, true);
      }
    }
  }


  /**
   * Trace a quarter of an axis aligned ellipse from the actual point
   * \param cx Center in user space
   * \param cy Center in user space
   * \param rx X radius
   * \param ry Y radius
   * \param start Binary angle of the actual point
   * \param x End point in user space
   * \param y End point in user space
   */
  inline void quarter(fix_type cx, fix_type cy, fix_type rx, fix_type ry, std::uint32_t start, fix_type x, fix_type y)
  {
    arc(space(cx, cy), vector(rx, 0), vector(0, ry), start, 0x40000000LL, space(x, y));
  }

public:

  /**
   * ctor
   * \param ras Rasterizer which takes the edges
   */
  explicit tracer(raster& ras)
    : ras_(ras)
    , m_()
    , first_()
    , cur_()
    , sfirst_()
    , scur_()
    , device_(true)
    , sub_(false)
  { }


  /**
   * Begin the geometry of a fill
   * \param m Matrix of the user space
   */
  void begin(const matrix_type& m)
  {
    m_      = m;
    device_ = true;
    sub_    = false;
    first_  = cur_ = sfirst_ = scur_ = space(0, 0);
  }


  /**
   * End the geometry
   */
  inline void end()
  {
    finish(false);
  }


  /**
   * Begin a new subpath
   * \param x Start point in user space
   * \param y Start point in user space
   */
  void move_to(fix_type x, fix_type y)
  {
    finish(false);
    sfirst_ = scur_ = space(x, y);
    first_  = cur_  = device_ ? scur_ : matrix_map(m_, x, y);
  }


  /**
   * Line from the actual point
   * \param x End point in user space
   * \param y End point in user space
   */
  void line_to(fix_type x, fix_type y)
  {
    const point_type s = space(x, y);
    vertex(s, static_cast<std::int64_t>(s.x) - scur_.x, static_cast<std::int64_t>(s.y) - scur_.y, false);
  }


  /**
   * Cubic bezier curve from the actual point
   * \param x1 First control point in user space
   * \param y1 First control point
   * \param x2 Second control point in user space
   * \param y2 Second control point
   * \param x End point in user space
   * \param y End point
   */
  void cubic_to(fix_type x1, fix_type y1, fix_type x2, fix_type y2, fix_type x, fix_type y)
  {
    curve(space(x1, y1), space(x2, y2), space(x, y));
  }


  /**
   * Quadratic bezier curve from the actual point
   * \param x1 Control point in user space
   * \param y1 Control point
   * \param x End point in user space
   * \param y End point
   */
  void quad_to(fix_type x1, fix_type y1, fix_type x, fix_type y)
  {
    // the same curve as cubic: the control points are at 2/3 of the way to the control point
    const point_type q  = space(x1, y1);
    const point_type p3 = space(x, y);
    const point_type p1 = { static_cast<std::int32_t>((scur_.x + 2 * static_cast<std::int64_t>(q.x) + 1) / 3),
                            static_cast<std::int32_t>((scur_.y + 2 * static_cast<std::int64_t>(q.y) + 1) / 3) };
    const point_type p2 = { static_cast<std::int32_t>((p3.x + 2 * static_cast<std::int64_t>(q.x) + 1) / 3),
                            static_cast<std::int32_t>((p3.y + 2 * static_cast<std::int64_t>(q.y) + 1) / 3) };
    curve(p1, p2, p3);
  }


  /**
   * Elliptical arc of a path
   * \param x0 Actual point in user space
   * \param y0 Actual point
   * \param rx X radius
   * \param ry Y radius
   * \param rotation Rotation of the ellipse as binary angle
   * \param large True for the large arc
   * \param sweep True for the positive angle direction
   * \param x End point in user space
   * \param y End point
   */
  void arc_to(fix_type x0, fix_type y0, fix_type rx, fix_type ry, std::uint32_t rotation, bool large, bool sweep, fix_type x, fix_type y)
  {
#ifdef SVG_SUPPORT_ARC
    rx = abs32(rx);
    ry = abs32(ry);
    if ((x0 == x) && (y0 == y)) {
      // no arc at all
      return;
    }
    if ((rx == 0) || (ry == 0)) {
      line_to(x, y);
      return;
    }
    // half of the chord in the unrotated ellipse
    std::int32_t rs, rc;
    sincos(rotation, rs, rc);
    const std::int64_t hx = (static_cast<std::int64_t>(x0) - x) / 2;
    const std::int64_t hy = (static_cast<std::int64_t>(y0) - y) / 2;
    const std::int64_t px = ( rc * hx + rs * hy) >> 30U;
    const std::int64_t py = (-rs * hx + rc * hy) >> 30U;
    // the ellipse scaled to the unit circle: angle and half length of the chord, 2.30 format
    std::int64_t len;
    const std::uint32_t alpha = polar(shl(px, 30U) / rx, shl(py, 30U) / ry, &len);
    std::int64_t  dist  = 0;              // distance of the center to the chord
    std::uint32_t beta  = 0x40000000U;    // half of the angle of the small arc
    if (len >= UNIT) {
      // the radii are too small for the chord, they are scaled up to an ellipse with the chord as diameter
      const std::int64_t limit = static_cast<std::int64_t>(FIX_MAX) << 30U;
      rx = len > limit / rx ? FIX_MAX : static_cast<fix_type>((rx * len) >> 30U);
      ry = len > limit / ry ? FIX_MAX : static_cast<fix_type>((ry * len) >> 30U);
    }
    else {
      dist = isqrt64(static_cast<std::uint64_t>((1LL << 60U) - len * len));
      beta = polar(dist, len, nullptr);
    }
    // the center is on the left or on the right of the chord
    const bool left = large != sweep;
    std::int32_t as, ac;
    sincos(alpha, as, ac);
    const std::int64_t ux = ((left ? dist : -dist) * as) >> 30U;
    const std::int64_t uy = ((left ? -dist : dist) * ac) >> 30U;
    const std::int64_t ex = (rx * ux) >> 30U;
    const std::int64_t ey = (ry * uy) >> 30U;
    const fix_type cx = sat(((rc * ex - rs * ey) >> 30U) + (static_cast<std::int64_t>(x0) + x) / 2);
    const fix_type cy = sat(((rs * ex + rc * ey) >> 30U) + (static_cast<std::int64_t>(y0) + y) / 2);
    // angles of the start point and of the arc
    const std::uint32_t start = left ? alpha + 0x40000000U - beta : alpha - 0x40000000U + beta;
    std::int64_t angle = left ? 2LL * beta : -2LL * beta;
    if (!sweep && (angle > 0)) {
      angle -= 1LL << 32U;
    }
    else if (sweep && (angle < 0)) {
      angle += 1LL << 32U;
    }
    arc(space(cx, cy),
        vector(static_cast<fix_type>((static_cast<std::int64_t>(rx) * rc) >> 30U), static_cast<fix_type>((static_cast<std::int64_t>(rx) * rs) >> 30U)),
        vector(static_cast<fix_type>((static_cast<std::int64_t>(ry) * -rs) >> 30U), static_cast<fix_type>((static_cast<std::int64_t>(ry) * rc) >> 30U)),
        start, angle, space(x, y));
#else
    (void)x0; (void)y0; (void)rx; (void)ry; (void)rotation; (void)large; (void)sweep;
    line_to(x, y);
#endif
  }


  /**
   * Close the subpath
   */
  inline void close()
  {
    finish(true);
  }


  /**
   * Rectangle with optional round corners as closed subpath
   * \param x Left in user space
   * \param y Top in user space
   * \param w Width, > 0
   * \param h Height, > 0
   * \param rx X radius of the corners, 0 to w / 2
   * \param ry Y radius of the corners, 0 to h / 2
   */
  void rect(fix_type x, fix_type y, fix_type w, fix_type h, fix_type rx, fix_type ry)
  {
    const fix_type r = fix_add(x, w);
    const fix_type b = fix_add(y, h);
    if ((rx <= 0) || (ry <= 0)) {
      move_to(x, y);
      line_to(r, y);
      line_to(r, b);
      line_to(x, b);
    }
    else {
      // the centers of the corners
      const fix_type xl = fix_add(x, rx), xr = fix_sub(r, rx);
      const fix_type yt = fix_add(y, ry), yb = fix_sub(b, ry);
      move_to(xl, y);
      line_to(xr, y);
      quarter(xr, yt, rx, ry, 0xC0000000U, r, yt);
      line_to(r, yb);
      quarter(xr, yb, rx, ry, 0x00000000U, xr, b);
      line_to(xl, b);
      quarter(xl, yb, rx, ry, 0x40000000U, x, yb);
      line_to(x, yt);
      quarter(xl, yt, rx, ry, 0x80000000U, xl, y);
    }
    close();
  }


  /**
   * Ellipse as closed subpath
   * \param cx Center in user space
   * \param cy Center in user space
   * \param rx X radius, > 0
   * \param ry Y radius, > 0
   */
  void ellipse(fix_type cx, fix_type cy, fix_type rx, fix_type ry)
  {
    move_to(fix_add(cx, rx), cy);
    arc(space(cx, cy), vector(rx, 0), vector(0, ry), 0U, 1LL << 32U, sfirst_);
    close();
  }
};


} // namespace detail


} // namespace svg

#endif  // _SVG_H_
