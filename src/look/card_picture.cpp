// SPDX-License-Identifier: MPL-2.0
#include "look/card_picture.hpp"

#include <math.h>
#include <stddef.h>

#include "core/colour.hpp"
#include "core/numbers.hpp"

namespace aura {
namespace {

/* A corner's radius as a share of the card's height: 16 px on the 304 px
 * chosen card. */
const float kRadiusShare = 16.0f / 304.0f;
/* Beyond the edge its soft end reaches, and inside it the chosen card's line. */
const float kSoftEnd = 0.75f, kLineReach = 2.75f;

struct Look {
  Rgb fill, accent;
  float fill_alpha, veil, framed, chosen, opacity;
  float half_w, half_h, radius;
};

/* What a pixel adds to the ground, its colour multiplied by its alpha (0 to
 * 255), and how much of the ground it leaves (0 to 1). */
struct Tint {
  float r, g, b, leaves;
};

float smoothstep(float from, float to, float v) {
  const float t = clamp01((v - from) / (to - from));
  return t * t * (3.0f - 2.0f * t);
}

/* The distance of a place from the edge of a box, negative inside: `qx` and
 * `qy` are how far beyond the middle of a corner's circle it is each way. */
float edge_distance(float qx, float qy, float radius) {
  const float outer = qx > 0.0f && qy > 0.0f ? sqrtf(qx * qx + qy * qy) : (qx > qy ? qx : qy);
  return outer - radius;
}

/* The shade under the name on a row `up` pixels above the card's middle: the
 * lower half, darkest at the foot. */
float shade_at(const Look& look, float up) {
  const float share = clamp01(0.5f + up / (2.0f * look.half_h));
  const float foot = look.framed * 0.92f * (1.0f - smoothstep(0.0f, 0.55f, share));
  return look.veil > foot ? look.veil : foot;
}

/* `d`: the pixel's distance from the rounded edge, negative inside. */
Tint tint_at(const Look& look, float dark, float d) {
  const float inside = 1.0f - smoothstep(-kSoftEnd, kSoftEnd, d);
  float a = inside * (look.fill_alpha > dark ? look.fill_alpha : dark);
  const float ground = look.fill_alpha * inside;
  Rgb c = {look.fill.r * ground, look.fill.g * ground, look.fill.b * ground};
  /* The edge: a hair of white, or two pixels of the accent when chosen. */
  const float wide = 1.0f + look.chosen;
  const float edge = look.framed * inside * smoothstep(-wide - kSoftEnd, -wide + kSoftEnd, d) *
                     (0.16f + 0.84f * look.chosen);
  const Rgb white = {255.0f, 255.0f, 255.0f};
  c = mix(c, mix(white, look.accent, look.chosen), edge);
  a = a * (1.0f - edge) + edge;
  /* The light round the chosen card, fading out to its reach. */
  const float away = clamp01(1.0f - d / kCardGlowReach);
  const float glow = look.framed * look.chosen * (1.0f - inside) * 0.34f * away * away;
  a += glow * (1.0f - a);
  const Tint tint = {(c.r + look.accent.r * glow) * look.opacity,
                     (c.g + look.accent.g * glow) * look.opacity,
                     (c.b + look.accent.b * glow) * look.opacity, 1.0f - a * look.opacity};
  return tint;
}

/* `count` pixels from `p`, all of one tint: whole numbers, 1/65536ths. */
void lay(uint8_t* p, int count, const Tint& tint) {
  if (tint.leaves >= 1.0f) return;
  const int leaves = static_cast<int>(tint.leaves * 65536.0f);
  const int add[3] = {static_cast<int>(tint.b * 65536.0f) + 32768,
                      static_cast<int>(tint.g * 65536.0f) + 32768,
                      static_cast<int>(tint.r * 65536.0f) + 32768};
  for (int i = 0; i < count; ++i, p += 4) {
    for (int channel = 0; channel < 3; ++channel) {
      const int v = (p[channel] * leaves + add[channel]) >> 16;
      p[channel] = static_cast<uint8_t>(v > 255 ? 255 : v);
    }
  }
}

void paint(const Canvas& canvas, const CardPlace& card, const Look& look) {
  /* Nothing shows further out than this; the glow is the chosen card's. */
  const float reach = look.framed * look.chosen > 0.0f ? kCardGlowReach : 1.0f;
  const int left = pixel_edge(floorf(card.x - look.half_w - reach), canvas.width);
  const int right = pixel_edge(ceilf(card.x + look.half_w + reach), canvas.width);
  const int top = pixel_edge(floorf(card.y - look.half_h - reach), canvas.height);
  const int foot = pixel_edge(ceilf(card.y + look.half_h + reach), canvas.height);
  const float r = look.radius;
  for (int y = top; y < foot; ++y) {
    uint8_t* row = canvas.pixels + static_cast<size_t>(y) * static_cast<size_t>(canvas.width) * 4;
    const float up = card.y - static_cast<float>(y) - 0.5f;
    const float dark = shade_at(look, up);
    const float qy = fabsf(up) - look.half_h + r;
    /* The middle of the row is all of one tint. Level with a corner or
     * outside, that is as far as the corners, the distance the row's own;
     * between them, as far as nothing of the edge or its line is near. */
    const bool level = qy > 0.0f && qy > r - kLineReach;
    const float run = level ? look.half_w - r : look.half_w - (r > kLineReach ? r : kLineReach);
    int from = left, to = left;
    if (run > 0.0f) {
      from = pixel_edge(ceilf(card.x - run - 0.5f), canvas.width);
      to = pixel_edge(floorf(card.x + run - 0.5f) + 1.0f, canvas.width);
      from = clamp_int(from, left, right);
      to = clamp_int(to, from, right);
      lay(row + from * 4, to - from, tint_at(look, dark, level ? qy - r : -look.half_h - r));
    }
    for (int x = left; x < right; ++x) {
      if (x == from && to > from) {
        x = to - 1; /* past the run */
        continue;
      }
      const float qx = fabsf(static_cast<float>(x) + 0.5f - card.x) - look.half_w + r;
      lay(row + x * 4, 1, tint_at(look, dark, edge_distance(qx, qy, r)));
    }
  }
}

bool drawable(const CardPlace& card) {
  return card.opacity > 0.0f && card.w > 0.0f && card.h > 0.0f;
}

}  // namespace

float card_radius(float height) {
  return height > 0.0f ? height * kRadiusShare : 0.0f;
}

float card_cover(const CardPlace& card, float dx, float dy) {
  const float r = card_radius(card.h);
  const float d = edge_distance(fabsf(dx) - card.w * 0.5f + r, fabsf(dy) - card.h * 0.5f + r, r);
  return 1.0f - smoothstep(-kSoftEnd, kSoftEnd, d);
}

void card_ground(const Canvas& canvas, const CardPlace& card, uint32_t colour) {
  if (!drawable(card)) return;
  const Look look = {rgb(colour), rgb(0),       1.0f,          0.0f,          0.0f,
                     card.chosen, card.opacity, card.w * 0.5f, card.h * 0.5f, card_radius(card.h)};
  paint(canvas, card, look);
}

void card_frame(const Canvas& canvas, const CardPlace& card, uint32_t accent) {
  if (!drawable(card)) return;
  const Look look = {rgb(0),      rgb(accent),  0.0f,          card.veil,     1.0f,
                     card.chosen, card.opacity, card.w * 0.5f, card.h * 0.5f, card_radius(card.h)};
  paint(canvas, card, look);
}

}  // namespace aura
