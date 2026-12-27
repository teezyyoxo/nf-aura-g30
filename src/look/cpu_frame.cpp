// SPDX-License-Identifier: MPL-2.0
#include "look/cpu_frame.hpp"

#include <stdlib.h>
#include <string.h>

#include "look/lamp.hpp"

namespace aura {

CpuFrame::CpuFrame() : canvas_(), ground_(NULL) {}

CpuFrame::~CpuFrame() {
  shutdown();
}

bool CpuFrame::init(int width, int height) {
  shutdown();
  /* Slow gradients: half the window's size, stretched, shows no difference. */
  const int w = width / 2, h = height / 2;
  if (w <= 0 || h <= 0) return false;
  const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
  uint8_t* lamp =
      static_cast<uint8_t*>(malloc(static_cast<size_t>(w) * static_cast<size_t>(h) * 4));
  ground_ = static_cast<uint8_t*>(malloc(size));
  canvas_.pixels = static_cast<uint8_t*>(calloc(1, size));
  if (!lamp || !ground_ || !canvas_.pixels) {
    free(lamp);
    shutdown();
    return false;
  }
  canvas_.width = width;
  canvas_.height = height;
  lamp_pixels(w, h, kLampScale, lamp);
  const Canvas ground = {ground_, width, height};
  stretch_picture(ground, lamp, w, h);
  free(lamp);
  return true;
}

void CpuFrame::lay_ground() {
  if (!canvas_.pixels) return;
  memcpy(canvas_.pixels, ground_, pitch() * static_cast<size_t>(canvas_.height));
}

void CpuFrame::shutdown() {
  free(canvas_.pixels);
  free(ground_);
  ground_ = NULL;
  canvas_ = Canvas();
}

}  // namespace aura
