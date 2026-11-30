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
// \brief svg test suite, geometry of filled shapes: lines, curves, arcs
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cmath>
#include <functional>

using namespace svg::detail;

static const double PI = 3.14159265358979323846;

typedef std::function<void(tracer&)>      geometry_type;
typedef std::function<bool(double, double)> inside_type;


namespace {

// number to 16.16
fix_type fx(double v)
{
  return static_cast<fix_type>(std::lround(v * 65536.0));
}


// fill a geometry with opaque white
void fill(test::canvas& cv, const matrix_type& m, const geometry_type& geometry, std::size_t memory = 1U << 20U, bool evenodd = false)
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
  ras.begin(evenodd);
  do {
    tr.begin(m);
    geometry(tr);
    tr.end();
  } while (ras.end());
  CHECK_FALSE(ras.skipped());
}


void fill(test::canvas& cv, const geometry_type& geometry)
{
  matrix_type m;
  matrix::identity(m);
  fill(cv, m, geometry);
}


// covered area in pixel
double covered(const test::canvas& cv)
{
  return static_cast<double>(cv.alpha_sum()) / 255.0;
}


// compare the canvas with a shape given by its inside function:
// pixels away from the outline are empty or opaque (but slivers below the samples), pixels at the outline are within the flatness
void check_shape(const test::canvas& cv, const inside_type& inside, int samples = 8)
{
  std::vector<int> ref(static_cast<std::size_t>(cv.width) * static_cast<std::size_t>(cv.height));
  for (int y = 0; y < cv.height; ++y) {
    for (int x = 0; x < cv.width; ++x) {
      int c = 0;
      for (int sy = 0; sy < samples; ++sy) {
        for (int sx = 0; sx < samples; ++sx) {
          c += inside(x + (sx + 0.5) / samples, y + (sy + 0.5) / samples) ? 1 : 0;
        }
      }
      ref[static_cast<std::size_t>(y * cv.width + x)] = c * 64 / (samples * samples);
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
      // the flatness of 1/4 pixel and the resolution of the samples
      if (((hi == 0) && (a > 8)) || ((lo == 64) && (a < 247)) || (std::abs(a - e) > 64 + 128 / samples)) {
        CAPTURE(x, y, a, e);
        FAIL_CHECK("pixel differs from the shape");
        ++failed;
      }
    }
  }
}


// reference of an elliptical arc which is closed by its chord
struct ref_arc
{
  double cx, cy, rx, ry, cp, sp;    // ellipse
  double x0, y0, x1, y1;            // chord
  double mx, my;                    // middle of the arc
  double area;
  double length;                    // upper bound of the length of the arc

  // SVG implementation notes F.6.5
  ref_arc(double ax, double ay, double arx, double ary, double phi, bool large, bool sweep, double bx, double by)
    : x0(ax), y0(ay), x1(bx), y1(by)
  {
    cp = std::cos(phi);
    sp = std::sin(phi);
    const double dx = (x0 - x1) / 2.0, dy = (y0 - y1) / 2.0;
    const double px = cp * dx + sp * dy, py = -sp * dx + cp * dy;
    rx = std::fabs(arx);
    ry = std::fabs(ary);
    const double lambda = px * px / (rx * rx) + py * py / (ry * ry);
    if (lambda > 1.0) {
      rx *= std::sqrt(lambda);
      ry *= std::sqrt(lambda);
    }
    double f = (rx * rx * ry * ry - rx * rx * py * py - ry * ry * px * px) / (rx * rx * py * py + ry * ry * px * px);
    f = std::sqrt(f < 0.0 ? 0.0 : f) * (large == sweep ? -1.0 : 1.0);
    const double qx = f * rx * py / ry, qy = -f * ry * px / rx;
    cx = cp * qx - sp * qy + (x0 + x1) / 2.0;
    cy = sp * qx + cp * qy + (y0 + y1) / 2.0;
    const double t1 = std::atan2((py - qy) / ry, (px - qx) / rx);
    double dt = std::atan2((-py - qy) / ry, (-px - qx) / rx) - t1;
    if (sweep && (dt < 0.0)) {
      dt += 2.0 * PI;
    }
    if (!sweep && (dt > 0.0)) {
      dt -= 2.0 * PI;
    }
    const double tm = t1 + dt / 2.0;
    mx = cx + cp * rx * std::cos(tm) - sp * ry * std::sin(tm);
    my = cy + sp * rx * std::cos(tm) + cp * ry * std::sin(tm);
    // segment of the unit circle, scaled to the ellipse
    area   = rx * ry * (std::fabs(dt) - std::sin(std::fabs(dt))) / 2.0;
    length = std::fabs(dt) * (rx > ry ? rx : ry);
  }

