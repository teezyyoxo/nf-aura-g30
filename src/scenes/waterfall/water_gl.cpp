// SPDX-License-Identifier: MPL-2.0
#include "scenes/waterfall/water_gl.hpp"

#include "scenes/waterfall/water.hpp"

/* assets/waterfall_frames.S: the waterfall's strip, kWaterfallFilm's exposures. */
extern "C" const unsigned char aura_waterfall_frames[];
extern "C" const unsigned char aura_waterfall_frames_end[];

namespace aura {

bool WaterGl::init(int width, int height) {
  return film_.init(kWaterfallFilm, aura_waterfall_frames, aura_waterfall_frames_end, "waterfall",
                    width, height);
}

void WaterGl::draw(const FilmFrame& frame, Quality::Level quality) {
  film_.draw(frame, 1.0f, quality == Quality::kFull);
}

void WaterGl::draw_preview(const FilmFrame& frame, float x0, float y0, float x1, float y1,
                           float radius, float opacity) {
  film_.draw_preview(frame, 1.0f, x0, y0, x1, y1, radius, opacity);
}

bool WaterGl::init_cpu(int width) {
  return picture_.init(kWaterfallFilm, aura_waterfall_frames, aura_waterfall_frames_end, width);
}

void WaterGl::paint(const Canvas& canvas, const FilmFrame& frame, Quality::Level quality) {
  picture_.paint(canvas, frame, 1.0f, quality == Quality::kFull, kFilmSurround);
}

void WaterGl::paint_card(const Canvas& canvas, const CardPlace& card, const FilmFrame& frame) {
  picture_.paint_card(canvas, card, frame, 1.0f);
}

}  // namespace aura
