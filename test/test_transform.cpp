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
// \brief svg test suite, transformation matrix
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cmath>

using namespace svg::detail;


namespace {

// number to 16.16
fix_type fx(double v)
{
  return static_cast<fix_type>(std::lround(v * 65536.0));
}

// device coordinate in pixel
double px(std::int32_t v)
{
  return v / 64.0;
}

// matrix in double as reference
struct ref_matrix
{
  double a, b, c, d, e, f;

  ref_matrix() : a(1), b(0), c(0), d(1), e(0), f(0) { }

  void multiply(double ta, double tb, double tc, double td, double te, double tf)
  {
    const ref_matrix m = *this;
    a = m.a * ta + m.c * tb;
    b = m.b * ta + m.d * tb;
    c = m.a * tc + m.c * td;
    d = m.b * tc + m.d * td;
    e = m.a * te + m.c * tf + m.e;
    f = m.b * te + m.d * tf + m.f;
  }
};

} // namespace


TEST_CASE("identity", "[matrix]")
{
  matrix_type m;
  matrix::identity(m);
  const point_type p = matrix::map(m, fx(1.5), fx(-2.25));
  CHECK(p.x == 96);
  CHECK(p.y == -144);
  CHECK(matrix::det(m) > 0);
  const point_type z = matrix::map(m, 0, 0);
  CHECK(z.x == 0);
  CHECK(z.y == 0);
}


TEST_CASE("basic transformations", "[matrix]")
{
  matrix_type m;

  matrix::identity(m);
  matrix::translate(m, fx(10), fx(-5));
  point_type p = matrix::map(m, fx(1), fx(1));
  CHECK(px(p.x) == 11.0);
  CHECK(px(p.y) == -4.0);

  matrix::identity(m);
  matrix::scale(m, fx(2), fx(0.5));
  p = matrix::map(m, fx(3), fx(8));
  CHECK(px(p.x) == 6.0);
  CHECK(px(p.y) == 4.0);

  // 90 degree: x axis to y axis
  matrix::identity(m);
  matrix::rotate(m, angle(fx(90)));
  p = matrix::map(m, fx(100), 0);
  CHECK(std::fabs(px(p.x)) <= 1.0 / 64.0);
  CHECK(std::fabs(px(p.y) - 100.0) <= 1.0 / 64.0);

  // skewX(45): x' = x + y
  matrix::identity(m);
  matrix::skew(m, angle(fx(45)), false);
  p = matrix::map(m, fx(10), fx(20));
  CHECK(std::fabs(px(p.x) - 30.0) <= 1.0 / 64.0);
  CHECK(px(p.y) == 20.0);

  // skewY(45): y' = y + x
  matrix::identity(m);
  matrix::skew(m, angle(fx(45)), true);
  p = matrix::map(m, fx(10), fx(20));
  CHECK(px(p.x) == 10.0);
  CHECK(std::fabs(px(p.y) - 30.0) <= 1.0 / 64.0);
}


TEST_CASE("order of transformations", "[matrix]")
{
  // the last transformation is applied first to the point
  matrix_type m;
  matrix::identity(m);
  matrix::translate(m, fx(10), 0);
  matrix::scale(m, fx(2), fx(2));
  point_type p = matrix::map(m, fx(1), 0);
  CHECK(px(p.x) == 12.0);

  matrix::identity(m);
  matrix::scale(m, fx(2), fx(2));
  matrix::translate(m, fx(10), 0);
  p = matrix::map(m, fx(1), 0);
  CHECK(px(p.x) == 22.0);

  // matrix(a b c d e f)
  matrix::identity(m);
  matrix::multiply(m, fx(1), fx(2), fx(3), fx(4), 16, fx(5), fx(6));
  p = matrix::map(m, fx(1), fx(1));
  CHECK(px(p.x) == 9.0);
  CHECK(px(p.y) == 12.0);
  CHECK(matrix::det(m) < 0);
}