  // inside of the ellipse and on the side of the chord where the arc is
  bool inside(double x, double y) const
  {
    const double u = (cp * (x - cx) + sp * (y - cy)) / rx, v = (-sp * (x - cx) + cp * (y - cy)) / ry;
    const double side = (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0);
    const double mid  = (x1 - x0) * (my - y0) - (y1 - y0) * (mx - x0);
    return (u * u + v * v <= 1.0) && ((side > 0.0) == (mid > 0.0));
  }
};


// point in polygon, even-odd
bool inside_polygon(const std::vector<std::pair<double, double> >& poly, double x, double y)
{
  bool in = false;
  for (std::size_t i = 0U, j = poly.size() - 1U; i < poly.size(); j = i++) {
    if (((poly[i].second > y) != (poly[j].second > y)) &&
        (x < (poly[j].first - poly[i].first) * (y - poly[i].second) / (poly[j].second - poly[i].second) + poly[i].first)) {
      in = !in;
    }
  }
  return in;
}

} // namespace


TEST_CASE("polygon", "[shapes]")
{
  test::canvas cv(12, 8);
  fill(cv, [](tracer& t) {
    t.move_to(fx(2), fx(1));
    t.line_to(fx(10), fx(1));
    t.line_to(fx(10), fx(6));
    t.line_to(fx(2), fx(6));
    t.close();
  });
  CHECK(covered(cv) == 40.0);
  CHECK(cv.alpha(2, 1) == 255U);
  CHECK(cv.alpha(9, 5) == 255U);
  CHECK(cv.alpha(1, 1) == 0U);
  CHECK(cv.alpha(10, 5) == 0U);

  // an open subpath is closed by a fill
  test::canvas open(12, 8);
  fill(open, [](tracer& t) {
    t.move_to(fx(2), fx(1));
    t.line_to(fx(10), fx(1));
    t.line_to(fx(10), fx(6));
    t.line_to(fx(2), fx(6));
  });
  CHECK(open.crc() == cv.crc());
}


TEST_CASE("subpaths", "[shapes]")
{
  // two subpaths, the second one is opened by a move
  test::canvas cv(16, 8);
  fill(cv, [](tracer& t) {
    t.move_to(fx(1), fx(1));
    t.line_to(fx(4), fx(1));
    t.line_to(fx(4), fx(4));
    t.line_to(fx(1), fx(4));
    t.move_to(fx(8), fx(2));
    t.line_to(fx(12), fx(2));
    t.line_to(fx(12), fx(6));
    t.line_to(fx(8), fx(6));
    t.close();
  });
  CHECK(covered(cv) == 9.0 + 16.0);

  // a subpath after a close starts at the first point of the closed one
  test::canvas after(16, 8);
  fill(after, [](tracer& t) {
    t.move_to(fx(1), fx(1));
    t.line_to(fx(4), fx(1));
    t.line_to(fx(4), fx(4));
    t.close();
    t.line_to(fx(4), fx(6));
    t.line_to(fx(1), fx(6));
  });
  // a triangle of 4.5 and a triangle of 7.5 pixel
  CHECK(std::fabs(covered(after) - 12.0) < 0.1);

  // a single point and a single line have no area
  test::canvas none(16, 8);
  fill(none, [](tracer& t) {
    t.move_to(fx(3), fx(3));
    t.move_to(fx(1), fx(1));
    t.line_to(fx(9), fx(5));
    t.close();
    t.close();
  });
  CHECK(none.pixels == 0U);
}


