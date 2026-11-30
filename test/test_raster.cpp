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
// \brief svg test suite, rasterizer
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cmath>

using namespace svg::detail;

typedef std::vector<point_type>   contour_type;
typedef std::vector<contour_type> shape_type;


namespace {

// result of a rasterization
struct fill_result
{
  int  walks;     // number of walks of the shape
  bool skipped;   // shape didn't fit into the memory
};


// point in pixel to 26.6
point_type pt(double x, double y)
{
  const point_type p = { static_cast<std::int32_t>(std::lround(x * 64.0)), static_cast<std::int32_t>(std::lround(y * 64.0)) };
  return p;
}


// rectangle contour, clockwise
contour_type rect(double x0, double y0, double x1, double y1)
{
  contour_type c;
  c.push_back(pt(x0, y0));
  c.push_back(pt(x1, y0));
  c.push_back(pt(x1, y1));
  c.push_back(pt(x0, y1));
  return c;
}


// reverse the direction of a contour
contour_type reverse(const contour_type& c)
{
  return contour_type(c.rbegin(), c.rend());
}


// fill a shape with opaque white
fill_result fill(test::canvas& cv, const shape_type& shape, std::size_t memory, bool evenodd = false, const svg::rect_type* clip = nullptr)
{
  std::vector<std::uint8_t> mem(memory + 16U, 0xA5U);
  painter paint(cv);
  budget  work;
  raster  ras(paint, work);
  work.set(0xFFFFFFFFU);
  paint.solid(0xFFFFFFFFU);
  const svg::rect_type all = { 0, 0, static_cast<std::int16_t>(cv.width), static_cast<std::int16_t>(cv.height) };
  ras.clip(clip ? *clip : all);
  ras.memory(memory ? mem.data() + 8U : nullptr, memory);
  ras.begin(evenodd);
  fill_result result = { 0, false };
  do {
    ++result.walks;
    for (std::size_t c = 0U; c < shape.size(); ++c) {
      for (std::size_t i = 0U; i < shape[c].size(); ++i) {
        ras.edge(shape[c][i], shape[c][(i + 1U) % shape[c].size()]);
      }
    }
  } while (ras.end());
  result.skipped = ras.skipped();
  // the memory around the working memory is untouched
  for (std::size_t i = 0U; i < 8U; ++i) {
    REQUIRE(mem[i] == 0xA5U);
    REQUIRE(mem[memory + 8U + i] == 0xA5U);
  }
  return result;
}


// signed area of a contour in pixel
double area(const contour_type& c)
{
  double a = 0.0;
  for (std::size_t i = 0U; i < c.size(); ++i) {
    const point_type& p = c[i];
    const point_type& q = c[(i + 1U) % c.size()];
    a += static_cast<double>(p.x) * q.y - static_cast<double>(q.x) * p.y;
  }
  return a / 2.0 / 4096.0;
}


// random star shaped polygon: number of vertices, center and radius out of the given ranges.
// All random values are taken in a defined order, so the shapes are the same with every compiler
contour_type random_polygon(test::random& rnd, int vmin, int vmax, int cmin, int cmax, int rmin, int rmax)
{
  const int    vertices = rnd.range(vmin, vmax);
  const double cx       = rnd.range(cmin, cmax);
  const double cy       = rnd.range(cmin, cmax);
  const double radius   = rnd.range(rmin, rmax);
  contour_type c;
  for (int i = 0; i < vertices; ++i) {
    const double a = (i + rnd.range(0, 60) / 100.0) * 2.0 * 3.14159265358979 / vertices;
    const double r = radius * rnd.range(50, 100) / 100.0;
    c.push_back(pt(cx + std::cos(a) * r, cy + std::sin(a) * r));
  }
  return c;
}


// random point in 1/64 pixel
point_type random_point(test::random& rnd, int lo, int hi)
{
  const std::int32_t x = rnd.range(lo, hi);
  const std::int32_t y = rnd.range(lo, hi);
  const point_type p = { x, y };
  return p;
}

} // namespace


TEST_CASE("pixel aligned rectangle", "[raster]")
{
  test::canvas cv(8, 6);
  const fill_result r = fill(cv, shape_type(1U, rect(2, 1, 6, 4)), 4096U);
  CHECK(r.walks == 1);
  CHECK_FALSE(r.skipped);
  CHECK(cv.art(0, 0, 8, 6) ==
    "        \n"
    "  ####  \n"
    "  ####  \n"
    "  ####  \n"
    "        \n"
    "        \n");
  CHECK(cv.outside == 0U);
  // the direction of the contour does not matter
  test::canvas cv2(8, 6);
  (void)fill(cv2, shape_type(1U, reverse(rect(2, 1, 6, 4))), 4096U);
  CHECK(cv2.crc() == cv.crc());
}


