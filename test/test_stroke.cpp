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
// \brief svg test suite, strokes: joins, caps and dashes
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cmath>
#include <functional>

#ifdef SVG_SUPPORT_STROKE

using namespace svg::detail;

static const double PI = 3.14159265358979323846;

typedef std::function<void(tracer&)>        geometry_type;
typedef std::function<bool(double, double)> inside_type;


namespace {

// number to 16.16
fix_type fx(double v)
{
  return static_cast<fix_type>(std::lround(v * 65536.0));
}


// parameters of a stroke
stroke_type pen(double width, int cap = cap_butt, int join = join_miter, double miter = 4.0)
{
  stroke_type s = stroke_type();
  s.width = fx(width);
  s.miter = fx(miter);
  s.cap   = static_cast<std::uint8_t>(cap);
  s.join  = static_cast<std::uint8_t>(join);
  return s;
}


#ifdef SVG_SUPPORT_DASH

// parameters of a dashed stroke
stroke_type dashed(stroke_type s, std::initializer_list<double> dashes, double offset = 0.0)
{
  for (std::initializer_list<double>::const_iterator it = dashes.begin(); it != dashes.end(); ++it) {
    s.dash[s.dashes++] = fx(*it);
  }
  s.offset = fx(offset);
  return s;
}

#endif


// stroke a geometry with opaque white
void stroke(test::canvas& cv, const matrix_type& m, const stroke_type& s, const geometry_type& geometry, std::size_t memory = 1U << 20U)
{
  std::vector<std::uint8_t> mem(memory);
  painter paint(cv);
  budget  work;
  raster  ras(paint, work);
  tracer  tr(ras);
  work.set(0xFFFFFFFFU);
  paint.solid(0xFFFFFFFFU);
  const svg::rect_type all = { 0, 0, static_cast<std::int16_t>(cv.width), static_cast<std::int16_t>(cv.height) };
  ras.clip(all);
  ras.memory(mem.data(), memory);
  // the outline of a stroke is filled with the nonzero rule
  ras.begin(false);
  do {
    tr.begin(m, s);
    geometry(tr);
    tr.end();
  } while (ras.end());
  CHECK_FALSE(ras.skipped());
}


void stroke(test::canvas& cv, const stroke_type& s, const geometry_type& geometry)
{
  matrix_type m;
  matrix::identity(m);
  stroke(cv, m, s, geometry);
}


// covered area in pixel
double covered(const test::canvas& cv)
{
  return static_cast<double>(cv.alpha_sum()) / 255.0;
}


// compare the canvas with a shape given by its inside function, see test_shapes.cpp
void check_shape(const test::canvas& cv, const inside_type& inside, int tolerance = 90)
{
  std::vector<int> ref(static_cast<std::size_t>(cv.width) * static_cast<std::size_t>(cv.height));
  for (int y = 0; y < cv.height; ++y) {
    for (int x = 0; x < cv.width; ++x) {
      int c = 0;
      for (int sy = 0; sy < 8; ++sy) {
        for (int sx = 0; sx < 8; ++sx) {
          c += inside(x + (sx + 0.5) / 8.0, y + (sy + 0.5) / 8.0) ? 1 : 0;
        }
      }
      ref[static_cast<std::size_t>(y * cv.width + x)] = c;
    }
  }
  int failed = 0;
  for (int y = 1; (y < cv.height - 1) && !failed; ++y) {
    for (int x = 1; (x < cv.width - 1) && !failed; ++x) {
      int lo = 64, hi = 0;
      for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
          const int c = ref[static_cast<std::size_t>((y + dy) * cv.width + x + dx)];
          lo = c < lo ? c : lo;
          hi = c > hi ? c : hi;
        }
      }
      const int a = static_cast<int>(cv.alpha(x, y));
      const int e = ref[static_cast<std::size_t>(y * cv.width + x)] * 255 / 64;
      if (((hi == 0) && (a > 8)) || ((lo == 64) && (a < 247)) || (std::abs(a - e) > tolerance)) {
        CAPTURE(x, y, a, e);
        FAIL_CHECK("pixel differs from the shape");
        ++failed;
      }
    }
  }
}


