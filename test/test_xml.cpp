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
// \brief svg test suite, XML tokenizer
//
///////////////////////////////////////////////////////////////////////////////

#include "test_common.hpp"

using namespace svg::detail;


namespace {

// slice to string
std::string str(const slice_type& s)
{
  return std::string(s.begin, s.end);
}


// all tokens of a document as text: <name attr=value ...> for a start tag, <name/> for an empty element, </name> for an end tag
std::string tokens(const std::string& doc, std::uint32_t limit = 0xFFFFFFFFU)
{
  budget work;
  work.set(limit);
  xml x(work);
  x.set(doc.data(), doc.data() + doc.size());
  std::string out;
  slice_type name, attr, value;
  for (int n = 0; n < 100000; ++n) {
    const int token = x.next(name);
    if (token == xml::tag_end) {
      return out;
    }
    if (token == xml::tag_close) {
      out += "</" + str(name) + ">";
      continue;
    }
    out += "<" + str(name);
    while (x.attr(attr, value)) {
      out += " " + str(attr) + "=" + str(value);
    }
    out += x.empty() ? "/>" : ">";
  }
  return out + " ENDLESS";
}

} // namespace


TEST_CASE("slices", "[xml]")
{
  const std::string text = "  hello world \t\r\n";
  const slice_type s = { text.data(), text.data() + text.size() };
  CHECK(str(trim(s)) == "hello world");
  const slice_type hello = { text.data() + 2, text.data() + 7 };
  CHECK(equal(hello, "hello"));
  CHECK_FALSE(equal(hello, "hell"));
  CHECK_FALSE(equal(hello, "hello!"));
  CHECK_FALSE(equal(hello, ""));
  CHECK(equal(hello, hello));
  CHECK_FALSE(equal(hello, s));
  const slice_type none = { text.data(), text.data() };
  CHECK(equal(none, ""));
  CHECK(str(trim(none)).empty());
  const std::string blank = " \t ";
  const slice_type b = { blank.data(), blank.data() + blank.size() };
  CHECK(str(trim(b)).empty());
  CHECK(is_space(' '));
  CHECK_FALSE(is_space('x'));
  CHECK(is_digit('7'));
  CHECK_FALSE(is_digit('/'));
}


TEST_CASE("tags and attributes", "[xml]")
{
  CHECK(tokens("<svg></svg>") == "<svg></svg>");
  CHECK(tokens("<svg/>") == "<svg/>");
  CHECK(tokens("<svg />") == "<svg/>");
  CHECK(tokens("<a><b/><c></c></a>") == "<a><b/><c></c></a>");
  CHECK(tokens("<rect x=\"1\" y='2'/>") == "<rect x=1 y=2/>");
  CHECK(tokens("<rect  x = \"1\"\n\ty\r\n=\t'2' />") == "<rect x=1 y=2/>");
  // quotes inside of the other quotes, tag characters inside of values
  CHECK(tokens("<a b=\"it's > / <\" c='say \"x\"'>") == "<a b=it's > / < c=say \"x\">");
  // names with prefix and other characters
  CHECK(tokens("<svg:g xlink:href=\"#a\" xml:id=\"b-1_2.c\"/>") == "<svg:g xlink:href=#a xml:id=b-1_2.c/>");
  // empty values and attributes without value
  CHECK(tokens("<a b=\"\" c d=''/>") == "<a b= c= d=/>");
  // values without quotes
  CHECK(tokens("<a b=1 c=two>") == "<a b=1 c=two>");
  // text is skipped
  CHECK(tokens("text<a>more &amp; text</a>end") == "<a></a>");
  CHECK(tokens("<a>1 &lt; 2</a>") == "<a></a>");
  CHECK(tokens("") == "");
  CHECK(tokens("just text") == "");
}


TEST_CASE("comments, instructions and declarations", "[xml]")
{
  CHECK(tokens("<?xml version=\"1.0\" encoding=\"UTF-8\"?><svg/>") == "<svg/>");
  CHECK(tokens("<a><!-- comment --></a>") == "<a></a>");
  CHECK(tokens("<a><!-- <b> -> -- > <c/> --></a>") == "<a></a>");
  CHECK(tokens("<a><!----></a>") == "<a></a>");
  CHECK(tokens("<a><![CDATA[ <b> ]] > ]]></a>") == "<a></a>");
  CHECK(tokens("<a><?php echo '<b>'; ?></a>") == "<a></a>");
  // document type with an internal subset: entities are never expanded
  CHECK(tokens("<!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\" \"http://www.w3.org/Graphics/SVG/1.1/DTD/svg11.dtd\"><svg/>") == "<svg/>");
  CHECK(tokens("<!DOCTYPE svg [ <!ENTITY a \"<b>>]\"> <!ENTITY c '&a;&a;'> ]><svg d=\"&c;\"/>") == "<svg d=&c;/>");
  CHECK(tokens("<!DOCTYPE svg [ <!ELEMENT x (y)> ] ><a/>") == "<a/>");
}