TEST_CASE("fractional rectangle", "[raster]")
{
  // every pixel has the coverage of its covered area
  test::canvas cv(8, 6);
  (void)fill(cv, shape_type(1U, rect(1.5, 0.25, 4.25, 3.5)), 4096U);
  for (int y = 0; y < 6; ++y) {
    for (int x = 0; x < 8; ++x) {
      const double w = std::max(0.0, std::min(x + 1.0, 4.25) - std::max(static_cast<double>(x), 1.5));
      const double h = std::max(0.0, std::min(y + 1.0, 3.5) - std::max(static_cast<double>(y), 0.25));
      const int expected = static_cast<int>((255U * static_cast<unsigned>(std::lround(w * h * 256.0))) >> 8U);
      CAPTURE(x, y);
      CHECK(static_cast<int>(cv.alpha(x, y)) == expected);
    }
  }
}


TEST_CASE("coverage is the area of the shape", "[raster]")
{
  test::random rnd(1U);
  for (int n = 0; n < 200; ++n) {
    test::canvas cv(64, 64);
    const contour_type c = random_polygon(rnd, 3, 12, 32, 32, 2, 30);
    (void)fill(cv, shape_type(1U, c), 65536U);
    const double covered = static_cast<double>(cv.alpha_sum()) / 255.0;
    const double expected = std::fabs(area(c));
    CAPTURE(n, covered, expected);
    // rounding of the cells and of alpha
    CHECK(std::fabs(covered - expected) <= 0.01 * expected + 0.5);
    CHECK(cv.outside == 0U);
  }
}


TEST_CASE("an edge and its reverse cancel", "[raster]")
{
  test::random rnd(2U);
  for (int n = 0; n < 500; ++n) {
    test::canvas cv(48, 48);
    shape_type shape;
    for (int i = 0; i < 6; ++i) {
      // a contour of two points is an edge and its reverse
      contour_type c;
      c.push_back(random_point(rnd, -640, 3700));
      c.push_back(random_point(rnd, -640, 3700));
      shape.push_back(c);
    }
    (void)fill(cv, shape, 8192U);
    CAPTURE(n);
    CHECK(cv.pixels == 0U);
  }
}


TEST_CASE("nothing is painted outside of the shape", "[raster]")
{
  test::random rnd(3U);
  for (int n = 0; n < 300; ++n) {
    test::canvas cv(64, 64);
    const contour_type c = random_polygon(rnd, 3, 9, 10, 54, 1, 30);
    (void)fill(cv, shape_type(1U, c), 65536U);
    std::int32_t x0 = 0x7FFFFFFF, y0 = 0x7FFFFFFF, x1 = -0x7FFFFFFF, y1 = -0x7FFFFFFF;
    for (std::size_t i = 0U; i < c.size(); ++i) {
      x0 = std::min(x0, c[i].x); x1 = std::max(x1, c[i].x);
      y0 = std::min(y0, c[i].y); y1 = std::max(y1, c[i].y);
    }
    for (int y = 0; y < 64; ++y) {
      for (int x = 0; x < 64; ++x) {
        if ((x < (x0 >> 6)) || (x > ((x1 - 1) >> 6)) || (y < (y0 >> 6)) || (y > ((y1 - 1) >> 6))) {
          CAPTURE(n, x, y);
          REQUIRE(cv.alpha(x, y) == 0U);
        }
      }
    }
  }
}