// distance of a point to a segment
double distance(double x, double y, double ax, double ay, double bx, double by)
{
  const double dx = bx - ax, dy = by - ay;
  const double l2 = dx * dx + dy * dy;
  double t = l2 > 0.0 ? ((x - ax) * dx + (y - ay) * dy) / l2 : 0.0;
  t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
  return std::hypot(x - (ax + t * dx), y - (ay + t * dy));
}

} // namespace


TEST_CASE("line with caps", "[stroke]")
{
  const geometry_type line = [](tracer& t) {
    t.move_to(fx(20), fx(30));
    t.line_to(fx(80), fx(30));
  };

  // butt: exactly the rectangle
  test::canvas butt(100, 60);
  stroke(butt, pen(10), line);
  CHECK(covered(butt) == 600.0);
  CHECK(butt.alpha(20, 25) == 255U);
  CHECK(butt.alpha(79, 34) == 255U);
  CHECK(butt.alpha(19, 30) == 0U);
  CHECK(butt.alpha(80, 30) == 0U);
  CHECK(butt.alpha(50, 24) == 0U);
  CHECK(butt.alpha(50, 35) == 0U);

  // square: longer by half of the width at both ends
  test::canvas square(100, 60);
  stroke(square, pen(10, cap_square), line);
  CHECK(covered(square) == 700.0);
  CHECK(square.alpha(15, 25) == 255U);
  CHECK(square.alpha(84, 34) == 255U);
  CHECK(square.alpha(14, 30) == 0U);

  // round: all points within half of the width
  test::canvas round(100, 60);
  stroke(round, pen(10, cap_round), line);
  // the chords of the caps are inside of the circle
  CHECK(std::fabs(covered(round) - (600.0 + PI * 25.0)) < 6.0);
  check_shape(round, [](double x, double y) { return distance(x, y, 20, 30, 80, 30) <= 5.0; });

  // the direction of the line does not matter
  test::canvas reverse(100, 60);
  stroke(reverse, pen(10, cap_round), [](tracer& t) {
    t.move_to(fx(80), fx(30));
    t.line_to(fx(20), fx(30));
  });
  CHECK(std::fabs(covered(reverse) - covered(round)) < 0.5);
}


TEST_CASE("sloped lines", "[stroke]")
{
  for (int angle_deg = 0; angle_deg < 360; angle_deg += 17) {
    const double a  = angle_deg * PI / 180.0;
    const double x1 = 64 + 40 * std::cos(a), y1 = 64 + 40 * std::sin(a);
    test::canvas cv(128, 128);
    stroke(cv, pen(7, cap_round), [x1, y1](tracer& t) {
      t.move_to(fx(64), fx(64));
      t.line_to(fx(x1), fx(y1));
    });
    CAPTURE(angle_deg);
    CHECK(std::fabs(covered(cv) - (40.0 * 7.0 + PI * 3.5 * 3.5)) < 5.0);
    check_shape(cv, [x1, y1](double x, double y) { return distance(x, y, 64, 64, x1, y1) <= 3.5; });
  }
}


TEST_CASE("line joins", "[stroke]")
{
  // a corner of 90 degree: outer corner at (85, 65)
  const geometry_type corner = [](tracer& t) {
    t.move_to(fx(20), fx(60));
    t.line_to(fx(80), fx(60));
    t.line_to(fx(80), fx(20));
  };
  const inside_type body = [](double x, double y) {
    return ((x >= 20) && (x <= 80) && (y >= 55) && (y <= 65)) || ((x >= 75) && (x <= 85) && (y >= 20) && (y <= 60));
  };

  test::canvas miter(100, 80);
  stroke(miter, pen(10, cap_butt, join_miter), corner);
  // the two lines overlap by 25 pixel, the miter adds 25 pixel
  CHECK(covered(miter) == 600.0 + 400.0);
  check_shape(miter, [&body](double x, double y) { return body(x, y) || ((x >= 80) && (x <= 85) && (y >= 60) && (y <= 65)); });

  test::canvas bevel(100, 80);
  stroke(bevel, pen(10, cap_butt, join_bevel), corner);
  CHECK(std::fabs(covered(bevel) - (600.0 + 400.0 - 12.5)) < 0.5);
  check_shape(bevel, [&body](double x, double y) { return body(x, y) || ((x >= 80) && (y >= 60) && (x - 80 + y - 60 <= 5)); });

  test::canvas round(100, 80);
  stroke(round, pen(10, cap_butt, join_round), corner);
  CHECK(std::fabs(covered(round) - (600.0 + 400.0 - 25.0 + PI * 25.0 / 4.0)) < 1.5);
  check_shape(round, [&body](double x, double y) { return body(x, y) || ((x >= 80) && (y >= 60) && (std::hypot(x - 80, y - 60) <= 5)); });

  // the same corner in the other direction
  test::canvas reverse(100, 80);
  stroke(reverse, pen(10, cap_butt, join_miter), [](tracer& t) {
    t.move_to(fx(80), fx(20));
    t.line_to(fx(80), fx(60));
    t.line_to(fx(20), fx(60));
  });
  CHECK(reverse.crc() == miter.crc());
}


