// SPDX-License-Identifier: MPL-2.0
/* Falling water over the whole window, from resident exposures of one fixed
 * shot. Scene and card share them; the sound is independent of playback. */
#ifndef AURA_SCENES_WATERFALL_WATER_GL_HPP
#define AURA_SCENES_WATERFALL_WATER_GL_HPP

#include "core/quality.hpp"
#include "gl/film_gl.hpp"
#include "look/film_picture.hpp"

namespace aura {

class WaterGl {
 public:
  /* Before ready, with a current context; the frames go up afterwards
   * through film(). */
  bool init(int width, int height);
  FilmGl& film() { return film_; }
  void draw(const FilmFrame& frame, Quality::Level quality);
  /* The shot filling a card's box (window coordinates, y up), its corners
   * rounded by `radius` pixels, blended by `opacity`. */
  void draw_preview(const FilmFrame& frame, float x0, float y0, float x1, float y1, float radius,
                    float opacity);
  /* The same on a canvas up to `width` pixels wide, where the CPU draws: no
   * context, and nothing to upload. False when the film cannot be played. */
  bool init_cpu(int width);
  bool painted() const { return picture_.ready(); }
  void paint(const Canvas& canvas, const FilmFrame& frame, Quality::Level quality);
  void paint_card(const Canvas& canvas, const CardPlace& card, const FilmFrame& frame);
  void shutdown() {
    film_.shutdown();
    picture_.shutdown();
  }

 private:
  FilmGl film_;
  FilmPicture picture_;
};

}  // namespace aura

#endif /* AURA_SCENES_WATERFALL_WATER_GL_HPP */
