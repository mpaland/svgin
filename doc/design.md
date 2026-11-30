# svg.h design

This is how the renderer works inside, and why. All of it is in the namespace `svg::detail` of `svg.h`, the sections
of the header have the same order as this document.

```
document ──► tokenizer ──► document walker ──► tracer ──────────────► rasterizer ──► painter ──► output
(constant     tags and      state stack,        lines, curves, arcs    edges to       color,      pixel()
 buffer)      attributes    properties,         to edges, strokes to   coverage of    gradient    span()
              as slices     references          their outline          the pixels                 box()
```

Nothing of the document is stored: an element is parsed, traced, rasterized and painted, then it is forgotten.
The memory which this needs doesn't depend on the size or on the complexity of the document.


## Numbers

| Value | Format | |
|---|---|---|
| Numbers of the document | 16.16 fixed point, `fix_type` | The range which SVG Tiny 1.2 specifies, values out of range saturate |
| Device coordinates | 26.6 fixed point, `point_type` | 1/64 pixel, limited to ±2^27 so that differences and products are safe |
| Matrix | 30 bit mantissas with a common exponent, `matrix_type` | A plain 16.16 matrix loses its precision with small scale factors |
| Angles | Binary angle, a turn is 2^32 | Sine and cosine by CORDIC with 30 iterations, 2.30 format |
| Coverage of a pixel | 0 to 256 | Exact covered area |
| Colors | ARGB with 8 bit per channel, not premultiplied | The alpha of a pixel is the opacity of the paint multiplied by its coverage |

There's no `float` and no `double`. 64 bit integers are used for products and where a value needs its full range:
the transformation of a point, the forward differences of a curve and the lengths of a stroke.


## Memory

All memory which is not on the stack is taken from the RAM buffer of the caller:

```
low                                                                              high
┌──────────┬──────────────┬─────────────────────────────────────┬────────────────────┐
│ id cache │ gradient     │ rasterizer                          │ states of the      │
│          │ colors       │ edges ──►              ◄── cells    │ open elements  ◄── │
└──────────┴──────────────┴─────────────────────────────────────┴────────────────────┘
```

| Part | Size | |
|---|---|---|
| Id cache | 8 byte × `SVG_CFG_ID_CACHE_SIZE` | Only if it takes less than an eighth of the buffer. Not with the icon profile |
| Gradient colors | 4 byte × `SVG_CFG_GRADIENT_LUT_SIZE` | Taken with the first gradient. Not with the icon profile |
| States | 100 byte for every open element with content, 72 byte with the icon profile | Stacked from the end of the buffer |
| Rasterizer | The rest | One row of a shape needs 2 byte × (width of the shape in pixel + 2) |

The rasterizer divides its memory for every shape: the cells of a band of rows at the end, the cache of the edges
at the start. With more memory a band has more rows, so a shape needs fewer passes.

**The buffer is the limit, not a requirement.** An element which needs more is left out and the rendering goes on:

| No memory for | Result |
|---|---|
| The state of an element with content | The element is left out with all its content, `limit_ram` |
| One row of a shape | The shape is left out, `limit_ram` |
| The colors of a gradient | The shape is painted with the last color of the gradient, `limit_ram` |
| The edges of a shape | No limit: the geometry is traced again for every band, which is slower |
| The id cache | No limit: an id is searched in the document every time |

As long as no limit is reported, the pixels are exactly the same with every size of the buffer. This is tested
with all documents of the W3C test suite.

The stack takes about 2 KB while a document is rendered (Cortex-M4, sum of the frames of the deepest call chain).
A quarter of it is the renderer itself, which lives on the stack for the time of a `render()` call. No function is
recursive.


## Tokenizer

`xml` is a pull tokenizer: `next()` returns the next start or end tag, `attr()` the next attribute of a start tag.
Names and values are slices of the document, nothing is copied. Text, comments, processing instructions, CDATA
and the document type with its internal subset are skipped. Entities are not expanded, so a document can't blow
up. The tokenizer takes any input, always makes progress and never reads beyond the end of the buffer.


## Document walker

`document` renders the elements in document order:

- **State**: the transformation and the inherited properties of every open element are a stack of states. A shape
  gets a copy of the state of its parent on the stack of the CPU, only elements with content take a state out of
  the RAM buffer.
- **References** (`url(#id)` and `use`) are resolved by a scan of the document with the tokenizer, never by a
  search of the text. The positions of the last found ids are cached and verified when they are used.
- **`use`** renders the referenced element as its content: the tokenizer jumps to the element and returns to the
  position behind the `use` when it ends. An element which uses itself or one of its parents is not rendered.
- **Paint servers** have their own inherited properties: `currentColor` and `inherit` of a gradient stop refer to
  the parents of the gradient, not to the painted element. These are read with a scan of the document, only when
  a stop needs them.
