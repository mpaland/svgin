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
// \brief svg test suite, numbers, lengths and colors
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

#include <cmath>
#include <cstdio>

using namespace svg::detail;


namespace {

// result of a parsed number
struct parsed
{
  bool        ok;
  double      value;
  std::size_t used;     // parsed characters
};


parsed num(const std::string& text)
{
  const char* p = text.data();
  fix_type v = 12345;
  parsed r;
  r.ok    = parse::number(p, text.data() + text.size(), v);
  r.value = v / 65536.0;
  r.used  = static_cast<std::size_t>(p - text.data());
  return r;
}


// check a number: value and parsed characters
#define CHECK_NUMBER(text, expected, chars)  do { const parsed r_ = num(text); CHECK(r_.ok); \
                                                  CHECK(std::fabs(r_.value - (expected)) <= 1.0 / 65536.0); CHECK(r_.used == (chars)); } while (0)

#define CHECK_NO_NUMBER(text)                do { const parsed r_ = num(text); CHECK_FALSE(r_.ok); CHECK(r_.used == 0U); } while (0)


// parse a color, 0 if it's not valid
svg::color_type col(const std::string& text)
{
  const slice_type s = { text.data(), text.data() + text.size() };
  svg::color_type c = 0x12345678U;
  return parse::color(s, c) ? c : 0U;
}

} // namespace


TEST_CASE("numbers", "[number]")
{
  CHECK_NUMBER("0", 0.0, 1U);
  CHECK_NUMBER("1", 1.0, 1U);
  CHECK_NUMBER("-1", -1.0, 2U);
  CHECK_NUMBER("+1", 1.0, 2U);
  CHECK_NUMBER("123", 123.0, 3U);
  CHECK_NUMBER("32767", 32767.0, 5U);
  CHECK_NUMBER("-32767", -32767.0, 6U);
  CHECK_NUMBER("0.5", 0.5, 3U);
  CHECK_NUMBER(".5", 0.5, 2U);
  CHECK_NUMBER("-.5", -0.5, 3U);
  CHECK_NUMBER("5.", 5.0, 2U);
  CHECK_NUMBER("0.25", 0.25, 4U);
  CHECK_NUMBER("3.14159265358979", 3.14159265358979, 16U);
  CHECK_NUMBER("0.0001", 0.0001, 6U);
  CHECK_NUMBER("0.00001", 0.00001, 7U);
  CHECK_NUMBER("123.456", 123.456, 7U);
  CHECK_NUMBER("-123.456", -123.456, 8U);
  CHECK_NUMBER("32767.9999", 32767.9999, 10U);
  CHECK_NUMBER("007", 7.0, 3U);
  CHECK_NUMBER("0.999999999999", 1.0, 14U);
}


TEST_CASE("numbers with exponent", "[number]")
{
  CHECK_NUMBER("1e2", 100.0, 3U);
  CHECK_NUMBER("1E2", 100.0, 3U);
  CHECK_NUMBER("1e+2", 100.0, 4U);
  CHECK_NUMBER("1e-2", 0.01, 4U);
  CHECK_NUMBER("1.5e3", 1500.0, 5U);
  CHECK_NUMBER("-2.5e-1", -0.25, 7U);
  CHECK_NUMBER(".5e1", 5.0, 4U);
  // the mantissa has a resolution of 2^-32, which is scaled by the exponent
  CHECK(std::fabs(num("1.23456789e4").value - 12345.6789) < 0.0002);
  CHECK(num("1.23456789e4").used == 12U);
  CHECK_NUMBER("12345.6789e-4", 1.23456789, 13U);
  CHECK_NUMBER("1e0", 1.0, 3U);
  CHECK_NUMBER("1e-20", 0.0, 5U);
  CHECK_NUMBER("0e99", 0.0, 4U);
  // not an exponent but a unit or the next token
  CHECK_NUMBER("1em", 1.0, 1U);
  CHECK_NUMBER("1ex", 1.0, 1U);
  CHECK_NUMBER("1e", 1.0, 1U);
  CHECK_NUMBER("1e+", 1.0, 1U);
  CHECK_NUMBER("1e-x", 1.0, 1U);
}


