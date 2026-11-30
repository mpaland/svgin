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


} // namespace detail


} // namespace svg

#endif  // _SVG_H_
