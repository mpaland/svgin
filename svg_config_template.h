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
// \brief svg renderer configuration template
// Copy this file as svg_config.h into the include path, adjust the values and
// define SVG_INCLUDE_CONFIG_H globally (e.g. gcc -DSVG_INCLUDE_CONFIG_H ...).
// All settings are optional, a setting which is not defined has its default.
//
///////////////////////////////////////////////////////////////////////////////

#ifndef _SVG_CONFIG_H_
#define _SVG_CONFIG_H_


///////////////////////////////////////////////////////////////////////////////
// L I M I T S

// maximum nesting depth of rendered elements, deeper elements are left out
// every level in use takes one state out of the RAM buffer
// default: 12
//#define SVG_CFG_MAX_DEPTH             12U

// number of colors of a gradient, 2 to 256, every color takes 4 byte of the RAM buffer
// default: 64
//#define SVG_CFG_GRADIENT_LUT_SIZE     64U

// number of cached element ids, every id takes 8 byte of the RAM buffer, 0 for no cache
// default: 8
//#define SVG_CFG_ID_CACHE_SIZE         8U

// maximum number of values of a dash array, longer arrays are drawn as solid stroke
// default: 8
//#define SVG_CFG_MAX_DASHES            8U

// work limit of a rendering: how many times every byte of the document may be
// parsed and every pixel of the target may be covered, rendering stops beyond
// default: 256
//#define SVG_CFG_WORK_BUDGET           256U


///////////////////////////////////////////////////////////////////////////////
// R E N D E R I N G

// maximum distance of a flattened curve to the true curve in 1/64 pixel
// default: 16 (1/4 pixel)
//#define SVG_CFG_FLATNESS              16

// resolution for the unit conversion of the document size in dots per inch
// default: 96
//#define SVG_CFG_DPI                   96

// language of the user for the systemLanguage attribute
// default: "en"
//#define SVG_CFG_LANGUAGE              "en"


///////////////////////////////////////////////////////////////////////////////
// F E A T U R E S
//
// every switch removes the according code

// gradients, they are drawn with the color of their last stop
//#define SVG_DISABLE_SUPPORT_GRADIENT

// strokes
//#define SVG_DISABLE_SUPPORT_STROKE

// dashed strokes, strokes are solid
//#define SVG_DISABLE_SUPPORT_DASH

// elliptical arc path command, it is drawn as a line
//#define SVG_DISABLE_SUPPORT_ARC

// anti aliasing, pixels are opaque
//#define SVG_DISABLE_SUPPORT_ANTIALIASING

// style attribute
//#define SVG_DISABLE_SUPPORT_STYLE_ATTR

// extended color keywords, the 16 basic keywords stay
//#define SVG_DISABLE_SUPPORT_COLOR_NAMES

// use element
//#define SVG_DISABLE_SUPPORT_USE


#endif  // _SVG_CONFIG_H_
