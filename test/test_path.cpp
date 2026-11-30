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
// \brief svg test suite, path data, point lists and transformation lists
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cmath>
#include <functional>

using namespace svg::detail;

typedef std::function<bool(tracer&)> geometry_type;


namespace {

// number to 16.16
fix_type fx(double v)
{
  return static_cast<fix_type>(std::lround(v * 65536.0));
}


// result of a rendering
struct result
{
  std::uint32_t crc;
  double        area;
  bool          valid;
};


// fill a geometry on a canvas of 128 x 128 pixel
result fill(const geometry_type& geometry)
{
  test::canvas cv(128, 128);
  std::vector<std::uint8_t> mem(1U << 18U);
  painter paint(cv);
  budget  work;
  raster  ras(paint, work);
  tracer  tr(ras);
  matrix_type m;
  matrix::identity(m);
  work.set(0xFFFFFFFFU);
  paint.solid(0xFFFFFFFFU);
  const svg::rect_type all = { 0, 0, 128, 128 };
  ras.clip(all);
  ras.memory(mem.data(), mem.size());
  ras.begin(true);
  result r = { 0U, 0.0, true };
  do {
    tr.begin(m);
    r.valid = geometry(tr);
    tr.end();
  } while (ras.end());
  r.crc  = cv.crc();
  r.area = static_cast<double>(cv.alpha_sum()) / 255.0;
  CHECK(cv.outside == 0U);
  return r;
}


// fill path data
result fill_path(const std::string& d)
{
  return fill([&d](tracer& t) {
    const slice_type s = { d.data(), d.data() + d.size() };
    return parse::path(s, t);
  });
}


// fill a list of points as polygon
result fill_points(const std::string& list, bool close = true)
{
  return fill([&list, close](tracer& t) {
    const slice_type s = { list.data(), list.data() + list.size() };
    return parse::points(s, t, close);
  });
}


// apply a transformation list to the identity and transform a point
bool trans(const std::string& text, double x, double y, double& ox, double& oy)
{
  matrix_type m;
  matrix::identity(m);
  const slice_type s = { text.data(), text.data() + text.size() };
  const bool ok = parse::transform(s, m);
  const point_type p = matrix::map(m, fx(x), fx(y));
  ox = p.x / 64.0;
  oy = p.y / 64.0;
  return ok;
}

} // namespace


TEST_CASE("path commands", "[path]")
{
  // the reference: a triangle
  const result ref = fill([](tracer& t) {
    t.move_to(fx(10), fx(10));
    t.line_to(fx(100), fx(10));
    t.line_to(fx(100), fx(80));
    t.close();
    return true;
  });
  CHECK(std::fabs(ref.area - 3150.0) < 1.0);

  static const char* same[] = {
    "M10 10 L100 10 L100 80 Z",
    "M10,10L100,10L100,80Z",
    "M 10 10 L 100 10 L 100 80 z",
    "M10 10 100 10 100 80",               // more coordinates behind a move are lines
    "M10 10 L100 10 100 80z",             // a command is repeated
    "m10 10 l90 0 l0 70 z",               // relative
    "m10 10 90 0 0 70",
    "M10 10 H100 V80 Z",
    "M10 10 h90 v70 z",
    "M10 10 H50 100 V40 80 Z",
    "  M10\t10\r\nL100,10 , 100 , 80  Z  ",
    "M1e1 1.0E1 L100.0 +10 L.1e3 80. Z",
    "M10-10 M10 10 L100 10 L100 80 Z",
    "M10 10L100 10 100 80ZM10 10",        // a single move at the end
  };
  for (std::size_t i = 0U; i < sizeof(same) / sizeof(same[0]); ++i) {
    const result r = fill_path(same[i]);
    CAPTURE(same[i]);
    CHECK(r.valid);
    CHECK(r.crc == ref.crc);
  }
}


