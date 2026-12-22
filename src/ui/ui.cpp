// SPDX-License-Identifier: MPL-2.0
#include "ui/ui.hpp"

#include <string.h>

#include "lvgl.h"
#include "nbt/app/log.hpp"

#include "ui/metrics.hpp"
#include "ui/panel_widgets.hpp"

namespace aura {
namespace {

void log_print(lv_log_level_t level, const char* text) {
  (void)level;
  const size_t length = strcspn(text, "\n");
  nbt::app::log_info("lvgl: %.*s", static_cast<int>(length), text);
}

/* A control's label says the state it is in, in words: the icon alone is
 * too small a difference to read at a glance. */
const char* mic_text(AudioSource::MicState state) {
  switch (state) {
    case AudioSource::kMicOn:
      return LV_SYMBOL_AUDIO "  Mic on";
    case AudioSource::kMicOff:
      return LV_SYMBOL_MUTE "  Mic off";
    case AudioSource::kMicUnavailable:
      break;
  }
  return LV_SYMBOL_MUTE "  Mic unavailable";
}

const char* sound_text(const UiState& state) {
  if (!state.action_available) return LV_SYMBOL_MUTE "  Sound unavailable";
  return state.sound_on ? LV_SYMBOL_VOLUME_MID "  Sound on" : LV_SYMBOL_MUTE "  Sound off";
}

const char* action_text(const UiState& state) {
  const SceneInfo& info = scene_info(state.selected);
  if (info.has_sound) return sound_text(state);
  if (info.has_mic) return mic_text(state.mic);
  return "";
}

/* What a card says in its middle while its scene cannot be opened; nothing
 * when it can. */
const char* card_note(const UiState& state, int scene) {
  if ((state.openable >> scene) & 1u) return "";
  return ((state.withdrawn >> scene) & 1u) ? "Unavailable" : "Loading";
}

/* A name on its card: larger and white on the chosen one. */
enum NameStyle { kNameHidden = 0, kNameChosen, kNamePlain };

/* The line under a place, as wide as the place and never a dot. */
void place_mark(void* mark, void* item) {
  lv_obj_update_layout(obj(item));
  const int width = lv_obj_get_width(obj(item));
  lv_obj_set_width(obj(mark), width > kFocusMinWidth ? width : kFocusMinWidth);
  lv_obj_align_to(obj(mark), obj(item), LV_ALIGN_OUT_BOTTOM_MID, 0, kFocusGap);
}

/* The navigator keeps the panel up while the colour sheet is open. */
bool panel_visible(const UiState& state) {
  return state.screen == Navigator::kScene && state.panel;
}

}  // namespace

void install_lvgl_log() {
  lv_log_register_print_cb(&log_print);
}

Ui::Ui()
    : theme_(NULL),
      shown_once_(false),
      welcome_(NULL),
      list_(NULL),
      ticks_(NULL),
      panel_(NULL),
      back_(NULL),
      back_mark_(NULL),
      panel_title_(NULL),
      actions_(NULL),
      mic_(NULL),
      mic_mark_(NULL),
      more_(NULL),
      more_mark_(NULL),
      fps_(NULL) {
  memset(&shown_, 0, sizeof(shown_));
  for (int i = 0; i < kSceneCount; ++i) {
    titles_[i] = notes_[i] = NULL;
    name_style_[i] = kNameHidden;
  }
}

Ui::~Ui() {}

bool Ui::build_welcome(int width, int height) {
  const Theme& theme = *theme_;
  lv_obj_t* screen = lv_screen_active();
  /* --- The welcome: the name, a line in the car's colour, a word. --- */
  lv_obj_t* welcome = box(screen, width, height);
  if (!welcome) return false;
  welcome_ = welcome;
  lv_obj_t* name = text(welcome, "AURA", font_display(), theme.text);
  lv_obj_t* line = box(welcome, width / 8, kFocusLine);
  lv_obj_t* word = text(welcome, "Sit back. Enjoy the ride.", font_body(), theme.dim);
  if (!name || !line || !word) return false;
  lv_obj_set_style_text_letter_space(name, 18, 0);
  lv_obj_align(name, LV_ALIGN_CENTER, 9, -height / 10);
  lv_obj_set_style_bg_color(line, lv_color_hex(theme.accent), 0);
  lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
  lv_obj_align(line, LV_ALIGN_CENTER, 0, height / 40);
  lv_obj_align(word, LV_ALIGN_CENTER, 0, height / 8);

  return true;
}

bool Ui::build_list(int width, int height) {
  const Theme& theme = *theme_;
  lv_obj_t* screen = lv_screen_active();
  /* --- The list: a heading, the gallery's words and what the controller
   * does. The cards themselves are drawn under this layer (gl/card_gl and
   * the scenes); here are each card's name, what it says while it cannot be
   * opened, and under the chosen card a tick per scene. --- */
  lv_obj_t* list = box(screen, width, height);
  if (!list) return false;
  list_ = list;
  lv_obj_t* heading = text(list, "Scenes", font_title(), theme.text);
  lv_obj_t* hint = text(list, "Turn to choose        Push to open        Hold BACK to quit",
                        font_body(), theme.dim);
  if (!heading || !hint) return false;
  lv_obj_align(heading, LV_ALIGN_TOP_LEFT, kEdgeMargin, kSpace8);
  lv_obj_set_width(hint, width - 2 * kEdgeMargin);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -kSpace8);
  for (int i = 0; i < kSceneCount; ++i) {
    lv_obj_t* title = text(list, scene_info(i).name, font_body(), theme.dim);
    lv_obj_t* note = text(list, "", font_body(), theme.dim);
    if (!title || !note) return false;
    lv_obj_set_hidden(title, true);
    lv_obj_set_hidden(note, true);
    titles_[i] = title;
    notes_[i] = note;
  }
  /* Where the row is: one tick per scene, the chosen one in the accent. */
  lv_obj_t* ticks = box(list, LV_SIZE_CONTENT, kFocusLine);
  if (!ticks) return false;
  ticks_ = ticks;
  lv_obj_set_flex_flow(ticks, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(ticks, kSpace2, 0);
  for (int i = 0; i < kSceneCount; ++i) {
    lv_obj_t* tick = box(ticks, kSpace6, kFocusLine);
    if (!tick) return false;
    lv_obj_set_style_radius(tick, kFocusLine / 2, 0);
    fill(tick, theme.text);
  }
  lv_obj_align(ticks, LV_ALIGN_TOP_MID, 0, height * 4 / 5);
  return true;
}

void Ui::place_cards(const CardSlot* slots, int count) {
  for (int i = 0; i < kSceneCount; ++i) {
    /* Words only on the chosen card and its neighbours: the cards fading at
     * the window's edges are too small and too dark to read. A scene is in
     * at most one such place, also where the row is a ring. */
    const CardPlace* card = NULL;
    for (int n = 0; n < count && !card; ++n) {
      if (slots[n].card == i && slots[n].place.opacity > 0.9f) card = &slots[n].place;
    }
    const bool chosen = card && card->chosen > 0.5f;
    const bool open = (shown_.openable >> i) & 1u;
    const int style = !card ? kNameHidden : (chosen ? kNameChosen : kNamePlain);
    /* A style is set only when it changes: setting one redraws the label. */
    if (style != name_style_[i]) {
      lv_obj_set_hidden(obj(titles_[i]), !card);
      lv_obj_set_hidden(obj(notes_[i]), !card);
      if (card) lv_obj_set_style_text_font(obj(titles_[i]), chosen ? font_title() : font_body(), 0);
      name_style_[i] = style;
    }
    if (!card) continue;
    lv_obj_set_style_text_color(obj(titles_[i]),
                                lv_color_hex(chosen && open ? theme_->text : theme_->dim), 0);
    /* The name in the card's lower left corner, over its shade. */
    const lv_font_t* font = chosen ? font_title() : font_body();
    const int inset = chosen ? kSpace6 : kSpace4;
    const int left = static_cast<int>(card->x - card->w * 0.5f) + inset;
    const int bottom = static_cast<int>(card->y + card->h * 0.5f) - inset;
    lv_obj_set_pos(obj(titles_[i]), left, bottom - lv_font_get_line_height(font));
    /* The note in the card's middle. */
    lv_obj_update_layout(obj(notes_[i]));
    lv_obj_set_pos(obj(notes_[i]), static_cast<int>(card->x) - lv_obj_get_width(obj(notes_[i])) / 2,
                   static_cast<int>(card->y) - lv_obj_get_height(obj(notes_[i])) / 2);
  }
}

bool Ui::build_panel(int width, int height) {
  (void)height;
  const Theme& theme = *theme_;
  lv_obj_t* screen = lv_screen_active();
  /* --- A scene's bar: the back arrow and the scene's name on the left, the
   * scene's controls on the right, each saying its state. A line in the
   * car's colour marks the place a push acts on. Over a photograph the bar
   * darkens the top of the picture (show_panel), so its text reads on bright
   * water as on the night-blue ground. --- */
  lv_obj_t* panel = box(screen, width, kBarHeight + kSpace6);
  if (!panel) return false;
  panel_ = panel;
  lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_style_bg_color(panel, lv_color_black(), 0);
  lv_obj_set_style_bg_grad_color(panel, lv_color_black(), 0);
  lv_obj_set_style_bg_grad_dir(panel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_main_opa(panel, LV_OPA_70, 0);
  lv_obj_set_style_bg_grad_opa(panel, LV_OPA_TRANSP, 0);
  lv_obj_t* bar = box(panel, width, kBarHeight);
  if (!bar) return false;
  lv_obj_t* back = text(bar, LV_SYMBOL_LEFT, font_title(), theme.text);
  lv_obj_t* back_mark = box(bar, kFocusMinWidth, kFocusLine);
  lv_obj_t* panel_title = text(bar, "", font_title(), theme.text);
  lv_obj_t* actions = box(bar, LV_SIZE_CONTENT, kControlHeight);
  if (!back || !back_mark || !panel_title || !actions) return false;
  lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(actions, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(actions, kSpace8, 0);
  lv_obj_t* mic = text(actions, "", font_body(), theme.text);
  lv_obj_t* more = text(actions, LV_SYMBOL_TINT "  Colour", font_body(), theme.text);
  lv_obj_t* mic_mark = box(bar, kFocusMinWidth, kFocusLine);
  lv_obj_t* more_mark = box(bar, kFocusMinWidth, kFocusLine);
  if (!mic || !more || !mic_mark || !more_mark) return false;
  back_ = back;
  back_mark_ = back_mark;
  panel_title_ = panel_title;
  actions_ = actions;
  mic_ = mic;
  mic_mark_ = mic_mark;
  more_ = more;
  more_mark_ = more_mark;
  lv_obj_align(back, LV_ALIGN_LEFT_MID, kEdgeMargin, 0);
  lv_obj_align(panel_title, LV_ALIGN_LEFT_MID, kEdgeMargin + kSpace8 + kSpace6, 0);
  lv_obj_align(actions, LV_ALIGN_RIGHT_MID, -kEdgeMargin, 0);
  fill(back_mark, theme.accent);
  fill(mic_mark, theme.accent);
  fill(more_mark, theme.accent);
  place_mark(back_mark, back);
  return true;
}

bool Ui::init(int width, int height, const Theme& theme) {
  theme_ = &theme;
  lv_obj_t* screen = lv_screen_active();
  /* The scene, or the background the frame was cleared to, shows through. */
  lv_obj_set_style_bg_opa(screen, LV_OPA_TRANSP, 0);
  lv_obj_set_style_bg_opa(lv_layer_bottom(), LV_OPA_TRANSP, 0);
  lv_obj_set_scrollable(screen, false);
  if (!build_welcome(width, height) || !build_list(width, height) || !build_panel(width, height) ||
      !colours_.init(width, height, theme)) {
    return false;
  }
  lv_obj_t* fps = text(screen, "", font_body(), theme.dim);
  if (!fps) return false;
  fps_ = fps;
  lv_obj_align(fps, LV_ALIGN_BOTTOM_RIGHT, -kEdgeMargin, -kSpace8);

  return true;
}

bool Ui::show(const UiState& state) {
  const bool first = !shown_once_;
  /* Field by field: the bytes between the fields are nobody's. */
  const bool changed =
      first || state.screen != shown_.screen || state.selected != shown_.selected ||
      state.openable != shown_.openable || state.withdrawn != shown_.withdrawn ||
      state.panel != shown_.panel || state.focus != shown_.focus || state.mic != shown_.mic ||
      state.sound_on != shown_.sound_on || state.action_available != shown_.action_available ||
      state.show_fps != shown_.show_fps || (state.show_fps && state.fps != shown_.fps);
  if (first || state.screen != shown_.screen) {
    lv_obj_set_hidden(obj(welcome_), state.screen != Navigator::kWelcome);
    lv_obj_set_hidden(obj(list_), state.screen != Navigator::kList);
  }
  if (first || state.openable != shown_.openable || state.withdrawn != shown_.withdrawn) {
    /* A scene that cannot open now says why in its card's middle; its name
     * is dimmed where place_cards() puts it. */
    for (int i = 0; i < kSceneCount; ++i) {
      lv_label_set_text_static(obj(notes_[i]), card_note(state, i));
    }
  }
  if (first || state.selected != shown_.selected) {
    for (int i = 0; i < kSceneCount; ++i) {
      lv_obj_t* tick = lv_obj_get_child(obj(ticks_), i);
      const bool on = i == state.selected;
      lv_obj_set_style_bg_color(tick, lv_color_hex(on ? theme_->accent : theme_->text), 0);
      lv_obj_set_style_bg_opa(tick, on ? LV_OPA_COVER : LV_OPA_20, 0);
    }
    lv_label_set_text_static(obj(panel_title_), scene_info(state.selected).name);
  }
  show_panel(state, first);
  const bool strip_changed = colours_.show(state, shown_, first);
  if (first || state.show_fps != shown_.show_fps || (state.show_fps && state.fps != shown_.fps)) {
    lv_obj_set_hidden(obj(fps_), !state.show_fps);
    if (state.show_fps) lv_label_set_text_fmt(obj(fps_), "%u fps", state.fps);
  }
  shown_ = state;
  shown_once_ = true;
  return changed || strip_changed;
}

void Ui::show_panel(const UiState& state, bool first) {
  if (first || panel_visible(state) != panel_visible(shown_)) {
    lv_obj_set_hidden(obj(panel_), !panel_visible(state));
  }
  const bool spectrum = scene_info(state.selected).has_colours;
  const bool scene_changed = first || state.selected != shown_.selected;
  const bool label_changed = scene_changed || state.mic != shown_.mic ||
                             state.sound_on != shown_.sound_on ||
                             state.action_available != shown_.action_available;
  if (scene_changed) {
    lv_obj_set_style_bg_opa(
        obj(panel_), scene_info(state.selected).is_picture ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_hidden(obj(mic_), !scene_has_action(state.selected));
    lv_obj_set_hidden(obj(more_), !spectrum);
  }
  if (label_changed) {
    lv_label_set_text_static(obj(mic_), action_text(state));
    /* Dimmed when a push cannot reach anything: no microphone, no audio device. */
    lv_obj_set_style_text_color(
        obj(mic_), lv_color_hex(state.action_available ? theme_->text : theme_->dim), 0);
    /* The controls keep their right edge: a longer label moves the others. */
    lv_obj_update_layout(obj(actions_));
    place_mark(mic_mark_, mic_);
    place_mark(more_mark_, more_);
  }
  if (scene_changed || state.focus != shown_.focus || state.colour_open != shown_.colour_open) {
    const bool in_strip = state.colour_open;
    lv_obj_set_hidden(obj(back_mark_), in_strip || state.focus != Navigator::kFocusBack);
    lv_obj_set_hidden(obj(mic_mark_), in_strip || !scene_has_action(state.selected) ||
                                          state.focus != Navigator::kFocusAction);
    lv_obj_set_hidden(obj(more_mark_),
                      !spectrum || (!in_strip && state.focus != Navigator::kFocusColours));
    /* With the strip open the line stays, fainter: where BACK returns to. */
    lv_obj_set_style_bg_opa(obj(more_mark_), in_strip ? LV_OPA_40 : LV_OPA_COVER, 0);
  }
}

}  // namespace aura