TEST_CASE("circle", "[shapes]")
{
  for (int r = 1; r <= 60; r += (r < 10 ? 1 : 7)) {
    test::canvas cv(128, 128);
    fill(cv, [r](tracer& t) { t.ellipse(fx(64), fx(64), fx(r), fx(r)); });
    const double expected = PI * r * r;
    CAPTURE(r);
    // the chords are inside of the circle, the area is smaller by the flatness at most
    CHECK(covered(cv) <= expected + 0.5);
    CHECK(covered(cv) >= expected - 2.0 * PI * r * 0.25 - 0.5);
    check_shape(cv, [r](double x, double y) { return (x - 64) * (x - 64) + (y - 64) * (y - 64) <= static_cast<double>(r) * r; });
  }
  // the smallest circles
  test::canvas dot(8, 8);
  fill(dot, [](tracer& t) { t.ellipse(fx(4), fx(4), fx(0.5), fx(0.5)); });
  CHECK(covered(dot) > 0.4);
  CHECK(covered(dot) < 0.8);
}


TEST_CASE("ellipse", "[shapes]")
{
  test::canvas cv(128, 96);
  fill(cv, [](tracer& t) { t.ellipse(fx(64.25), fx(48.5), fx(50), fx(20)); });
  CHECK(std::fabs(covered(cv) - PI * 50 * 20) < 30.0);
  check_shape(cv, [](double x, double y) { return (x - 64.25) * (x - 64.25) / 2500.0 + (y - 48.5) * (y - 48.5) / 400.0 <= 1.0; });

  // rotated by 30 degree around its center
  test::canvas rot(128, 128);
  matrix_type m;
  matrix::identity(m);
  matrix::translate(m, fx(64), fx(64));
  matrix::rotate(m, angle(fx(30)));
  fill(rot, m, [](tracer& t) { t.ellipse(0, 0, fx(50), fx(20)); });
  CHECK(std::fabs(covered(rot) - PI * 50 * 20) < 30.0);
  check_shape(rot, [](double x, double y) {
    const double c = std::cos(-30 * PI / 180.0), s = std::sin(-30 * PI / 180.0);
    const double u = (x - 64) * c - (y - 64) * s, v = (x - 64) * s + (y - 64) * c;
    return u * u / 2500.0 + v * v / 400.0 <= 1.0;
  });
}


TEST_CASE("rectangle", "[shapes]")
{
  test::canvas cv(64, 48);
  fill(cv, [](tracer& t) { t.rect(fx(4), fx(6), fx(40), fx(30), 0, 0); });
  CHECK(covered(cv) == 1200.0);

  // round corners
  test::canvas round(64, 48);
  fill(round, [](tracer& t) { t.rect(fx(4), fx(6), fx(40), fx(30), fx(10), fx(6)); });
  const double expected = 1200.0 - (4.0 - PI) * 10 * 6;
  CHECK(covered(round) <= expected + 0.5);
  CHECK(covered(round) >= expected - 8.0);
  check_shape(round, [](double x, double y) {
    if ((x < 4) || (x > 44) || (y < 6) || (y > 36)) {
      return false;
    }
    const double dx = x < 14 ? 14 - x : (x > 34 ? x - 34 : 0.0);
    const double dy = y < 12 ? 12 - y : (y > 30 ? y - 30 : 0.0);
    return dx * dx / 100.0 + dy * dy / 36.0 <= 1.0;
  });

  // the maximum radii make an ellipse
  test::canvas full(64, 48), ellipse(64, 48);
  fill(full, [](tracer& t) { t.rect(fx(4), fx(6), fx(40), fx(30), fx(20), fx(15)); });
  fill(ellipse, [](tracer& t) { t.ellipse(fx(24), fx(21), fx(20), fx(15)); });
  CHECK(std::fabs(covered(full) - covered(ellipse)) < 4.0);
}