TEST_CASE("miter limit", "[stroke]")
{
  // a corner of 30 degree: the miter is 1 / sin(15) = 3.86 times the width
  const double a = 30 * PI / 180.0;
  const geometry_type corner = [a](tracer& t) {
    t.move_to(fx(120), fx(100));
    t.line_to(fx(60), fx(100));
    t.line_to(fx(60 + 60 * std::cos(a)), fx(100 - 60 * std::sin(a)));
  };
  // a point near the tip of the miter, on the bisector
  const double tip = 5.0 / std::sin(a / 2.0);
  const int tx = static_cast<int>(60 - 0.8 * tip * std::cos(a / 2.0));
  const int ty = static_cast<int>(100 + 0.8 * tip * std::sin(a / 2.0));

  test::canvas within(160, 140), beyond(160, 140), bevel(160, 140);
  stroke(within, pen(10, cap_butt, join_miter, 4.0), corner);
  stroke(beyond, pen(10, cap_butt, join_miter, 3.5), corner);
  stroke(bevel, pen(10, cap_butt, join_bevel), corner);
  CHECK(within.alpha(tx, ty) == 255U);
  CHECK(beyond.alpha(tx, ty) == 0U);
  CHECK(beyond.crc() == bevel.crc());
  // the miter adds a kite to the bevel
  CHECK(covered(within) > covered(bevel) + 50.0);

  // a limit below 1 is 1: always a bevel
  test::canvas one(160, 140);
  stroke(one, pen(10, cap_butt, join_miter, 0.1), corner);
  CHECK(one.crc() == bevel.crc());
}


TEST_CASE("closed shapes", "[stroke]")
{
  // a frame: the outer minus the inner rectangle
  test::canvas frame(100, 80);
  stroke(frame, pen(6), [](tracer& t) { t.rect(fx(20), fx(20), fx(60), fx(40), 0, 0); });
  CHECK(covered(frame) == 66.0 * 46.0 - 54.0 * 34.0);
  CHECK(frame.alpha(17, 17) == 255U);
  CHECK(frame.alpha(82, 62) == 255U);
  CHECK(frame.alpha(16, 16) == 0U);
  CHECK(frame.alpha(50, 40) == 0U);
  CHECK(frame.alpha(23, 23) == 0U);

  // the same frame as path which is closed by a line to the start
  test::canvas path(100, 80);
  stroke(path, pen(6), [](tracer& t) {
    t.move_to(fx(20), fx(20));
    t.line_to(fx(80), fx(20));
    t.line_to(fx(80), fx(60));
    t.line_to(fx(20), fx(60));
    t.line_to(fx(20), fx(20));
    t.close();
  });
  CHECK(path.crc() == frame.crc());

  // an open path has caps instead of the join
  test::canvas open(100, 80);
  stroke(open, pen(6), [](tracer& t) {
    t.move_to(fx(20), fx(20));
    t.line_to(fx(80), fx(20));
    t.line_to(fx(80), fx(60));
    t.line_to(fx(20), fx(60));
    t.line_to(fx(20), fx(20));
  });
  CHECK(covered(open) == covered(frame) - 9.0);
  CHECK(open.alpha(17, 17) == 0U);

  // a ring
  test::canvas ring(128, 128);
  stroke(ring, pen(8), [](tracer& t) { t.ellipse(fx(64), fx(64), fx(40), fx(40)); });
  CHECK(std::fabs(covered(ring) - PI * (44.0 * 44.0 - 36.0 * 36.0)) < 40.0);
  check_shape(ring, [](double x, double y) { return std::fabs(std::hypot(x - 64, y - 64) - 40.0) <= 4.0; });

  // a rounded rectangle
  test::canvas round(128, 96);
  stroke(round, pen(6), [](tracer& t) { t.rect(fx(14), fx(18), fx(100), fx(60), fx(20), fx(20)); });
  check_shape(round, [](double x, double y) {
    const double dx = x < 34 ? 34 - x : (x > 94 ? x - 94 : 0.0);
    const double dy = y < 38 ? 38 - y : (y > 58 ? y - 58 : 0.0);
    const double d  = ((dx > 0) && (dy > 0)) ? std::hypot(dx, dy) - 20.0
                    : std::max(std::max(14 - x, x - 114), std::max(18 - y, y - 78));
    return std::fabs(d) <= 3.0;
  });
}


