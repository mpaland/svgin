# svg.h feature reference

`svg.h` renders the **static, secure subset of [SVG Tiny 1.2](https://www.w3.org/TR/SVGTiny12/)**.
"Secure static" means: everything that only *describes a picture* is supported, everything that
*executes, animates, loads or needs a font engine* is parsed and skipped. A document can never make the
renderer run code, fetch a resource, allocate memory or loop forever.

Legend

| Mark | Meaning |
|:---:|---|
| ✔ | Supported |
| ◐ | Supported with a documented restriction |
| ○ | Parsed and skipped, never an error |
| ✘ | Rejected by design (security) |
| ＋ | Extension: not part of SVG Tiny 1.2, but common in real files |


## Elements

| Element | | Notes |
|---|:---:|---|
| `svg` | ✔ | `width`, `height` (with units), `viewBox`, `preserveAspectRatio`. A nested `svg` is treated like `g` |
| `g` | ✔ | |
| `defs` | ✔ | Content is only drawn when referenced |
| `use` | ✔ | Local references `#id` only. `x`, `y`. Reference cycles are refused, nesting is limited by the RAM buffer |
| `switch` | ✔ | First direct child whose conditional attributes pass is drawn |
| `a` | ✔ | Drawn like `g`, the link itself is ignored |
| `path` | ✔ | All commands: `M L H V C S Q T A Z` absolute and relative |
| `rect` | ✔ | `rx`, `ry` rounded corners |
| `circle`, `ellipse` | ✔ | |
| `line`, `polyline`, `polygon` | ✔ | |
| `linearGradient` | ✔ | `x1 y1 x2 y2`, `gradientUnits` |
| `radialGradient` | ✔ | `cx cy r`, `gradientUnits` |
| `stop` | ✔ | `offset`, `stop-color`, `stop-opacity`. Any number of stops |
| `solidColor` | ✔ | `solid-color`, `solid-opacity` |
| `title`, `desc`, `metadata` | ○ | |
| `text`, `tspan`, `textArea`, `tbreak` | ○ | Text is planned for a later version |
| `font`, `font-face`, `font-face-src`, `font-face-uri`, `glyph`, `missing-glyph`, `hkern` | ○ | |
| `image` | ○ | No raster decoders in the renderer |
| `animate`, `animateColor`, `animateMotion`, `animateTransform`, `set`, `mpath`, `discard` | ○ | The document is drawn in its initial, not animated state |
| `animation`, `audio`, `video`, `prefetch`, `foreignObject` | ○ | |
| `script`, `handler`, `listener` | ✘ | Never executed, content is skipped |
| Elements of other namespaces, unknown elements | ○ | Skipped together with their content |


## Properties and attributes

### Painting

| Property | | Notes |
|---|:---:|---|
| `fill` | ✔ | `none`, color, `currentColor`, `url(#id)` with optional fallback, `inherit` |
| `fill-rule` | ✔ | `nonzero`, `evenodd` |
| `fill-opacity` | ✔ | |
| `stroke` | ✔ | Same values as `fill` |
| `stroke-width` | ✔ | |
| `stroke-linecap` | ✔ | `butt`, `round`, `square` |
| `stroke-linejoin` | ✔ | `miter`, `round`, `bevel` |
| `stroke-miterlimit` | ✔ | |
| `stroke-dasharray` | ◐ | Up to `SVG_CFG_MAX_DASHES` values, longer lists are drawn solid. The first and the last dash of a closed subpath are capped, not joined |
| `stroke-dashoffset` | ✔ | |
| `stroke-opacity` | ✔ | |
| `color` | ✔ | Value of `currentColor` |
| `vector-effect` | ✔ | `none`, `non-scaling-stroke` |
| `viewport-fill`, `viewport-fill-opacity` | ✔ | On the root `svg` |
| `solid-color`, `solid-opacity` | ✔ | |
| `stop-color`, `stop-opacity` | ✔ | |
| `display` | ✔ | `none` removes the element and its content |
| `visibility` | ✔ | `visible`, `hidden` |
| `opacity` | ＋ | Multiplied into the fill and stroke opacity of every shape below. Overlapping shapes of a group are therefore blended one by one, not as a group |
| `style` attribute | ＋ | `style="name:value;…"` declarations of the properties in this table |
| `color-rendering`, `shape-rendering`, `image-rendering`, `buffered-rendering`, `pointer-events` | ○ | Rendering hints |
| Text and font properties, `audio-level`, `display-align`, `line-increment` | ○ | |

### Colors

| Syntax | | Notes |
|---|:---:|---|
| `#rgb`, `#rrggbb` | ✔ | |
| `rgb(r, g, b)` | ✔ | Integers and percentages |
| Color keywords | ✔ | The 16 keywords of SVG Tiny 1.2, any case |
| Extended color keywords | ＋ | All 147 SVG 1.1 names |
| `currentColor`, `none`, `inherit` | ✔ | |
| System colors | ○ | Drawn as if the property was not specified |

### Geometry, structure and coordinates

| Attribute | | Notes |
|---|:---:|---|
| `transform` | ✔ | `matrix`, `translate`, `scale`, `rotate`, `skewX`, `skewY` and lists of them |
| `transform="ref(svg …)"` | ○ | Constrained transformations are not supported, the element is drawn untransformed |
| `viewBox`, `preserveAspectRatio` | ✔ | All alignments, `meet` and `slice`, `none` |
| Units on `width` / `height` of `svg` | ✔ | `px`, `pt`, `pc`, `mm`, `cm`, `in`, `%` |
| `gradientUnits` | ✔ | `objectBoundingBox`, `userSpaceOnUse` |
| `id`, `xml:id` | ✔ | |
| `xlink:href`, `href` | ◐ | Local fragment `#id` only |
| `requiredFeatures`, `requiredExtensions`, `requiredFormats`, `requiredFonts`, `systemLanguage` | ✔ | Evaluated on every element and for `switch` |
| External references, `xml:base` | ✘ | Nothing is ever loaded |
| Event, focus, navigation, timing and RDFa attributes | ○ | |

### XML

| Feature | | Notes |
|---|:---:|---|
| Elements, attributes with `"` or `'` | ✔ | The document is a constant memory buffer, it is never modified and needs no terminating zero |
| Comments, processing instructions, `CDATA` | ✔ | Skipped |
| `<!DOCTYPE …>` with internal subset | ✔ | Skipped as a whole |
| Namespace prefixes | ◐ | `svg:` prefixed and unprefixed element names are SVG elements, all other prefixes are foreign |
| Character and entity references in attribute values | ◐ | Not expanded. No supported attribute needs them |
| Entity declarations | ✘ | Never expanded, an entity bomb is harmless |
| Encodings | ◐ | UTF-8 and every ASCII compatible single byte encoding |


## Numbers and precision

- Numbers are 16.16 fixed point, the range `-32767.9999 … +32767.9999` which SVG Tiny 1.2 specifies. Values out
  of range saturate. Scientific notation is supported.
- Transformations keep 30 significant bits, device coordinates have 1/64 pixel resolution.
- Anti aliasing uses the exact covered area of every pixel with 256 levels.
- No `float`, no `double`, no math library.


## Limits

All limits degrade the picture, none of them is an error and none of them can crash:

| Limit | Controlled by | When it is reached |
|---|---|---|
| RAM | Size of the buffer given to the renderer | Shapes or subtrees which do not fit are left out, the result reports it |
| Nesting depth | RAM buffer, hard cap `SVG_CFG_MAX_DEPTH` | The subtree is left out |
| Dash array length | `SVG_CFG_MAX_DASHES` | The stroke is drawn solid |
| Work | `SVG_CFG_WORK_BUDGET` | Rendering stops, everything drawn so far stays |
| Render target | 32767 x 32767 pixels | — |


## Compile time switches

The renderer is made for small systems, so every feature which is not needed can be removed from the build.
A switch is defined globally (e.g. `-DSVG_DISABLE_SUPPORT_GRADIENT`), in `svg_config.h` or as CMake option of the
same name. A document with a feature which is switched off is rendered without it, this is never an error.

| Switch | Removes | Rendering without it | Saves |
|---|---|---|---|
| `SVG_DISABLE_SUPPORT_GRADIENT` | `linearGradient`, `radialGradient`, `stop` | The color behind the reference is painted: `url(#g) red` is red, `url(#g)` is nothing | 5.2 KB |
| `SVG_DISABLE_SUPPORT_SOLID_COLOR` | `solidColor` | The color behind the reference is painted | 0.4 KB |
| `SVG_DISABLE_SUPPORT_STROKE` | All stroke properties | Only fills are rendered | 7.8 KB |
| `SVG_DISABLE_SUPPORT_DASH` | `stroke-dasharray`, `stroke-dashoffset` | Strokes are solid | 2.5 KB |
| `SVG_DISABLE_SUPPORT_ARC` | Elliptical arc path command | An arc is a line to its end point | 1.5 KB |
| `SVG_DISABLE_SUPPORT_SHAPES` | `rect`, `circle`, `ellipse`, `line`, `polyline`, `polygon` | Only `path` elements are rendered | 2.8 KB |
| `SVG_DISABLE_SUPPORT_NATIVE_SHAPES` | `line()`, `circle()` and `disc()` of the output | All shapes are rasterized, `native_shapes()` has no effect | 0.7 KB |
| `SVG_DISABLE_SUPPORT_TRANSFORM` | `transform` attribute | Elements are not transformed. The viewBox, the position and the scale of a rendering are not affected | 1.2 KB |
| `SVG_DISABLE_SUPPORT_ANTIALIASING` | Anti aliasing | Pixels are opaque | - |
| `SVG_DISABLE_SUPPORT_STYLE_ATTR` | `style` attribute | Only the presentation attributes are read | 0.7 KB |
| `SVG_DISABLE_SUPPORT_COLOR_NAMES` | Extended color keywords | The 16 basic keywords, `#rgb`, `#rrggbb` and `rgb()` are left | 2.4 KB |
| `SVG_DISABLE_SUPPORT_USE` | `use` | A `use` element renders nothing | 0.2 KB |
| `SVG_DISABLE_SUPPORT_CONDITIONAL` | `requiredFeatures`, `requiredExtensions`, `requiredFormats`, `requiredFonts`, `systemLanguage` | The conditions are not checked, a `switch` renders its first child | 1.0 KB |
| `SVG_DISABLE_SUPPORT_UNITS` | Units `pt`, `pc`, `mm`, `cm`, `in` of the document size | The size is taken as pixel | 0.3 KB |
| `SVG_DISABLE_SUPPORT_ASPECT_RATIO` | `preserveAspectRatio` | A viewBox is fitted and centered (`xMidYMid meet`) | 0.6 KB |

The savings are code and constants of a single switch for a Cortex-M4 (clang 21, `-Os`). They are not just added
up: without gradients, solid colors and `use` no element is referenced any more, so the search for ids and the
id cache are removed, too. And arcs alone save 3.1 KB, once the basic shapes are switched off.

### Icon profile

`SVG_PROFILE_ICON` is the renderer for the small icons of an embedded user interface. This one define switches off
all what icons normally don't have: gradients, solid colors, dashes, native shapes, the style attribute, the
extended color keywords, `use`, conditional processing, units and `preserveAspectRatio`. This is left:

- `path` with all commands and the basic shapes
- `svg` with `viewBox`, `g` with `transform`
- Fills and strokes with a color: `#rgb`, `#rrggbb`, `rgb()`, the 16 basic keywords and `currentColor`
- Fill rule, stroke width, caps, joins and miter limit, all opacities, `display` and `visibility`

An icon out of these features is rendered with exactly the same pixels as by the complete renderer. More switches
can be set in addition to the profile. Icons of one color often are nothing but filled paths, and an optimizer like
SVGO converts shapes and transformations into path data anyway.

| Configuration | Code + constants, `-Os` | Code + constants, `-Oz` | RAM per nesting level |
|---|---|---|---|
| All features | 38.4 + 5.3 KB | 28.1 + 5.6 KB | 100 byte |
| `SVG_PROFILE_ICON` | 26.9 + 2.0 KB | 20.3 + 2.3 KB | 72 byte |
| ... and `SVG_DISABLE_SUPPORT_STROKE` | 22.0 + 1.7 KB | 16.9 + 2.0 KB | 52 byte |
| ... and `SVG_DISABLE_SUPPORT_SHAPES` | 20.1 + 1.6 KB | 15.5 + 1.8 KB | 52 byte |
| ... and `SVG_DISABLE_SUPPORT_TRANSFORM` | 18.8 + 1.5 KB | 14.7 + 1.8 KB | 52 byte |
| ... and `SVG_DISABLE_SUPPORT_ARC` | 15.7 + 1.3 KB | 12.5 + 1.6 KB | 52 byte |

Measured for a Cortex-M4 with clang 21 and `test/freestanding.cpp`, which uses the complete public interface. The
compiler has a large influence: clang inlines a lot with `-Os`, `-Oz` is its option for a small renderer.
The RAM is the part of the RAM buffer which every open `g` element takes while its content is rendered.

### Micro profile

`SVG_PROFILE_MICRO` is a second, much smaller renderer in the same header. It has the same interface, `svg::renderer`
and `svg::output` are used in the same way, but it renders nothing but the filled paths of an icon:

| | |
|---|---|
| Elements | `svg`, `g`, `a` and `path`. All other elements are left out with their content |
| Path data | All commands, absolute and relative. The ellipse of an arc is not rotated, and radii which are too small for the chord are not scaled up |
| Properties | `fill`, `fill-rule`, `opacity`, `fill-opacity`, `color` and `display` as attributes, inherited from `g` elements. All opacities of an element and its parents are multiplied |
| Colors | `#rgb`, `#rrggbb`, the 16 basic keywords, `none` and `currentColor` |
| Document | `viewBox`, `width` and `height` without units. The viewBox is fitted and centered |
| Numbers | Four decimal places, exponents |
| Limits | A path is 1023 pixel wide at most. Nesting depth `SVG_CFG_MAX_DEPTH`. There's no work budget, `progress()` is called for every element |
| Not supported | Strokes, basic shapes, `transform`, gradients, `use`, `switch`, the `style` attribute, `rgb()` and all what is not listed above |

Icons are prepared for it once: an optimizer like SVGO converts shapes, transformations and styles into path data
and attributes, strokes are converted to outlines by the drawing program.

Three of the switches above have an effect: `SVG_DISABLE_SUPPORT_ARC` (an arc is a line),
`SVG_DISABLE_SUPPORT_COLOR_NAMES` (only `black` and `white` are left) and `SVG_DISABLE_SUPPORT_ANTIALIASING`.

| Configuration | Code `-Oz` | Code `-Os` | Constants |
|---|---|---|---|
| `SVG_PROFILE_MICRO` | 4.9 KB | 5.9 KB | 0.3 KB |
| ... and `SVG_DISABLE_SUPPORT_ARC` | 4.2 KB | 4.8 KB | 0.3 KB |
| ... and `SVG_DISABLE_SUPPORT_COLOR_NAMES` | 4.2 KB | 4.8 KB | 0.2 KB |

Measured for a Cortex-M4 with clang 21 and an application which renders icons into a rectangle. `info()` and
`render()` with a position and a scale add 0.35 KB if they are used. For x86 GCC with `-Os` gives the same size as
clang with `-Oz`, so this is the size to expect from GCC. On a Cortex-M0 the compiler adds its functions for the 32 bit division and the 64 bit multiplication, a
64 bit value is never divided.

The memory is as small as the code:

- The RAM buffer only holds the cells of the rasterizer: one row of a path needs 2 byte x (width of the path in
  pixel + 2), this is 100 byte for an icon of 48 pixel. A path is traced once for every band of rows which fits into
  the buffer, so more memory makes it faster. A path which is wider than the buffer takes is left out
- The stack takes about 0.9 KB (Cortex-M4, sum of the frames of the deepest call chain)
- The pixels are exactly the same with every size of the buffer and with every clipping
