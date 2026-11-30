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
// \brief svg test suite, fixed point and CORDIC functions
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cmath>

using namespace svg::detail;

static const double PI = 3.14159265358979323846;


TEST_CASE("saturation and shift", "[fixed]")
{
  CHECK(sat(0) == 0);
  CHECK(sat(12345) == 12345);
  CHECK(sat(-12345) == -12345);
  CHECK(sat(0x7FFFFFFFLL) == 0x7FFFFFFF);
  CHECK(sat(0x80000000LL) == 0x7FFFFFFF);
  CHECK(sat(-0x80000000LL) == -0x7FFFFFFF);
  CHECK(sat(INT64_MAX) == 0x7FFFFFFF);
  CHECK(sat(INT64_MIN) == -0x7FFFFFFF);

  CHECK(shl(1, 4U) == 16);
  CHECK(shl(-1, 4U) == -16);
  CHECK(shl(-3, 16U) == -196608);

  CHECK(abs32(5) == 5);
  CHECK(abs32(-5) == 5);
  CHECK(abs32(-0x7FFFFFFF) == 0x7FFFFFFF);
}


TEST_CASE("multiply and divide", "[fixed]")
{
  CHECK(fix_mul(FIX_ONE, FIX_ONE) == FIX_ONE);
  CHECK(fix_mul(2 * FIX_ONE, 3 * FIX_ONE) == 6 * FIX_ONE);
  CHECK(fix_mul(-2 * FIX_ONE, 3 * FIX_ONE) == -6 * FIX_ONE);
  CHECK(fix_mul(FIX_ONE / 2, FIX_ONE / 2) == FIX_ONE / 4);
  CHECK(fix_mul(FIX_MAX, FIX_MAX) == FIX_MAX);
  CHECK(fix_mul(-FIX_MAX, FIX_MAX) == -FIX_MAX);
  CHECK(fix_mul(0, FIX_MAX) == 0);

  CHECK(fix_div(6 * FIX_ONE, 3 * FIX_ONE) == 2 * FIX_ONE);
  CHECK(fix_div(-6 * FIX_ONE, 3 * FIX_ONE) == -2 * FIX_ONE);
  CHECK(fix_div(FIX_ONE, 4 * FIX_ONE) == FIX_ONE / 4);
  CHECK(fix_div(FIX_ONE, 0) == FIX_MAX);
  CHECK(fix_div(-FIX_ONE, 0) == -FIX_MAX);
  CHECK(fix_div(FIX_MAX, 1) == FIX_MAX);
  CHECK(fix_div(-FIX_MAX, 1) == -FIX_MAX);
}


TEST_CASE("bits, isqrt and muldiv", "[fixed]")
{
  CHECK(bits(0U) == 0U);
  CHECK(bits(1U) == 1U);
  CHECK(bits(255U) == 8U);
  CHECK(bits(256U) == 9U);
  CHECK(bits(0x80000000ULL) == 32U);
  CHECK(bits(0xFFFFFFFFFFFFFFFFULL) == 64U);

  CHECK(isqrt(0U) == 0U);
  CHECK(isqrt(1U) == 1U);
  CHECK(isqrt(3U) == 1U);
  CHECK(isqrt(4U) == 2U);
  CHECK(isqrt(99U) == 9U);
  CHECK(isqrt(100U) == 10U);
  CHECK(isqrt(0xFFFFFFFFU) == 65535U);
  test::random rnd(4711U);
  for (int i = 0; i < 10000; ++i) {
    const std::uint32_t v = rnd.next();
    const std::uint64_t r = isqrt(v);
    CHECK(r * r <= v);
    CHECK((r + 1U) * (r + 1U) > v);
  }

  CHECK(math::isqrt64(0U) == 0U);
  CHECK(math::isqrt64(1000000ULL * 1000000ULL) == 1000000U);
  CHECK(math::isqrt64(0xFFFFFFFFFFFFFFFFULL) == 0xFFFFFFFFU);
  for (int i = 0; i < 10000; ++i) {
    const std::uint32_t w[3] = { rnd.next(), rnd.next(), rnd.next() % 40U };
    const std::uint64_t v = ((static_cast<std::uint64_t>(w[0]) << 32U) | w[1]) >> w[2];
    const std::uint64_t r = math::isqrt64(v);
    // one too low at most
    CHECK(r * r <= v);
    CHECK((r + 2U) * (r + 2U) > v);
  }

  CHECK(floor_muldiv(7, 3, 2) == 10);
  CHECK(floor_muldiv(7, -3, 2) == -11);
  CHECK(floor_muldiv(-7, 3, 2) == -11);
  CHECK(floor_muldiv(6, -3, 2) == -9);
  CHECK(floor_muldiv(0x10000000, 0x10000000, 0x10000000) == 0x10000000);
}


