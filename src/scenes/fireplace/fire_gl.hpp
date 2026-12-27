// SPDX-License-Identifier: MPL-2.0
/* Wood, flames and their reflections from the same exposure. Scene and card
 * share the resident frames; the sound is independent of playback. */
#ifndef AURA_SCENES_FIREPLACE_FIRE_GL_HPP
#define AURA_SCENES_FIREPLACE_FIRE_GL_HPP

#include "core/quality.hpp"
#include "gl/film_gl.hpp"
#include "look/film_picture.hpp"
#include "scenes/fireplace/fire.hpp"

namespace aura {

class FireGl {
 public:
  /* Before ready, with a current context; the frames go up afterwards
   * through film(). */
  bool init(int width, int height);
  FilmGl& film() { return film_; }
  void draw(const Fire& fire, Quality::Level quality);
  /* The shot filling a card's box (window coordinates, y up), its corners
   * rounded by `radius` pixels, blended by `opacity`. */
  void draw_preview(const Fire& fire, float x0, float y0, float x1, float y1, float radius,
                    float opacity);
  /* The same on a canvas up to `width` pixels wide, where the CPU draws: no
   * context, and nothing to upload. False when the film cannot be played. */
  bool init_cpu(int width);
  bool painted() const { return picture_.ready(); }
  void paint(const Canvas& canvas, const Fire& fire, Quality::Level quality);
  void paint_card(const Canvas& canvas, const CardPlace& card, const Fire& fire);
  void shutdown() {
    film_.shutdown();
    picture_.shutdown();
  }

 private:
  FilmGl film_;
  FilmPicture picture_;
};

}  // namespace aura

#endif /* AURA_SCENES_FIREPLACE_FIRE_GL_HPP */
