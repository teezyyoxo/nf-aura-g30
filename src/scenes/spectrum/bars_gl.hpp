// SPDX-License-Identifier: MPL-2.0
/* The spectrum scene on OpenGL ES 2: bars_geometry.hpp's triangles, drawn
 * straight to the window (sharp edges: no reduced-size buffer), in two draws. */
#ifndef AURA_SCENES_SPECTRUM_BARS_GL_HPP
#define AURA_SCENES_SPECTRUM_BARS_GL_HPP

#include "look/canvas.hpp"
#include "scenes/spectrum/bars_geometry.hpp"

namespace aura {

class BarsGl {
 public:
  BarsGl();
  ~BarsGl();
  /* The shader and the buffer; the window's context must be current. */
  bool init();
  /* Draws over what the caller drew behind (the backdrop). Blending is off again afterwards. */
  void draw(const Bars& bars, bool reflections, uint32_t colour);
  /* A row of bars anywhere in the window: a card's preview. */
  void draw_row(const float* heights, const float* peaks, const BarLayout& layout, bool reflections,
                uint32_t colour);
  /* The same two pictures on a canvas, where the CPU draws: no context, and
   * init() not called. */
  void paint(const Canvas& canvas, const Bars& bars, bool reflections, uint32_t colour);
  void paint_row(const Canvas& canvas, const float* heights, const float* peaks,
                 const BarLayout& layout, bool reflections, uint32_t colour);
  void shutdown();

 private:
  BarsGl(const BarsGl&);
  BarsGl& operator=(const BarsGl&);

  unsigned program_, vbo_;
  int a_pos_, a_colour_;
  BarVertex vertices_[kMaxBarVertices];
};

}  // namespace aura

#endif /* AURA_SCENES_SPECTRUM_BARS_GL_HPP */
