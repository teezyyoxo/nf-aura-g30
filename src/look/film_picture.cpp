// SPDX-License-Identifier: MPL-2.0
#include "look/film_picture.hpp"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "core/numbers.hpp"
#include "look/card_picture.hpp"

namespace aura {
namespace {

/* Full-range Y'CbCr to R, G, B in 64ths, so that a sum fits 16 bits: 1.402,
 * .344, .714 and 1.772. */
const int kRedCr = 90, kGreenCb = 22, kGreenCr = 46, kBlueCb = 113;

inline uint8_t from_64ths(int16_t sum) {
  const int16_t v = static_cast<int16_t>(sum >> 6);
  return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
}

/* The largest sum, 64 * 255 + 113 * 127 + 32, is 30703. */
void colour_row(const int16_t* luma, const int16_t* cb, const int16_t* cr, int count,
                uint8_t* bgra) {
  for (int x = 0; x < count; ++x) {
    const int16_t y = static_cast<int16_t>(luma[x] * 64 + 32);
    bgra[x * 4] = from_64ths(static_cast<int16_t>(y + kBlueCb * cb[x]));
    bgra[x * 4 + 1] = from_64ths(static_cast<int16_t>(y - kGreenCb * cb[x] - kGreenCr * cr[x]));
    bgra[x * 4 + 2] = from_64ths(static_cast<int16_t>(y + kRedCr * cr[x]));
    bgra[x * 4 + 3] = 255;
  }
}

/* Up to four stored rows mixed into one, each by its share of 256. The
 * shares come to at most 256, and with `rest` a sum fits 16 bits. */
struct Mix {
  const uint8_t* rows[4];
  int shares[4];
  int rest;
};

void mix_rows(const Mix& mix, int count, uint8_t* out) {
  const uint8_t *a = mix.rows[0], *b = mix.rows[1], *c = mix.rows[2], *d = mix.rows[3];
  const unsigned sa = static_cast<unsigned>(mix.shares[0]);
  const unsigned sb = static_cast<unsigned>(mix.shares[1]);
  const unsigned sc = static_cast<unsigned>(mix.shares[2]);
  const unsigned sd = static_cast<unsigned>(mix.shares[3]);
  const unsigned rest = static_cast<unsigned>(mix.rest);
  if (sc + sd == 0) { /* one exposure: half the reading */
    for (int i = 0; i < count; ++i)
      out[i] = static_cast<uint8_t>((a[i] * sa + b[i] * sb + rest) >> 8);
    return;
  }
  for (int i = 0; i < count; ++i) {
    out[i] = static_cast<uint8_t>((a[i] * sa + b[i] * sb + c[i] * sc + d[i] * sd + rest) >> 8);
  }
}

/* The stored column (0 to 1) at `place` (0 to 1) across the film as shown. */
float stored_at(const float* mesh, float place) {
  /* film_mesh's first four columns, two corners of three numbers each. */
  int i = 0;
  while (i < 2 && place > mesh[(i + 1) * 6]) ++i;
  const float x0 = mesh[i * 6], x1 = mesh[(i + 1) * 6];
  const float u0 = mesh[i * 6 + 2], u1 = mesh[(i + 1) * 6 + 2];
  return x1 > x0 ? u0 + (u1 - u0) * (place - x0) / (x1 - x0) : u1;
}

}  // namespace

FilmPicture::FilmPicture()
    : film_(),
      strip_(NULL),
      width_(0),
      memory_(NULL),
      luma_at_(NULL),
      chroma_at_(NULL),
      luma_(NULL),
      chroma_(NULL),
      y_(NULL),
      cb_(NULL),
      cr_(NULL),
      bgra_(NULL) {}

FilmPicture::~FilmPicture() {
  shutdown();
}

bool FilmPicture::init(const FilmFormat& film, const uint8_t* begin, const uint8_t* end,
                       int width) {
  shutdown();
  if (width <= 0 || !begin || !film_valid(film) || end - begin != film_bytes(film)) return false;
  /* One block, the widest elements first, so each part is aligned. */
  const size_t w = static_cast<size_t>(width),
               stored = static_cast<size_t>(film_stored_width(film));
  memory_ = static_cast<uint8_t*>(
      malloc(w * (2 * sizeof(Between) + 3 * sizeof(int16_t) + 4) + 2 * stored));
  if (!memory_) return false;
  luma_at_ = reinterpret_cast<Between*>(memory_);
  chroma_at_ = luma_at_ + w;
  y_ = reinterpret_cast<int16_t*>(chroma_at_ + w);
  cb_ = y_ + w;
  cr_ = cb_ + w;
  bgra_ = reinterpret_cast<uint8_t*>(cr_ + w);
  luma_ = bgra_ + w * 4;
  chroma_ = luma_ + stored;
  film_ = film;
  strip_ = begin;
  width_ = width;
  return true;
}

FilmPicture::Between FilmPicture::between(float place, int count) {
  /* Samples stand in the middle of their share of the picture; beyond the
   * first and the last one there is only that one. */
  const float at = place * static_cast<float>(count) - 0.5f;
  Between b = {0, 0};
  if (!(at > 0.0f) || count < 2) return b;
  if (at >= static_cast<float>(count - 1)) {
    b.at = count - 2;
    b.part = 256;
    return b;
  }
  b.at = static_cast<int>(at);
  b.part = static_cast<int>((at - static_cast<float>(b.at)) * 256.0f + 0.5f);
  return b;
}

bool FilmPicture::shows(const FilmFrame& frame) const {
  return strip_ && frame.current >= 0 && frame.current < film_.frames && frame.next >= 0 &&
         frame.next < film_.frames;
}

void FilmPicture::set_column(int x, float u) {
  const int stored = film_stored_width(film_);
  luma_at_[x] = between(u, stored);
  chroma_at_[x] = between(u, stored / 2);
}

void FilmPicture::row(const FilmFrame& frame, float exposure, bool interpolate, float v, int count,
                      uint8_t* bgra) {
  const int stored = film_stored_width(film_), luma_size = stored * film_.height;
  const uint8_t* current = strip_ + static_cast<long>(frame.current) * (luma_size + luma_size / 2);
  const uint8_t* next = strip_ + static_cast<long>(frame.next) * (luma_size + luma_size / 2);
  const int light = static_cast<int>(clamp01(exposure) * 256.0f + 0.5f);
  const int later =
      interpolate ? static_cast<int>(static_cast<float>(light) * clamp01(frame.blend) + 0.5f) : 0;

  for (int plane = 0; plane < 2; ++plane) {
    const int rows = plane ? film_.height / 2 : film_.height;
    const Between at = between(v, rows);
    const long upper = (plane ? luma_size : 0) + static_cast<long>(at.at) * stored;
    const long lower = upper + (rows > 1 ? stored : 0);
    const int below = ((light - later) * at.part + 128) >> 8,
              below_later = (later * at.part + 128) >> 8;
    /* Less light brings a chroma sample nearer to neutral, which is 128. */
    const Mix mix = {{current + upper, current + lower, next + upper, next + lower},
                     {light - later - below, below, later - below_later, below_later},
                     128 + (plane ? 128 * (256 - light) : 0)};
    mix_rows(mix, stored, plane ? chroma_ : luma_);
  }

  for (int x = 0; x < count; ++x) {
    const Between l = luma_at_[x], c = chroma_at_[x];
    const uint8_t *p = luma_ + l.at, *q = chroma_ + c.at * 2;
    y_[x] = static_cast<int16_t>((p[0] * (256 - l.part) + p[1] * l.part + 128) >> 8);
    cb_[x] = static_cast<int16_t>(((q[0] * (256 - c.part) + q[2] * c.part + 128) >> 8) - 128);
    cr_[x] = static_cast<int16_t>(((q[1] * (256 - c.part) + q[3] * c.part + 128) >> 8) - 128);
  }
  colour_row(y_, cb_, cr_, count, bgra);
}

void FilmPicture::paint(const Canvas& canvas, const FilmFrame& frame, float exposure,
                        bool interpolate, uint32_t surround) {
  if (!shows(frame) || canvas.width <= 0 || canvas.width > width_ || canvas.height <= 0) return;
  const FilmBox box = fit_film(film_, canvas.width, canvas.height, -1, -1, 1, 1);
  const float w = box.w * static_cast<float>(canvas.width);
  const float h = box.h * static_cast<float>(canvas.height);
  const float x0 = (static_cast<float>(canvas.width) - w) * 0.5f;
  const float y0 = (static_cast<float>(canvas.height) - h) * 0.5f;
  const int left = first_centre(x0, canvas.width), right = first_centre(x0 + w, canvas.width);
  const int top = first_centre(y0, canvas.height), foot = first_centre(y0 + h, canvas.height);
  if (left > 0 || top > 0 || right < canvas.width || foot < canvas.height) clear(canvas, surround);
  if (right <= left) return;

  float mesh[kFilmMeshFloats];
  film_mesh(film_, mesh);
  for (int x = left; x < right; ++x) {
    set_column(x - left, stored_at(mesh, (static_cast<float>(x) + 0.5f - x0) / w));
  }
  for (int y = top; y < foot; ++y) {
    row(frame, exposure, interpolate, (static_cast<float>(y) + 0.5f - y0) / h, right - left,
        canvas.pixels + (static_cast<size_t>(y) * static_cast<size_t>(canvas.width) +
                         static_cast<size_t>(left)) *
                            4);
  }
}

void FilmPicture::paint_card(const Canvas& canvas, const CardPlace& card, const FilmFrame& frame,
                             float exposure) {
  if (!shows(frame) || canvas.width > width_) return;
  if (!(card.opacity > 0.0f) || !(card.w > 0.0f) || !(card.h > 0.0f)) return;
  const float x0 = card.x - card.w * 0.5f, y0 = card.y - card.h * 0.5f;
  const int left = first_centre(x0, canvas.width);
  const int right = first_centre(x0 + card.w, canvas.width);
  const int top = first_centre(y0, canvas.height);
  const int foot = first_centre(y0 + card.h, canvas.height);
  if (right <= left) return;

  float crop[4];
  film_crop(film_, card.w / card.h, crop);
  for (int x = left; x < right; ++x) {
    const float across = clamp01((static_cast<float>(x) + 0.5f - x0) / card.w);
    set_column(x - left, crop[0] + (crop[2] - crop[0]) * across);
  }
  /* Between the corners a row is covered alike, but for its two ends. */
  const float inner = card.w * 0.5f - card_radius(card.h) - 2.0f;
  const int from = clamp_int(pixel_edge(ceilf(card.x - inner), canvas.width), left, right);
  const int to = clamp_int(pixel_edge(floorf(card.x + inner), canvas.width), from, right);
  const float opacity = clamp01(card.opacity) * 255.0f;
  for (int y = top; y < foot; ++y) {
    const float dy = static_cast<float>(y) + 0.5f - card.y;
    const float down = clamp01((static_cast<float>(y) + 0.5f - y0) / card.h);
    row(frame, exposure, false, crop[1] + (crop[3] - crop[1]) * down, right - left, bgra_);
    const uint8_t middle = static_cast<uint8_t>(opacity * card_cover(card, 0.0f, dy) + 0.5f);
    for (int x = left; x < right; ++x) {
      uint8_t alpha = middle;
      if (inner <= 0.0f || x < from || x >= to) {
        const float dx = static_cast<float>(x) + 0.5f - card.x;
        alpha = static_cast<uint8_t>(opacity * card_cover(card, dx, dy) + 0.5f);
      }
      bgra_[(x - left) * 4 + 3] = alpha;
    }
    const Canvas line = {
        canvas.pixels + (static_cast<size_t>(y) * static_cast<size_t>(canvas.width) +
                         static_cast<size_t>(left)) *
                            4,
        right - left, 1};
    const Span all = {0, right - left - 1};
    blend_row(line, 0, bgra_, all);
  }
}

void FilmPicture::shutdown() {
  free(memory_);
  memory_ = NULL;
  strip_ = NULL;
  width_ = 0;
}

}  // namespace aura