TEST_CASE("end of a number", "[number]")
{
  CHECK_NUMBER("12 34", 12.0, 2U);
  CHECK_NUMBER("12,34", 12.0, 2U);
  CHECK_NUMBER("12-34", 12.0, 2U);
  CHECK_NUMBER("1.5.5", 1.5, 3U);
  CHECK_NUMBER("1.5-2", 1.5, 3U);
  CHECK_NUMBER("12px", 12.0, 2U);
  CHECK_NUMBER("50%", 50.0, 2U);
  CHECK_NUMBER("0x10", 0.0, 1U);
  CHECK_NO_NUMBER("");
  CHECK_NO_NUMBER(" 1");
  CHECK_NO_NUMBER("-");
  CHECK_NO_NUMBER("+");
  CHECK_NO_NUMBER(".");
  CHECK_NO_NUMBER("-.");
  CHECK_NO_NUMBER("e5");
  CHECK_NO_NUMBER("abc");
  CHECK_NO_NUMBER("--1");
  CHECK_NO_NUMBER("nan");
  CHECK_NO_NUMBER("inf");
  CHECK_NO_NUMBER(",1");
}


TEST_CASE("numbers out of range", "[number]")
{
  // saturation, not an error
  CHECK(num("32768").value > 32767.99);
  CHECK(num("99999").value > 32767.99);
  CHECK(num("-99999").value < -32767.99);
  CHECK(num("123456789012345678901234567890").value > 32767.99);
  CHECK(num("123456789012345678901234567890").used == 30U);
  CHECK(num("1e99").value > 32767.99);
  CHECK(num("1e99").used == 4U);
  CHECK(num("-1e99").value < -32767.99);
  CHECK(num("1e999999999999").value > 32767.99);
  CHECK(num("1e-999999999999").value == 0.0);
  CHECK(num("0.00000000000000000000000000000000000001").value == 0.0);
  CHECK(num("0.99999999999999999999999999999999999999").value == 1.0);
}


TEST_CASE("random numbers", "[number]")
{
  test::random rnd(21U);
  for (int n = 0; n < 20000; ++n) {
    const int ip   = rnd.range(0, 32766);
    const int fp   = rnd.range(0, 999999);
    const bool neg = rnd.range(0, 1) != 0;
    const int digits = rnd.range(1, 6);
    char text[48];
    std::snprintf(text, sizeof(text), "%s%d.%0*d", neg ? "-" : "", ip, digits, fp % static_cast<int>(std::pow(10.0, digits)));
    const double expected = std::atof(text);
    const parsed r = num(text);
    CAPTURE(text);
    REQUIRE(r.ok);
    REQUIRE(std::fabs(r.value - expected) <= 0.51 / 65536.0);
    REQUIRE(r.used == std::string(text).size());
  }
}


TEST_CASE("lists of numbers", "[number]")
{
  fix_type v[6];
  const auto list = [&v](const std::string& text, std::uint32_t count, std::size_t& used) {
    const char* p = text.data();
    const std::uint32_t n = parse::numbers(p, text.data() + text.size(), v, count);
    used = static_cast<std::size_t>(p - text.data());
    return n;
  };
  std::size_t used = 0U;
  CHECK(list("1 2 3", 6U, used) == 3U);
  CHECK(used == 5U);
  CHECK(v[2] == 3 * FIX_ONE);
  CHECK(list("1,2,3", 6U, used) == 3U);
  CHECK(list(" 1 , 2\t,\n3 ", 6U, used) == 3U);
  CHECK(used == 10U);
  CHECK(list("1-2+3.5.25", 6U, used) == 4U);
  CHECK(v[1] == -2 * FIX_ONE);
  CHECK(v[3] == FIX_ONE / 4);
  CHECK(list("1 2 3", 2U, used) == 2U);
  CHECK(used == 3U);
  CHECK(list("1,,2", 6U, used) == 1U);
  CHECK(used == 1U);
  CHECK(list("1 x", 6U, used) == 1U);
  CHECK(used == 1U);
  CHECK(list("", 6U, used) == 0U);
  CHECK(list(", 1", 6U, used) == 0U);
  CHECK(used == 0U);
  CHECK(list("1", 0U, used) == 0U);
}


