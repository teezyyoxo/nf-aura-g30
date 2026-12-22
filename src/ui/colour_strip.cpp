// SPDX-License-Identifier: MPL-2.0
#include "ui/colour_strip.hpp"

#include "lvgl.h"

#include "look/hue_rail.hpp"
#include "ui/metrics.hpp"
#include "ui/panel_widgets.hpp"
#include "ui/ui.hpp"

namespace aura {
namespace {

const uint32_t kSurface = 0x101b26, kEdge = 0x2d4153, kRadioEdge = 0x708495;
const int kThumbRoom = kSpace2; /* half the widest thumb, so neither end is cropped */
const int kRadio = 12;          /* the mark of the colour in use */
const int kHintWidth = 336;     /* the longest of the instructions below */

bool visible(const UiState& state) {
  return state.screen == Navigator::kScene && state.colour_open;
}

void row(lv_obj_t* widget, int gap) {
  lv_obj_set_flex_flow(widget, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(widget, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(widget, gap, 0);
}

void edge(lv_obj_t* widget, int radius, int thickness, uint32_t colour) {
  lv_obj_set_style_radius(widget, radius, 0);
  lv_obj_set_style_border_width(widget, thickness, 0);
  lv_obj_set_style_border_color(widget, lv_color_hex(colour), 0);
}

void focus_frame(void* frame, bool focused) {
  lv_obj_set_style_border_opa(obj(frame), focused ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

void select_mark(void* mark, bool selected) {
  lv_obj_set_style_bg_opa(obj(mark), selected ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

/* What the knob does where it is: one line, in the words of the list's own. */
const char* instruction(const UiState& state) {
  if (state.colour_editing) return "Push to keep     BACK to cancel";
  if (state.colour_focus == Navigator::kColourSlider) return "Push to edit     BACK to close";
  return "Push to apply     BACK to close";
}

}  // namespace

ColourStrip::ColourStrip()
    : rail_width_(0), strip_(NULL), thumb_(NULL), hint_(NULL), manual_(), blue_(), ambient_() {}

bool ColourStrip::build_choice(Choice* choice, const char* title, const Theme& theme) {
  lv_obj_t* frame = box(obj(strip_), LV_SIZE_CONTENT, kControlHeight);
  if (!frame) return false;
  row(frame, kSpace2);
  lv_obj_set_style_pad_hor(frame, kSpace3, 0);
  edge(frame, kRadius, 2, theme.accent);
  focus_frame(frame, false);
  lv_obj_t* mark = box(frame, kRadio, kRadio);
  if (!mark || !text(frame, title, font_body(), theme.text)) return false;
  edge(mark, LV_RADIUS_CIRCLE, 2, kRadioEdge);
  fill(mark, theme.text);
  select_mark(mark, false);
  choice->frame = frame;
  choice->mark = mark;
  return true;
}

bool ColourStrip::build_ramp() {
  lv_obj_t* slot = box(obj(manual_.frame), rail_width_ + 2 * kThumbRoom, kSpace6);
  if (!slot) return false;
  lv_obj_t* rail = lv_canvas_create(slot);
  lv_obj_t* thumb = box(slot, kSpace2, kSpace4);
  if (!rail || !thumb) return false;
  hue_rail_pixels(rail_width_, kRailHeight, pixels_);
  lv_canvas_set_buffer(rail, pixels_, rail_width_, kRailHeight, LV_COLOR_FORMAT_XRGB8888);
  if (!lv_canvas_get_draw_buf(rail)) return false;
  lv_obj_center(rail);
  fill(thumb, kSurface);
  edge(thumb, LV_RADIUS_CIRCLE, 2, 0xffffff);
  thumb_ = thumb;
  return true;
}

bool ColourStrip::init(int width, int height, const Theme& theme) {
  /* Full-height reflections end at 87.5% of the screen: this single row
   * begins below them, and ends short of the counter at bottom right. */
  const int strip_height = kControlHeight + kSpace2;
  if (height - strip_height - kSpace2 < height * 7 / 8) return false;
  rail_width_ = width / 8;
  if (rail_width_ > kMaxRailWidth) rail_width_ = kMaxRailWidth;
  if (rail_width_ < 2) return false;
  lv_obj_t* strip = box(lv_screen_active(), LV_SIZE_CONTENT, strip_height);
  if (!strip) return false;
  strip_ = strip;
  row(strip, kSpace4);
  lv_obj_set_style_pad_hor(strip, kSpace2, 0);
  fill(strip, kSurface);
  edge(strip, kRadius + kSpace1, 1, kEdge);
  lv_obj_align(strip, LV_ALIGN_BOTTOM_MID, 0, -kSpace2);
  /* The colour in use is the bars' own: the strip names the ways to choose it. */
  if (!build_choice(&manual_, "Manual", theme) || !build_ramp() ||
      !build_choice(&blue_, "Default blue", theme) || !build_choice(&ambient_, "Ambient", theme))
    return false;
  lv_obj_t* hint = text(strip, "", font_body(), theme.dim);
  if (!hint) return false;
  /* One width for every instruction keeps the strip still as they change. */
  lv_obj_set_width(hint, kHintWidth);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  hint_ = hint;
  lv_obj_set_hidden(strip, true);
  return true;
}

void ColourStrip::place_thumb(int degrees, bool editing) {
  const int thumb_width = editing ? kSpace4 : kSpace2;
  const int x = kThumbRoom + hue_rail_column(degrees, rail_width_) - thumb_width / 2;
  lv_obj_set_size(obj(thumb_), thumb_width, editing ? kSpace6 : kSpace4);
  lv_obj_align(obj(thumb_), LV_ALIGN_LEFT_MID, x, 0);
  lv_obj_set_style_bg_color(obj(thumb_), lv_color_hex(spectrum_hue_rgb(degrees)), 0);
}

bool ColourStrip::show(const UiState& state, const UiState& previous, bool first) {
  const bool was_open = !first && visible(previous), open = visible(state);
  if (open != was_open) lv_obj_set_hidden(obj(strip_), !open);
  if (!open) return was_open;
  const bool focus = !was_open || state.colour_focus != previous.colour_focus;
  const bool mode = !was_open || state.colour_mode != previous.colour_mode;
  const bool editing = !was_open || state.colour_editing != previous.colour_editing;
  const bool hue = !was_open || state.colour_hue != previous.colour_hue;
  const bool ambient = !was_open || state.ambient_available != previous.ambient_available;
  if (ambient) lv_obj_set_hidden(obj(ambient_.frame), !state.ambient_available);
  if (focus) {
    focus_frame(manual_.frame, state.colour_focus == Navigator::kColourSlider);
    focus_frame(blue_.frame, state.colour_focus == Navigator::kColourDefault);
    focus_frame(ambient_.frame, state.colour_focus == Navigator::kColourAmbient);
  }
  if (mode) {
    select_mark(manual_.mark, state.colour_mode == SpectrumColour::kManual);
    select_mark(blue_.mark, state.colour_mode == SpectrumColour::kDefault);
    select_mark(ambient_.mark, state.colour_mode == SpectrumColour::kAmbient);
  }
  if (hue || editing) place_thumb(state.colour_hue, state.colour_editing);
  if (focus || editing) lv_label_set_text_static(obj(hint_), instruction(state));
  return focus || mode || editing || hue || ambient;
}

}  // namespace aura