TEST_CASE("wide strokes of tight curves", "[stroke]")
{
  // the stroke is wider than the curve: the inner side is covered completely
  for (int r = 1; r <= 9; r += 2) {
    test::canvas cv(96, 96);
    stroke(cv, pen(40), [r](tracer& t) { t.ellipse(fx(48), fx(48), fx(r), fx(r)); });
    CAPTURE(r);
    CHECK(std::fabs(covered(cv) - PI * (r + 20.0) * (r + 20.0)) < 30.0);
    check_shape(cv, [r](double x, double y) { return std::hypot(x - 48, y - 48) <= r + 20.0; });
  }

  // a half circle of radius 4 with a width of 30, butt caps
  test::canvas half(96, 96);
  stroke(half, pen(30), [](tracer& t) {
    t.move_to(fx(44), fx(48));
    t.arc_to(fx(44), fx(48), fx(4), fx(4), 0U, false, true, fx(52), fx(48));
  });
  // The normals of the half circle reach 19 pixel to the outer side and 11 pixel beyond the center to the inner side.
  // The inner side is made of overlapping parts, their coverages add up at the outline, so it is not anti aliased there
  check_shape(half, [](double x, double y) { return std::hypot(x - 48, y - 48) <= ((y <= 48) ? 19.0 : 11.0); }, 160);

  // a cubic curve with a cusp like turn
  test::canvas turn(128, 128);
  stroke(turn, pen(24, cap_round, join_round), [](tracer& t) {
    t.move_to(fx(30), fx(90));
    t.cubic_to(fx(64), fx(10), fx(64), fx(10), fx(98), fx(90));
  });
  // all points of the stroke are within half of the width of the curve
  std::vector<std::pair<double, double> > curve;
  for (int i = 0; i <= 200; ++i) {
    const double t = i / 200.0, u = 1.0 - t;
    curve.push_back(std::make_pair(u * u * u * 30 + 3 * u * u * t * 64 + 3 * u * t * t * 64 + t * t * t * 98,
                                   u * u * u * 90 + 3 * u * u * t * 10 + 3 * u * t * t * 10 + t * t * t * 90));
  }
  check_shape(turn, [&curve](double x, double y) {
    for (std::size_t i = 0U; i + 1U < curve.size(); ++i) {
      if (distance(x, y, curve[i].first, curve[i].second, curve[i + 1U].first, curve[i + 1U].second) <= 12.0) {
        return true;
      }
    }
    return false;
  });
}


TEST_CASE("self overlapping strokes", "[stroke]")
{
  // crossing lines and a path which runs back on itself: overlaps are covered once, never cancelled
  test::canvas cross(64, 64);
  stroke(cross, pen(8), [](tracer& t) {
    t.move_to(fx(10), fx(10));
    t.line_to(fx(54), fx(54));
    t.move_to(fx(54), fx(10));
    t.line_to(fx(10), fx(54));
  });
  CHECK(cross.alpha(32, 32) == 255U);
  CHECK(cross.alpha(30, 32) == 255U);
  CHECK(cross.alpha(32, 29) == 255U);
  CHECK(cross.alpha(32, 20) == 0U);

  test::canvas back(64, 64), once(64, 64);
  stroke(back, pen(8), [](tracer& t) {
    t.move_to(fx(10), fx(32));
    t.line_to(fx(54), fx(32));
    t.line_to(fx(10), fx(32));
    t.line_to(fx(54), fx(32));
  });
  stroke(once, pen(8), [](tracer& t) {
    t.move_to(fx(10), fx(32));
    t.line_to(fx(54), fx(32));
  });
  CHECK(covered(back) == covered(once));

  // a figure of eight
  test::canvas eight(96, 96);
  stroke(eight, pen(10, cap_round, join_round), [](tracer& t) {
    t.move_to(fx(48), fx(48));
    t.cubic_to(fx(90), fx(0), fx(90), fx(96), fx(48), fx(48));
    t.cubic_to(fx(6), fx(0), fx(6), fx(96), fx(48), fx(48));
    t.close();
  });
  CHECK(eight.alpha(48, 48) == 255U);
  CHECK(eight.alpha(50, 47) == 255U);
  CHECK(eight.alpha(46, 49) == 255U);
}


