#pragma once

#include "lvgl.h"
#include "ride_logic.h"

#include <stdint.h>

typedef struct {
    lv_obj_t *paint;
    const ride_state_t *state;
    uint16_t pedal_blend_q8;
    lv_obj_t *distance_label;
    lv_obj_t *distance_title_label;
    lv_obj_t *clock_label;
    lv_obj_t *speed_arc;
    lv_obj_t *speed_label;
    lv_obj_t *speed_limit_label;
    lv_obj_t *accident_bg;
    lv_obj_t *accident_label;
    lv_obj_t *status_label;
    lv_obj_t *status_bg;
    lv_obj_t *light_countdown_label;
    lv_obj_t *light_countdown_bg;
    lv_obj_t *progress_bar;
    char distance_text[20];
    char clock_text[16];
    char speed_text[32];
    char speed_limit_text[24];
    char status_text[40];
    char light_countdown_text[24];
    uint32_t last_distance_m;
    uint32_t last_elapsed_sec;
    uint32_t last_light_remaining_sec;
    int32_t last_speed_x10;
    int32_t last_speed_limit_x10;
    uint32_t last_speed_color;
    uint8_t police_blink_tick;
    bool police_blue;
    int last_status_code;
    int last_light_color;
    uint8_t last_overtakes;
    uint32_t total_m;
} ride_view_t;

void ride_view_create(ride_view_t *view, lv_obj_t *parent, const ride_state_t *state);
void ride_view_update(ride_view_t *view, const ride_state_t *state);
