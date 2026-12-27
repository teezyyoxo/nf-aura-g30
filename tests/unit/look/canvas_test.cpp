// SPDX-License-Identifier: MPL-2.0
#include "look/canvas.hpp"

#include <math.h>
#include <string.h>

#include "check.hpp"
#include "look/painted.hpp"

namespace {

const aura::Shade kRed = {255, 0, 0, 255};

void a_place_becomes_a_pixel_of_the_canvas() {
  check::current = __func__;
  CHECK(aura::pixel_edge(3.9f, 8) == 3 && aura::pixel_edge(7.9f, 8) == 7);
  CHECK(aura::pixel_edge(8.0f, 8) == 8 && aura::pixel_edge(1e30f, 8) == 8);
  CHECK(aura::pixel_edge(-0.5f, 8) == 0 && aura::pixel_edge(-INFINITY, 8) == 0);
  CHECK(aura::pixel_edge(INFINITY, 8) == 8 && aura::pixel_edge(NAN, 8) == 0);
  /* Pixel 2's centre is 2.5: an edge there still has it, one past it not. */
  CHECK(aura::first_centre(2.5f, 8) == 2 && aura::first_centre(2.51f, 8) == 3);
  CHECK(aura::first_centre(-9.0f, 8) == 0 && aura::first_centre(7.6f, 8) == 8);
  CHECK(aura::first_centre(NAN, 8) == 0);
}

void clearing_gives_every_pixel_the_colour() {
  check::current = __func__;
  Painted<3, 2> p(0);
  aura::clear(p.canvas, 0x102030);
  for (int y = 0; y < 2; ++y) {
    for (int x = 0; x < 3; ++x) CHECK(p.at(x, y) == 0x102030);
  }
}

void a_picture_half_the_size_is_stretched_over_the_whole_canvas() {
  check::current = __func__;
  /* Red, green over blue, white; each covers a quarter. */
  const uint8_t rgba[] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
  Painted<4, 4> p(0);
  aura::stretch_picture(p.canvas, rgba, 2, 2);
  CHECK(p.at(0, 0) == 0xff0000 && p.at(1, 1) == 0xff0000);
  CHECK(p.at(2, 0) == 0x00ff00 && p.at(3, 1) == 0x00ff00);
  CHECK(p.at(0, 2) == 0x0000ff && p.at(1, 3) == 0x0000ff);
  CHECK(p.at(2, 2) == 0xffffff && p.at(3, 3) == 0xffffff);
  /* An odd size reads nothing past the picture (the sanitizers would say). */
  Painted<5, 3> odd(0);
  aura::stretch_picture(odd.canvas, rgba, 2, 2);
  CHECK(odd.at(4, 2) == 0xffffff);
  /* No picture: nothing is touched. */
  aura::stretch_picture(odd.canvas, rgba, 0, 2);
  CHECK(odd.at(4, 2) == 0xffffff);
}

void a_rectangle_holds_the_pixels_whose_centres_it_holds() {
  check::current = __func__;
  /* 10 pixels across: clip -0.4 is column 3.0, 0.4 is column 7.0; the
   * centres 3.5 to 6.5 are inside. 10 down: y 0.2 is row 4.0, -0.2 row 6.0. */
  Painted<10, 10> p(0x000001);
  aura::fill_gradient(p.canvas, -0.4f, -0.2f, 0.4f, 0.2f, kRed, kRed);
  CHECK(p.at(2, 5) == 0x000001 && p.at(3, 5) == 0xff0000);
  CHECK(p.at(6, 5) == 0xff0000 && p.at(7, 5) == 0x000001);
  CHECK(p.at(5, 3) == 0x000001 && p.at(5, 4) == 0xff0000);
  CHECK(p.at(5, 5) == 0xff0000 && p.at(5, 6) == 0x000001);
}

void a_gradient_runs_from_its_foot_to_its_top() {
  check::current = __func__;
  const aura::Shade low = {0, 0, 0, 255}, high = {200, 100, 40, 255};
  Painted<1, 4> p(0xffffff);
  aura::fill_gradient(p.canvas, -1, -1, 1, 1, low, high);
  /* The centres lie at 1/8, 3/8, 5/8 and 7/8 of the way up. */
  CHECK(p.near_to(0, 3, 25, 12, 5));
  CHECK(p.near_to(0, 2, 75, 37, 15));
  CHECK(p.near_to(0, 1, 125, 62, 25));
  CHECK(p.near_to(0, 0, 175, 87, 35));
}

void a_shade_that_covers_in_part_lets_the_ground_through() {
  check::current = __func__;
  const aura::Shade none = {200, 0, 0, 0}, half = {200, 0, 0, 128};
  Painted<2, 1> p(0x000064); /* 100 of blue */
  aura::fill_gradient(p.canvas, -1, -1, 1, 1, none, none);
  CHECK(p.at(0, 0) == 0x000064);
  aura::fill_gradient(p.canvas, -1, -1, 1, 1, half, half);
  CHECK(p.near_to(0, 0, 100, 0, 50)); /* 128 of 255 is half */
}

void a_rectangle_past_the_edges_is_cut_and_one_of_no_size_is_nothing() {
  check::current = __func__;
  Painted<4, 4> p(0);
  aura::fill_gradient(p.canvas, 1.5f, -9, 9, 9, kRed, kRed);
  aura::fill_gradient(p.canvas, 0.5f, 0, 0.5f, 1, kRed, kRed);
  aura::fill_gradient(p.canvas, 0.5f, 0, -0.5f, 1, kRed, kRed);
  aura::fill_gradient(p.canvas, NAN, 0, 1, 1, kRed, kRed);
  aura::fill_gradient(p.canvas, -1, NAN, 1, 1, kRed, kRed);
  for (int x = 0; x < 4; ++x) CHECK(p.at(x, 1) == 0);
  aura::fill_gradient(p.canvas, -1e30f, -INFINITY, 1e30f, INFINITY, kRed, kRed);
  CHECK(p.at(0, 0) == 0xff0000 && p.at(3, 3) == 0xff0000);
}

void only_the_part_of_a_row_that_shows_is_its_span() {
  check::current = __func__;
  uint8_t row[5 * 4];
  memset(row, 0, sizeof(row));
  row[0] = 9; /* a colour with no alpha does not show */
  aura::Span s = aura::visible_span(row, 5);
  CHECK(s.last < s.first);
  row[1 * 4 + 3] = 1;
  row[3 * 4 + 3] = 255;
  s = aura::visible_span(row, 5);
  CHECK(s.first == 1 && s.last == 3);
}

void a_layer_goes_over_the_canvas_by_its_alpha() {
  check::current = __func__;
  /* B, G, R, A: none, half red, opaque green. */
  const uint8_t row[] = {255, 255, 255, 0, 0, 0, 200, 128, 0, 255, 0, 255};
  const aura::Span all = {0, 2};
  Painted<3, 2> p(0x000064);
  aura::blend_row(p.canvas, 1, row, all);
  CHECK(p.at(0, 1) == 0x000064);
  CHECK(p.near_to(1, 1, 100, 0, 50));
  CHECK(p.at(2, 1) == 0x00ff00);
  CHECK(p.at(2, 0) == 0x000064); /* the row above is another row */
  /* Outside the canvas, and a span past its columns. */
  const aura::Span wide = {-4, 2};
  aura::blend_row(p.canvas, 2, row, all);
  aura::blend_row(p.canvas, -1, row, all);
  aura::blend_row(p.canvas, 0, row, wide);
  CHECK(p.at(2, 0) == 0x00ff00);
}

}  // namespace

void run_look_canvas_tests() {
  a_place_becomes_a_pixel_of_the_canvas();
  clearing_gives_every_pixel_the_colour();
  a_picture_half_the_size_is_stretched_over_the_whole_canvas();
  a_rectangle_holds_the_pixels_whose_centres_it_holds();
  a_gradient_runs_from_its_foot_to_its_top();
  a_shade_that_covers_in_part_lets_the_ground_through();
  a_rectangle_past_the_edges_is_cut_and_one_of_no_size_is_nothing();
  only_the_part_of_a_row_that_shows_is_its_span();
  a_layer_goes_over_the_canvas_by_its_alpha();
}
