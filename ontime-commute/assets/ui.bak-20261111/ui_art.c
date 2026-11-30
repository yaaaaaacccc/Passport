#include "ui_art.h"

extern const uint8_t art_menu_map[];
const lv_image_dsc_t art_menu = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565,
    .header.flags = 0,
    .header.w = 240,
    .header.h = 320,
    .header.stride = 480,
    .data_size = 153600,
    .data = art_menu_map,
};

extern const uint8_t art_car_map[];
const lv_image_dsc_t art_car = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 108,
    .header.h = 108,
    .header.stride = 216,
    .data_size = 34992,
    .data = art_car_map,
};

extern const uint8_t art_bike_map[];
const lv_image_dsc_t art_bike = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 74,
    .header.h = 108,
    .header.stride = 148,
    .data_size = 23976,
    .data = art_bike_map,
};

extern const uint8_t art_walk_map[];
const lv_image_dsc_t art_walk = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 108,
    .header.h = 108,
    .header.stride = 216,
    .data_size = 34992,
    .data = art_walk_map,
};

extern const uint8_t art_car_sm_map[];
const lv_image_dsc_t art_car_sm = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 58,
    .header.h = 58,
    .header.stride = 116,
    .data_size = 10092,
    .data = art_car_sm_map,
};

extern const uint8_t art_bike_sm_map[];
const lv_image_dsc_t art_bike_sm = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 39,
    .header.h = 58,
    .header.stride = 78,
    .data_size = 6786,
    .data = art_bike_sm_map,
};

extern const uint8_t art_walk_sm_map[];
const lv_image_dsc_t art_walk_sm = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 64,
    .header.h = 64,
    .header.stride = 128,
    .data_size = 12288,
    .data = art_walk_sm_map,
};

extern const uint8_t art_token_map[];
const lv_image_dsc_t art_token = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 40,
    .header.h = 40,
    .header.stride = 80,
    .data_size = 4800,
    .data = art_token_map,
};

extern const uint8_t art_light_map[];
const lv_image_dsc_t art_light = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 118,
    .header.h = 118,
    .header.stride = 236,
    .data_size = 41772,
    .data = art_light_map,
};

extern const uint8_t art_road_scene_map[];
const lv_image_dsc_t art_road_scene = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565,
    .header.flags = 0,
    .header.w = 240,
    .header.h = 320,
    .header.stride = 480,
    .data_size = 153600,
    .data = art_road_scene_map,
};

extern const uint8_t art_cheer_map[];
const lv_image_dsc_t art_cheer = {
    .header.magic = LV_IMAGE_HEADER_MAGIC,
    .header.cf = LV_COLOR_FORMAT_RGB565A8,
    .header.flags = 0,
    .header.w = 61,
    .header.h = 96,
    .header.stride = 122,
    .data_size = 17568,
    .data = art_cheer_map,
};