TEST_CASE("subpaths without length", "[stroke]")
{
  const geometry_type dots = [](tracer& t) {
    t.move_to(fx(16), fx(16));       // a single move: nothing
    t.move_to(fx(48), fx(16));       // closed without a segment: a dot
    t.close();
    t.move_to(fx(16), fx(48));       // a line without length: a dot
    t.line_to(fx(16), fx(48));
    t.move_to(fx(48), fx(48));       // a curve without length: a dot
    t.cubic_to(fx(48), fx(48), fx(48), fx(48), fx(48), fx(48));
  };
  test::canvas butt(64, 64), round(64, 64), square(64, 64);
  stroke(butt, pen(12, cap_butt), dots);
  stroke(round, pen(12, cap_round), dots);
  stroke(square, pen(12, cap_square), dots);
  CHECK(butt.pixels == 0U);
  CHECK(covered(square) == 3.0 * 144.0);
  CHECK(std::fabs(covered(round) - 3.0 * PI * 36.0) < 20.0);
  check_shape(round, [](double x, double y) {
    return (std::hypot(x - 48, y - 16) <= 6) || (std::hypot(x - 16, y - 48) <= 6) || (std::hypot(x - 48, y - 48) <= 6);
  });
  CHECK(round.alpha(16, 16) == 0U);

  // closing twice is not a second dot
  test::canvas twice(64, 64), single(64, 64);
  stroke(twice, pen(12, cap_round, join_bevel), [](tracer& t) {
    t.move_to(fx(16), fx(16));
    t.line_to(fx(48), fx(16));
    t.line_to(fx(48), fx(48));
    t.close();
    t.close();
  });
  stroke(single, pen(12, cap_round, join_bevel), [](tracer& t) {
    t.move_to(fx(16), fx(16));
    t.line_to(fx(48), fx(16));
    t.line_to(fx(48), fx(48));
    t.close();
  });
  CHECK(twice.crc() == single.crc());
}


TEST_CASE("transformed strokes", "[stroke]")
{
  const geometry_type line = [](tracer& t) {
    t.move_to(fx(0), fx(-10));
    t.line_to(fx(0), fx(10));
    t.move_to(fx(-10), fx(0));
    t.line_to(fx(10), fx(0));
  };
  matrix_type m;
  matrix::identity(m);
  matrix::translate(m, fx(64), fx(64));
  matrix::scale(m, fx(4), fx(1));

  // the vertical line is 4 times as wide as the horizontal line
  test::canvas scaled(128, 128);
  stroke(scaled, m, pen(4), line);
  CHECK(scaled.alpha(57, 56) == 255U);     // vertical line: 16 wide
  CHECK(scaled.alpha(70, 72) == 255U);
  CHECK(scaled.alpha(55, 56) == 0U);
  CHECK(scaled.alpha(30, 63) == 255U);     // horizontal line: 4 wide, 80 long
  CHECK(scaled.alpha(100, 65) == 255U);
  CHECK(scaled.alpha(30, 61) == 0U);
  CHECK(scaled.alpha(30, 66) == 0U);
  CHECK(covered(scaled) == 16.0 * 20.0 + 80.0 * 4.0 - 16.0 * 4.0);

  // a non scaling stroke has its width in pixel
  stroke_type fixed = pen(4);
  fixed.fixed = true;
  test::canvas constant(128, 128);
  stroke(constant, m, fixed, line);
  CHECK(covered(constant) == 4.0 * 20.0 + 80.0 * 4.0 - 16.0);
  CHECK(constant.alpha(62, 56) == 255U);
  CHECK(constant.alpha(61, 56) == 0U);

  // a circle under a non uniform scale: an ellipse with a stroke of varying width
  test::canvas ellipse(128, 128);
  stroke(ellipse, m, pen(4, cap_butt, join_round), [](tracer& t) { t.ellipse(0, 0, fx(10), fx(10)); });
  check_shape(ellipse, [](double x, double y) {
    const double r = std::hypot((x - 64) / 4.0, y - 64);
    return std::fabs(r - 10.0) <= 2.0;
  });

  // mirrored and rotated: the same area
  matrix_type r;
  matrix::identity(r);
  matrix::translate(r, fx(64), fx(64));
  matrix::rotate(r, angle(fx(30)));
  matrix::scale(r, fx(-1), fx(1));
  test::canvas rotated(128, 128), plain(128, 128);
  const geometry_type shape = [](tracer& t) {
    t.move_to(fx(-30), fx(-20));
    t.line_to(fx(30), fx(-20));
    t.line_to(fx(0), fx(25));
    t.close();
  };
  matrix_type p;
  matrix::identity(p);
  matrix::translate(p, fx(64), fx(64));
  stroke(rotated, r, pen(6), shape);
  stroke(plain, p, pen(6), shape);
  CHECK(std::fabs(covered(rotated) - covered(plain)) < 3.0);
}


