// SPDX-License-Identifier: MPL-2.0
#include "look/film_picture.hpp"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.hpp"
#include "core/numbers.hpp"
#include "look/painted.hpp"

namespace {

/* Two exposures of 16 x 8, stored as they are shown. */
const aura::FilmFormat kSmall = {16, 8, 0, 0, 8, 30, 2};
enum { kSmallBytes = 2 * 16 * 8 * 3 / 2 };
const aura::FilmFrame kFirst = {0, 1, 0.0f};

struct Strip {
  uint8_t bytes[kSmallBytes];
  /* Each exposure all of one colour: its luma, and one chroma for both. */
  Strip(int y0, int y1, int cb, int cr) {
    for (int f = 0; f < 2; ++f) {
      uint8_t* exposure = bytes + f * 192;
      memset(exposure, f ? y1 : y0, 128);
      for (int i = 0; i < 64; i += 2) {
        exposure[128 + i] = static_cast<uint8_t>(cb);
        exposure[129 + i] = static_cast<uint8_t>(cr);
      }
    }
  }
};

void only_a_film_of_the_right_size_is_taken() {
  check::current = __func__;
  const Strip s(100, 100, 128, 128);
  const uint8_t* end = s.bytes + kSmallBytes;
  aura::FilmPicture film;
  CHECK(!film.ready());
  CHECK(!film.init(kSmall, s.bytes, end - 1, 32) && !film.ready());
  CHECK(!film.init(kSmall, NULL, NULL, 32) && !film.init(kSmall, s.bytes, end, 0));
  const aura::FilmFormat none = {0, 8, 0, 0, 8, 30, 2};
  CHECK(!film.init(none, s.bytes, s.bytes, 32));
  CHECK(film.init(kSmall, s.bytes, end, 32) && film.ready());
  film.shutdown();
  CHECK(!film.ready());
}

void luma_and_chroma_become_a_colour() {
  check::current = __func__;
  /* Y 100, Cr 50 over neutral, Cb neutral: R = 100 + 1.402 * 50 = 170.1,
   * G = 100 - .714 * 50 = 64.3, B = 100. */
  const Strip red(100, 100, 128, 178);
  aura::FilmPicture film;
  CHECK(film.init(kSmall, red.bytes, red.bytes + kSmallBytes, 32));
  Painted<32, 16> p(0);
  film.paint(p.canvas, kFirst, 1.0f, false, 0);
  CHECK(p.near_to(0, 0, 170, 64, 100) && p.near_to(31, 15, 170, 64, 100));
  /* Half the light is half of each: 85, 32, 50. */
  film.paint(p.canvas, kFirst, 0.5f, false, 0);
  CHECK(p.near_to(16, 8, 85, 32, 50));
  /* Past white and past black there is nothing: Y 240, Cb 100 over neutral:
   * R = 240, G = 240 - 34.4 = 205.6, B = 417. */
  const Strip pale(240, 240, 228, 128);
  CHECK(film.init(kSmall, pale.bytes, pale.bytes + kSmallBytes, 32));
  film.paint(p.canvas, kFirst, 1.0f, false, 0);
  CHECK(p.near_to(5, 5, 240, 206, 255));
}

void two_exposures_are_mixed_only_when_asked() {
  check::current = __func__;
  const Strip s(100, 200, 128, 128);
  aura::FilmPicture film;
  CHECK(film.init(kSmall, s.bytes, s.bytes + kSmallBytes, 32));
  Painted<32, 16> p(0);
  const aura::FilmFrame quarter = {0, 1, 0.25f};
  film.paint(p.canvas, quarter, 1.0f, true, 0);
  CHECK(p.near_to(9, 9, 125, 125, 125));
  film.paint(p.canvas, quarter, 1.0f, false, 0);
  CHECK(p.near_to(9, 9, 100, 100, 100));
  /* An exposure the film does not have is not looked for. */
  const aura::FilmFrame past = {0, 2, 0.5f}, before = {-1, 0, 0.5f};
  Painted<32, 16> untouched(0x010203);
  film.paint(untouched.canvas, past, 1.0f, true, 0);
  film.paint(untouched.canvas, before, 1.0f, true, 0);
  CHECK(untouched.at(9, 9) == 0x010203);
}

void a_window_of_another_shape_keeps_the_films() {
  check::current = __func__;
  const Strip s(200, 200, 128, 128);
  aura::FilmPicture film;
  CHECK(film.init(kSmall, s.bytes, s.bytes + kSmallBytes, 32));
  /* 2:1 in 32 x 32: 32 x 16, eight rows left above and below. */
  Painted<32, 32> p(0xffffff);
  film.paint(p.canvas, kFirst, 1.0f, false, 0x030304);
  CHECK(p.at(5, 7) == 0x030304 && p.at(5, 24) == 0x030304);
  CHECK(p.near_to(5, 8, 200, 200, 200) && p.near_to(5, 23, 200, 200, 200));
}

void a_card_has_round_corners_and_lets_the_ground_through() {
  check::current = __func__;
  const Strip s(200, 200, 128, 128);
  aura::FilmPicture film;
  CHECK(film.init(kSmall, s.bytes, s.bytes + kSmallBytes, 200));
  /* 160 x 152 in the middle of 200 x 200: x 20..180, y 24..176, corners 8. */
  const aura::CardPlace whole = {100, 100, 160, 152, 0, 1, 0};
  Painted<200, 200> p(0x000064);
  film.paint_card(p.canvas, whole, kFirst, 1.0f);
  CHECK(p.near_to(100, 100, 200, 200, 200) && p.near_to(22, 100, 200, 200, 200));
  CHECK(p.near_to(100, 26, 200, 200, 200) && p.near_to(177, 173, 200, 200, 200) == false);
  CHECK(p.at(20, 24) == 0x000064 && p.at(179, 175) == 0x000064); /* a corner */
  CHECK(p.at(18, 100) == 0x000064 && p.at(100, 178) == 0x000064);
  /* A pixel whose centre is outside is not the card's, soft edge or not: the
   * GPU's quad ends there too. */
  CHECK(p.at(19, 100) == 0x000064 && p.at(180, 100) == 0x000064);
  CHECK(p.at(100, 23) == 0x000064 && p.at(100, 176) == 0x000064);
  /* Half there: half of 200, and half of the ground's 100. */
  const aura::CardPlace half = {100, 100, 160, 152, 0, 0.5f, 0};
  Painted<200, 200> q(0x000064);
  film.paint_card(q.canvas, half, kFirst, 1.0f);
  CHECK(q.near_to(100, 100, 100, 100, 150));
}

void a_card_past_the_window_or_of_no_size_is_cut() {
  check::current = __func__;
  const Strip s(200, 200, 128, 128);
  aura::FilmPicture film;
  CHECK(film.init(kSmall, s.bytes, s.bytes + kSmallBytes, 64));
  const aura::CardPlace places[] = {{0, 0, 40, 30, 0, 1, 1},    {64, 48, 40, 30, 0, 1, 1},
                                    {-90, 10, 40, 30, 0, 1, 1}, {30, 900, 40, 30, 0, 1, 1},
                                    {30, 20, 0, 30, 0, 1, 1},   {30, 20, 40, -1, 0, 1, 1},
                                    {NAN, 20, 40, 30, 0, 1, 1}, {30, 20, 2, 1, 0, 1, 1},
                                    {30, 20, 40, 30, 0, 0, 1},  {32, 24, 1e9f, 1e9f, 0, 1, 1}};
  Painted<64, 48> p(0);
  for (unsigned i = 0; i < sizeof(places) / sizeof(places[0]); ++i) {
    film.paint_card(p.canvas, places[i], kFirst, 1.0f);
  }
  CHECK(p.near_to(0, 0, 200, 200, 200) && p.near_to(63, 47, 200, 200, 200));
}

/* What the shader reads: a plane at (u, v), linear between the middles of
 * its samples and held at its edges. */
float sample(const uint8_t* plane, int w, int h, int step, float u, float v) {
  const float x = fminf(fmaxf(u * static_cast<float>(w) - 0.5f, 0.0f), static_cast<float>(w - 1));
  const float y = fminf(fmaxf(v * static_cast<float>(h) - 0.5f, 0.0f), static_cast<float>(h - 1));
  const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
  const int x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
  const float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
  const float top = static_cast<float>(plane[(y0 * w + x0) * step]) * (1 - fx) +
                    static_cast<float>(plane[(y0 * w + x1) * step]) * fx;
  const float foot = static_cast<float>(plane[(y1 * w + x0) * step]) * (1 - fx) +
                     static_cast<float>(plane[(y1 * w + x1) * step]) * fx;
  return top * (1 - fy) + foot * fy;
}

/* How far a channel is from the shader's formula at a stored place, at most. */
int distance(const uint8_t* p, const uint8_t* strip, int w, int h, float u, float v, float blend,
             float exposure) {
  const int one = w * h * 3 / 2, luma = w * h;
  float s[3];
  for (int i = 0; i < 3; ++i) {
    const int from = i ? luma + i - 1 : 0, shrink = i ? 2 : 1;
    const float a = sample(strip + from, w / shrink, h / shrink, shrink, u, v);
    const float b = sample(strip + one + from, w / shrink, h / shrink, shrink, u, v);
    s[i] = a * (1 - blend) + b * blend;
  }
  const float cb = s[1] - 128.0f, cr = s[2] - 128.0f;
  const float want[3] = {s[0] + 1.772f * cb, s[0] - .344136f * cb - .714136f * cr,
                         s[0] + 1.402f * cr};
  int most = 0;
  for (int i = 0; i < 3; ++i) {
    const float held = fminf(fmaxf(exposure * want[i], 0.0f), 255.0f);
    const int off = abs(static_cast<int>(p[i]) - static_cast<int>(held + 0.5f));
    if (off > most) most = off;
  }
  return most;
}

/* A film of noise is the hardest to enlarge: every pixel of the window and
 * of a card against the shader's own formula, worked in floats. Whole
 * numbers in three steps may be a few 255ths away, and no more. */
void every_pixel_is_the_shaders() {
  check::current = __func__;
  /* Dark sides 8 wide stored as 2: 48 columns shown, 36 stored. */
  const aura::FilmFormat kSides = {48, 18, 8, 2, 24, 30, 2};
  enum { kStored = 36, kRows = 18, kBytes = 2 * kStored * kRows * 3 / 2 };
  static uint8_t strip[kBytes];
  uint32_t state = 77;
  for (int i = 0; i < kBytes; ++i) {
    strip[i] = static_cast<uint8_t>(aura::random_unit(&state) * 255.0f);
  }
  aura::FilmPicture film;
  CHECK(film.init(kSides, strip, strip + kBytes, 128));
  static Painted<128, 48> p(0);
  const aura::FilmFrame mixed = {0, 1, 0.4f};
  film.paint(p.canvas, mixed, 0.97f, true, 0);
  int most = 0;
  for (int y = 0; y < 48; ++y) {
    for (int x = 0; x < 128; ++x) {
      /* The window's column in the film's own, then in the stored ones. */
      const float c = (static_cast<float>(x) + 0.5f) * 48.0f / 128.0f;
      const float stored = c < 8.0f    ? c / 8.0f * 2.0f
                           : c > 40.0f ? 34.0f + (c - 40.0f) / 8.0f * 2.0f
                                       : c - 6.0f;
      const int off = distance(p.bytes + (y * 128 + x) * 4, strip, kStored, kRows, stored / 36.0f,
                               (static_cast<float>(y) + 0.5f) / 48.0f, 0.4f, 0.97f);
      if (off > most) most = off;
    }
  }
  CHECK(most <= 4);

  /* A card of 96 x 48 is 2:1; the 24 middle columns allow 24 x 12: columns
   * 12 to 36 (stored 6 to 30), rows 3 to 15. */
  static Painted<128, 48> q(0);
  const aura::CardPlace card = {64, 24, 96, 48, 0, 1, 1};
  film.paint_card(q.canvas, card, mixed, 1.0f);
  most = 0;
  for (int y = 4; y < 44; ++y) {
    for (int x = 20; x < 108; ++x) {
      const float u = (6.0f + (static_cast<float>(x) + 0.5f - 16.0f) / 4.0f) / 36.0f;
      const float v = (3.0f + (static_cast<float>(y) + 0.5f) / 4.0f) / 18.0f;
      const int off =
          distance(q.bytes + (y * 128 + x) * 4, strip, kStored, kRows, u, v, 0.0f, 1.0f);
      if (off > most) most = off;
    }
  }
  CHECK(most <= 4);
}

}  // namespace

void run_look_film_picture_tests() {
  only_a_film_of_the_right_size_is_taken();
  luma_and_chroma_become_a_colour();
  two_exposures_are_mixed_only_when_asked();
  a_window_of_another_shape_keeps_the_films();
  a_card_has_round_corners_and_lets_the_ground_through();
  a_card_past_the_window_or_of_no_size_is_cut();
  every_pixel_is_the_shaders();
}
