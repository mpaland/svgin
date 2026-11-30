# Conformance with the W3C SVG Tiny 1.2 test suite

The renderer is tested with all 496 documents of the [W3C SVG Tiny 1.2 test suite](https://www.w3.org/Graphics/SVG/Test/20080912/)
(beta 3, 2008-09-12). Every document is listed in [test/w3c/manifest.txt](../test/w3c/manifest.txt) with its class:

| Class | Tests | |
|---|---:|---|
| render | 110 | The test is in the scope of the renderer. Its rendering is compared with the reference image of the suite |
| robust | 386 | The test needs a feature out of the scope. It is rendered without an error, what is not supported is left out |

**All 110 tests in the scope pass.** The pixels of all 496 renderings have the same checksum with MSVC, GCC and clang.


## How a rendering is compared

The documents are rendered with 480 x 360 pixel, the size of the reference images. The references are made by
another renderer, so two renderings are never the same pixel by pixel. A pixel is counted as different, if its color
is not in the range of the colors of the reference image around it: this accepts another anti aliasing and edges
which are moved by a fraction of a pixel, but no missing, additional or moved shape. Not compared are the texts of
a test (its labels, which are found in the document), as text is not rendered, and the outermost pixel of the image.
The difference is the percentage of the different pixels, a test passes with 0.5 % at most.


## Tests in the scope

### Coordinates and transformations

| Test | Difference | |
|---|---:|---|
| coords-coord-01-t | 0.00 % |  |
| coords-trans-01-t | 0.00 % |  |
| coords-trans-02-t | 0.00 % |  |
| coords-trans-03-t | 0.00 % |  |
| coords-trans-04-t | 0.00 % |  |
| coords-trans-05-t | 0.00 % |  |
| coords-trans-06-t | 0.00 % |  |
| coords-trans-07-t | 0.00 % |  |
| coords-trans-08-t | 0.00 % |  |
| coords-trans-09-t | 0.00 % |  |
| coords-units-01-t | 0.00 % |  |

### Linking

| Test | Difference | |
|---|---:|---|
| linking-a-201-t | 0.00 % |  |

### Metadata

| Test | Difference | |
|---|---:|---|
| metadata-example-01-t | 0.00 % |  |

### Painting

| Test | Difference | |
|---|---:|---|
| paint-color-01-t | 0.00 % |  |
| paint-color-03-t | 0.00 % |  |
| paint-color-05-t | 0.00 % |  |
| paint-color-201-t | 0.00 % |  |
| paint-fill-01-t | 0.00 % |  |
| paint-fill-02-t | 0.00 % |  |
| paint-fill-03-t | 0.00 % |  |
| paint-fill-04-t | 0.00 % |  |
| paint-fill-05-t | 0.00 % |  |
| paint-grad-04-t | 0.00 % |  |
| paint-grad-05-t | 0.00 % |  |
| paint-grad-07-t | 0.00 % |  |
| paint-grad-08-t | 0.00 % |  |
| paint-grad-09-t | 0.00 % |  |
| paint-grad-11-t | 0.00 % |  |
| paint-grad-12-t | 0.00 % |  |
| paint-grad-15-t | 0.00 % |  |
| paint-grad-16-t | 0.39 % |  |
| paint-grad-17-t | 0.00 % |  |
| paint-grad-18-t | 0.00 % |  |
| paint-grad-201-t | 0.00 % |  |
| paint-grad-203-t | 0.00 % |  |
| paint-grad-204-t | 0.00 % |  |
| paint-grad-205-t | 0.00 % |  |
| paint-nsstroke-201-t | 0.00 % |  |
| paint-other-201-t | 0.00 % |  |
| paint-stroke-01-t | 0.00 % |  |
| paint-stroke-02-t | 0.00 % |  |
| paint-stroke-03-t | 0.00 % |  |
| paint-stroke-04-t | 0.11 % |  |
| paint-stroke-05-t | 0.00 % |  |
| paint-stroke-06-t | 0.11 % |  |
| paint-stroke-07-t | 0.00 % |  |
| paint-stroke-08-t | 0.00 % |  |
| paint-stroke-202-t | 0.00 % |  |
| paint-stroke-204-t | 0.71 % | Anti aliasing fringes of the covered red reference shapes |
| paint-stroke-207-t | 0.27 % |  |
| paint-vfill-205-t | 0.00 % |  |

### Paths

| Test | Difference | |
|---|---:|---|
| paths-data-01-t | 0.00 % |  |
| paths-data-02-t | 0.00 % |  |
| paths-data-04-t | 0.00 % |  |
| paths-data-05-t | 0.00 % |  |
| paths-data-06-t | 0.00 % |  |
| paths-data-07-t | 0.00 % |  |
| paths-data-08-t | 0.00 % |  |
| paths-data-09-t | 0.00 % |  |
| paths-data-10-t | 0.00 % |  |
| paths-data-12-t | 0.00 % |  |
| paths-data-13-t | 0.00 % |  |
| paths-data-14-t | 0.00 % |  |
| paths-data-15-t | 0.00 % |  |

### Rendering

| Test | Difference | |
|---|---:|---|
| render-elems-01-t | 0.00 % |  |
| render-elems-02-t | 0.00 % |  |
| render-elems-06-t | 0.00 % |  |
| render-elems-07-t | 0.00 % |  |
| render-elems-08-t | 0.00 % |  |

### Basic shapes

| Test | Difference | |
|---|---:|---|
| shapes-circle-01-t | 0.00 % |  |
| shapes-circle-02-t | 0.00 % |  |
| shapes-circle-03-t | 0.00 % |  |
| shapes-ellipse-01-t | 0.00 % |  |
| shapes-ellipse-02-t | 0.00 % |  |
| shapes-ellipse-03-t | 0.00 % |  |
| shapes-intro-01-t | 0.00 % |  |
| shapes-line-01-t | 0.00 % |  |
| shapes-line-02-t | 0.01 % |  |
| shapes-polygon-01-t | 0.00 % |  |
| shapes-polygon-02-t | 0.00 % |  |
| shapes-polyline-01-t | 0.00 % |  |
| shapes-polyline-02-t | 0.00 % |  |
| shapes-rect-01-t | 0.00 % |  |
| shapes-rect-02-t | 0.00 % |  |
| shapes-rect-03-t | 0.00 % |  |

### Structure

| Test | Difference | |
|---|---:|---|
| struct-cond-01-t | 0.00 % |  |
| struct-cond-02-t | 0.00 % |  |
| struct-cond-03-t | 0.00 % |  |
| struct-cond-204-t | 0.02 % |  |
| struct-cond-205-t | 0.01 % |  |
| struct-cond-209-t | 0.00 % |  |
| struct-cond-210-t | 0.00 % |  |
| struct-defs-01-t | 0.00 % |  |
| struct-defs-201-t | 0.00 % |  |
| struct-frag-02-t | 0.00 % |  |
| struct-frag-03-t | 0.00 % |  |
| struct-frag-04-t | 0.00 % |  |
| struct-frag-06-t | 0.00 % |  |
| struct-group-01-t | 0.00 % |  |
| struct-group-03-t | 0.00 % |  |
| struct-svg-201-t | 0.00 % |  |
| struct-svg-202-t | 0.00 % |  |
| struct-svg-204-t | 0.00 % |  |
| struct-use-01-t | 0.80 % | The used image and text are not rendered |
| struct-use-03-t | 0.00 % |  |
| struct-use-09-t | 0.00 % |  |
| struct-use-208-t | 0.00 % |  |
| struct-use-recursion-01-t | 0.00 % |  |

### Styling

| Test | Difference | |
|---|---:|---|
| styling-inherit-01-t | 0.00 % |  |
| styling-pres-01-t | 0.00 % |  |


## Tests out of the scope

| Needs | Tests |
|---|---:|
| Animation | 96 |
| Scripting | 95 |
| Audio and video | 58 |
| Text | 41 |
| Interactivity | 27 |
| Raster images | 20 |
| Fonts | 13 |
| External references | 12 |
| Linking | 11 |
| Constrained transformations | 4 |
| Progressive rendering | 4 |
| Raster images and fonts | 2 |
| UTF-16 encoding and text | 1 |
| Entity declarations | 1 |
| System colors | 1 |


## Deviations

| | |
|---|---|
| `struct-use-01-t` | The limit of this test is 1 %: it uses an image and a text, which are not rendered |
| `paint-stroke-204-t` | The limit of this test is 1 %: the anti aliased edges of the red reference shapes, which are covered by the strokes, shine through |
| UTF-16 | Documents are read as UTF-8 or any other encoding which contains ASCII. A UTF-16 document is not rendered |
| Entities | Entity declarations of the document type are not expanded, an attribute with such an entity has no valid value |
| System colors | The system color keywords of CSS2 are no valid colors |
| Fill rule | The fill rule is applied to the covered area of a pixel, see [design.md](design.md#rasterizer) |
| Opacity of a group | `opacity` is multiplied to the opacity of the fill and of the stroke of every shape of a group, the shapes are not blended as one picture. It is no property of SVG Tiny 1.2 |