TEST_CASE("fill rules", "[raster]")
{
  // two nested rectangles of the same direction
  shape_type same;
  same.push_back(rect(1, 1, 9, 9));
  same.push_back(rect(3, 3, 7, 7));
  // two nested rectangles of opposite direction
  shape_type opposite;
  opposite.push_back(rect(1, 1, 9, 9));
  opposite.push_back(reverse(rect(3, 3, 7, 7)));

  const char* solid =
    "          \n"
    " ######## \n"
    " ######## \n"
    " ######## \n"
    " ######## \n"
    " ######## \n"
    " ######## \n"
    " ######## \n"
    " ######## \n"
    "          \n";
  const char* hole =
    "          \n"
    " ######## \n"
    " ######## \n"
    " ##    ## \n"
    " ##    ## \n"
    " ##    ## \n"
    " ##    ## \n"
    " ######## \n"
    " ######## \n"
    "          \n";

  test::canvas a(10, 10), b(10, 10), c(10, 10), d(10, 10);
  (void)fill(a, same, 4096U, false);
  (void)fill(b, same, 4096U, true);
  (void)fill(c, opposite, 4096U, false);
  (void)fill(d, opposite, 4096U, true);
  CHECK(a.art(0, 0, 10, 10) == solid);
  CHECK(b.art(0, 0, 10, 10) == hole);
  CHECK(c.art(0, 0, 10, 10) == hole);
  CHECK(d.art(0, 0, 10, 10) == hole);
}


TEST_CASE("high winding numbers", "[raster]")
{
  // the cells wrap, nonzero is exact up to a winding of 127
  shape_type odd, even;
  for (int i = 0; i < 127; ++i) {
    odd.push_back(rect(1, 1, 5, 5));
  }
  for (int i = 0; i < 126; ++i) {
    even.push_back(rect(1, 1, 5, 5));
  }
  test::canvas a(6, 6), b(6, 6), c(6, 6), d(6, 6);
  (void)fill(a, odd, 65536U, false);
  (void)fill(b, odd, 65536U, true);
  (void)fill(c, even, 65536U, false);
  (void)fill(d, even, 65536U, true);
  CHECK(a.alpha_sum() == 16U * 255U);
  CHECK(b.alpha_sum() == 16U * 255U);
  CHECK(c.alpha_sum() == 16U * 255U);
  CHECK(d.alpha_sum() == 0U);
}


TEST_CASE("the result does not depend on the memory size", "[raster]")
{
  test::random rnd(4U);
  for (int n = 0; n < 60; ++n) {
    shape_type shape;
    const int contours = rnd.range(1, 4);
    for (int i = 0; i < contours; ++i) {
      shape.push_back(random_polygon(rnd, 3, 24, 20, 76, 2, 44));
    }
    const bool evenodd = (n & 1) != 0;
    test::canvas reference(96, 96);
    const fill_result r = fill(reference, shape, 1U << 20U, evenodd);
    CHECK(r.walks == 1);
    // from one band with cached edges down to a walk for every row
    static const std::size_t sizes[] = { 16384U, 4096U, 1500U, 777U, 400U, 257U, 200U };
    for (std::size_t s = 0U; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
      test::canvas cv(96, 96);
      const fill_result q = fill(cv, shape, sizes[s], evenodd);
      CAPTURE(n, sizes[s], q.walks);
      CHECK_FALSE(q.skipped);
      CHECK(cv.crc() == reference.crc());
    }
  }
}


TEST_CASE("a shape which does not fit is left out", "[raster]")
{
  // a row of 40 pixel needs 42 cells: the column of the right edge and one cell for the carry
  const shape_type shape(1U, rect(4, 4, 44, 12));
  static const std::size_t sizes[] = { 0U, 1U, 2U, 7U, 8U, 33U, 83U };
  for (std::size_t s = 0U; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
    test::canvas cv(48, 16);
    const fill_result r = fill(cv, shape, sizes[s]);
    CAPTURE(sizes[s]);
    CHECK(r.skipped);
    CHECK(cv.pixels == 0U);
  }
  test::canvas cv(48, 16);
  const fill_result r = fill(cv, shape, 84U);
  CHECK_FALSE(r.skipped);
  CHECK(r.walks == 9);      // one walk to collect, one for every row
  CHECK(cv.alpha_sum() == 40U * 8U * 255U);
}


