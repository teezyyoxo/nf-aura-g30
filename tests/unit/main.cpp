// SPDX-License-Identifier: MPL-2.0
/* The logic of Aura, without a window: every test file's tests, in turn.
 * `make unit-test`. A new test file adds its run function to both lists. */
#include <stdio.h>

#include "check.hpp"

namespace check {
int failures = 0;
const char* current = "";
}  // namespace check

void run_core_audio_source_tests();
void run_core_colour_record_tests();
void run_core_colour_tests();
void run_core_film_tests();
void run_core_gallery_tests();
void run_core_navigator_tests();
void run_core_numbers_tests();
void run_core_pcm_loop_tests();
void run_core_quality_tests();
void run_core_spectrum_colour_tests();
void run_core_theme_tests();
void run_look_canvas_tests();
void run_look_card_picture_tests();
void run_look_cpu_frame_tests();
void run_look_film_picture_tests();
void run_look_hue_rail_tests();
void run_look_lamp_tests();
void run_scenes_fireplace_fire_tests();
void run_scenes_fireplace_preview_tests();
void run_scenes_spectrum_bars_geometry_tests();
void run_scenes_spectrum_bars_tests();
void run_scenes_spectrum_preview_tests();
void run_scenes_waterfall_water_tests();

int main() {
  run_core_audio_source_tests();
  run_core_colour_record_tests();
  run_core_colour_tests();
  run_core_film_tests();
  run_core_gallery_tests();
  run_core_navigator_tests();
  run_core_numbers_tests();
  run_core_pcm_loop_tests();
  run_core_quality_tests();
  run_core_spectrum_colour_tests();
  run_core_theme_tests();
  run_look_canvas_tests();
  run_look_card_picture_tests();
  run_look_cpu_frame_tests();
  run_look_film_picture_tests();
  run_look_hue_rail_tests();
  run_look_lamp_tests();
  run_scenes_fireplace_fire_tests();
  run_scenes_fireplace_preview_tests();
  run_scenes_spectrum_bars_geometry_tests();
  run_scenes_spectrum_bars_tests();
  run_scenes_spectrum_preview_tests();
  run_scenes_waterfall_water_tests();
  if (check::failures) {
    fprintf(stderr, "%d check(s) failed\n", check::failures);
    return 1;
  }
  printf("unit tests: OK\n");
  return 0;
}