- **Work budget**: every parsed byte and every covered pixel is counted. A document which makes the renderer work
  more than `SVG_CFG_WORK_BUDGET` times its own size plus the size of the target is stopped, so the time of a
  rendering is bounded for any document. `output::progress()` is called for every element, for a watchdog or to
  stop the rendering.


## Tracer

`tracer` turns the geometry of a shape into edges in device space.

- **Curves** are flattened by forward differences with n = 2^k steps. k comes out of the second differences of
  the control points in device space, so a curve has just as many steps as its size on the display needs
  (`SVG_CFG_FLATNESS`). The differences are exact, the last point is exactly the end point. A curve outside of
  the clipping is one line.
- **Arcs** and ellipses are traced by a rotating unit vector. The arc of a path is converted from its end points
  to its center in the space of the unit circle, where it is the chord of a circle: its angle and its length
  come from one CORDIC, radii which are too small are scaled up as the specification says.
- **Strokes** are traced as their outline. Every segment of the path has a normal, the left side of the outline
  is emitted forward and the right side backward, joins and caps connect them to closed contours. The edges are
  emitted as they come, nothing is stored and no vertex is computed twice. The outline is made in the stroke
  space, which is the user space, so a stroke is correct with any transformation. The ends of a curve get their
  true tangents for caps and joins.
- **Dashes** cut the segments of the path before the outline is made. Dashes outside of the clipping are skipped
  by their count, a pattern which is shorter than a pixel is a solid stroke with the opacity of its dashes.


## Rasterizer

`raster` accumulates the signed area which every edge covers in the cells of its row, a running sum over the row
gives the coverage of every pixel. This is exact for any polygon and needs no sorting and no list of active edges.

- A cell is 16 bit, 256 is a completely covered pixel. Cells wrap around and are never saturated, so the even-odd
  rule is exact for any number of overlapping contours and the nonzero rule up to a winding of 127.
- The rows of a shape are rendered in bands. If the shape has more edges than the cache takes, the geometry is
  traced again for every band.
- Edges are clipped: an edge on the left of the clipping becomes a vertical edge at the left border, which keeps
  the winding. The clipping of the rasterizer is 1023 x 1023 pixel at most, a bigger target is rendered in tiles.
- Only the columns which a shape touches are swept. Runs of pixels with the same coverage leave as one `span()`,
  a rectangle on the pixel grid as one `box()` without the rasterizer.

The fill rule is applied to the area of a pixel, not to sub pixels. If contours with opposite directions cross
inside of one pixel, its coverage can differ from a renderer which samples sub pixels.


## Output

The output gets pixels with a color and an alpha, it has to blend them: `dst = dst + (src - dst) * alpha / 255`
for every channel. An output without blending, like the one of `test/freestanding.cpp`, draws the pixels with an
alpha of 128 and more, which gives sharp edges without anti aliasing.

`span()` and `box()` have default implementations out of `pixel()`. A driver should implement them if it can fill
faster than pixel by pixel, the pixels are the same.


## Code size

Small helper functions are `inline`. Larger functions which are not members of a class are static members of the
structs `math`, `matrix`, `parse` and `names`: a function which is marked as `inline` is inlined by clang at every
call up to a large size, even with `-Os`. This alone was 20 % of the code.

Every feature has a switch, see [features.md](features.md#compile-time-switches). The switches remove the entry
points of a feature and the members of its data, the compiler drops the functions which are not used any more.


## Micro renderer

`micro` is the renderer of `SVG_PROFILE_MICRO`. The switches can't make the document renderer smaller than 12 KB,
because its parts are made for the complete SVG Tiny 1.2: a matrix with 30 bit precision, edges which are clipped
exactly and cached, strokes, a state with all properties, references. An icon of filled paths needs none of it, so
the micro renderer is written for this one case and shares only the interface:

- **No matrix**: a scale and an offset, as there are no transformations. All math is 32 bit with 64 bit products,
  no 64 bit value is divided. Points are arrays of x and y, both coordinates run through the same code.
- **No stored geometry**: a path is traced once for its bounding box and then once for every band of rows which
  fits into the RAM buffer. The cells of a row take the complete width of the path, so no edge is clipped in x,
  and a band takes all edges exactly in y. This is why the pixels don't depend on the size of the buffer or on
  the clipping, without any code for it.
- **Rasterizer**: the same signed area in cells as the document renderer, but an edge is just split at the rows
  and at the pixel columns it crosses.
- **Curves** are the polynomial of a cubic curve, evaluated at 2^k positions. Quadratic curves become cubic ones.
- **Arcs**: the half chord in the space of the unit circle gives the sine and the cosine of the half angle of the
  arc and the vector from the center to the start point. The angle is halved until its chords are flat enough, the
  vector is rotated by this step. This needs one square root function and no trigonometry.
- **Tokenizer and properties**: tags and attributes are read as they come, the names are found in lists of words.
  The inherited properties are a small stack on the stack of the CPU, the RAM buffer is for the rasterizer only.