TEST_CASE("path subpaths", "[path]")
{
  // a move without a close starts a new subpath, a fill closes both
  CHECK(fill_path("M10 10 H50 V50 H10 M60 60 H100 V100 H60").area == 3200.0);
  CHECK(fill_path("M10 10 h40 v40 h-40 z m50 50 h40 v40 h-40 z").area == 3200.0);
  // a relative move behind a close is relative to the start of the closed subpath
  CHECK(fill_path("M10 10 h40 v40 h-40 z m50 50 h40 v40 h-40 z").crc == fill_path("M10 10 H50 V50 H10 Z M60 60 H100 V100 H60 Z").crc);
  // a line behind a close starts at the start of the closed subpath
  CHECK(fill_path("M10 10 H50 V50 Z L50 50 L10 50").area == 1600.0);
  // a hole with the even-odd rule
  CHECK(fill_path("M10 10 H110 V110 H10 Z M40 40 H80 V80 H40 Z").area == 10000.0 - 1600.0);
}


TEST_CASE("path curves", "[path]")
{
  const result cubic = fill([](tracer& t) {
    t.move_to(fx(10), fx(100));
    t.cubic_to(fx(10), fx(20), fx(110), fx(20), fx(110), fx(100));
    t.close();
    return true;
  });
  CHECK(fill_path("M10 100 C10 20 110 20 110 100 Z").crc == cubic.crc);
  CHECK(fill_path("M10 100 c0 -80 100 -80 100 0 z").crc == cubic.crc);
  CHECK(fill_path("M10,100C10,20,110,20,110,100z").crc == cubic.crc);

  // smooth curve: the first control point is the reflection of the last one
  const result smooth = fill([](tracer& t) {
    t.move_to(fx(10), fx(64));
    t.cubic_to(fx(10), fx(20), fx(60), fx(20), fx(60), fx(64));
    t.cubic_to(fx(60), fx(108), fx(110), fx(108), fx(110), fx(64));
    t.close();
    return true;
  });
  CHECK(fill_path("M10 64 C10 20 60 20 60 64 S110 108 110 64 Z").crc == smooth.crc);
  CHECK(fill_path("M10 64 c0 -44 50 -44 50 0 s50 44 50 0 z").crc == smooth.crc);
  // without a curve before, the first control point is the actual point
  CHECK(fill_path("M10 64 S60 20 60 64 Z").crc == fill_path("M10 64 C10 64 60 20 60 64 Z").crc);
  CHECK(fill_path("M10 64 L20 64 S60 20 60 64 Z").crc == fill_path("M10 64 L20 64 C20 64 60 20 60 64 Z").crc);
  CHECK(fill_path("M10 64 Q20 20 30 64 S60 20 60 64 Z").crc == fill_path("M10 64 Q20 20 30 64 C30 64 60 20 60 64 Z").crc);

  // quadratic curves
  const result quad = fill([](tracer& t) {
    t.move_to(fx(10), fx(100));
    t.quad_to(fx(60), fx(0), fx(110), fx(100));
    t.close();
    return true;
  });
  CHECK(fill_path("M10 100 Q60 0 110 100 Z").crc == quad.crc);
  CHECK(fill_path("M10 100 q50 -100 100 0 z").crc == quad.crc);
  const result smooth_quad = fill([](tracer& t) {
    t.move_to(fx(10), fx(64));
    t.quad_to(fx(35), fx(14), fx(60), fx(64));
    t.quad_to(fx(85), fx(114), fx(110), fx(64));
    t.close();
    return true;
  });
  CHECK(fill_path("M10 64 Q35 14 60 64 T110 64 Z").crc == smooth_quad.crc);
  CHECK(fill_path("M10 64 q25 -50 50 0 t50 0 z").crc == smooth_quad.crc);
  CHECK(std::fabs(fill_path("M10 64 T60 20 L60 64 Z").area - fill_path("M10 64 L60 20 L60 64 Z").area) < 1.0);
  CHECK(fill_path("M10 64 C10 20 60 20 60 64 T110 64 110 100 Z").crc == fill_path("M10 64 C10 20 60 20 60 64 L110 64 Q160 64 110 100 Z").crc);
}


