// SPDX-License-Identifier: MPL-2.0
#include "look/canvas.hpp"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "core/colour.hpp"
#include "core/numbers.hpp"

namespace aura {
namespace {

uint8_t* row_of(const Canvas& canvas, int y) {
  return canvas.pixels + static_cast<size_t>(y) * static_cast<size_t>(canvas.width) * 4;
}

/* `over` on `under` by `alpha` of 255, to the nearest step. */
inline uint8_t cover(int under, int over, int alpha) {
  const int sum = under * (255 - alpha) + over * alpha + 128;
  return static_cast<uint8_t>((sum + (sum >> 8)) >> 8);
}

inline void put(uint8_t* p, int r, int g, int b, int alpha) {
  p[0] = cover(p[0], b, alpha);
  p[1] = cover(p[1], g, alpha);
  p[2] = cover(p[2], r, alpha);
}

float between(uint8_t low, uint8_t high, float t) {
  return static_cast<float>(low) + (static_cast<float>(high) - static_cast<float>(low)) * t;
}

}  // namespace

int pixel_edge(float at, int size) {
  if (!(at > 0.0f)) return 0;
  return at >= static_cast<float>(size) ? size : static_cast<int>(at);
}

int first_centre(float edge, int size) {
  return pixel_edge(ceilf(edge - 0.5f), size);
}

void clear(const Canvas& canvas, uint32_t colour) {
  const uint8_t pixel[4] = {static_cast<uint8_t>(colour), static_cast<uint8_t>(colour >> 8),
                            static_cast<uint8_t>(colour >> 16), 0};
  if (canvas.width <= 0 || canvas.height <= 0) return;
  uint8_t* first = row_of(canvas, 0);
  for (int x = 0; x < canvas.width; ++x) memcpy(first + x * 4, pixel, sizeof(pixel));
  for (int y = 1; y < canvas.height; ++y) {
    memcpy(row_of(canvas, y), first, static_cast<size_t>(canvas.width) * 4);
  }
}

void stretch_picture(const Canvas& canvas, const uint8_t* rgba, int width, int height) {
  if (width <= 0 || height <= 0) return;
  for (int y = 0; y < canvas.height; ++y) {
    const size_t from = static_cast<size_t>(static_cast<int64_t>(y) * height / canvas.height);
    const uint8_t* row = rgba + from * static_cast<size_t>(width) * 4;
    uint8_t* out = row_of(canvas, y);
    for (int x = 0; x < canvas.width; ++x, out += 4) {
      const uint8_t* in = row + static_cast<int64_t>(x) * width / canvas.width * 4;
      out[0] = in[2];
      out[1] = in[1];
      out[2] = in[0];
      out[3] = 0;
    }
  }
}

void fill_gradient(const Canvas& canvas, float x0, float y0, float x1, float y1, const Shade& low,
                   const Shade& high) {
  if (!(x1 > x0) || !(y1 > y0)) return; /* also when one is not a number */
  const float w = static_cast<float>(canvas.width), h = static_cast<float>(canvas.height);
  const int left = first_centre((x0 + 1.0f) * 0.5f * w, canvas.width);
  const int right = first_centre((x1 + 1.0f) * 0.5f * w, canvas.width);
  const float top_edge = (1.0f - y1) * 0.5f * h, foot_edge = (1.0f - y0) * 0.5f * h;
  const int top = first_centre(top_edge, canvas.height);
  const int foot = first_centre(foot_edge, canvas.height);
  for (int y = top; y < foot; ++y) {
    /* One colour along the row. */
    const float up = clamp01((foot_edge - static_cast<float>(y) - 0.5f) / (foot_edge - top_edge));
    const int alpha = to_byte(between(low.a, high.a, up) + 0.5f);
    if (alpha == 0) continue;
    const int r = to_byte(between(low.r, high.r, up) + 0.5f);
    const int g = to_byte(between(low.g, high.g, up) + 0.5f);
    const int b = to_byte(between(low.b, high.b, up) + 0.5f);
    uint8_t* p = row_of(canvas, y) + left * 4;
    for (int x = left; x < right; ++x, p += 4) put(p, r, g, b, alpha);
  }
}

Span visible_span(const uint8_t* bgra, int width) {
  Span span = {0, width - 1};
  while (span.first < width && bgra[span.first * 4 + 3] == 0) ++span.first;
  while (span.last > span.first && bgra[span.last * 4 + 3] == 0) --span.last;
  return span;
}

void blend_row(const Canvas& canvas, int y, const uint8_t* bgra, const Span& span) {
  if (y < 0 || y >= canvas.height) return;
  const int first = span.first < 0 ? 0 : span.first;
  const int last = span.last >= canvas.width ? canvas.width - 1 : span.last;
  uint8_t* row = row_of(canvas, y);
  for (int x = first; x <= last; ++x) {
    const uint8_t* over = bgra + x * 4;
    if (over[3]) put(row + x * 4, over[2], over[1], over[0], over[3]);
  }
}

}  // namespace aura
