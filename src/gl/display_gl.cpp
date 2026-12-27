// SPDX-License-Identifier: MPL-2.0
#include "gl/display_gl.hpp"

#include <GLES2/gl2.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "nbt/app/log.hpp"

namespace aura {
namespace {

void flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
  (void)px_map; /* direct mode: the whole buffer, areas in screen coordinates */
  DisplayGl* display = static_cast<DisplayGl*>(lv_display_get_user_data(disp));
  if (display) {
    display->flushed(area->x1, area->y1, area->x2, area->y2, lv_display_flush_is_last(disp));
  }
  lv_display_flush_ready(disp);
}

/* LVGL's ARGB8888 is B, G, R, A in memory: uploaded as RGBA, swizzled here. */
const char* const kFragment =
    "precision mediump float;\n"
    "uniform sampler2D u_tex;\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "  gl_FragColor = texture2D(u_tex, v_uv).bgra;\n"
    "}\n";

}  // namespace

DisplayGl::DisplayGl()
    : width_(0),
      height_(0),
      stride_(0),
      buffer_(NULL),
      scratch_(NULL),
      spans_(NULL),
      gl_(false),
      frame_(false),
      texture_(0),
      display_(NULL) {}

DisplayGl::~DisplayGl() {
  shutdown();
}

bool DisplayGl::init(int width, int height, bool gl) {
  width_ = width;
  height_ = height;
  gl_ = gl;
  stride_ = static_cast<int>(
      lv_draw_buf_width_to_stride(static_cast<uint32_t>(width), LV_COLOR_FORMAT_ARGB8888));
  const size_t size = static_cast<size_t>(stride_) * static_cast<size_t>(height);
  buffer_ = static_cast<uint8_t*>(calloc(1, size));
  scratch_ = gl ? static_cast<uint8_t*>(malloc(size)) : NULL;
  spans_ = gl ? NULL : static_cast<Span*>(malloc(static_cast<size_t>(height) * sizeof(Span)));
  if (!buffer_ || (gl ? !scratch_ : !spans_)) {
    nbt::app::log_info("display: no memory for %dx%d", width, height);
    return false;
  }
  const Span nothing = {0, -1};
  for (int y = 0; spans_ && y < height; ++y) spans_[y] = nothing;
  lv_display_t* disp = lv_display_create(width, height);
  if (!disp) return false;
  display_ = disp;
  lv_display_set_user_data(disp, this);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_ARGB8888);
  lv_display_set_buffers(disp, buffer_, NULL, static_cast<uint32_t>(size),
                         LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_display_set_flush_cb(disp, &flush_cb);
  if (!gl) return true;

  if (!quad_.init(kFragment, "display")) return false;
  texture_ = make_texture(width, height, NULL, false, "display");
  return texture_ != 0;
}

void DisplayGl::flushed(int x1, int y1, int x2, int y2, bool last) {
  if (gl_ && texture_) {
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 >= width_) x2 = width_ - 1;
    if (y2 >= height_) y2 = height_ - 1;
    if (x2 >= x1 && y2 >= y1) {
      const int w = x2 - x1 + 1, h = y2 - y1 + 1;
      glBindTexture(GL_TEXTURE_2D, texture_);
      const uint8_t* src =
          buffer_ + static_cast<size_t>(y1) * stride_ + static_cast<size_t>(x1) * 4;
      if (w == width_ && stride_ == width_ * 4) {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y1, w, h, GL_RGBA, GL_UNSIGNED_BYTE, src);
      } else {
        /* OpenGL ES 2 has no row length: the area's rows, packed. */
        for (int r = 0; r < h; ++r) {
          memcpy(scratch_ + static_cast<size_t>(r) * w * 4, src + static_cast<size_t>(r) * stride_,
                 static_cast<size_t>(w) * 4);
        }
        glTexSubImage2D(GL_TEXTURE_2D, 0, x1, y1, w, h, GL_RGBA, GL_UNSIGNED_BYTE, scratch_);
      }
    }
  }
  for (int y = y1 < 0 ? 0 : y1; spans_ && y <= y2 && y < height_; ++y) {
    spans_[y] = visible_span(buffer_ + static_cast<size_t>(y) * stride_, width_);
  }
  if (last) frame_ = true;
}

bool DisplayGl::take_frame() {
  const bool f = frame_;
  frame_ = false;
  return f;
}

void DisplayGl::draw(int vw, int vh) {
  if (!gl_) return;
  glViewport(0, 0, vw, vh);
  /* LVGL's colours are not multiplied by their alpha. */
  quad_.draw(texture_, true);
}

void DisplayGl::paint(const Canvas& canvas) {
  if (!spans_ || canvas.width != width_ || canvas.height != height_) return;
  for (int y = 0; y < height_; ++y) {
    blend_row(canvas, y, buffer_ + static_cast<size_t>(y) * stride_, spans_[y]);
  }
}

void DisplayGl::shutdown() {
  if (texture_) {
    GLuint t = texture_;
    glDeleteTextures(1, &t);
  }
  texture_ = 0;
  quad_.shutdown();
  if (display_) {
    lv_display_delete(static_cast<lv_display_t*>(display_));
    display_ = NULL;
  }
  free(buffer_);
  free(scratch_);
  free(spans_);
  buffer_ = scratch_ = NULL;
  spans_ = NULL;
}

}  // namespace aura
