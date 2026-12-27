// SPDX-License-Identifier: MPL-2.0
#include "gl/card_gl.hpp"

#include <GLES2/gl2.h>

#include "core/colour.hpp"
#include "gl/shader.hpp"
#include "look/card_picture.hpp"
#include "nbt/app/log.hpp"

namespace aura {
namespace {

const GLfloat kCorners[] = {0, 0, 1, 0, 0, 1, 1, 1};

const char* const kVertex =
    "attribute vec2 corner; uniform vec4 box; uniform vec2 ext; varying vec2 at;\n"
    "void main(){ vec2 c=2.*corner-1.; at=c*ext; gl_Position=vec4(box.xy+box.zw*c,0.,1.); }";

/* `at`: the fragment from the card's middle, in pixels, y up. `d`: its
 * distance from the card's rounded edge, negative inside. look = (veil,
 * framed, chosen, opacity). The colour written is multiplied by its alpha.
 * A card is up to 512 pixels wide, where mediump would place its edge to
 * half a pixel: highp where the GPU has it. */
const char* const kFragment = AURA_GLSL_PRECISE
    "precision mediump float; varying AT vec2 at; uniform AT vec2 half_size;"
    "uniform vec4 look, fill; uniform vec3 accent; uniform float radius, reach;\n"
    "void main(){" AURA_GLSL_ROUNDED_EDGE
    "float inside=1.-smoothstep(-.75,.75,d);"
    /* The shade under the name: the lower half, darkest at the foot. */
    "float up=clamp(.5+at.y/(2.*half_size.y),0.,1.);"
    "float dark=max(look.x,look.y*.92*(1.-smoothstep(0.,.55,up)));"
    "float a=inside*max(fill.a,dark);"
    "vec3 rgb=fill.rgb*fill.a*inside;"
    /* The edge: a hair of white, or two pixels of the accent when chosen. */
    "float wide=mix(1.,2.,look.z);"
    "float edge=look.y*inside*smoothstep(-wide-.75,-wide+.75,d)*mix(.16,1.,look.z);"
    "rgb=rgb*(1.-edge)+mix(vec3(1.),accent,look.z)*edge; a=a*(1.-edge)+edge;"
    /* The light round the chosen card, fading out to `reach`. */
    "float away=clamp(1.-d/reach,0.,1.);"
    "float glow=look.y*look.z*(1.-inside)*.34*away*away;"
    "rgb+=accent*glow; a+=glow*(1.-a);"
    "gl_FragColor=vec4(rgb,a)*look.w;}";

void set_rgb(GLint location, uint32_t colour, float alpha, bool with_alpha) {
  const Rgb c = rgb(colour);
  const float r = c.r / 255.0f, g = c.g / 255.0f, b = c.b / 255.0f;
  if (with_alpha) {
    glUniform4f(location, r, g, b, alpha);
  } else {
    glUniform3f(location, r, g, b);
  }
}

}  // namespace

CardGl::CardGl()
    : program_(0),
      vbo_(0),
      corner_(-1),
      box_(-1),
      ext_(-1),
      half_size_(-1),
      look_(-1),
      fill_(-1),
      accent_(-1),
      radius_(-1),
      reach_(-1),
      width_(0),
      height_(0) {}

CardGl::~CardGl() {
  shutdown();
}

bool CardGl::init(int width, int height) {
  shutdown();
  if (width <= 0 || height <= 0) return false;
  width_ = width;
  height_ = height;
  program_ = link_program(kVertex, kFragment, "card");
  if (!program_) return false;
  corner_ = glGetAttribLocation(program_, "corner");
  box_ = glGetUniformLocation(program_, "box");
  ext_ = glGetUniformLocation(program_, "ext");
  half_size_ = glGetUniformLocation(program_, "half_size");
  look_ = glGetUniformLocation(program_, "look");
  fill_ = glGetUniformLocation(program_, "fill");
  accent_ = glGetUniformLocation(program_, "accent");
  radius_ = glGetUniformLocation(program_, "radius");
  reach_ = glGetUniformLocation(program_, "reach");
  if (corner_ < 0 || box_ < 0 || ext_ < 0 || half_size_ < 0 || look_ < 0 || fill_ < 0 ||
      accent_ < 0 || radius_ < 0 || reach_ < 0) {
    nbt::app::log_info("card: the shader program lacks an attribute or a uniform");
    shutdown();
    return false;
  }
  GLuint vbo = 0;
  glGenBuffers(1, &vbo);
  vbo_ = vbo;
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(kCorners), kCorners, GL_STATIC_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  const GLenum err = glGetError();
  if (!vbo_ || err != GL_NO_ERROR) {
    nbt::app::log_info("card: vertex buffer: GL error 0x%x", err);
    shutdown();
    return false;
  }
  return true;
}

void CardGl::paint(const CardPlace& card, uint32_t fill, float fill_alpha, bool framed,
                   uint32_t accent) {
  if (!program_ || !vbo_ || !(card.opacity > 0.0f) || !(card.w > 0.0f) || !(card.h > 0.0f)) return;
  const float w = static_cast<float>(width_), h = static_cast<float>(height_);
  /* The quad: the card and the light's reach round it. */
  const float ext_x = card.w * 0.5f + kCardGlowReach, ext_y = card.h * 0.5f + kCardGlowReach;
  glUseProgram(program_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glEnableVertexAttribArray(static_cast<GLuint>(corner_));
  glVertexAttribPointer(static_cast<GLuint>(corner_), 2, GL_FLOAT, GL_FALSE, 0, 0);
  glUniform4f(box_, card.x / w * 2.0f - 1.0f, 1.0f - card.y / h * 2.0f, ext_x / w * 2.0f,
              ext_y / h * 2.0f);
  glUniform2f(ext_, ext_x, ext_y);
  glUniform2f(half_size_, card.w * 0.5f, card.h * 0.5f);
  glUniform1f(radius_, card_radius(card.h));
  glUniform1f(reach_, kCardGlowReach);
  glUniform4f(look_, framed ? card.veil : 0.0f, framed ? 1.0f : 0.0f, card.chosen, card.opacity);
  set_rgb(fill_, fill, fill_alpha, true);
  set_rgb(accent_, accent, 1.0f, false);
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glDisable(GL_BLEND);
  glDisableVertexAttribArray(static_cast<GLuint>(corner_));
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void CardGl::ground(const CardPlace& card, uint32_t colour) {
  paint(card, colour, 1.0f, false, 0);
}

void CardGl::frame(const CardPlace& card, uint32_t accent) {
  paint(card, 0, 0.0f, true, accent);
}

void CardGl::shutdown() {
  if (vbo_) glDeleteBuffers(1, &vbo_);
  if (program_) glDeleteProgram(program_);
  vbo_ = program_ = 0;
}

}  // namespace aura