TEST_CASE("path arcs", "[path]")
{
  const result arc = fill([](tracer& t) {
    t.move_to(fx(24), fx(64));
    t.arc_to(fx(24), fx(64), fx(40), fx(30), angle(fx(20)), true, false, fx(104), fx(64));
    t.close();
    return true;
  });
  CHECK(fill_path("M24 64 A40 30 20 1 0 104 64 Z").crc == arc.crc);
  CHECK(fill_path("M24 64 a40 30 20 1 0 80 0 z").crc == arc.crc);
  CHECK(fill_path("M24,64A40,30,20,1,0,104,64Z").crc == arc.crc);
  // the flags need no separators
  CHECK(fill_path("M24 64 A40 30 20 10 104 64 Z").crc == arc.crc);
  CHECK(fill_path("M24 64 A40 30 20 10104 64 Z").crc == arc.crc);
  CHECK(fill_path("M24 64a40 30 20 1080 0z").crc == arc.crc);

  // a circle of two arcs
  const result circle = fill_path("M24 64 A40 40 0 1 1 104 64 A40 40 0 1 1 24 64 Z");
  CHECK(std::fabs(circle.area - 3.14159265 * 1600.0) < 60.0);
  CHECK(fill_path("M24 64 a40 40 0 1 1 80 0 40 40 0 1 1 -80 0").crc == circle.crc);

  // a flag has to be 0 or 1
  CHECK_FALSE(fill_path("M24 64 A40 30 20 2 0 104 64 Z").valid);
  CHECK_FALSE(fill_path("M24 64 A40 30 20 1 0.5 104 64 Z").valid);
  CHECK_FALSE(fill_path("M24 64 A40 30 20 1 0 104").valid);
}


TEST_CASE("path errors", "[path]")
{
  // an invalid path is rendered up to the error
  const result triangle = fill_path("M10 10 L100 10 L100 80");
  static const char* partial[] = {
    "M10 10 L100 10 L100 80 L",
    "M10 10 L100 10 L100 80 L5",
    "M10 10 L100 10 L100 80 X 1 2",
    "M10 10 L100 10 L100 80 L 5 #",
    "M10 10 L100 10 L100 80 C 1 2 3 4 5",
    "M10 10 L100 10 L100 80 Z 5 5",
    "M10 10 L100 10 L100 80 A 1 1 0 3 0 50 50",
    "M10 10 L100 10 L100 80 Q",
    "M10 10 L100 10 L100 80 H",
    "M10 10 L100 10 L100 80 M 5",
  };
  for (std::size_t i = 0U; i < sizeof(partial) / sizeof(partial[0]); ++i) {
    const result r = fill_path(partial[i]);
    CAPTURE(partial[i]);
    CHECK_FALSE(r.valid);
    CHECK(r.crc == triangle.crc);
  }
  // nothing to render
  static const char* nothing[] = { "", "   ", "L10 10", "10 10", "Z", "x", "M", "M10", "M10 a", ",", "M 1e", "#", "\x01\xff" };
  for (std::size_t i = 0U; i < sizeof(nothing) / sizeof(nothing[0]); ++i) {
    const result r = fill_path(nothing[i]);
    CAPTURE(i);
    CHECK(r.area == 0.0);
  }
  CHECK(fill_path("").valid);
  CHECK(fill_path("  ").valid);
  CHECK_FALSE(fill_path("L10 10").valid);
  CHECK_FALSE(fill_path("M").valid);

  // huge and odd numbers must not crash
  (void)fill_path("M1e99 -1e99 L-1e99 1e99 C 99999 99999 -99999 -99999 1e30 1e-30 A 1e9 1e-9 1e9 1 1 0 0 Z");
  (void)fill_path("M0 0 l32767 32767 l32767 32767 l32767 32767 h-99999 v-99999 z");
  (void)fill_path("M0 0 a1 1 0 0 0 0 0 a0 0 0 0 0 5 5 a1e-9 1e-9 0 1 1 100 100");
  (void)fill_path("M5 5 T 9 9 T 1e9 1e9 S 1 1 -1e9 -1e9");
}


TEST_CASE("path with random characters", "[path]")
{
  // any input ends
  test::random rnd(31U);
  static const char alphabet[] = "MmLlHhVvCcSsQqTtAaZz0123456789 ,.-+eE#x";
  for (int n = 0; n < 3000; ++n) {
    std::string d = "M10 10";
    const int len = rnd.range(0, 60);
    for (int i = 0; i < len; ++i) {
      d += alphabet[rnd.range(0, static_cast<std::int32_t>(sizeof(alphabet)) - 2)];
    }
    (void)fill_path(d);
  }
  SUCCEED();
}


