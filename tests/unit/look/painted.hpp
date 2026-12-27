// SPDX-License-Identifier: MPL-2.0
/* A small canvas for a test, all of one colour to begin with. */
#ifndef AURA_TESTS_UNIT_LOOK_PAINTED_HPP
#define AURA_TESTS_UNIT_LOOK_PAINTED_HPP

#include <stdint.h>
#include <stdlib.h>

#include "look/canvas.hpp"

template <int W, int H>
struct Painted {
  uint8_t bytes[W * H * 4];
  aura::Canvas canvas;

  explicit Painted(uint32_t colour) {
    for (int i = 0; i < W * H; ++i) {
      bytes[i * 4] = static_cast<uint8_t>(colour);
      bytes[i * 4 + 1] = static_cast<uint8_t>(colour >> 8);
      bytes[i * 4 + 2] = static_cast<uint8_t>(colour >> 16);
      bytes[i * 4 + 3] = 0;
    }
    canvas.pixels = bytes;
    canvas.width = W;
    canvas.height = H;
  }
  /* 0xRRGGBB. */
  uint32_t at(int x, int y) const {
    const uint8_t* p = bytes + (y * W + x) * 4;
    return static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[1]) << 8 | p[0];
  }
  /* Within a step or so of a channel: how a half is rounded is not the point. */
  bool near_to(int x, int y, int r, int g, int b) const {
    const uint8_t* p = bytes + (y * W + x) * 4;
    return abs(p[2] - r) <= 1 && abs(p[1] - g) <= 1 && abs(p[0] - b) <= 1;
  }
};

#endif /* AURA_TESTS_UNIT_LOOK_PAINTED_HPP */
