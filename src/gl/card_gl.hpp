// SPDX-License-Identifier: MPL-2.0
/* What makes a rectangle of the gallery a card, on OpenGL ES 2: a rounded
 * ground under a scene that has no picture of its own, and over every card
 * its frame: the shade its name stands on, the veil that darkens a card not
 * chosen, a fine edge, and round the chosen card a line and a soft light in
 * the accent colour. One quad and no texture for each. look/card_picture is
 * the same picture drawn by the CPU: the two change together. */
#ifndef AURA_GL_CARD_GL_HPP
#define AURA_GL_CARD_GL_HPP

#include <stdint.h>

#include "core/gallery.hpp"

namespace aura {

class CardGl {
 public:
  CardGl();
  ~CardGl();
  /* The shader and the quad, for a window `width` x `height`; the window's
   * context must be current. False, with the reason in the log, on failure. */
  bool init(int width, int height);
  /* The card's shape filled with `colour` (0xRRGGBB), before its content. */
  void ground(const CardPlace& card, uint32_t colour);
  /* Over the card's content: shade, veil, edge and, as far as the card is
   * chosen, the line and light in `accent` (0xRRGGBB). */
  void frame(const CardPlace& card, uint32_t accent);
  void shutdown();

 private:
  CardGl(const CardGl&);
  CardGl& operator=(const CardGl&);

  void paint(const CardPlace& card, uint32_t fill, float fill_alpha, bool framed, uint32_t accent);

  unsigned program_, vbo_;
  int corner_, box_, ext_, half_size_, look_, fill_, accent_, radius_, reach_;
  int width_, height_;
};

}  // namespace aura

#endif /* AURA_GL_CARD_GL_HPP */