TEST_CASE("cubic curve", "[shapes]")
{
  // a circle of four cubic curves
  const double k = 0.5522847498;
  for (int r = 2; r <= 50; r += 12) {
    test::canvas cv(128, 128);
    fill(cv, [r, k](tracer& t) {
      const double c = 64;
      t.move_to(fx(c + r), fx(c));
      t.cubic_to(fx(c + r), fx(c + k * r), fx(c + k * r), fx(c + r), fx(c), fx(c + r));
      t.cubic_to(fx(c - k * r), fx(c + r), fx(c - r), fx(c + k * r), fx(c - r), fx(c));
      t.cubic_to(fx(c - r), fx(c - k * r), fx(c - k * r), fx(c - r), fx(c), fx(c - r));
      t.cubic_to(fx(c + k * r), fx(c - r), fx(c + r), fx(c - k * r), fx(c + r), fx(c));
      t.close();
    });
    CAPTURE(r);
    CHECK(std::fabs(covered(cv) - PI * r * r) <= 2.0 * PI * r * 0.25 + 0.5);
    check_shape(cv, [r](double x, double y) { return (x - 64) * (x - 64) + (y - 64) * (y - 64) <= static_cast<double>(r) * r; });
  }

  // a curve with a loop and a cusp compared with the curve in double
  static const double pts[2][8] = { { 10, 100, 150, 10, -30, 10, 110, 100 }, { 10, 60, 120, 10, 10, 110, 120, 60 } };
  for (int n = 0; n < 2; ++n) {
    const double* p = pts[n];
    std::vector<std::pair<double, double> > poly;
    for (int i = 0; i <= 400; ++i) {
      const double t = i / 400.0, u = 1.0 - t;
      poly.push_back(std::make_pair(u * u * u * p[0] + 3 * u * u * t * p[2] + 3 * u * t * t * p[4] + t * t * t * p[6],
                                    u * u * u * p[1] + 3 * u * u * t * p[3] + 3 * u * t * t * p[5] + t * t * t * p[7]));
    }
    test::canvas cv(128, 128);
    fill(cv, [p](tracer& t) {
      t.move_to(fx(p[0]), fx(p[1]));
      t.cubic_to(fx(p[2]), fx(p[3]), fx(p[4]), fx(p[5]), fx(p[6]), fx(p[7]));
    });
    CAPTURE(n);
    // nonzero fill of the canvas, even-odd of the reference: the same for a curve without overlapping loops
    check_shape(cv, [&poly](double x, double y) { return inside_polygon(poly, x, y); });
  }
}


TEST_CASE("quadratic curve", "[shapes]")
{
  // a parabola segment: area is 2/3 of the enclosing box
  test::canvas cv(128, 96);
  fill(cv, [](tracer& t) {
    t.move_to(fx(14), fx(80));
    t.quad_to(fx(64), fx(-40), fx(114), fx(80));
    t.close();
  });
  CHECK(std::fabs(covered(cv) - 2.0 / 3.0 * 100 * 60) < 30.0);
  check_shape(cv, [](double x, double y) {
    const double u = (x - 14) / 100.0;
    return (u >= 0) && (u <= 1) && (y <= 80) && (y >= 80 - 240 * u * (1 - u));
  });
}


