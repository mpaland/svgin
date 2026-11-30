# An SVG Renderer for Embedded Systems

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Standard](https://img.shields.io/badge/c%2B%2B-11-blue.svg)](https://en.wikipedia.org/wiki/C%2B%2B11)

`svg.h` is a renderer for the static and secure subset of [SVG Tiny 1.2](https://www.w3.org/TR/SVGTiny12/) in a single
C++11 header. It is made for microcontrollers: icons, symbols and graphics of a user interface are rendered directly
out of the flash memory to any display, with a few hundred bytes of RAM.


## Highlights and Design Goals

- **No heap**: no `malloc`, no `new`. All working memory is one buffer which you provide, its size is the RAM limit
- **No floating point**: 16.16 fixed point math only, no `float`, no `double`, no math library
- **No library**: the object file refers to nothing but `memcpy`/`memset` which the compiler itself may create.
  No exceptions, no RTTI, no recursion
- **No tree**: the document is a constant buffer (flash) which is rendered in document order, it is never copied
  or modified
- **Anti aliased**: exact area coverage with 256 levels, nonzero and even-odd fill rule
- **Complete geometry**: paths with all commands, basic shapes, transformations, strokes with all caps and joins,
  dashes, linear and radial gradients, opacities, `use` and `switch`
- **Small**: a switch for every feature, the profile for icons has about 20 KB of code. And a micro renderer
  for filled icons in 4 to 5 KB
- **Robust**: any input is rendered without a crash, an endless loop or an access outside of its buffers. A document
  can't run code, load a resource or allocate memory. Fuzzed and tested with ASan and UBSan
- **Tested**: with the complete W3C SVG Tiny 1.2 test suite, the pixels are the same with MSVC, GCC and clang
- Simple output: only one function to draw a pixel is mandatory
- MIT license


## Usage

Add `svg.h` to your project and implement the output. This is all it needs for a display with a frame buffer:

```cpp
#include "svg.h"

class display : public svg::output
{
public:
  // color is ARGB, its alpha is the opacity of the pixel
  void pixel(std::int16_t x, std::int16_t y, svg::color_type color) override
  {
    frame_buffer_blend(x, y, color);
  }
};

display              out;
static std::uint8_t  ram[1024];
svg::renderer        renderer(out, ram, sizeof(ram));

// render at position 10, 20 in its own size
renderer.render(icon, icon_size, 10, 20);

// ... scaled by 1.5
renderer.render(icon, icon_size, 10, 20, svg::scale(3U, 2U));

// ... or fitted into a rectangle: left, top, right, bottom
const svg::rect_type area = { 0, 0, 64, 64 };
renderer.render(icon, icon_size, area);
```

The document is a memory buffer with its length, it needs no terminating zero. `info()` returns the size of a
document in pixel without drawing it. All `render()` functions take an optional clipping rectangle.


### Output

| Function | | |
|---|---|---|
| `pixel(x, y, color)` | mandatory | One pixel, the alpha of the color is the opacity of the paint multiplied by the coverage of the pixel |
| `span(x0, x1, y, color)` | optional | Horizontal line of pixels with the same color, `x1` is included |
| `box(rect, color)` | optional | Filled rectangle, right and bottom are outside |
| `line()`, `circle()`, `disc()` | optional | Native shapes for hardware which draws them itself, enabled by `renderer::native_shapes()` |
| `progress()` | optional | Called for every element, return false to stop the rendering. The place for a watchdog |

Without native shapes every output gets exactly the same pixels, so a display driver with fast `span()` and `box()`
functions only makes the rendering faster.


### Memory

The RAM buffer is the only memory which is used beside the stack. A bigger buffer makes the rendering faster,
a smaller one never makes it fail: what doesn't fit is left out and the rendering goes on.

- The rasterizer needs 2 bytes per pixel of the *width* of a shape for one row, more rows are rendered at once
  if there's more memory
- Every open group takes one state: 100 bytes, 72 bytes with the icon profile
- A gradient takes 256 bytes for its colors (`SVG_CFG_GRADIENT_LUT_SIZE`), the cache of ids 64 bytes

An icon of 48 x 48 pixel is rendered with 512 bytes, all 496 documents of the W3C test suite are rendered completely
with 4096 bytes at 480 x 360 pixel. The result of `render()` is `svg::complete` or a bit mask:

| Result | |
|---|---|
| `limit_ram` | Elements are left out, the RAM buffer is too small for them. `skipped()` returns their number |
| `limit_depth` | Elements are left out, they are nested deeper than `SVG_CFG_MAX_DEPTH` |
| `limit_dash` | Strokes are solid, their dash array is longer than `SVG_CFG_MAX_DASHES` |
| `limit_work` | Rendering is stopped, the work budget is spent: see `SVG_CFG_WORK_BUDGET` |
| `aborted` | Rendering is stopped by `progress()` |
| `no_document` | Nothing is rendered, the buffer has no `svg` element |


## Features

[doc/features.md](doc/features.md) is the complete list of all elements, attributes and properties.
In short:

| | |
|---|---|
| Rendered | `svg`, `g`, `defs`, `use`, `switch`, `a`, `path`, `rect`, `circle`, `ellipse`, `line`, `polyline`, `polygon`, `linearGradient`, `radialGradient`, `stop`, `solidColor` |
| Painting | Fill and stroke with color, gradient or `currentColor`, fill rule, all opacities, stroke width, caps, joins, miter limit, dashes, non scaling stroke, `viewport-fill` |
| Structure | `viewBox`, `preserveAspectRatio`, units, `transform`, `display`, `visibility`, conditional processing, `style` attribute |
| Skipped | Text and fonts (planned), images, animation, audio, video, metadata, unknown elements |
| Rejected | Scripts, external references, expansion of entities |


## A Small Renderer

The complete renderer is about 28 to 38 KB of code. A user interface with a set of icons needs far less, so every
feature has a switch to remove it from the build. `SVG_PROFILE_ICON` sets the switches of all what icons normally
don't have:

| Configuration | Code `-Os` | Code `-Oz` |
|---|---|---|
| All features | 38.4 KB | 28.1 KB |
| `SVG_PROFILE_ICON`: paths, shapes, transformations, fill and stroke with a color | 26.9 KB | 20.3 KB |
| ... and `SVG_DISABLE_SUPPORT_STROKE`: filled icons | 22.0 KB | 16.9 KB |
| ... and `SVG_DISABLE_SUPPORT_SHAPES`, `SVG_DISABLE_SUPPORT_TRANSFORM`: filled paths | 18.8 KB | 14.7 KB |
| `SVG_PROFILE_MICRO`: an own small renderer for the filled paths of an icon | 5.9 KB | 4.9 KB |
| ... and `SVG_DISABLE_SUPPORT_ARC` | 4.8 KB | 4.2 KB |

Cortex-M4, clang 21, without the constants of 0.2 to 5.6 KB. An icon which needs only the features of a
configuration is rendered with exactly the same pixels by all configurations of the complete renderer. All switches
with their savings are listed in [doc/features.md](doc/features.md#compile-time-switches).

The micro profile is another renderer behind the same interface. It needs 100 bytes of RAM for an icon of 48 pixel
and 0.9 KB of stack, and renders paths with a fill color, a fill rule and an opacity: no strokes, no shapes, no
transformations. See [doc/features.md](doc/features.md#micro-profile) for what it takes.


## Configuration

All settings are optional. Define them globally, or define `SVG_INCLUDE_CONFIG_H` and set them in a file `svg_config.h`,
see [svg_config_template.h](svg_config_template.h).

| Define | Default | |
|---|---|---|
| `SVG_INCLUDE_CONFIG_H` | - | Include `svg_config.h` |
| `SVG_PROFILE_ICON` | - | Small renderer for icons |
| `SVG_PROFILE_MICRO` | - | Smallest renderer for filled icons |
| `SVG_DISABLE_SUPPORT_...` | - | Remove a feature, see [doc/features.md](doc/features.md#compile-time-switches) |
| `SVG_CFG_MAX_DEPTH` | 12 | Maximum nesting depth of rendered elements |
| `SVG_CFG_GRADIENT_LUT_SIZE` | 64 | Number of colors of a gradient |
| `SVG_CFG_ID_CACHE_SIZE` | 8 | Number of cached element ids, 0 for no cache |
| `SVG_CFG_MAX_DASHES` | 12 | Maximum number of values of a dash array |
| `SVG_CFG_WORK_BUDGET` | 256 | Work limit: how often every byte of the document may be parsed and every pixel may be covered |
| `SVG_CFG_FLATNESS` | 16 | Maximum distance of a flattened curve to the true curve in 1/64 pixel |
| `SVG_CFG_DPI` | 96 | Resolution for the units of the document size |
| `SVG_CFG_LANGUAGE` | "en" | Language of the user for `systemLanguage` |

With CMake the library is the target `svg::svg`, the switches are options of the same name:

```cmake
set(SVG_PROFILE_ICON ON)
add_subdirectory(svg)
target_link_libraries(firmware PRIVATE svg::svg)
```


## Test Suite

The tests are written with [Catch](https://github.com/catchorg/Catch2) and need the
[W3C SVG Tiny 1.2 test suite](https://www.w3.org/Graphics/SVG/Test/20080912/), which is fetched once by a script:

```
python -I tools/w3c_fetch.py
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

| Test | |
|---|---|
| Unit tests | Fixed point math, rasterizer, tracer, stroker, tokenizer, parsers, structure, paint and the public interface |
| W3C test suite | All 496 documents: 110 are in the scope of the renderer and are compared with their reference image, the other 386 need animation, text, scripts or images and have to be rendered without an error |
| Checksums | The pixels of every document of the test suite have the same checksum with MSVC, GCC and clang |
| Robustness | Hostile documents, the documents of the test suite truncated, mutated and with RAM buffers down to nothing |
| Feature switches | The icon profile and the smallest renderer render icons with the same pixels, every switch compiles without a warning |
| Micro profile | Its renderer is compared with the complete renderer and with the exact area of circles. Clipping and any size of the RAM buffer give the same pixels |
| Constraints | The object file of the renderer is compiled without floating point registers, exceptions and RTTI, and its symbols are checked: no heap, no library |
| Fuzzer | libFuzzer with ASan and UBSan: `cmake -DSVG_BUILD_FUZZER=ON` |
| Benchmark | `svg_bench` prints the time of a rendering for a set of icons and for the test suite |


## License

svg.h is written by Marco Paland and licensed under the [MIT license](LICENSE).