#ifdef SVG_SUPPORT_DASH

TEST_CASE("dashes", "[stroke][dash]")
{
  const geometry_type line = [](tracer& t) {
    t.move_to(fx(10), fx(8));
    t.line_to(fx(110), fx(8));
  };
  // the alpha of the pixels along the line as text
  const std::function<std::string(const test::canvas&)> row = [](const test::canvas& cv) {
    std::string s;
    for (int x = 10; x < 110; ++x) {
      s += cv.alpha(x, 8) == 255U ? '#' : (cv.alpha(x, 8) == 0U ? '.' : '?');
    }
    return s;
  };

  test::canvas a(120, 16);
  stroke(a, dashed(pen(4), { 10, 5 }), line);
  CHECK(row(a) == "##########.....##########.....##########.....##########.....##########.....##########.....##########");
  CHECK(covered(a) == 70.0 * 4.0);

  // an offset moves the pattern to the start of the path
  test::canvas b(120, 16);
  stroke(b, dashed(pen(4), { 10, 5 }, 12), line);
  CHECK(row(b) == "...##########.....##########.....##########.....##########.....##########.....##########.....#######");

  // a negative offset moves it to the end
  test::canvas c(120, 16);
  stroke(c, dashed(pen(4), { 10, 5 }, -3), line);
  CHECK(row(c) == "...##########.....##########.....##########.....##########.....##########.....##########.....#######");

  // an odd number of values is repeated: 6 on, 2 off, 4 on, 6 off, 2 on, 4 off
  test::canvas d(120, 16);
  stroke(d, dashed(pen(4), { 6, 2, 4 }), line);
  CHECK(row(d) == "######..####......##....######..####......##....######..####......##....######..####......##....####");

  // square caps make the dashes longer
  test::canvas e(120, 16);
  stroke(e, dashed(pen(4, cap_square), { 6, 10 }), line);
  CHECK(row(e).substr(0, 34) == "########......##########......####");

  // dashes of no length are dots with round caps and nothing with butt caps
  test::canvas f(120, 16), g(120, 16);
  stroke(f, dashed(pen(6, cap_round), { 0, 10 }), line);
  stroke(g, dashed(pen(6, cap_butt), { 0, 10 }), line);
  // 10 dots, a dash of no length at the very end of the path is not drawn
  CHECK(std::fabs(covered(f) - 10.0 * PI * 9.0) < 35.0);
  CHECK(f.alpha(20, 8) == 255U);
  CHECK(f.alpha(25, 8) == 0U);
  CHECK(g.pixels == 0U);

  // not valid or without length: a solid stroke
  test::canvas solid(120, 16), zero(120, 16), negative(120, 16);
  stroke(solid, pen(4), line);
  stroke(zero, dashed(pen(4), { 0, 0 }), line);
  stroke(negative, dashed(pen(4), { 5, -1 }), line);
  CHECK(zero.crc() == solid.crc());
  CHECK(negative.crc() == solid.crc());

  // a pattern below one pixel is a solid stroke, too
  test::canvas tiny(120, 16);
  stroke(tiny, dashed(pen(4), { 0.25, 0.25 }), line);
  CHECK(tiny.crc() == solid.crc());
}


