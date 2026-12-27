// SPDX-License-Identifier: MPL-2.0
/* A photographic loop: a strip of exposures played forward for ever, shown
 * over the whole window or small on a card. What a film is, where it fits
 * and which exposures a moment shows are decided here; gl/film_gl draws it. */
#ifndef AURA_CORE_FILM_HPP
#define AURA_CORE_FILM_HPP

#include <stdint.h>

namespace aura {

enum {
  kFilmMaxFrames = 72, /* the most exposures a film may have */
  kFilmMeshFloats = 36 /* 12 corners of x, y and the stored column */
};

/* What a film stands on where its shape leaves some of the window. */
const uint32_t kFilmSurround = 0x030304;

struct FilmFormat {
  int width, height; /* the picture as shown, in the film's own pixels */
  /* A film with dark sides stores the `margin` columns at either side as
   * `packed_margin` columns; both 0 for a film stored as it is shown. */
  int margin, packed_margin;
  int card_width; /* the central columns a card may show */
  int fps, frames;
};

/* True for a film this code can play: sizes that are positive and even where
 * its 4:2:0 colour needs them, stored rows a multiple of 4 bytes (GL's row
 * alignment), margins inside the picture, 1 to kFilmMaxFrames exposures.
 * Everything below expects a valid film. */
bool film_valid(const FilmFormat& film);
/* The columns each exposure is stored with. */
int film_stored_width(const FilmFormat& film);
/* The bytes of the whole strip: 8-bit Y'CbCr 4:2:0, one exposure after the other. */
long film_bytes(const FilmFormat& film);
uint32_t film_loop_ms(const FilmFormat& film);

struct FilmBox {
  float x, y, w, h; /* centre and half extents, in clip coordinates */
};
/* The largest box of the film's shape inside x0..x1, y0..y1 of a window of
 * `width` x `height` pixels; no extent when there is no room. */
FilmBox fit_film(const FilmFormat& film, int width, int height, float x0, float y0, float x1,
                 float y1);

/* The part of each stored exposure that fills a card of `aspect` (width over
 * height) without stretching: `crop` gets the stored column and row of its
 * top left and of its bottom right, each 0 to 1. It is cut about the
 * picture's middle from the card_width columns a card may show, and from
 * less of the height when the card is wider than they are. */
void film_crop(const FilmFormat& film, float aspect, float* crop);

/* The picture as a triangle strip of 8 corners (the two packed sides and the
 * middle between them), each its place in the box (x, y from 0 to 1, y down)
 * and the stored column there (0 to 1); then a card's 4, its place only (0
 * for the column: film_crop gives a card's columns). */
void film_mesh(const FilmFormat& film, float* corners);

struct FilmFrame {
  int current, next;
  float blend; /* 0: all `current`; towards 1: `next` */
};

/* The loop's clock. Time is supplied by the screen, never by the sound
 * device: muting or leaving a scene does not change the film's pace. */
class FilmClock {
 public:
  explicit FilmClock(const FilmFormat& film);
  void step(uint32_t dt_ms);
  /* 0 to 1, wraps with the loop. */
  float phase() const;
  FilmFrame frame() const;

 private:
  int fps_, frames_;
  uint32_t loop_ms_; /* film_loop_ms */
  uint32_t phase_ms_;
};

/* How a scene's card moves: while chosen it plays, and every step is a new
 * picture; when it stops being chosen, one more picture at rest; then none. */
class CardMotion {
 public:
  CardMotion() : moving_(false) {}
  /* True when the card's picture changed and should be drawn. */
  bool changed(bool moving);

 private:
  bool moving_;
};

/* A film on its card: still while the card is not chosen, playing while it is. */
class FilmPreview {
 public:
  explicit FilmPreview(const FilmFormat& film);
  /* True when the picture changed and should be drawn. */
  bool step(uint32_t dt_ms, bool moving);
  FilmFrame frame() const { return clock_.frame(); }

 private:
  FilmClock clock_;
  CardMotion motion_;
};

}  // namespace aura

#endif /* AURA_CORE_FILM_HPP */