TEST_CASE("angle conversion", "[cordic]")
{
  CHECK(angle(0) == 0U);
  CHECK(angle(90 * FIX_ONE) == 0x40000000U - 1U);     // rounded down
  CHECK(angle(-90 * FIX_ONE) == 0xC0000000U);
  CHECK(angle(180 * FIX_ONE) == 0x80000000U - 1U);
  // more than a turn wraps
  CHECK(angle(450 * FIX_ONE) - angle(90 * FIX_ONE) <= 4U);
}


TEST_CASE("sine and cosine", "[cordic]")
{
  // every 0.37 degree of two turns
  for (int i = -1000; i <= 1000; ++i) {
    const double  degree = i * 0.37;
    std::int32_t  s, c;
    math::sincos(angle(static_cast<fix_type>(std::lround(degree * 65536.0))), s, c);
    const double es = std::sin(degree * PI / 180.0);
    const double ec = std::cos(degree * PI / 180.0);
    // the angle has a resolution of 2^-16 degree, the CORDIC of 2^-28
    CHECK(std::fabs(s / 1073741824.0 - es) < 4e-7);
    CHECK(std::fabs(c / 1073741824.0 - ec) < 4e-7);
  }

  std::int32_t s, c;
  math::sincos(0U, s, c);
  CHECK(std::abs(c - UNIT) <= 16);
  CHECK(std::abs(s) <= 16);
  math::sincos(0x40000000U, s, c);
  CHECK(std::abs(s - UNIT) <= 16);
  CHECK(std::abs(c) <= 16);
  math::sincos(0x80000000U, s, c);
  CHECK(std::abs(c + UNIT) <= 16);
  CHECK(std::abs(s) <= 16);
  math::sincos(0xC0000000U, s, c);
  CHECK(std::abs(s + UNIT) <= 16);
  CHECK(std::abs(c) <= 16);
}


TEST_CASE("arcus tangent", "[cordic]")
{
  CHECK(math::polar(0, 0, nullptr) == 0U);
  for (int i = -500; i <= 500; ++i) {
    const double a = i * 0.0125;     // radiant, more than a turn
    for (int scale = 0; scale < 3; ++scale) {
      // small, medium and huge vectors
      const double       len = scale == 0 ? 37.0 : (scale == 1 ? 1.0e6 : 3.0e17);
      const std::int64_t x   = static_cast<std::int64_t>(std::llround(std::cos(a) * len));
      const std::int64_t y   = static_cast<std::int64_t>(std::llround(std::sin(a) * len));
      if ((x == 0) && (y == 0)) {
        continue;
      }
      const double expected = std::atan2(static_cast<double>(y), static_cast<double>(x));
      std::int64_t length   = 0;
      double       result   = math::polar(x, y, &length) * (2.0 * PI / 4294967296.0);
      CHECK(std::fabs(static_cast<double>(length) - std::sqrt(static_cast<double>(x) * static_cast<double>(x) + static_cast<double>(y) * static_cast<double>(y))) <= 1.0 + len * 2e-7);
      if (result > PI) {
        result -= 2.0 * PI;
      }
      double diff = std::fabs(result - expected);
      if (diff > PI) {
        diff = 2.0 * PI - diff;
      }
      CHECK(diff < 1e-6);
    }
  }
}


TEST_CASE("arc steps", "[cordic]")
{
  const std::uint64_t turn = 0x100000000ULL;
  // at least one chord per quarter
  CHECK(math::arc_steps(turn, 1) == 4U);
  CHECK(math::arc_steps(turn / 4U, 1) == 1U);
  CHECK(math::arc_steps(1U, 64) == 1U);
  // the sagitta of every chord is within the flatness
  for (int radius = 1; radius <= 2000; radius += 13) {
    const std::uint32_t n     = math::arc_steps(turn, radius * 64);
    const double        delta = 2.0 * PI / n;
    const double        error = radius * (1.0 - std::cos(delta / 2.0));
    if (n < 255U) {
      CHECK(error <= SVG_CFG_FLATNESS / 64.0);
    }
    CHECK(n >= 4U);
  }
  // huge values saturate
  CHECK(math::arc_steps(turn * 3U, 0x7FFFFFFF) == 255U);
  CHECK(math::arc_steps(turn, -5) >= 1U);
}
