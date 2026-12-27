// SPDX-License-Identifier: MPL-2.0
#include "scenes/fireplace/fire_gl.hpp"

/* assets/fireplace_frames.S: the hearth's strip, kHearthFilm's exposures. */
extern "C" const unsigned char aura_hearth_frames[];
extern "C" const unsigned char aura_hearth_frames_end[];

namespace aura {
namespace {

/* The flame's breath as light: a few hundredths either way. */
float exposure_of(const Fire& fire) {
  return .94f + .06f * fire.intensity();
}

}  // namespace

bool FireGl::init(int width, int height) {
  return film_.init(kHearthFilm, aura_hearth_frames, aura_hearth_frames_end, "fireplace", width,
                    height);
}

void FireGl::draw(const Fire& fire, Quality::Level quality) {
  film_.draw(fire.film_frame(), exposure_of(fire), quality == Quality::kFull);
}

void FireGl::draw_preview(const Fire& fire, float x0, float y0, float x1, float y1, float radius,
                          float opacity) {
  film_.draw_preview(fire.film_frame(), exposure_of(fire), x0, y0, x1, y1, radius, opacity);
}

bool FireGl::init_cpu(int width) {
  return picture_.init(kHearthFilm, aura_hearth_frames, aura_hearth_frames_end, width);
}

void FireGl::paint(const Canvas& canvas, const Fire& fire, Quality::Level quality) {
  picture_.paint(canvas, fire.film_frame(), exposure_of(fire), quality == Quality::kFull,
                 kFilmSurround);
}

void FireGl::paint_card(const Canvas& canvas, const CardPlace& card, const Fire& fire) {
  picture_.paint_card(canvas, card, fire.film_frame(), exposure_of(fire));
}

}  // namespace aura
