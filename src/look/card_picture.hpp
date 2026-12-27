// SPDX-License-Identifier: MPL-2.0
/* What makes a rectangle of the gallery a card: its shape, and, where the
 * CPU draws, its ground and its frame in pixels. gl/card_gl's shader is the
 * same picture on the GPU: the two change together. */
#ifndef AURA_LOOK_CARD_PICTURE_HPP
#define AURA_LOOK_CARD_PICTURE_HPP

#include <stdint.h>

#include "core/gallery.hpp"
#include "look/canvas.hpp"

namespace aura {

/* The chosen card's light reaches this far beyond its edge, in pixels. */
const float kCardGlowReach = 28.0f;

/* The radius of a card's corners, for a card `height` pixels high: the same
 * share of every card, so a small card is the large one in small. */
float card_radius(float height);
/* How much of the pixel whose centre is `dx`, `dy` from the card's middle the
 * card's shape covers, 0 to 1: its edge is soft, a pixel and a half wide. */
float card_cover(const CardPlace& card, float dx, float dy);

/* The card's shape filled with `colour` (0xRRGGBB), before its content. */
void card_ground(const Canvas& canvas, const CardPlace& card, uint32_t colour);
/* Over the card's content: the shade its name stands on, the veil that
 * darkens a card not chosen, a fine edge and, as far as the card is chosen,
 * a line and a soft light round it in `accent` (0xRRGGBB). */
void card_frame(const Canvas& canvas, const CardPlace& card, uint32_t accent);

}  // namespace aura

#endif /* AURA_LOOK_CARD_PICTURE_HPP */