TEST_CASE("clipping", "[raster]")
{
  test::random rnd(5U);
  for (int n = 0; n < 200; ++n) {
    // a shape which exceeds the canvas to all sides, compared with the cut of the unclipped shape
    shape_type shape;
    shape.push_back(random_polygon(rnd, 3, 16, 0, 64, 10, 90));
    const bool evenodd = (n & 1) != 0;
    const svg::rect_type clip = { static_cast<std::int16_t>(rnd.range(0, 30)),  static_cast<std::int16_t>(rnd.range(0, 30)),
                                  static_cast<std::int16_t>(rnd.range(34, 64)), static_cast<std::int16_t>(rnd.range(34, 64)) };
    test::canvas clipped(64, 64);
    (void)fill(clipped, shape, 1U << 20U, evenodd, &clip);
    CHECK(clipped.outside == 0U);

    // the same shape moved into a big canvas
    shape_type moved = shape;
    for (std::size_t i = 0U; i < moved[0].size(); ++i) {
      moved[0][i].x += 128 * 64;
      moved[0][i].y += 128 * 64;
    }
    test::canvas full(320, 320);
    (void)fill(full, moved, 1U << 20U, evenodd);

    for (int y = 0; y < 64; ++y) {
      for (int x = 0; x < 64; ++x) {
        const bool inside = (x >= clip.left) && (x < clip.right) && (y >= clip.top) && (y < clip.bottom);
        CAPTURE(n, x, y);
        if (inside) {
          // the clipped edges are rounded to 1/64 pixel
          REQUIRE(std::abs(static_cast<int>(clipped.alpha(x, y)) - static_cast<int>(full.alpha(x + 128, y + 128))) <= 8);
        }
        else {
          REQUIRE(clipped.alpha(x, y) == 0U);
        }
      }
    }
  }
}


TEST_CASE("clipped shapes with any memory size", "[raster]")
{
  test::random rnd(6U);
  for (int n = 0; n < 40; ++n) {
    shape_type shape;
    shape.push_back(random_polygon(rnd, 3, 30, -20, 84, 10, 120));
    test::canvas reference(64, 64);
    (void)fill(reference, shape, 1U << 20U);
    // a row of the 64 pixel wide clip needs 66 cells
    static const std::size_t sizes[] = { 2048U, 600U, 132U };
    for (std::size_t s = 0U; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
      test::canvas cv(64, 64);
      const fill_result r = fill(cv, shape, sizes[s]);
      CAPTURE(n, sizes[s]);
      CHECK_FALSE(r.skipped);
      CHECK(cv.crc() == reference.crc());
      CHECK(cv.outside == 0U);
    }
  }
}


TEST_CASE("shape covers the clip", "[raster]")
{
  // all edges are outside
  test::canvas cv(16, 12);
  (void)fill(cv, shape_type(1U, rect(-100, -100, 200, 200)), 256U);
  CHECK(cv.alpha_sum() == 16U * 12U * 255U);
  CHECK(cv.outside == 0U);

  // shapes outside of the clip paint nothing
  test::canvas cv2(16, 12);
  shape_type outside;
  outside.push_back(rect(-50, 2, -10, 8));
  outside.push_back(rect(20, 2, 50, 8));
  outside.push_back(rect(2, -50, 8, -10));
  outside.push_back(rect(2, 20, 8, 50));
  (void)fill(cv2, outside, 256U);
  CHECK(cv2.pixels == 0U);
}


TEST_CASE("degenerated shapes", "[raster]")
{
  test::canvas cv(16, 16);
  shape_type shape;
  shape.push_back(contour_type());                       // empty
  shape.push_back(contour_type(1U, pt(3, 3)));           // point
  shape.push_back(rect(2, 5, 9, 5));                     // no height
  shape.push_back(rect(5, 2, 5, 9));                     // no width
  (void)fill(cv, shape, 1024U);
  CHECK(cv.pixels == 0U);

  // an empty clip
  const svg::rect_type none = { 5, 5, 5, 5 };
  (void)fill(cv, shape_type(1U, rect(0, 0, 16, 16)), 1024U, false, &none);
  CHECK(cv.pixels == 0U);

  // far outside coordinates
  shape_type huge(1U, contour_type());
  huge[0].push_back(pt(-4000000, -4000000));
  huge[0].push_back(pt(4000000, -3000000));
  huge[0].push_back(pt(8, 4000000));
  (void)fill(cv, huge, 1024U);
  CHECK(cv.outside == 0U);
  CHECK(cv.alpha(8, 8) == 255U);
}


TEST_CASE("output functions", "[raster]")
{
  // the native functions get the same pixels as the fallbacks
  test::random rnd(7U);
  for (int n = 0; n < 50; ++n) {
    shape_type shape;
    shape.push_back(random_polygon(rnd, 3, 12, 32, 32, 8, 40));
    test::canvas        fallback(64, 64);
    test::canvas_native native(64, 64);
    (void)fill(fallback, shape, 8192U);
    (void)fill(native, shape, 8192U);
    CHECK(native.crc() == fallback.crc());
    CHECK(native.pixels < fallback.pixels);
  }
}