TEST_CASE("lengths", "[number]")
{
  const auto len = [](const std::string& text, bool& percent) {
    const char* p = text.data();
    fix_type v = 0;
    percent = false;
    return parse::length(p, text.data() + text.size(), v, percent) ? v / 65536.0 : -1.0;
  };
  bool percent = false;
  CHECK(len("100", percent) == 100.0);
  CHECK_FALSE(percent);
  CHECK(len(" 100px", percent) == 100.0);
  CHECK(len("1in", percent) == SVG_CFG_DPI);
  CHECK(std::fabs(len("72pt", percent) - SVG_CFG_DPI) < 0.01);
  CHECK(std::fabs(len("6pc", percent) - SVG_CFG_DPI) < 0.01);
  CHECK(std::fabs(len("25.4mm", percent) - SVG_CFG_DPI) < 0.01);
  CHECK(std::fabs(len("2.54cm", percent) - SVG_CFG_DPI) < 0.01);
  CHECK(len("50%", percent) == 50.0);
  CHECK(percent);
  CHECK(len("12abc", percent) == 12.0);
  CHECK_FALSE(percent);
  CHECK(len("abc", percent) == -1.0);
  CHECK(len("", percent) == -1.0);
  // saturation
  CHECK(len("30000in", percent) > 32767.99);
}


TEST_CASE("colors", "[color]")
{
  CHECK(col("#000000") == 0xFF000000U);
  CHECK(col("#ffffff") == 0xFFFFFFFFU);
  CHECK(col("#FFFFFF") == 0xFFFFFFFFU);
  CHECK(col("#12aBcD") == 0xFF12ABCDU);
  CHECK(col("#fff") == 0xFFFFFFFFU);
  CHECK(col("#1a2") == 0xFF11AA22U);
  CHECK(col("  #F00  ") == 0xFFFF0000U);
  CHECK(col("#") == 0U);
  CHECK(col("#ff") == 0U);
  CHECK(col("#ffff") == 0U);
  CHECK(col("#fffff") == 0U);
  CHECK(col("#fffffff") == 0U);
  CHECK(col("#ggg") == 0U);
  CHECK(col("#12345g") == 0U);
  CHECK(col("# fff") == 0U);

  CHECK(col("rgb(255,0,0)") == 0xFFFF0000U);
  CHECK(col("rgb( 1 , 2 , 3 )") == 0xFF010203U);
  CHECK(col("rgb(1 2 3)") == 0xFF010203U);
  CHECK(col("RGB(10,20,30)") == 0xFF0A141EU);
  CHECK(col("rgb(100%,0%,50%)") == 0xFFFF0080U);
  CHECK(col("rgb(12.5%, 0.4%, 99.9%)") == 0xFF2001FFU);
  // values out of range are limited
  CHECK(col("rgb(300,-5,1e9)") == 0xFFFF00FFU);
  CHECK(col("rgb(200%,-10%,100%)") == 0xFFFF00FFU);
  CHECK(col("rgb(1,2)") == 0U);
  CHECK(col("rgb(1,2,3") == 0U);
  CHECK(col("rgb(1,2,3,4)") == 0U);
  CHECK(col("rgb(1,2,3) x") == 0U);
  CHECK(col("rgb(a,b,c)") == 0U);
  CHECK(col("rgb()") == 0U);
  CHECK(col("rgb") == 0U);

  CHECK(col("black") == 0xFF000000U);
  CHECK(col("white") == 0xFFFFFFFFU);
  CHECK(col("red") == 0xFFFF0000U);
  CHECK(col("lime") == 0xFF00FF00U);
  CHECK(col("blue") == 0xFF0000FFU);
  CHECK(col("aqua") == 0xFF00FFFFU);
  CHECK(col("yellow") == 0xFFFFFF00U);
  CHECK(col("fuchsia") == 0xFFFF00FFU);
  CHECK(col("gray") == 0xFF808080U);
  CHECK(col("silver") == 0xFFC0C0C0U);
  CHECK(col("maroon") == 0xFF800000U);
  CHECK(col("olive") == 0xFF808000U);
  CHECK(col("green") == 0xFF008000U);
  CHECK(col("purple") == 0xFF800080U);
  CHECK(col("teal") == 0xFF008080U);
  CHECK(col("navy") == 0xFF000080U);
  CHECK(col(" Red ") == 0xFFFF0000U);
  CHECK(col("BLUE") == 0xFF0000FFU);
  CHECK(col("") == 0U);
  CHECK(col("   ") == 0U);
  CHECK(col("re") == 0U);
  CHECK(col("redd") == 0U);
  CHECK(col("none") == 0U);
  CHECK(col("currentColor") == 0U);
  CHECK(col("notacolor") == 0U);
  CHECK(col("zzz") == 0U);
  CHECK(col("a") == 0U);

#ifdef SVG_SUPPORT_COLOR_NAMES
  CHECK(col("aliceblue") == 0xFFF0F8FFU);
  CHECK(col("yellowgreen") == 0xFF9ACD32U);
  CHECK(col("orange") == 0xFFFFA500U);
  CHECK(col("darkgray") == 0xFFA9A9A9U);
  CHECK(col("darkgrey") == 0xFFA9A9A9U);
  CHECK(col("darkgreen") == 0xFF006400U);
  CHECK(col("lightgoldenrodyellow") == 0xFFFAFAD2U);
  CHECK(col("LightSteelBlue") == 0xFFB0C4DEU);
  CHECK(col("mediumspringgreen") == 0xFF00FA9AU);
  CHECK(col("rebeccapurple") == 0U);
#else
  CHECK(col("orange") == 0U);
  CHECK(col("aliceblue") == 0U);
#endif
}


