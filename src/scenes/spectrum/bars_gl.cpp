// SPDX-License-Identifier: MPL-2.0
#include "scenes/spectrum/bars_gl.hpp"

#include <GLES2/gl2.h>
#include <stddef.h>

#include "gl/shader.hpp"
#include "nbt/app/log.hpp"

namespace aura {
namespace {

const char* const kVertex =
    "attribute vec2 a_pos;\n"
    "attribute vec4 a_colour;\n"
    "varying lowp vec4 v_colour;\n"
    "void main() {\n"
    "  gl_Position = vec4(a_pos, 0.0, 1.0);\n"
    "  v_colour = a_colour;\n"
    "}\n";
/* One colour per fragment, from the vertices: no texture, no branch. */
const char* const kFragment =
    "precision lowp float;\n"
    "varying lowp vec4 v_colour;\n"
    "void main() {\n"
    "  gl_FragColor = v_colour;\n"
    "}\n";

}  // namespace

BarsGl::BarsGl() : program_(0), vbo_(0), a_pos_(-1), a_colour_(-1) {
  const BarVertex none = {0.0f, 0.0f, 0, 0, 0, 0};
  for (size_t i = 0; i < kMaxBarVertices; ++i) vertices_[i] = none;
}

BarsGl::~BarsGl() {
  shutdown();
}

bool BarsGl::init() {
  program_ = link_program(kVertex, kFragment, "spectrum");
  if (!program_) return false;
  a_pos_ = glGetAttribLocation(program_, "a_pos");
  a_colour_ = glGetAttribLocation(program_, "a_colour");
  if (a_pos_ < 0 || a_colour_ < 0) {
    nbt::app::log_info("spectrum: the shader program lacks an attribute");
    return false;
  }
  GLuint vbo = 0;
  glGenBuffers(1, &vbo);
  vbo_ = vbo;
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(vertices_), NULL, GL_DYNAMIC_DRAW);
  const GLenum err = glGetError();
  if (err != GL_NO_ERROR) {
    nbt::app::log_info("spectrum: vertex buffer: GL error 0x%x", err);
    return false;
  }
  return true;
}

void BarsGl::draw(const Bars& bars, bool reflections, uint32_t colour) {
  draw_row(bars.heights(), bars.peaks(), scene_layout(), reflections, colour);
}

void BarsGl::draw_row(const float* heights, const float* peaks, const BarLayout& layout,
                      bool reflections, uint32_t colour) {
  if (!program_ || !vbo_ || layout.count <= 0 || layout.count > kBands) return;
  const BarGeometry g = build_bars(heights, peaks, layout, reflections, vertices_, colour);
  const size_t count = g.opaque + g.reflection;

  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glUseProgram(program_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(count * sizeof(BarVertex)),
                  vertices_);
  glEnableVertexAttribArray(static_cast<GLuint>(a_pos_));
  glEnableVertexAttribArray(static_cast<GLuint>(a_colour_));
  glVertexAttribPointer(static_cast<GLuint>(a_pos_), 2, GL_FLOAT, GL_FALSE, sizeof(BarVertex),
                        reinterpret_cast<const void*>(offsetof(BarVertex, x)));
  glVertexAttribPointer(static_cast<GLuint>(a_colour_), 4, GL_UNSIGNED_BYTE, GL_TRUE,
                        sizeof(BarVertex), reinterpret_cast<const void*>(offsetof(BarVertex, r)));
  glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(g.opaque));
  if (g.reflection) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, static_cast<GLint>(g.opaque), static_cast<GLsizei>(g.reflection));
    glDisable(GL_BLEND);
  }
  glDisableVertexAttribArray(static_cast<GLuint>(a_colour_));
}

void BarsGl::paint(const Canvas& canvas, const Bars& bars, bool reflections, uint32_t colour) {
  paint_row(canvas, bars.heights(), bars.peaks(), scene_layout(), reflections, colour);
}

void BarsGl::paint_row(const Canvas& canvas, const float* heights, const float* peaks,
                       const BarLayout& layout, bool reflections, uint32_t colour) {
  if (layout.count <= 0 || layout.count > kBands) return;
  const BarGeometry g = build_bars(heights, peaks, layout, reflections, vertices_, colour);
  for (size_t i = 0; i < g.opaque + g.reflection; i += kVerticesPerQuad) {
    /* A quad's first vertex is its lower left, its fifth the upper right. */
    const BarVertex &low = vertices_[i], &high = vertices_[i + 4];
    const Shade foot = {low.r, low.g, low.b, low.a}, top = {high.r, high.g, high.b, high.a};
    fill_gradient(canvas, low.x, low.y, high.x, high.y, foot, top);
  }
}

void BarsGl::shutdown() {
  if (vbo_) {
    GLuint b = vbo_;
    glDeleteBuffers(1, &b);
  }
  if (program_) glDeleteProgram(program_);
  vbo_ = program_ = 0;
}

}  // namespace aura
