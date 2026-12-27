// SPDX-License-Identifier: MPL-2.0
/* A frame drawn by the CPU, for a head unit whose GPU compiles no shader: a
 * window's worth of pixels, and the few strokes Aura's pictures are made of.
 * Each takes the place of a quad gl/ draws, gives the same colours, and
 * leaves alone whatever falls outside the canvas. */
#ifndef AURA_LOOK_CANVAS_HPP
#define AURA_LOOK_CANVAS_HPP

#include <stdint.h>

namespace aura {

/* Rows from the top, `width` * 4 bytes each: B, G, R and an unused byte. */
struct Canvas {
  uint8_t* pixels;
  int width, height;
};

/* The first and last column of a row that are not wholly transparent;
 * `last` < `first` when all of them are. */
struct Span {
  int first, last;
};

/* One end of a gradient: a colour and how much of it covers, 0 to 255. */
struct Shade {
  uint8_t r, g, b, a;
};

/* A place in pixels as a column or row between 0 and `size`, whatever it is:
 * 0 also for what is not a number. */
int pixel_edge(float at, int size);
/* The first pixel whose centre is at `edge` or after it, as pixel_edge: what
 * a shape from one edge to another covers, as GL has it. */
int first_centre(float edge, int size);

/* All of it in `colour` (0xRRGGBB). */
void clear(const Canvas& canvas, uint32_t colour);
/* All of it from `rgba`, a picture `width` x `height` (R, G, B, A, the top
 * row first), stretched: for slow gradients, whose pixels do not show. */
void stretch_picture(const Canvas& canvas, const uint8_t* rgba, int width, int height);
/* The rectangle from (x0, y0) to (x1, y1), in clip coordinates (-1 to 1, y
 * up), from `low` along its foot to `high` along its top: a pixel belongs to
 * it when its centre does, as with a GL triangle. */
void fill_gradient(const Canvas& canvas, float x0, float y0, float x1, float y1, const Shade& low,
                   const Shade& high);
/* The part of a row of `width` B, G, R, A pixels that shows. */
Span visible_span(const uint8_t* bgra, int width);
/* Row `y` of a layer over the canvas: `bgra` holds the row's pixels, their
 * colours not multiplied by their alpha; only `span` of it is read. */
void blend_row(const Canvas& canvas, int y, const uint8_t* bgra, const Span& span);

}  // namespace aura

#endif /* AURA_LOOK_CANVAS_HPP */