TEST_CASE("precision of small and big scales", "[matrix]")
{
  // a plain 16.16 matrix loses 0.15 pixel here
  matrix_type m;
  matrix::identity(m);
  matrix::scale(m, fx(0.01), fx(0.01));
  matrix::scale(m, fx(100), fx(100));
  point_type p = matrix::map(m, fx(300), fx(300));
  // 0.01 is not exact in 16.16, the product is 0.99945
  CHECK(std::fabs(px(p.x) - 300.0 * (655.0 / 65536.0) * 100.0) <= 1.0 / 64.0);

  // 30 times half and double
  matrix::identity(m);
  for (int i = 0; i < 30; ++i) {
    matrix::scale(m, fx(0.5), fx(0.5));
  }
  for (int i = 0; i < 30; ++i) {
    matrix::scale(m, fx(2), fx(2));
  }
  p = matrix::map(m, fx(1234.5), fx(-4321.25));
  CHECK(px(p.x) == 1234.5);
  CHECK(px(p.y) == -4321.25);

  // a full turn in 1 degree steps
  matrix::identity(m);
  for (int i = 0; i < 360; ++i) {
    matrix::rotate(m, angle(fx(1)));
  }
  p = matrix::map(m, fx(1000), fx(500));
  CHECK(std::fabs(px(p.x) - 1000.0) <= 0.05);
  CHECK(std::fabs(px(p.y) - 500.0) <= 0.05);
}


TEST_CASE("random transformation lists", "[matrix]")
{
  test::random rnd(11U);
  for (int n = 0; n < 2000; ++n) {
    matrix_type m;
    ref_matrix  r;
    matrix::identity(m);
    const int count = rnd.range(1, 6);
    for (int i = 0; i < count; ++i) {
      switch (rnd.range(0, 3)) {
        case 0 : {
          const fix_type x = rnd.range(-200 * 65536, 200 * 65536), y = rnd.range(-200 * 65536, 200 * 65536);
          matrix::translate(m, x, y);
          r.multiply(1, 0, 0, 1, x / 65536.0, y / 65536.0);
          break;
        }
        case 1 : {
          const fix_type x = rnd.range(65536 / 8, 4 * 65536), y = rnd.range(65536 / 8, 4 * 65536);
          matrix::scale(m, x, y);
          r.multiply(x / 65536.0, 0, 0, y / 65536.0, 0, 0);
          break;
        }
        case 2 : {
          const fix_type a = rnd.range(-360 * 65536, 360 * 65536);
          matrix::rotate(m, angle(a));
          const double rad = a / 65536.0 * 3.14159265358979323846 / 180.0;
          r.multiply(std::cos(rad), std::sin(rad), -std::sin(rad), std::cos(rad), 0, 0);
          break;
        }
        default : {
          const fix_type v[6] = { rnd.range(-2 * 65536, 2 * 65536), rnd.range(-2 * 65536, 2 * 65536), rnd.range(-2 * 65536, 2 * 65536),
                                  rnd.range(-2 * 65536, 2 * 65536), rnd.range(-50 * 65536, 50 * 65536), rnd.range(-50 * 65536, 50 * 65536) };
          matrix::multiply(m, v[0], v[1], v[2], v[3], 16, v[4], v[5]);
          r.multiply(v[0] / 65536.0, v[1] / 65536.0, v[2] / 65536.0, v[3] / 65536.0, v[4] / 65536.0, v[5] / 65536.0);
          break;
        }
      }
    }
    const fix_type x = rnd.range(-500 * 65536, 500 * 65536), y = rnd.range(-500 * 65536, 500 * 65536);
    const point_type p = matrix::map(m, x, y);
    const double ex = r.a * (x / 65536.0) + r.c * (y / 65536.0) + r.e;
    const double ey = r.b * (x / 65536.0) + r.d * (y / 65536.0) + r.f;
    if ((std::fabs(ex) < 1.0e6) && (std::fabs(ey) < 1.0e6)) {
      CAPTURE(n, ex, ey, px(p.x), px(p.y));
      // 1/64 pixel resolution of the translation per transformation and the rounding of the result
      CHECK(std::fabs(px(p.x) - ex) <= 0.15 + std::fabs(ex) * 1e-6);
      CHECK(std::fabs(px(p.y) - ey) <= 0.15 + std::fabs(ey) * 1e-6);
    }
    const double det = r.a * r.d - r.b * r.c;
    if (std::fabs(det) > 1e-6) {
      CHECK((matrix::det(m) > 0) == (det > 0));
    }
  }
}