#ifdef SVG_SUPPORT_COLOR_NAMES

TEST_CASE("all color keywords", "[color]")
{
  // every keyword of SVG 1.1 is found, this also proves the order of the table
  static const char* names[] = {
    "aliceblue", "antiquewhite", "aqua", "aquamarine", "azure", "beige", "bisque", "black", "blanchedalmond", "blue", "blueviolet",
    "brown", "burlywood", "cadetblue", "chartreuse", "chocolate", "coral", "cornflowerblue", "cornsilk", "crimson", "cyan", "darkblue",
    "darkcyan", "darkgoldenrod", "darkgray", "darkgreen", "darkgrey", "darkkhaki", "darkmagenta", "darkolivegreen", "darkorange",
    "darkorchid", "darkred", "darksalmon", "darkseagreen", "darkslateblue", "darkslategray", "darkslategrey", "darkturquoise",
    "darkviolet", "deeppink", "deepskyblue", "dimgray", "dimgrey", "dodgerblue", "firebrick", "floralwhite", "forestgreen", "fuchsia",
    "gainsboro", "ghostwhite", "gold", "goldenrod", "gray", "green", "greenyellow", "grey", "honeydew", "hotpink", "indianred",
    "indigo", "ivory", "khaki", "lavender", "lavenderblush", "lawngreen", "lemonchiffon", "lightblue", "lightcoral", "lightcyan",
    "lightgoldenrodyellow", "lightgray", "lightgreen", "lightgrey", "lightpink", "lightsalmon", "lightseagreen", "lightskyblue",
    "lightslategray", "lightslategrey", "lightsteelblue", "lightyellow", "lime", "limegreen", "linen", "magenta", "maroon",
    "mediumaquamarine", "mediumblue", "mediumorchid", "mediumpurple", "mediumseagreen", "mediumslateblue", "mediumspringgreen",
    "mediumturquoise", "mediumvioletred", "midnightblue", "mintcream", "mistyrose", "moccasin", "navajowhite", "navy", "oldlace",
    "olive", "olivedrab", "orange", "orangered", "orchid", "palegoldenrod", "palegreen", "paleturquoise", "palevioletred",
    "papayawhip", "peachpuff", "peru", "pink", "plum", "powderblue", "purple", "red", "rosybrown", "royalblue", "saddlebrown",
    "salmon", "sandybrown", "seagreen", "seashell", "sienna", "silver", "skyblue", "slateblue", "slategray", "slategrey", "snow",
    "springgreen", "steelblue", "tan", "teal", "thistle", "tomato", "turquoise", "violet", "wheat", "white", "whitesmoke", "yellow",
    "yellowgreen"
  };
  CHECK(sizeof(names) / sizeof(names[0]) == 147U);
  for (std::size_t i = 0U; i < sizeof(names) / sizeof(names[0]); ++i) {
    CAPTURE(names[i]);
    CHECK((col(names[i]) >> 24U) == 0xFFU);
    // a keyword with one more or one less character is not a color
    CHECK(col(std::string(names[i]) + "x") == 0U);
    CHECK(col(std::string(names[i]).substr(1)) == 0U);
  }
}

#endif
