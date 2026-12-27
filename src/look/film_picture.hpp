// SPDX-License-Identifier: MPL-2.0
/* A film (core/film.hpp) painted by the CPU: the exposures are read where
 * they lie, enlarged, mixed and turned into colours a row at a time, in
 * whole numbers. gl/film_gl's shaders are the same picture on the GPU: the
 * two change together. */
#ifndef AURA_LOOK_FILM_PICTURE_HPP
#define AURA_LOOK_FILM_PICTURE_HPP

#include <stdint.h>

#include "core/film.hpp"
#include "core/gallery.hpp"
#include "look/canvas.hpp"

namespace aura {

class FilmPicture {
 public:
  FilmPicture();
  ~FilmPicture();
  /* The strip `begin`..`end` checked against the film's size, and the rows
   * worked in, for canvases up to `width` pixels wide. False when it is not
   * a film this can play or there is no memory. The strip stays the caller's
   * and outlives this. */
  bool init(const FilmFormat& film, const uint8_t* begin, const uint8_t* end, int width);
  bool ready() const { return strip_ != 0; }
  /* Over the whole canvas, on `surround` (0xRRGGBB) where the film's shape
   * leaves some of it. `exposure` is 0 to 1; `interpolate` mixes the two
   * exposures of `frame`, without it the current one is shown. */
  void paint(const Canvas& canvas, const FilmFrame& frame, float exposure, bool interpolate,
             uint32_t surround);
  /* Filling a card from the film's middle, without stretching, with the
   * card's rounded corners and opacity. */
  void paint_card(const Canvas& canvas, const CardPlace& card, const FilmFrame& frame,
                  float exposure);
  void shutdown();

 private:
  FilmPicture(const FilmPicture&);
  FilmPicture& operator=(const FilmPicture&);

  /* Between which two samples a pixel lies: `at` and the one after it, whose
   * share is `part` of 256. */
  struct Between {
    int at, part;
  };
  static Between between(float place, int count);
  bool shows(const FilmFrame& frame) const;
  void set_column(int x, float u);
  void row(const FilmFrame& frame, float exposure, bool interpolate, float v, int count,
           uint8_t* bgra);

  FilmFormat film_;
  const uint8_t* strip_;
  int width_;
  uint8_t* memory_;
  Between *luma_at_, *chroma_at_; /* for each pixel of the row */
  uint8_t *luma_, *chroma_;       /* one stored row, exposures and rows mixed */
  int16_t *y_, *cb_, *cr_;        /* for each pixel of the row */
  uint8_t* bgra_;                 /* a card's row, before it is blended */
};

}  // namespace aura

#endif /* AURA_LOOK_FILM_PICTURE_HPP */
