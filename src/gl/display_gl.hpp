// SPDX-License-Identifier: MPL-2.0
/* LVGL's display on the SDK's OpenGL ES 2 window, after NBTFoundry's LVGL
 * example: LVGL draws in software into a full-panel 32-bit buffer with alpha
 * (direct mode: only what changed is redrawn), the changed areas go to a
 * texture, and the texture is blended as one quad over what the scene drew.
 * Without OpenGL (the health check, a head unit whose CPU draws) only the
 * buffer is drawn, and paint() blends it onto a canvas. */
#ifndef AURA_GL_DISPLAY_GL_HPP
#define AURA_GL_DISPLAY_GL_HPP

#include <stddef.h>
#include <stdint.h>

#include "gl/textured_quad.hpp"
#include "look/canvas.hpp"

namespace aura {

class DisplayGl {
 public:
  DisplayGl();
  ~DisplayGl();
  /* Creates LVGL's display, `width` x `height`; with `gl`, also the texture
   * and shader (the window's context must be current). After lv_init(). */
  bool init(int width, int height, bool gl);
  /* True once per frame LVGL drew (the caller then shows a frame). */
  bool take_frame();
  /* Blends the texture over the viewport `vw` x `vh`; blending is off again
   * afterwards. */
  void draw(int vw, int vh);
  /* Blends the panels over `canvas`, of the display's own size; only without
   * `gl`. */
  void paint(const Canvas& canvas);
  /* Before lv_deinit(). */
  void shutdown();

  /* For LVGL's flush callback. */
  void flushed(int x1, int y1, int x2, int y2, bool last);

 private:
  DisplayGl(const DisplayGl&);
  DisplayGl& operator=(const DisplayGl&);

  int width_, height_, stride_;
  uint8_t* buffer_;
  uint8_t* scratch_;
  Span* spans_; /* without gl: what shows of each row, so the rest is not read */
  bool gl_, frame_;
  TexturedQuad quad_;
  unsigned texture_;
  void* display_; /* lv_display_t */
};

}  // namespace aura

#endif /* AURA_GL_DISPLAY_GL_HPP */
