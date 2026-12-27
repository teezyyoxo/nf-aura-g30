// SPDX-License-Identifier: MPL-2.0
/* The window's picture where the CPU draws it: the canvas each frame is
 * painted on, and the lamp's ground kept ready at the window's size, so that
 * a frame begins with a copy and not with its gradients. */
#ifndef AURA_LOOK_CPU_FRAME_HPP
#define AURA_LOOK_CPU_FRAME_HPP

#include <stddef.h>
#include <stdint.h>

#include "look/canvas.hpp"

namespace aura {

class CpuFrame {
 public:
  CpuFrame();
  ~CpuFrame();
  /* The canvas, black, and the ground, for a window `width` x `height`;
   * false without the memory or a size. Once, before the first frame. */
  bool init(int width, int height);
  const Canvas& canvas() const { return canvas_; }
  /* The canvas's rows are this many bytes apart. */
  size_t pitch() const { return static_cast<size_t>(canvas_.width) * 4; }
  /* The whole canvas becomes the ground of the list and of Spectrum. */
  void lay_ground();
  void shutdown();

 private:
  CpuFrame(const CpuFrame&);
  CpuFrame& operator=(const CpuFrame&);

  Canvas canvas_;
  uint8_t* ground_;
};

}  // namespace aura

#endif /* AURA_LOOK_CPU_FRAME_HPP */
