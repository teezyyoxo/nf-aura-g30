// SPDX-License-Identifier: MPL-2.0
#include "look/cpu_frame.hpp"

#include <string.h>

#include "check.hpp"
#include "look/lamp.hpp"

namespace {

enum { kW = 64, kH = 24 };

void a_frame_begins_black_and_takes_the_lamps_ground() {
  check::current = __func__;
  aura::CpuFrame frame;
  CHECK(frame.init(kW, kH));
  if (!frame.canvas().pixels) return;
  CHECK(frame.canvas().width == kW && frame.canvas().height == kH);
  CHECK(frame.pitch() == kW * 4);
  int lit = 0;
  for (int i = 0; i < kW * kH * 4; ++i) lit += frame.canvas().pixels[i] != 0;
  CHECK(lit == 0);

  /* The GPU's backdrop: the lamp at half the window's size, stretched. */
  static uint8_t lamp[kW / 2 * (kH / 2) * 4];
  aura::lamp_pixels(kW / 2, kH / 2, aura::kLampScale, lamp);
  frame.lay_ground();
  int wrong = 0;
  for (int y = 0; y < kH; ++y) {
    for (int x = 0; x < kW; ++x) {
      const uint8_t* p = frame.canvas().pixels + (y * kW + x) * 4;
      const uint8_t* q = lamp + (y / 2 * (kW / 2) + x / 2) * 4;
      wrong += p[0] != q[2] || p[1] != q[1] || p[2] != q[0]; /* B, G, R of R, G, B */
    }
  }
  CHECK(wrong == 0);
}

void what_was_painted_is_gone_under_the_next_ground() {
  check::current = __func__;
  aura::CpuFrame frame;
  CHECK(frame.init(kW, kH));
  if (!frame.canvas().pixels) return;
  static uint8_t ground[kW * kH * 4];
  frame.lay_ground();
  memcpy(ground, frame.canvas().pixels, sizeof(ground));
  aura::clear(frame.canvas(), 0xffffff);
  CHECK(memcmp(ground, frame.canvas().pixels, sizeof(ground)) != 0);
  frame.lay_ground();
  CHECK(memcmp(ground, frame.canvas().pixels, sizeof(ground)) == 0);
}

void a_window_of_no_size_has_no_frame() {
  check::current = __func__;
  aura::CpuFrame none, thin;
  CHECK(!none.init(0, 480));
  CHECK(!thin.init(1280, 1)); /* half of it is nothing */
  none.lay_ground();          /* nothing to draw on: nothing happens */
  CHECK(none.canvas().pixels == NULL);
}

}  // namespace

void run_look_cpu_frame_tests() {
  a_frame_begins_black_and_takes_the_lamps_ground();
  what_was_painted_is_gone_under_the_next_ground();
  a_window_of_no_size_has_no_frame();
}