TEST_CASE("extreme values", "[matrix]")
{
  matrix_type m;

  // singular
  matrix::identity(m);
  matrix::scale(m, 0, fx(1));
  CHECK(matrix::det(m) == 0);
  point_type p = matrix::map(m, fx(100), fx(100));
  CHECK(p.x == 0);
  CHECK(px(p.y) == 100.0);

  matrix::identity(m);
  matrix::scale(m, 0, 0);
  CHECK(matrix::det(m) == 0);
  p = matrix::map(m, FIX_MAX, -FIX_MAX);
  CHECK(p.x == 0);
  CHECK(p.y == 0);
  // still usable
  matrix::scale(m, fx(2), fx(2));
  matrix::translate(m, fx(1), fx(1));
  CHECK(matrix::det(m) == 0);

  // huge scales saturate
  matrix::identity(m);
  for (int i = 0; i < 10; ++i) {
    matrix::scale(m, FIX_MAX, FIX_MAX);
    p = matrix::map(m, FIX_MAX, -FIX_MAX);
    CHECK(p.x == DEVICE_MAX);
    CHECK(p.y == -DEVICE_MAX);
    CHECK(m.shift >= 0);
    CHECK(m.shift <= 52);
  }
  matrix::translate(m, FIX_MAX, FIX_MAX);
  matrix::translate(m, FIX_MAX, FIX_MAX);
  CHECK(m.e == FIX_MAX);
  CHECK(m.f == FIX_MAX);

  // tiny scales vanish
  matrix::identity(m);
  for (int i = 0; i < 10; ++i) {
    matrix::scale(m, 1, 1);
    CHECK(m.shift >= 0);
    CHECK(m.shift <= 52);
  }
  p = matrix::map(m, FIX_MAX, FIX_MAX);
  CHECK(p.x == 0);
  CHECK(p.y == 0);

  // the tangent of 90 degree
  matrix::identity(m);
  matrix::skew(m, 0x40000000U, false);
  p = matrix::map(m, 0, fx(1));
  CHECK(abs32(p.x) > 64 * 1000);

  // all coordinates stay in the device range
  test::random rnd(12U);
  for (int n = 0; n < 2000; ++n) {
    matrix::identity(m);
    for (int i = rnd.range(1, 8); i; --i) {
      // a list is initialized in a defined order
      const std::int32_t v[7] = { static_cast<std::int32_t>(rnd.next()) / 2, static_cast<std::int32_t>(rnd.next()) / 2, static_cast<std::int32_t>(rnd.next()) / 2,
                                  static_cast<std::int32_t>(rnd.next()) / 2, rnd.range(0, 30), static_cast<std::int32_t>(rnd.next()) / 2,
                                  static_cast<std::int32_t>(rnd.next()) / 2 };
      matrix::multiply(m, v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
      CHECK(m.shift >= 0);
      CHECK(m.shift <= 52);
      CHECK(abs32(m.a) <= UNIT);
      CHECK(abs32(m.d) <= UNIT);
    }
    const fix_type q[2] = { static_cast<std::int32_t>(rnd.next()) / 2, static_cast<std::int32_t>(rnd.next()) / 2 };
    p = matrix::map(m, q[0], q[1]);
    CHECK(abs32(p.x) <= DEVICE_MAX);
    CHECK(abs32(p.y) <= DEVICE_MAX);
  }
}