TEST_CASE("elliptical arc", "[shapes]")
{
  // all four arcs of the same chord, some rotations and radii
  static const double cases[][5] = {
    // rx, ry, rotation, end x, end y (start is 40,60)
    { 30, 30,   0, 80,  60 },
    { 40, 25,   0, 90,  70 },
    { 40, 25,  30, 85,  50 },
    { 25, 50, -70, 70,  90 },
    { 60, 20, 120, 60,  40 },
    { 10, 10,   0, 100, 60 },     // radii too small: scaled to a half circle
    {  5, 20,  45, 90,  90 },     // radii too small
    { 300, 300, 0, 80,  62 },     // nearly a line
  };
  for (std::size_t n = 0U; n < sizeof(cases) / sizeof(cases[0]); ++n) {
    for (int flags = 0; flags < 4; ++flags) {
      const double* c     = cases[n];
      const bool    large = (flags & 1) != 0;
      const bool    sweep = (flags & 2) != 0;
      if (large && (c[0] > 200)) {
        // does not fit into the canvas
        continue;
      }
      const ref_arc ref(40, 60, c[0], c[1], c[2] * PI / 180.0, large, sweep, c[3], c[4]);
      test::canvas cv(640, 640);
      matrix_type m;
      matrix::identity(m);
      matrix::translate(m, fx(280), fx(260));
      fill(cv, m, [c, large, sweep](tracer& t) {
        t.move_to(fx(40), fx(60));
        t.arc_to(fx(40), fx(60), fx(c[0]), fx(c[1]), angle(fx(c[2])), large, sweep, fx(c[3]), fx(c[4]));
        t.close();
      });
      CAPTURE(n, large, sweep, ref.area);
      // the chords are inside of the arc by the flatness of 1/4 pixel at most
      CHECK(std::fabs(covered(cv) - ref.area) <= ref.length * 0.25 + 3.0);
      check_shape(cv, [&ref](double x, double y) { return ref.inside(x - 280, y - 260); }, 4);
    }
  }
}


TEST_CASE("degenerated arcs", "[shapes]")
{
  // a radius of zero is a line, the same end point is nothing
  test::canvas cv(64, 64), line(64, 64);
  fill(cv, [](tracer& t) {
    t.move_to(fx(10), fx(10));
    t.arc_to(fx(10), fx(10), 0, fx(20), 0U, false, true, fx(50), fx(10));
    t.arc_to(fx(50), fx(10), fx(20), fx(20), 0U, true, true, fx(50), fx(10));
    t.line_to(fx(50), fx(40));
    t.close();
  });
  fill(line, [](tracer& t) {
    t.move_to(fx(10), fx(10));
    t.line_to(fx(50), fx(10));
    t.line_to(fx(50), fx(40));
    t.close();
  });
  CHECK(cv.crc() == line.crc());

  // extreme values must not crash
  test::canvas extreme(64, 64);
  fill(extreme, [](tracer& t) {
    t.move_to(-FIX_MAX, -FIX_MAX);
    t.arc_to(-FIX_MAX, -FIX_MAX, 1, FIX_MAX, 12345U, true, false, FIX_MAX, FIX_MAX);
    t.arc_to(FIX_MAX, FIX_MAX, FIX_MAX, 1, 0x80000000U, false, true, -FIX_MAX, FIX_MAX);
    t.arc_to(-FIX_MAX, FIX_MAX, FIX_MAX, FIX_MAX, 0U, false, false, 0, 0);
    t.arc_to(0, 0, 1, 1, 0U, false, false, 1, 0);
    t.cubic_to(FIX_MAX, -FIX_MAX, -FIX_MAX, FIX_MAX, FIX_MAX, FIX_MAX);
    t.quad_to(-FIX_MAX, -FIX_MAX, FIX_MAX, -FIX_MAX);
    t.rect(-FIX_MAX, -FIX_MAX, FIX_MAX, FIX_MAX, FIX_MAX, FIX_MAX);
    t.ellipse(FIX_MAX, FIX_MAX, FIX_MAX, FIX_MAX);
    t.ellipse(0, 0, 1, 1);
  });
  CHECK(extreme.outside == 0U);
}