TEST_CASE("dashes of paths", "[stroke][dash]")
{
  // the pattern goes on over the corners, every subpath starts it again
  test::canvas cv(64, 64);
  stroke(cv, dashed(pen(2), { 8, 8 }), [](tracer& t) {
    t.move_to(fx(10), fx(10));
    t.line_to(fx(30), fx(10));     // 8 on, 8 off, 4 on
    t.line_to(fx(30), fx(40));     // 4 on, 8 off, 8 on, 8 off, 2 on
    t.move_to(fx(10), fx(50));
    t.line_to(fx(40), fx(50));     // 8 on, 8 off, 8 on, 6 off
  });
  CHECK(cv.alpha(12, 10) == 255U);
  CHECK(cv.alpha(20, 10) == 0U);
  CHECK(cv.alpha(28, 10) == 255U);
  CHECK(cv.alpha(30, 12) == 255U);
  CHECK(cv.alpha(30, 18) == 0U);
  CHECK(cv.alpha(30, 25) == 255U);
  CHECK(cv.alpha(30, 34) == 0U);
  CHECK(cv.alpha(30, 39) == 255U);
  CHECK(cv.alpha(12, 50) == 255U);
  CHECK(cv.alpha(20, 50) == 0U);
  CHECK(cv.alpha(30, 50) == 255U);
  CHECK(cv.alpha(37, 50) == 0U);

  // a dashed circle: half of the ring
  test::canvas ring(128, 128);
  stroke(ring, dashed(pen(6), { 5, 5 }), [](tracer& t) { t.ellipse(fx(64), fx(64), fx(40), fx(40)); });
  CHECK(std::fabs(covered(ring) - PI * 80.0 * 6.0 / 2.0) < 25.0);

  // dashes under a scale: 4 times as long
  matrix_type m;
  matrix::identity(m);
  matrix::scale(m, fx(4), fx(4));
  test::canvas scaled(128, 32);
  stroke(scaled, m, dashed(pen(1), { 2, 2 }), [](tracer& t) {
    t.move_to(fx(2), fx(4));
    t.line_to(fx(30), fx(4));
  });
  CHECK(scaled.alpha(10, 16) == 255U);
  CHECK(scaled.alpha(15, 16) == 255U);
  CHECK(scaled.alpha(17, 16) == 0U);
  CHECK(scaled.alpha(23, 16) == 0U);
  CHECK(scaled.alpha(25, 16) == 255U);
}


TEST_CASE("dashes outside of the clip", "[stroke][dash]")
{
  // a very long line with very short dashes: only the visible part is dashed
  test::canvas cv(64, 16);
  matrix_type m;
  matrix::identity(m);
  stroke(cv, m, dashed(pen(4), { 2, 2 }), [](tracer& t) {
    t.move_to(fx(-30000), fx(8));
    t.line_to(fx(30000), fx(8));
  }, 4096U);
  CHECK(covered(cv) == 32.0 * 4.0);
  CHECK(cv.alpha(1, 8) == 255U);
  CHECK(cv.alpha(2, 8) == 0U);
  CHECK(cv.alpha(4, 8) == 255U);
  CHECK(cv.outside == 0U);

  // the pattern is in phase behind a part which is not visible
  test::canvas phase(64, 64);
  stroke(phase, m, dashed(pen(4), { 6, 6 }), [](tracer& t) {
    t.move_to(fx(8), fx(8));
    t.line_to(fx(8), fx(-1000));
    t.line_to(fx(32), fx(-1000));
    t.line_to(fx(32), fx(32));
  }, 4096U);
  // 1008 + 24 + 1000 = 2032 units up to y = 0: 2032 mod 12 = 4
  CHECK(phase.alpha(32, 0) == 255U);
  CHECK(phase.alpha(32, 1) == 255U);
  CHECK(phase.alpha(32, 2) == 0U);
  CHECK(phase.alpha(32, 7) == 0U);
  CHECK(phase.alpha(32, 8) == 255U);
}

