// SPDX-License-Identifier: MPL-2.0
#include "look/card_picture.hpp"

#include <math.h>
#include <string.h>

#include "check.hpp"
#include "look/painted.hpp"

namespace {

enum { kW = 300, kH = 200 };
typedef Painted<kW, kH> Window;

/* 200 x 120 in the middle of the window: columns 50 to 249, rows 40 to 159. */
aura::CardPlace card(float veil, float opacity, float chosen) {
  const aura::CardPlace c = {150, 100, 200, 120, veil, opacity, chosen};
  return c;
}

void the_corner_is_the_same_share_of_every_card() {
  check::current = __func__;
  CHECK(near(aura::card_radius(304), 16.0f)); /* the chosen card's */
  CHECK(near(aura::card_radius(152), 8.0f));
  CHECK(near(aura::card_radius(0), 0.0f) && near(aura::card_radius(-5), 0.0f));
}

void the_ground_fills_the_card_and_leaves_its_corners() {
  check::current = __func__;
  Window w(0x640000);
  aura::card_ground(w.canvas, card(0, 1, 1), 0x00c800);
  CHECK(w.at(150, 100) == 0x00c800);
  CHECK(w.at(52, 100) == 0x00c800 && w.at(247, 100) == 0x00c800);
  CHECK(w.at(150, 42) == 0x00c800 && w.at(150, 157) == 0x00c800);
  CHECK(w.at(47, 100) == 0x640000 && w.at(252, 100) == 0x640000);
  CHECK(w.at(150, 37) == 0x640000 && w.at(150, 162) == 0x640000);
  /* The radius is 6.3: the very corner is outside the rounded edge. */
  CHECK(w.at(50, 40) == 0x640000 && w.at(249, 159) == 0x640000);
}

void a_card_half_there_is_half_the_colour() {
  check::current = __func__;
  Window w(0x640000);
  aura::card_ground(w.canvas, card(0, 0.5f, 1), 0x00c800);
  CHECK(w.near_to(150, 100, 50, 100, 0));
  aura::card_ground(w.canvas, card(0, 0, 1), 0x0000ff); /* not drawn at all */
  CHECK(w.near_to(150, 100, 50, 100, 0));
}

void the_veil_darkens_and_the_foot_is_darker_than_the_head() {
  check::current = __func__;
  Window w(0xc8c8c8);
  aura::card_frame(w.canvas, card(0.25f, 1, 0), 0x0000ff);
  /* 200 with a quarter taken: 150. The upper part has the veil only. */
  CHECK(w.near_to(150, 60, 150, 150, 150));
  /* At the foot the shade is .92 * (1 - smoothstep(0, .55, up)). Row 150 is
   * 50.5 below the middle: up = .5 - 50.5 / 120 = .0792, t = .144, and
   * smoothstep = t * t * (3 - 2t) = .0562; the shade .868: 200 * .132 = 26. */
  CHECK(w.near_to(150, 150, 26, 26, 26));
  CHECK(w.at(20, 100) == 0xc8c8c8); /* no light round a card not chosen */
}

void only_the_chosen_card_has_a_line_and_a_light_of_the_accent() {
  check::current = __func__;
  Window w(0);
  aura::card_frame(w.canvas, card(0, 1, 1), 0x0000ff);
  /* The line, 2 wide with a soft end: 1.5 inside the edge it is
   * smoothstep(-2.75, -1.25, -1.5): t = .833, .926 of 255. */
  CHECK(w.near_to(51, 100, 0, 0, 236));
  /* The light: .34 * (1 - d / 28)^2 of the accent. Column 39 is 10.5 out:
   * .34 * .625^2 = .1328, 34 of 255; past 28 there is none. */
  CHECK(w.near_to(39, 100, 0, 0, 34));
  CHECK(w.near_to(260, 100, 0, 0, 34));
  CHECK(w.at(20, 100) == 0 && w.at(150, 10) == 0);
  CHECK(w.at(150, 100) == 0); /* the middle is the scene's */
}

void every_pixel_of_a_side_is_the_same_whichever_way_it_was_reached() {
  check::current = __func__;
  /* The card is even about its middle: so must its picture be, left and
   * right, wherever a row is drawn as one run and wherever pixel by pixel. */
  Window w(0x808080);
  aura::card_ground(w.canvas, card(0, 1, 0.6f), 0x204060);
  aura::card_frame(w.canvas, card(0.3f, 0.8f, 0.6f), 0x81c4ff);
  int uneven = 0;
  for (int y = 0; y < kH; ++y) {
    for (int x = 0; x < kW / 2; ++x) uneven += w.at(x, y) != w.at(kW - 1 - x, y);
  }
  CHECK(uneven == 0);
}

void a_card_past_the_window_or_of_no_size_is_cut() {
  check::current = __func__;
  Window w(0);
  const aura::CardPlace places[] = {
      {0, 0, 200, 120, 0, 1, 1},       {300, 200, 200, 120, 0, 1, 1},
      {-900, 100, 200, 120, 0, 1, 1},  {150, 5000, 200, 120, 0, 1, 1},
      {150, 100, 0, 120, 0, 1, 1},     {150, 100, 200, -1, 0, 1, 1},
      {NAN, 100, 200, 120, 0, 1, 1},   {150, 100, 3, 2, 0, 1, 1},
      {150, 100, 1e9f, 1e9f, 0, 1, 1},
  };
  for (unsigned i = 0; i < sizeof(places) / sizeof(places[0]); ++i) {
    aura::card_ground(w.canvas, places[i], 0x00ff00);
    aura::card_frame(w.canvas, places[i], 0x0000ff);
  }
  /* The last one covers it all, and the window is its middle, where the shade
   * under the name is .92 * (1 - smoothstep(0, .55, .5)) = .0214: 249.5. */
  CHECK(w.near_to(150, 60, 0, 250, 0));
  CHECK(w.near_to(0, 0, 0, 250, 0) && w.near_to(kW - 1, kH - 1, 0, 250, 0));
}

}  // namespace

void run_look_card_picture_tests() {
  the_corner_is_the_same_share_of_every_card();
  the_ground_fills_the_card_and_leaves_its_corners();
  a_card_half_there_is_half_the_colour();
  the_veil_darkens_and_the_foot_is_darker_than_the_head();
  only_the_chosen_card_has_a_line_and_a_light_of_the_accent();
  every_pixel_of_a_side_is_the_same_whichever_way_it_was_reached();
  a_card_past_the_window_or_of_no_size_is_cut();
}