TEST_CASE("transformed shapes", "[shapes]")
{
  const geometry_type shape = [](tracer& t) {
    t.rect(fx(-10), fx(-6), fx(20), fx(12), fx(3), fx(3));
    t.ellipse(fx(0), fx(0), fx(4), fx(4));
  };
  const double base = 240.0 - (4.0 - PI) * 9.0;

  test::canvas plain(128, 128), scaled(128, 128), rotated(128, 128), mirrored(128, 128), skewed(128, 128);
  matrix_type m;
  matrix::identity(m);
  matrix::translate(m, fx(64), fx(64));
  fill(plain, m, shape, 1U << 20U, true);
  // the circle is a hole with the even-odd rule
  CHECK(std::fabs(covered(plain) - (base - PI * 16.0)) < 6.0);

  matrix_type s = m;
  matrix::scale(s, fx(3), fx(2));
  fill(scaled, s, shape, 1U << 20U, true);
  CHECK(std::fabs(covered(scaled) - 6.0 * (base - PI * 16.0)) < 20.0);

  matrix_type r = m;
  matrix::rotate(r, angle(fx(33)));
  fill(rotated, r, shape, 1U << 20U, true);
  CHECK(std::fabs(covered(rotated) - (base - PI * 16.0)) < 6.0);

  // mirrored: the same pixels as the plain shape, which is symmetric
  matrix_type f = m;
  matrix::scale(f, fx(-1), fx(1));
  fill(mirrored, f, shape, 1U << 20U, true);
  CHECK(std::fabs(covered(mirrored) - covered(plain)) < 1.0);
  for (int y = 50; y < 78; ++y) {
    for (int x = 0; x < 64; ++x) {
      REQUIRE(std::abs(static_cast<int>(mirrored.alpha(x, y)) - static_cast<int>(plain.alpha(127 - x, y))) <= 8);
    }
  }

  // a skew keeps the area
  matrix_type k = m;
  matrix::skew(k, angle(fx(40)), false);
  fill(skewed, k, shape, 1U << 20U, true);
  CHECK(std::fabs(covered(skewed) - (base - PI * 16.0)) < 6.0);
}


TEST_CASE("curves outside of the clip", "[shapes]")
{
  // huge curves around the canvas, only their winding counts
  test::canvas cv(32, 32);
  matrix_type m;
  matrix::identity(m);
  fill(cv, m, [](tracer& t) {
    t.move_to(fx(-2000), fx(16));
    t.cubic_to(fx(-2000), fx(-3000), fx(2000), fx(-3000), fx(2000), fx(16));
    t.cubic_to(fx(2000), fx(3000), fx(-2000), fx(3000), fx(-2000), fx(16));
    t.close();
  }, 256U);
  CHECK(covered(cv) == 32.0 * 32.0);
  CHECK(cv.outside == 0U);

  // completely outside
  test::canvas none(32, 32);
  fill(none, m, [](tracer& t) {
    t.ellipse(fx(-500), fx(16), fx(100), fx(100));
    t.ellipse(fx(500), fx(16), fx(100), fx(100));
    t.ellipse(fx(16), fx(-500), fx(100), fx(100));
    t.ellipse(fx(16), fx(500), fx(100), fx(100));
  }, 256U);
  CHECK(none.pixels == 0U);

  // a big circle which cuts the canvas
  test::canvas cut(32, 32);
  fill(cut, m, [](tracer& t) { t.ellipse(fx(-1000), fx(16), fx(1016), fx(1016)); }, 256U);
  check_shape(cut, [](double x, double y) { return (x + 1000) * (x + 1000) + (y - 16) * (y - 16) <= 1016.0 * 1016.0; });
}


TEST_CASE("geometry with any memory size", "[shapes]")
{
  const geometry_type shape = [](tracer& t) {
    t.rect(fx(6), fx(6), fx(80), fx(50), fx(12), fx(12));
    t.ellipse(fx(46), fx(31), fx(18), fx(14));
    t.move_to(fx(10), fx(80));
    t.cubic_to(fx(30), fx(40), fx(60), fx(110), fx(86), fx(70));
    t.quad_to(fx(50), fx(95), fx(10), fx(80));
  };
  matrix_type m;
  matrix::identity(m);
  test::canvas reference(96, 96);
  fill(reference, m, shape, 1U << 20U, true);
  static const std::size_t sizes[] = { 8192U, 2048U, 1024U, 500U, 196U };
  for (std::size_t s = 0U; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
    test::canvas cv(96, 96);
    fill(cv, m, shape, sizes[s], true);
    CAPTURE(sizes[s]);
    CHECK(cv.crc() == reference.crc());
  }
}
