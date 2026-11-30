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

Every switch removes the according code from the build.

| Switch | Removes |
|---|---|
| `SVG_DISABLE_SUPPORT_GRADIENT` | Gradients, they are drawn with their fallback or first stop color |
| `SVG_DISABLE_SUPPORT_STROKE` | Strokes |
| `SVG_DISABLE_SUPPORT_DASH` | Dashes, strokes are solid |
| `SVG_DISABLE_SUPPORT_ARC` | Elliptical arc path command, it is drawn as a line |
| `SVG_DISABLE_SUPPORT_ANTIALIASING` | Anti aliasing, pixels are opaque |
| `SVG_DISABLE_SUPPORT_STYLE_ATTR` | `style` attribute |
| `SVG_DISABLE_SUPPORT_COLOR_NAMES` | Extended color keywords, the 16 basic keywords stay |
| `SVG_DISABLE_SUPPORT_USE` | `use` element |