TEST_CASE("point lists", "[path]")
{
  const result triangle = fill_path("M10 10 L100 10 L100 80 Z");
  CHECK(fill_points("10,10 100,10 100,80").crc == triangle.crc);
  CHECK(fill_points("10 10 100 10 100 80").crc == triangle.crc);
  CHECK(fill_points(" 10,10,100,10,100,80 ").crc == triangle.crc);
  CHECK(fill_points("10,10\n100,10\t100,80", false).crc == triangle.crc);
  CHECK(fill_points("1e1,10 100-10 100,80").area != triangle.area);
  CHECK(fill_points("").valid);
  CHECK(fill_points("").area == 0.0);
  CHECK(fill_points("10,10").area == 0.0);
  // an odd number of coordinates is an error, the list is rendered up to it
  const result odd = fill_points("10,10 100,10 100,80 50");
  CHECK_FALSE(odd.valid);
  CHECK(fill_points("10,10 100,10 x").valid == false);
  CHECK(fill_points("10,10 100,10 100,80 x").area == triangle.area);
}


TEST_CASE("transformation lists", "[matrix]")
{
  double x = 0, y = 0;
  CHECK(trans("", 3, 4, x, y));
  CHECK(x == 3.0);
  CHECK(y == 4.0);
  CHECK(trans("translate(10,20)", 3, 4, x, y));
  CHECK(x == 13.0);
  CHECK(y == 24.0);
  CHECK(trans("translate(10)", 3, 4, x, y));
  CHECK(x == 13.0);
  CHECK(y == 4.0);
  CHECK(trans("scale(2)", 3, 4, x, y));
  CHECK(x == 6.0);
  CHECK(y == 8.0);
  CHECK(trans("scale(2 -3)", 3, 4, x, y));
  CHECK(x == 6.0);
  CHECK(y == -12.0);
  CHECK(trans("rotate(90)", 3, 4, x, y));
  CHECK(std::fabs(x + 4.0) < 0.02);
  CHECK(std::fabs(y - 3.0) < 0.02);
  // rotation around a point
  CHECK(trans("rotate(90, 10, 10)", 20, 10, x, y));
  CHECK(std::fabs(x - 10.0) < 0.02);
  CHECK(std::fabs(y - 20.0) < 0.02);
  CHECK(trans("skewX(45)", 3, 4, x, y));
  CHECK(std::fabs(x - 7.0) < 0.02);
  CHECK(y == 4.0);
  CHECK(trans("skewY(45)", 3, 4, x, y));
  CHECK(x == 3.0);
  CHECK(std::fabs(y - 7.0) < 0.02);
  CHECK(trans("matrix(1 2 3 4 5 6)", 1, 1, x, y));
  CHECK(x == 9.0);
  CHECK(y == 12.0);

  // lists are applied from the right to the left to a point
  CHECK(trans("translate(10,0) scale(2)", 1, 1, x, y));
  CHECK(x == 12.0);
  CHECK(trans("scale(2) translate(10,0)", 1, 1, x, y));
  CHECK(x == 22.0);
  CHECK(trans("  translate( 10 , 0 ) , scale(2)\n,translate(1,1)  ", 1, 1, x, y));
  CHECK(x == 14.0);
  CHECK(y == 4.0);
  CHECK(trans("translate(10,0)scale(2)", 1, 1, x, y));
  CHECK(x == 12.0);
  CHECK(trans("translate (10,0)", 1, 1, x, y));
  CHECK(x == 11.0);

  // an invalid list does not change the matrix
  static const char* invalid[] = {
    "translate", "translate(", "translate(1,2", "translate()", "translate(1,2,3)", "scale()", "scale(1,2,3)", "rotate(1,2)",
    "rotate()", "skewX()", "skewX(1,2)", "matrix(1,2,3,4,5)", "matrix(1,2,3,4,5,6,7)", "foo(1)", "(1)", "translate(1) x",
    "translate(a)", "ref(svg)", "scale(2) bar(1)", "Translate(1)", "skewx(1)", "1 2 3", ")", "translate(1))"
  };
  for (std::size_t i = 0U; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
    CAPTURE(invalid[i]);
    CHECK_FALSE(trans(invalid[i], 3, 4, x, y));
    CHECK(x == 3.0);
    CHECK(y == 4.0);
  }
}