#endif  // SVG_SUPPORT_DASH


TEST_CASE("directions at the limits of the normal", "[stroke]")
{
  // the components of a direction are scaled to 16 bit: down to -32768 for both of them
  matrix_type m;
  matrix::identity(m);
  static const std::int32_t ends[] = { 1, 0, 2, 3, 0x7FFF, 0xFFFF, 0x10001 };
  for (std::size_t i = 0U; i < sizeof(ends) / sizeof(ends[0]); ++i) {
    const std::int32_t e = ends[i];
    test::canvas cv(64, 64);
    stroke(cv, m, pen(4, cap_round, join_round), [e](tracer& t) {
      t.move_to(1048576 + e, 1048576 + e);
      t.line_to(e, e);
      t.line_to(1048576 + e, e);
      t.line_to(e, 1048576 + e);
      t.line_to(2097151 + e, 2097151 + e);
      t.close();
    });
    CAPTURE(e);
    CHECK(cv.outside == 0U);
    CHECK(cv.alpha(8, 8) == 255U);
  }
}


TEST_CASE("strokes with any memory size", "[stroke]")
{
  const geometry_type shape = [](tracer& t) {
    t.rect(fx(10), fx(10), fx(70), fx(50), fx(12), fx(12));
    t.move_to(fx(12), fx(84));
    t.cubic_to(fx(30), fx(40), fx(60), fx(110), fx(84), fx(70));
    t.line_to(fx(50), fx(30));
  };
  stroke_type s = pen(5, cap_round, join_round);
#ifdef SVG_SUPPORT_DASH
  s = dashed(s, { 9, 4, 2, 4 }, 3);
#endif
  matrix_type m;
  matrix::identity(m);
  test::canvas reference(96, 96);
  stroke(reference, m, s, shape, 1U << 20U);
  static const std::size_t sizes[] = { 16384U, 4096U, 1024U, 500U, 196U };
  for (std::size_t i = 0U; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
    test::canvas cv(96, 96);
    stroke(cv, m, s, shape, sizes[i]);
    CAPTURE(sizes[i]);
    CHECK(cv.crc() == reference.crc());
  }
}


TEST_CASE("extreme strokes", "[stroke]")
{
  // nothing of this may crash or paint outside of the canvas
  test::canvas cv(64, 64);
  matrix_type m;
  matrix::identity(m);
  const geometry_type shape = [](tracer& t) {
    t.move_to(-FIX_MAX, -FIX_MAX);
    t.line_to(FIX_MAX, FIX_MAX);
    t.line_to(-FIX_MAX, FIX_MAX);
    t.cubic_to(FIX_MAX, -FIX_MAX, -FIX_MAX, FIX_MAX, 0, 0);
    t.arc_to(0, 0, FIX_MAX, 1, 12345678U, true, true, 100, 100);
    t.line_to(100, 100);
    t.line_to(101, 100);
    t.close();
    t.rect(-FIX_MAX, -FIX_MAX, FIX_MAX, FIX_MAX, FIX_MAX / 3, FIX_MAX / 5);
    t.ellipse(0, 0, 1, 1);
    t.ellipse(fx(32), fx(32), FIX_MAX, FIX_MAX);
  };
  static const double widths[] = { 0.0001, 1.0, 100.0, 30000.0 };
  for (std::size_t w = 0U; w < sizeof(widths) / sizeof(widths[0]); ++w) {
    for (int style = 0; style < 9; ++style) {
      stroke_type s = pen(widths[w], style % 3, style / 3, style);
      s.fixed = (style & 1) != 0;
#ifdef SVG_SUPPORT_DASH
      if (style & 2) {
        s = dashed(s, { 3, 1, 0, 2 }, -7);
      }
#endif
      stroke(cv, m, s, shape, 2048U);
    }
  }
  matrix::scale(m, FIX_MAX, 1);
  stroke(cv, m, pen(3, cap_round, join_round), shape, 2048U);
  matrix::scale(m, 1, 1);
  stroke(cv, m, pen(3, cap_square, join_miter, 100), shape, 2048U);
  CHECK(cv.outside == 0U);
}

#endif  // SVG_SUPPORT_STROKE