TEST_CASE("malformed documents", "[xml]")
{
  // not closed constructs end the document
  CHECK(tokens("<a><!-- no end") == "<a>");
  CHECK(tokens("<a><![CDATA[ no end") == "<a>");
  CHECK(tokens("<a><?pi no end") == "<a>");
  CHECK(tokens("<a><!DOCTYPE [ no end") == "<a>");
  CHECK(tokens("<a b=\"no end") == "<a b=no end>");
  CHECK(tokens("<a b='no end") == "<a b=no end>");
  CHECK(tokens("<a b") == "<a b=>");
  CHECK(tokens("<a b=") == "<a b=>");
  CHECK(tokens("<a") == "<a>");
  CHECK(tokens("<") == "");
  CHECK(tokens("</") == "</>");
  CHECK(tokens("</a") == "</a>");
  // a tag inside of a tag ends it
  CHECK(tokens("<a b=\"1\" <c/>") == "<a b=1><c/>");
  CHECK(tokens("<a <b>") == "<a><b>");
  CHECK(tokens("</a <b>") == "</a><b>");
  // tags without a name are text
  CHECK(tokens("< a><>< /><b/>") == "<b/>");
  CHECK(tokens("<a/ b='1'>") == "<a b=1>");
  CHECK(tokens("<a =1>") == "<a =1>");
  CHECK(tokens("<a b==2>") == "<a b==2>");
  CHECK(tokens("</a b='1'>") == "</a>");
  CHECK(tokens("</>") == "</>");
  // bytes of any value
  const std::string binary = std::string("<a\0b='\x01\xff'>\0<c/>", 16);
  CHECK(tokens(binary).substr(0, 2) == "<a");
  CHECK(tokens(binary).find("<c/>") != std::string::npos);
}


TEST_CASE("every start of a document", "[xml]")
{
  // the tokenizer makes progress and stays inside of the document for every truncation
  const std::string doc =
    "<?xml version=\"1.0\"?>\n<!DOCTYPE svg [<!ENTITY e \"x\">]>\n"
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"10\" height='20'>\n"
    "  <!-- comment --><g id=\"a\"><rect x=\"1\" y=\"2\"/><![CDATA[ data ]]></g>\n"
    "  <path d=\"M0 0 L10 10\" />text</svg>\n";
  for (std::size_t n = 0U; n <= doc.size(); ++n) {
    // an own buffer without anything behind
    std::vector<char> part(doc.begin(), doc.begin() + static_cast<std::ptrdiff_t>(n));
    budget work;
    work.set(0xFFFFFFFFU);
    xml x(work);
    x.set(part.data(), part.data() + part.size());
    slice_type name, attr, value;
    int count = 0;
    for (;;) {
      const int token = x.next(name);
      if (token == xml::tag_end) {
        break;
      }
      REQUIRE(name.begin >= part.data());
      REQUIRE(name.end <= part.data() + part.size());
      REQUIRE(name.begin <= name.end);
      if (token == xml::tag_open) {
        while (x.attr(attr, value)) {
          REQUIRE(attr.begin >= part.data());
          REQUIRE(value.end <= part.data() + part.size());
          REQUIRE(value.begin <= value.end);
        }
      }
      REQUIRE(++count < 100);
    }
  }
  CHECK(tokens(doc) == "<svg xmlns=http://www.w3.org/2000/svg width=10 height=20><g id=a><rect x=1 y=2/></g><path d=M0 0 L10 10/></svg>");
}


TEST_CASE("skip and seek", "[xml]")
{
  const std::string doc = "<a><b x='1'><c/><d><e/></d></b><f y='2'/><g></g></a>";
  budget work;
  work.set(0xFFFFFFFFU);
  xml x(work);
  x.set(doc.data(), doc.data() + doc.size());
  slice_type name, attr, value;

  REQUIRE(x.next(name) == xml::tag_open);     // a
  REQUIRE(x.next(name) == xml::tag_open);     // b, its attributes are not read
  CHECK(str(name) == "b");
  const char* b = x.tag();
  CHECK(x.tell() == b);
  x.skip();
  REQUIRE(x.next(name) == xml::tag_open);     // f
  CHECK(str(name) == "f");
  const char* f = x.tag();
  REQUIRE(x.attr(attr, value));
  CHECK(str(attr) == "y");
  CHECK_FALSE(x.attr(attr, value));
  CHECK(x.empty());
  // an empty element has nothing to skip
  x.skip();
  REQUIRE(x.next(name) == xml::tag_open);     // g
  CHECK(str(name) == "g");
  CHECK_FALSE(x.attr(attr, value));
  CHECK_FALSE(x.empty());
  x.skip();
  REQUIRE(x.next(name) == xml::tag_close);    // a
  CHECK(str(name) == "a");
  CHECK(x.next(name) == xml::tag_end);
  CHECK(x.next(name) == xml::tag_end);

  // back to an element
  x.seek(b);
  REQUIRE(x.next(name) == xml::tag_open);
  CHECK(str(name) == "b");
  REQUIRE(x.attr(attr, value));
  CHECK(str(value) == "1");
  x.seek(f);
  REQUIRE(x.next(name) == xml::tag_open);
  CHECK(str(name) == "f");

  // skip of an element which is not closed ends the document
  const std::string open = "<a><b><c></b>";
  x.set(open.data(), open.data() + open.size());
  REQUIRE(x.next(name) == xml::tag_open);
  x.skip();
  CHECK(x.next(name) == xml::tag_end);

  // no document
  x.set(nullptr, nullptr);
  CHECK(x.next(name) == xml::tag_end);
  x.skip();
  CHECK_FALSE(x.attr(attr, value));
}


TEST_CASE("work limit of the tokenizer", "[xml]")
{
  const std::string doc = "<a><b x='1'/><c y='2'/><d/><e/><f/><g/><h/></a>";
  // the document ends where the limit is reached
  std::string last;
  for (std::uint32_t limit = 1U; limit < 200U; ++limit) {
    const std::string t = tokens(doc, limit);
    CAPTURE(limit, t);
    CHECK(t.find("ENDLESS") == std::string::npos);
    CHECK(t.size() >= last.size());
    last = t;
  }
  CHECK(last == tokens(doc));
  CHECK(tokens(doc, 1U).empty());
}
