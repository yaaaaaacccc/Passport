#include "ride_view.h"

#include "game_logic.h"
#include "src/widgets/arc/lv_arc.h"
#include "src/draw/lv_draw_rect.h"
#include "src/draw/lv_draw_triangle.h"
#include "src/draw/lv_draw_image.h"
#include "src/draw/lv_draw_label.h"
#include "ui_art.h"

#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(font_ui_14);

#define VIEW_W 240
#define VIEW_H 320
#define HORIZON_Y 92
#define ROAD_BOTTOM_Y 320
#define HUD_DARK 0x0E1A22
#define HUD_TEAL 0x168A8A
#define HUD_GREEN 0x36B37E
#define HUD_RED 0xEF5D54
#define HUD_GOLD 0xEFB946
#define SKY_BLUE 0x8EC6E8
#define WATER_BLUE 0x2E6A8A
#define WATER_LT 0x4A8AA8
#define RAIL_DARK 0x2A3034
#define RAIL_LT 0xD8DCE0
#define CHEVRON_YEL 0xFFE56A
#define CHEVRON_WHT 0xFFF6C8
#define ASPHALT 0x3E474C
#define BIKE_GREEN 0x2E9B6C
#define SIDEWALK 0xB9BDB2
#define CURB_CREAM 0xF5E4B2
#define DASH_WHT 0xE7E4D2
#define YELLOW_LINE 0xF1C94E

/* Feature positions are expressed in a normalized 1,800 m biome. The full
 * commute is divided into three equal visual chapters below, so the game-time
 * distance multiplier does not make the scenery cycle every few seconds. */
#define BIOME_HOME 0
#define BIOME_CITY 1
#define BIOME_HWY  2
#define BIOME_SEG_M 1800u
#define BIOME_FADE_HALF_DIV 60u
#define BIOME_PLATE_BOTTOM 84
#define FEAT_RAMP_M 80u
#define SCENE_LOOKAHEAD_M 100u

#define SCENE_STRAIGHT 0
#define SCENE_CURVE_L  1
#define SCENE_CURVE_R  2
#define SCENE_UPHILL   3
#define SCENE_DOWNHILL 4
#define SCENE_BRIDGE   5
#define SCENE_LAKESIDE 6

#define PLAYER_DEST_CAR  24
#define PLAYER_DEST_BIKE 22
#define PLAYER_DEST_WALK 22

typedef struct {
    int biome;
    int biome_from;
    int biome_to;
    int biome_mix;
    int type;
    int next_type;
    int amount;
    int shift;
    int horizon;
    int arrow;
} scene_info_t;

static void fill_rect(lv_layer_t *layer, int x, int y, int w, int h, uint32_t color, int radius) {
    if (!layer || w <= 0 || h <= 0) return;
    lv_area_t area = {.x1 = x, .y1 = y, .x2 = x + w - 1, .y2 = y + h - 1};
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = lv_color_hex(color);
    dsc.bg_opa = LV_OPA_COVER;
    dsc.border_width = 0;
    dsc.radius = radius;
    lv_draw_rect(layer, &dsc, &area);
}

static void fill_rect_opa(lv_layer_t *layer, int x, int y, int w, int h,
                          uint32_t color, int radius, lv_opa_t opa) {
    if (!layer || w <= 0 || h <= 0) return;
    lv_area_t area = {.x1 = x, .y1 = y, .x2 = x + w - 1, .y2 = y + h - 1};
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = lv_color_hex(color);
    dsc.bg_opa = opa;
    dsc.border_width = 0;
    dsc.radius = radius;
    lv_draw_rect(layer, &dsc, &area);
}

static void draw_art_pose(lv_layer_t *layer, const lv_image_dsc_t *src, int cx, int by,
                          int dest_w, int flip_x, int rotation) {
    if (!layer || !src || dest_w < 2) return;
    int src_w = src->header.w;
    int src_h = src->header.h;
    if (src_w <= 0 || src_h <= 0) return;
    int32_t scale = dest_w * LV_SCALE_NONE / src_w;
    if (scale < 24) scale = 24;
    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = src;
    dsc.opa = LV_OPA_COVER;
    dsc.scale_x = flip_x ? -scale : scale;
    dsc.scale_y = scale;
    dsc.rotation = rotation;
    dsc.antialias = 0;
    dsc.pivot.x = src_w / 2;
    dsc.pivot.y = src_h;
    int x1 = cx - src_w / 2;
    int y1 = by - src_h;
    lv_area_t coords = {.x1 = x1, .y1 = y1, .x2 = x1 + src_w - 1, .y2 = y1 + src_h - 1};
    lv_draw_image(layer, &dsc, &coords);
}

static void draw_art(lv_layer_t *layer, const lv_image_dsc_t *src, int cx, int by,
                     int dest_w, int flip_x) {
    draw_art_pose(layer, src, cx, by, dest_w, flip_x, 0);
}

static void triangle(lv_layer_t *layer, int x0, int y0, int x1, int y1, int x2, int y2,
                     uint32_t color) {
    lv_draw_triangle_dsc_t dsc;
    lv_draw_triangle_dsc_init(&dsc);
    dsc.p[0].x = x0;
    dsc.p[0].y = y0;
    dsc.p[1].x = x1;
    dsc.p[1].y = y1;
    dsc.p[2].x = x2;
    dsc.p[2].y = y2;
    dsc.color = lv_color_hex(color);
    dsc.opa = LV_OPA_COVER;
    lv_draw_triangle(layer, &dsc);
}

static void quad(lv_layer_t *layer, int x0, int y0, int x1, int y1,
                 int x2, int y2, int x3, int y3, uint32_t color) {
    triangle(layer, x0, y0, x1, y1, x2, y2, color);
    triangle(layer, x0, y0, x2, y2, x3, y3, color);
}

static int clampi(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint32_t mix_rgb(uint32_t a, uint32_t b, int t256);

static int road_y_h(int depth, int horizon) {
    depth = clampi(depth, 0, 1000);
    int span = ROAD_BOTTOM_Y - horizon;
    if (span < 80) span = 80;
    return horizon + depth * depth * span / 1000000;
}

/* MOTOR half only: 6 at horizon, 60 at bottom (~120px asphalt, ~30px x 4 lanes). */
static int road_half_width(int depth) {
    return 6 + clampi(depth, 0, 1000) * 54 / 1000;
}

static int bike_lane_width(int depth) {
    return 3 + clampi(depth, 0, 1000) * 25 / 1000;
}

static int sidewalk_width(int depth) {
    return 4 + clampi(depth, 0, 1000) * 24 / 1000;
}

static int facility_curb(int depth) {
    return 1 + clampi(depth, 0, 1000) * 1 / 1000;
}

static int bike_outer(int depth) {
    return road_half_width(depth) + facility_curb(depth) + bike_lane_width(depth);
}

static int motor_lane_width(int depth) {
    return road_half_width(depth) / 2;
}

static int player_facility_width(int depth, const ride_state_t *s) {
    if (!s) return motor_lane_width(depth);
    if (s->vehicle == VEH_WALK) return sidewalk_width(depth);
    if (s->vehicle == VEH_BIKE) return bike_lane_width(depth);
    return motor_lane_width(depth);
}

static int cap_to_facility(int dest_w, int depth, const ride_state_t *s) {
    int cap = player_facility_width(depth, s) * 70 / 100;
    if (cap < 4) cap = 4;
    if (dest_w > cap) dest_w = cap;
    return dest_w;
}

static uint32_t traveled_m(const ride_state_t *s) {
    if (!s) return 0;
    if (s->mode != RIDE_MODE_ROUTE) return s->distance_traveled_m;
    if (s->total_m > s->distance_left_m) return s->total_m - s->distance_left_m;
    return 0;
}

static void feature_window(int biome, uint32_t pos, uint32_t seed, uint32_t idx,
                           int *type, uint32_t *into, uint32_t *len) {
    *type = SCENE_STRAIGHT;
    *into = 0;
    *len = 1;
    if (biome == BIOME_HOME) {
        /* One gentle curve, mid-biome. No hills, no bridges. */
        if (pos >= 600u && pos < 950u) {
            *type = (seed & 1u) ? SCENE_CURVE_L : SCENE_CURVE_R;
            *into = pos - 600u;
            *len = 350u;
        }
    } else if (biome == BIOME_HWY) {
        /* Features are spaced hundreds of metres apart. Bridge only on
         * every other visit to the highway, never in 小区 or 城市. */
        if (pos >= 350u && pos < 800u) {
            *type = (seed & 2u) ? SCENE_CURVE_L : SCENE_CURVE_R;
            *into = pos - 350u;
            *len = 450u;
        } else if (pos >= 900u && pos < 1080u) {
            *type = SCENE_LAKESIDE;
            *into = pos - 900u;
            *len = 180u;
        } else if (pos >= 1100u && pos < 1450u) {
            *type = (idx & 1u) ? SCENE_UPHILL : SCENE_DOWNHILL;
            *into = pos - 1100u;
            *len = 350u;
        } else if (pos >= 1580u && pos < 1780u && ((idx / 3u) & 1u) == 0u) {
            *type = SCENE_BRIDGE;
            *into = pos - 1580u;
            *len = 200u;
        }
    }
    /* 城市 is a straight avenue. */
}

static int feature_amount(uint32_t into, uint32_t len) {
    uint32_t ramp = FEAT_RAMP_M;
    if (ramp * 2u > len) ramp = len / 2u;
    if (ramp == 0u) return 256;
    if (into < ramp) {
        int t = (int)(into * 256u / ramp);
        return t * t * (768 - 2 * t) / 65536;
    }
    if (into + ramp >= len) {
        uint32_t left = len - into;
        int t = (int)(left * 256u / ramp);
        if (t > 256) t = 256;
        return t * t * (768 - 2 * t) / 65536;
    }
    return 256;
}

static scene_info_t scene_of(const ride_state_t *s) {
    /* traveled_m is constant for a frame; cache so center_x / road_y
     * do not recompute the plan dozens of times. */
    static const ride_state_t *cs;
    static uint32_t cat = 0xFFFFFFFFu;
    static uint32_t cseed;
    static uint32_t ctotal;
    static int cvehicle = -1;
    static scene_info_t cached;
    uint32_t at = traveled_m(s);
    uint32_t total = s && s->total_m ? s->total_m : BIOME_SEG_M * 3u;
    uint32_t seed = s ? s->seed : 0u;
    int vehicle = s ? (int)s->vehicle : -1;
    if (s && s->mode != RIDE_MODE_ROUTE) at %= total;
    else if (at > total) at = total;
    if (s && s == cs && at == cat && seed == cseed && total == ctotal && vehicle == cvehicle)
        return cached;

    scene_info_t sc;
    uint32_t idx = (uint32_t)((uint64_t)at * 3u / total);
    if (idx > BIOME_HWY) idx = BIOME_HWY;
    uint32_t segment_start = (uint32_t)((uint64_t)total * idx / 3u);
    uint32_t segment_end = (uint32_t)((uint64_t)total * (idx + 1u) / 3u);
    uint32_t segment_len = segment_end - segment_start;
    if (segment_len == 0u) segment_len = 1u;
    uint32_t local = at > segment_start ? at - segment_start : 0u;
    uint32_t pos = (uint32_t)((uint64_t)local * BIOME_SEG_M / segment_len);
    if (pos > BIOME_SEG_M) pos = BIOME_SEG_M;
    sc.biome = (int)idx;
    sc.biome_from = sc.biome;
    sc.biome_to = sc.biome;
    sc.biome_mix = 0;
    uint32_t fade_half = total / BIOME_FADE_HALF_DIV;
    if (fade_half == 0u) fade_half = 1u;
    for (uint32_t boundary_idx = 1u; boundary_idx < 3u; boundary_idx++) {
        uint32_t boundary = (uint32_t)((uint64_t)total * boundary_idx / 3u);
        uint32_t fade_start = boundary > fade_half ? boundary - fade_half : 0u;
        uint32_t fade_end = boundary + fade_half;
        if (at >= fade_start && at <= fade_end) {
            sc.biome_from = (int)boundary_idx - 1;
            sc.biome_to = (int)boundary_idx;
            sc.biome_mix = (int)(((uint64_t)(at - fade_start) * 256u) /
                                 (fade_end - fade_start));
            if (sc.biome_mix > 256) sc.biome_mix = 256;
            break;
        }
    }
    int type;
    uint32_t into, len;
    feature_window(sc.biome, pos, seed, idx, &type, &into, &len);
    sc.type = type;
    sc.amount = (type == SCENE_STRAIGHT) ? 0 : feature_amount(into, len);

    int ntype = SCENE_STRAIGHT;
    uint32_t remain_feat = (type == SCENE_STRAIGHT) ? 0u : (len - into);
    if (type != SCENE_STRAIGHT) {
        uint32_t after = pos + remain_feat;
        if (after < BIOME_SEG_M) {
            uint32_t ni, nl;
            feature_window(sc.biome, after, seed, idx, &ntype, &ni, &nl);
        }
    } else {
        uint32_t p = pos + 8u;
        while (p < BIOME_SEG_M && p <= pos + SCENE_LOOKAHEAD_M) {
            uint32_t ni, nl;
            int t;
            feature_window(sc.biome, p, seed, idx, &t, &ni, &nl);
            if (t != SCENE_STRAIGHT) {
                ntype = t;
                break;
            }
            p += 10u;
        }
    }
    sc.next_type = ntype;

    sc.shift = 0;
    sc.horizon = HORIZON_Y;
    int sh_max = (sc.biome == BIOME_HOME) ? 22 : 36;
    if (sc.type == SCENE_CURVE_L) sc.shift = -sh_max * sc.amount / 256;
    else if (sc.type == SCENE_CURVE_R) sc.shift = sh_max * sc.amount / 256;
    if (sc.type == SCENE_UPHILL) sc.horizon = HORIZON_Y - 18 * sc.amount / 256;
    else if (sc.type == SCENE_DOWNHILL) sc.horizon = HORIZON_Y + 20 * sc.amount / 256;
    else if (sc.type == SCENE_BRIDGE) sc.horizon = HORIZON_Y - 8 * sc.amount / 256;

    sc.arrow = sc.type;
    if (sc.type == SCENE_STRAIGHT) sc.arrow = ntype;
    else if (remain_feat < SCENE_LOOKAHEAD_M && ntype != type) sc.arrow = ntype;

    if (s) {
        cs = s;
        cat = at;
        cseed = seed;
        ctotal = total;
        cvehicle = vehicle;
        cached = sc;
    }
    return sc;
}

static int center_x(int depth, const ride_state_t *s) {
    int shift = 0;
    if (s) {
        scene_info_t sc = scene_of(s);
        int far = 1000 - clampi(depth, 0, 1000);
        shift = (int)((int64_t)sc.shift * far * far / 1000000);
    }
    return VIEW_W / 2 + shift;
}

static int road_y(int depth, const ride_state_t *s) {
    int horizon = HORIZON_Y;
    if (s) horizon = scene_of(s).horizon;
    return road_y_h(depth, horizon);
}

static int lane_center(int lane_q8, int depth, const ride_state_t *s) {
    int half = road_half_width(depth);
    int center = center_x(depth, s);
    int t = lane_q8 - (int)RIDE_PLAYER_LANE_MIN * 256;
    if (t < 0) t = 0;
    if (t > 256) t = 256;
    if (s->vehicle == VEH_WALK) {
        /* Right sidewalk, past motor + curb + bike. Inner nearer bike, outer nearer houses. */
        int inner = center + bike_outer(depth) + 1;
        int sw = sidewalk_width(depth);
        return inner + sw * (256 + t) / (256 * 3);
    }
    if (s->vehicle == VEH_BIKE) {
        /* Right green bike lane. Existing two player-lane indices = inner/outer spread. */
        int inner = center + road_half_width(depth) + facility_curb(depth);
        int bw = bike_lane_width(depth);
        return inner + bw * (256 + t) / (256 * 3);
    }
    /* VEH_CAR: 4-lane motor formula. Player stays on the right two motor lanes. */
    {
        int lane_offset_q8 = lane_q8 - 384;
        return center + lane_offset_q8 * half * 2 / (256 * (int)RIDE_LANE_COUNT);
    }
}

static int road_lane_center(int lane, int depth, const ride_state_t *s) {
    int half = road_half_width(depth);
    int lane_offset_q8 = lane * 256 - 384;
    return center_x(depth, s) + lane_offset_q8 * half * 2 / (256 * (int)RIDE_LANE_COUNT);
}

static void draw_text(lv_layer_t *layer, int x, int y, int w, int h,
                      const char *text, uint32_t color, lv_text_align_t align) {
    if (!layer || !text) return;
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.font = &font_ui_14;
    dsc.color = lv_color_hex(color);
    dsc.opa = LV_OPA_COVER;
    dsc.align = align;
    dsc.text = text;
    lv_area_t area = {.x1 = x, .y1 = y, .x2 = x + w - 1, .y2 = y + h - 1};
    lv_draw_label(layer, &dsc, &area);
}


static const lv_image_dsc_t *biome_plate(int biome) {
    if (biome == BIOME_CITY) return &art_road_scene_city;
    if (biome == BIOME_HWY) return &art_road_scene_highway;
    return &art_road_scene_home;
}

static uint32_t biome_sky(int biome) {
    if (biome == BIOME_CITY) return 0x82B2D6;
    if (biome == BIOME_HWY) return 0x76B8E2;
    return 0xE8A880;
}

static uint32_t biome_ground(int biome) {
    if (biome == BIOME_CITY) return 0xB9BDB2;
    if (biome == BIOME_HWY) return 0x5C9448;
    return 0x6A8C50;
}

static void draw_biome_plate(lv_layer_t *layer, int biome, lv_opa_t opa,
                             int x, int y, const lv_area_t *clip_band) {
    if (!layer || !clip_band || opa == LV_OPA_TRANSP) return;
    lv_area_t previous_clip = layer->_clip_area;
    lv_area_t clipped = {
        .x1 = previous_clip.x1 > clip_band->x1 ? previous_clip.x1 : clip_band->x1,
        .y1 = previous_clip.y1 > clip_band->y1 ? previous_clip.y1 : clip_band->y1,
        .x2 = previous_clip.x2 < clip_band->x2 ? previous_clip.x2 : clip_band->x2,
        .y2 = previous_clip.y2 < clip_band->y2 ? previous_clip.y2 : clip_band->y2,
    };
    if (clipped.x1 > clipped.x2 || clipped.y1 > clipped.y2) return;
    layer->_clip_area = clipped;

    const lv_image_dsc_t *src = biome_plate(biome);
    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = src;
    dsc.opa = opa;
    dsc.antialias = 0;
    lv_area_t coords = {.x1 = x, .y1 = y, .x2 = x + src->header.w - 1,
                        .y2 = y + src->header.h - 1};
    lv_draw_image(layer, &dsc, &coords);
    layer->_clip_area = previous_clip;
}

static void draw_horizon_detail(lv_layer_t *layer, int biome, uint32_t travel) {
    const int base_y = HORIZON_Y + 1;
    if (biome == BIOME_CITY) {
        static const uint8_t x_pos[] = {2, 22, 45, 71, 154, 179, 204, 226};
        static const uint8_t widths[] = {17, 14, 18, 15, 16, 18, 14, 18};
        static const uint8_t heights[] = {38, 34, 46, 38, 37, 48, 35, 42};
        static const uint32_t colors[] = {0x526A78, 0x627A82, 0x4D6676, 0x71858A};
        int drift = (int)((travel / 48u) % 18u);
        for (int i = 0; i < 8; i++) {
            int direction = i < 4 ? -1 : 1;
            int x = (int)x_pos[i] + direction * drift;
            if (x < -widths[i]) x += VIEW_W + 36;
            if (x > VIEW_W) x -= VIEW_W + 36;
            int top = base_y - heights[i];
            fill_rect(layer, x, top, widths[i], heights[i], colors[i % 4], 1);
            for (int wy = top + 4; wy < base_y - 2; wy += 7) {
                for (int wx = x + 3; wx < x + widths[i] - 2; wx += 6)
                    fill_rect(layer, wx, wy, 2, 3, 0xB8D3D3, 0);
            }
        }
        return;
    }

    if (biome == BIOME_HWY) {
        uint32_t drift = (travel / 120u) % 64u;
        int hill = (int)drift;
        triangle(layer, -24 + hill, base_y, 30 + hill, 49, 88 + hill, base_y, 0x5D8655);
        triangle(layer, 124 - hill, base_y, 191 - hill, 47, 267 - hill, base_y, 0x6C955E);
        triangle(layer, -5, base_y, 42, 61, 92, base_y, 0x86A968);
        triangle(layer, 146, base_y, 205, 57, 248, base_y, 0x86A968);
        return;
    }

    static const uint8_t tree_x[] = {10, 39, 68, 172, 201, 230};
    uint32_t drift = (travel / 80u) % 14u;
    for (int i = 0; i < 6; i++) {
        int direction = i < 3 ? -1 : 1;
        int x = (int)tree_x[i] + direction * (int)drift;
        int h = 36 + (i % 3) * 5;
        triangle(layer, x - 12, base_y, x, base_y - h, x + 12, base_y, 0x547C4F);
        fill_rect(layer, x - 2, base_y - h / 2, 4, h / 2, 0x80674B, 0);
    }
}

static void draw_skyline(lv_layer_t *layer, const ride_state_t *s) {
    scene_info_t sc = scene_of(s);
    int mix = sc.biome_mix;
    uint32_t sky = mix_rgb(biome_sky(sc.biome_from), biome_sky(sc.biome_to), mix);
    uint32_t ground = mix_rgb(biome_ground(sc.biome_from), biome_ground(sc.biome_to), mix);
    uint32_t travel = s->road_scroll_q8 / 40u;
    fill_rect(layer, 0, 0, VIEW_W, VIEW_H, sky, 0);
    fill_rect(layer, 0, BIOME_PLATE_BOTTOM, VIEW_W, VIEW_H - BIOME_PLATE_BOTTOM, ground, 0);

    /* Scene plates contain a baked-in road. Only their small skyline crop is
     * linked into the firmware; the moving road below owns pavement and perspective. */
    const lv_area_t plate_band = {.x1 = 0, .y1 = 0, .x2 = VIEW_W - 1,
                                  .y2 = BIOME_PLATE_BOTTOM - 1};
    int hx = sc.shift / 5;
    int hy = (sc.horizon - HORIZON_Y) / 3;
    draw_biome_plate(layer, sc.biome_from, LV_OPA_COVER, hx, hy, &plate_band);
    if (sc.biome_to != sc.biome_from && mix > 0) {
        lv_opa_t opa = (lv_opa_t)(mix * 255 / 256);
        draw_biome_plate(layer, sc.biome_to, opa, hx, hy, &plate_band);
    }

    /* Rebuild the near horizon with small moving scene details, rather than
     * leaving the plate's baked road and lane marks visible under the road. */
    fill_rect(layer, 0, BIOME_PLATE_BOTTOM - 10, VIEW_W, 10, ground, 0);
    draw_horizon_detail(layer, sc.biome, travel);
}

typedef struct {
    uint32_t asp_far, asp_near;
    uint32_t bike_far, bike_near;
    uint32_t walk_far, walk_near;
    uint32_t curb, dash, yellow;
    int sun;           /* -1 = sun from the left, +1 from the right */
    int center_yellow; /* 1 = 城市 double yellow, 0 = white dashed centre */
} pave_pal_t;

/* Colours sampled from the three user illustrations. */
static const pave_pal_t PAVE_PAL[3] = {
    /* 小区 */ {0x766C72, 0x544A58, 0x5A8C72, 0x3A745C, 0xD6C6BE, 0xC2B2AA, 0xAEA49C, 0xECE6DC, 0x000000, -1, 0},
    /* 城市 */ {0x746C6C, 0x524A4C, 0x548A76, 0x347260, 0xCCC4BC, 0xB8AEA6, 0xC4BCB2, 0xECE6DE, 0xE4BA4E,  1, 1},
    /* 公路 */ {0x726A66, 0x464046, 0x5C8062, 0x406650, 0x8A8E6C, 0x6E7458, 0x5A5856, 0xECE8E0, 0x000000,  1, 0},
};

static uint32_t mix_rgb(uint32_t a, uint32_t b, int t256) {
    if (t256 < 0) t256 = 0;
    if (t256 > 256) t256 = 256;
    int ar = (int)((a >> 16) & 0xFFu), ag = (int)((a >> 8) & 0xFFu), ab = (int)(a & 0xFFu);
    int br = (int)((b >> 16) & 0xFFu), bg = (int)((b >> 8) & 0xFFu), bb = (int)(b & 0xFFu);
    int r = ar + (br - ar) * t256 / 256;
    int g = ag + (bg - ag) * t256 / 256;
    int bl = ab + (bb - ab) * t256 / 256;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

static uint32_t sun_tint(uint32_t c, int toward_sun) {
    int r = (int)((c >> 16) & 0xFFu);
    int g = (int)((c >> 8) & 0xFFu);
    int b = (int)(c & 0xFFu);
    int d = toward_sun * 14;
    r = clampi(r + d, 0, 255);
    g = clampi(g + d * 3 / 4, 0, 255);
    b = clampi(b + d / 2, 0, 255);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static void draw_trapezoid(lv_layer_t *layer, const ride_state_t *s) {
    scene_info_t sc = scene_of(s);
    const pave_pal_t *p0 = &PAVE_PAL[clampi(sc.biome_from, 0, 2)];
    const pave_pal_t *p1 = &PAVE_PAL[clampi(sc.biome_to, 0, 2)];
    pave_pal_t blended = *p0;
    if (sc.biome_mix > 0) {
        blended.asp_far = mix_rgb(p0->asp_far, p1->asp_far, sc.biome_mix);
        blended.asp_near = mix_rgb(p0->asp_near, p1->asp_near, sc.biome_mix);
        blended.bike_far = mix_rgb(p0->bike_far, p1->bike_far, sc.biome_mix);
        blended.bike_near = mix_rgb(p0->bike_near, p1->bike_near, sc.biome_mix);
        blended.walk_far = mix_rgb(p0->walk_far, p1->walk_far, sc.biome_mix);
        blended.walk_near = mix_rgb(p0->walk_near, p1->walk_near, sc.biome_mix);
        blended.curb = mix_rgb(p0->curb, p1->curb, sc.biome_mix);
        blended.dash = mix_rgb(p0->dash, p1->dash, sc.biome_mix);
        blended.yellow = mix_rgb(p0->yellow, p1->yellow, sc.biome_mix);
        if (sc.biome_mix >= 128) {
            blended.sun = p1->sun;
            blended.center_yellow = p1->center_yellow;
        }
    }
    const pave_pal_t *p = &blended;

    /* Depth bands use the same curved centerline and perspective projection
     * as the lane markings. This keeps the pavement attached to the road on
     * bends instead of laying straight polygons under curved dashes. */
    const int NB = 12;
    for (int i = 0; i < NB; i++) {
        int d0 = i * 1000 / NB;
        int d1 = (i + 1) * 1000 / NB;
        int y0 = road_y(d0, s);
        int y1 = road_y(d1, s);
        if (y1 <= y0) y1 = y0 + 1;
        int t0 = d0 * 256 / 1000;
        int t1 = d1 * 256 / 1000;
        int tm = (t0 + t1) / 2;
        /* ease so the far end stays lighter a little longer */
        int te = tm * tm / 256;
        te = tm - (tm - te) / 6;
        uint32_t asp = mix_rgb(p->asp_far, p->asp_near, te);
        uint32_t bk = mix_rgb(p->bike_far, p->bike_near, te);
        uint32_t wk = mix_rgb(p->walk_far, p->walk_near, te);
        uint32_t asp_l = sun_tint(asp, -p->sun);
        uint32_t asp_r = sun_tint(asp,  p->sun);
        uint32_t bk_l = sun_tint(bk, -p->sun);
        uint32_t bk_r = sun_tint(bk,  p->sun);
        uint32_t wk_l = sun_tint(wk, -p->sun);
        uint32_t wk_r = sun_tint(wk,  p->sun);

        int c0 = center_x(d0, s), c1 = center_x(d1, s);
        int ml0 = c0 - road_half_width(d0), ml1 = c1 - road_half_width(d1);
        int mr0 = c0 + road_half_width(d0), mr1 = c1 + road_half_width(d1);
        int bli0 = ml0 - facility_curb(d0), bli1 = ml1 - facility_curb(d1);
        int bri0 = mr0 + facility_curb(d0), bri1 = mr1 + facility_curb(d1);
        int blo0 = bli0 - bike_lane_width(d0), blo1 = bli1 - bike_lane_width(d1);
        int bro0 = bri0 + bike_lane_width(d0), bro1 = bri1 + bike_lane_width(d1);
        int wl0 = blo0 - sidewalk_width(d0), wl1 = blo1 - sidewalk_width(d1);
        int wr0 = bro0 + sidewalk_width(d0), wr1 = bro1 + sidewalk_width(d1);

        quad(layer, ml0, y0, c0, y0, c1, y1, ml1, y1, asp_l);
        quad(layer, c0, y0, mr0, y0, mr1, y1, c1, y1, asp_r);
        quad(layer, blo0, y0, bli0, y0, bli1, y1, blo1, y1, bk_l);
        quad(layer, bri0, y0, bro0, y0, bro1, y1, bri1, y1, bk_r);
        quad(layer, bli0, y0, ml0, y0, ml1, y1, bli1, y1, p->curb);
        quad(layer, mr0, y0, bri0, y0, bri1, y1, mr1, y1, p->curb);
        if (sc.type != SCENE_BRIDGE) {
            quad(layer, wl0, y0, blo0, y0, blo1, y1, wl1, y1, wk_l);
            quad(layer, bro0, y0, wr0, y0, wr1, y1, bro1, y1, wk_r);
        }
        if (p->center_yellow) {
            int tw0 = 1 + d0 * 2 / 1000;
            int tw1 = 1 + d1 * 2 / 1000;
            int g0 = 1 + d0 * 3 / 1000;
            int g1 = 1 + d1 * 3 / 1000;
            quad(layer, c0 - g0 - tw0, y0, c0 - g0, y0, c1 - g1, y1, c1 - g1 - tw1, y1, p->yellow);
            quad(layer, c0 + g0, y0, c0 + g0 + tw0, y0, c1 + g1 + tw1, y1, c1 + g1, y1, p->yellow);
        }
    }

    uint32_t scroll = s->road_scroll_q8;
    int offset = (int)((scroll >> 8) % 150u);
    uint32_t lane_dash = mix_rgb(p->dash, 0x000000, 40);
    for (int i = -1; i < 8; i++) {
        int depth = (i * 150 + offset + 1000) % 1000;
        if (depth < 45) continue;
        int y = road_y(depth, s);
        int half = road_half_width(depth);
        int cx = center_x(depth, s);
        int dash_h = 1 + depth * 8 / 1000;
        int dash_w = 1 + depth * 2 / 1000;
        for (int side = -1; side <= 1; side += 2) {
            int x = cx + side * half / 2;
            fill_rect(layer, x - dash_w / 2, y - dash_h / 2, dash_w, dash_h, lane_dash, 1);
        }
        if (!p->center_yellow) {
            int ch = 2 + depth * 10 / 1000;
            int cw = 1 + depth * 3 / 1000;
            fill_rect(layer, cx - cw / 2, y - ch / 2, cw, ch, p->dash, 1);
        }
    }

    /* Hill slope shading and a simple crest on climbs. */
    if (sc.type == SCENE_UPHILL && sc.amount > 40) {
        int crest_y = sc.horizon + 6;
        int mid = center_x(80, s);
        int hw = road_half_width(180);
        fill_rect_opa(layer, mid - hw, crest_y, hw * 2, 5, 0xD8E4C8, 2, LV_OPA_70);
    } else if (sc.type == SCENE_DOWNHILL && sc.amount > 40) {
        int mid = center_x(60, s);
        int hw = road_half_width(200) + bike_lane_width(200);
        fill_rect_opa(layer, mid - hw, sc.horizon + 6, hw * 2, 10, 0x6AA0B8, 0, (lv_opa_t)28);
    }
}

static void draw_bridge(lv_layer_t *layer, const ride_state_t *s, const scene_info_t *sc) {
    if (sc->type != SCENE_BRIDGE || sc->amount < 32) return;
    int top_y = sc->horizon;
    /* Water / drop outside the deck, two big trapezoids (no stepped bands). */
    {
        int c0 = center_x(0, s);
        int c1 = center_x(1000, s);
        int o0 = bike_outer(0) + sidewalk_width(0) * (256 - sc->amount) / 256;
        int o1 = bike_outer(1000) + sidewalk_width(1000) * (256 - sc->amount) / 256;
        int y0 = sc->horizon;
        int y1 = ROAD_BOTTOM_Y;
        quad(layer, 0, y0, c0 - o0, y0, c1 - o1, y1, 0, y1, WATER_BLUE);
        quad(layer, c0 + o0, y0, VIEW_W, y0, VIEW_W, y1, c1 + o1, y1, WATER_BLUE);
        /* a couple of far highlights, not full-width bands */
        fill_rect_opa(layer, 0, y0 + 18, c0 - o0 - 2, 2, WATER_LT, 0, LV_OPA_40);
        fill_rect_opa(layer, c0 + o0 + 2, y0 + 18, VIEW_W - (c0 + o0 + 2), 2, WATER_LT, 0, LV_OPA_40);
    }
    /* Sky just under the horizon outside the deck, so houses give way. */
    int ct = center_x(0, s);
    int deck0 = bike_outer(0) + 2;
    fill_rect(layer, 0, 0, clampi(ct - deck0, 0, VIEW_W), top_y + 4, SKY_BLUE, 0);
    fill_rect(layer, clampi(ct + deck0, 0, VIEW_W), 0,
              VIEW_W - clampi(ct + deck0, 0, VIEW_W), top_y + 4, SKY_BLUE, 0);

    /* Concrete piers sit just beyond the deck edges in the water. Their
     * increasing width and height make the bridge read as an elevated span. */
    int pier_offset = (int)((s->road_scroll_q8 >> 8) % 270u);
    for (int i = 0; i < 4; i++) {
        int depth = 150 + i * 250 + pier_offset;
        if (depth > 930) continue;
        int y = road_y(depth, s);
        int cx = center_x(depth, s);
        int width = 2 + depth * 5 / 1000;
        int height = 8 + depth * 25 / 1000;
        int deck_outer = bike_outer(depth) +
                         sidewalk_width(depth) * (256 - sc->amount) / 256;
        int outer = deck_outer + width / 2 + 3;
        for (int side = -1; side <= 1; side += 2) {
            int x = cx + side * outer;
            int x0 = x - width / 2;
            int x1 = x + width / 2;
            int base_expand = 1 + depth * 2 / 1000;
            quad(layer, x0, y - 4, x1, y - 4,
                 x1 + base_expand, y + height, x0 - base_expand, y + height,
                 0x788D91);
            fill_rect(layer, x0, y - 4, width, 2, 0xD0D2C7, 0);
            fill_rect_opa(layer, x0 - 1, y + height + 1, width + 2,
                          2 + depth / 400, WATER_LT, 0, LV_OPA_40);
        }
    }

    /* Rail posts + beam along both deck edges. */
    uint32_t scroll = s->road_scroll_q8;
    int offset = (int)((scroll >> 8) % 90u);
    for (int i = 0; i < 12; i++) {
        int depth = (i * 90 + offset) % 1000;
        if (depth < 50) continue;
        int y = road_y(depth, s);
        int cx = center_x(depth, s);
        int outer = bike_outer(depth);
        int post_h = 4 + depth * 14 / 1000;
        int post_w = 1 + depth * 2 / 1000;
        for (int side = -1; side <= 1; side += 2) {
            int x = cx + side * outer;
            fill_rect(layer, x - post_w / 2, y - post_h, post_w, post_h, RAIL_DARK, 0);
            fill_rect(layer, x - post_w / 2, y - post_h, post_w, 2, RAIL_LT, 0);
        }
    }
    /* Continuous top rail as two thin quads following the deck edge. */
    int c0 = center_x(80, s);
    int c1 = center_x(1000, s);
    int o0 = bike_outer(80);
    int o1 = bike_outer(1000);
    int y0 = road_y(80, s) - (4 + 80 * 14 / 1000);
    int y1 = road_y(1000, s) - (4 + 1000 * 14 / 1000);
    for (int side = -1; side <= 1; side += 2) {
        int x0 = c0 + side * o0;
        int x1 = c1 + side * o1;
        quad(layer, x0 - 1, y0, x0 + 1, y0, x1 + 2, y1, x1 - 2, y1, RAIL_LT);
        /* drop shadow under the deck for a slight elevation */
        int dy0 = road_y(80, s);
        int dy1 = road_y(1000, s);
        quad(layer, x0, dy0, x0 + side * 3, dy0 + 3, x1 + side * 5, dy1 + 4, x1, dy1, 0x1A2428);
    }
}

static int arrow_dir(int kind)
{
    if (kind == SCENE_CURVE_L) return 3;
    if (kind == SCENE_CURVE_R) return 1;
    if (kind == SCENE_DOWNHILL) return 2;
    return 0;
}

/* Emoji-style ➡️: filled triangular head + rectangular shaft.
 * dir: 0=up, 1=right, 2=down, 3=left. (cx,cy) is the center.
 * head_w and shaft_w are half-widths. */
static void draw_filled_arrow(lv_layer_t *layer, int cx, int cy,
                              int length, int head_len, int head_w, int shaft_w,
                              int dir, uint32_t color)
{
    if (!layer || length < 6 || head_w < 2) return;
    if (head_len < 3) head_len = length * 2 / 5;
    if (head_len > length * 3 / 5) head_len = length * 3 / 5;
    if (shaft_w < 1) shaft_w = 1;
    if (shaft_w > head_w) shaft_w = head_w * 3 / 5;

    int fx, fy, px, py;
    if (dir == 1)      { fx =  1; fy =  0; px =  0; py =  1; }
    else if (dir == 2) { fx =  0; fy =  1; px = -1; py =  0; }
    else if (dir == 3) { fx = -1; fy =  0; px =  0; py = -1; }
    else               { fx =  0; fy = -1; px =  1; py =  0; }

    int half = length / 2;
    int tx = cx + fx * half;
    int ty = cy + fy * half;
    int hx = tx - fx * head_len;
    int hy = ty - fy * head_len;
    int sx = cx - fx * half;
    int sy = cy - fy * half;

    triangle(layer, tx, ty,
             hx + px * head_w, hy + py * head_w,
             hx - px * head_w, hy - py * head_w, color);

    /* Shaft overlaps the head so there is no seam. */
    int ox = hx + fx * (head_len / 5 + 1);
    int oy = hy + fy * (head_len / 5 + 1);
    quad(layer,
         ox + px * shaft_w, oy + py * shaft_w,
         ox - px * shaft_w, oy - py * shaft_w,
         sx - px * shaft_w, sy - py * shaft_w,
         sx + px * shaft_w, sy + py * shaft_w, color);
}

static void draw_hud_arrow(lv_layer_t *layer, const scene_info_t *sc)
{
    /* Only show a direction badge for turns, hills and bridges. */
    if (!sc || sc->arrow == SCENE_STRAIGHT) return;
    /* Compact high-contrast badge just below the top HUD, left side. */
    const int x = 8, y = 84, w = 82, h = 30;
    fill_rect(layer, x, y, w, h, 0x0A141A, 6);
    fill_rect(layer, x + 1, y + 1, w - 2, h - 2, 0x16242C, 5);
    int dir = arrow_dir(sc->arrow);
    int acx = x + 18;
    int acy = y + h / 2;
    int length = 18, head_len = 8, head_w = 8, shaft_w = 3;
    if (dir == 1 || dir == 3) {
        length = 20;
        head_len = 9;
        head_w = 8;
        shaft_w = 4;
    }
    draw_filled_arrow(layer, acx, acy, length + 2, head_len + 1, head_w + 2, shaft_w + 1,
                      dir, 0x1A2010);
    draw_filled_arrow(layer, acx, acy, length, head_len, head_w, shaft_w, dir, CHEVRON_YEL);
    const char *label = "直行";
    if (sc->arrow == SCENE_CURVE_L) label = "左转";
    else if (sc->arrow == SCENE_CURVE_R) label = "右转";
    else if (sc->arrow == SCENE_UPHILL) label = "上坡";
    else if (sc->arrow == SCENE_DOWNHILL) label = "下坡";
    else if (sc->arrow == SCENE_BRIDGE) label = "桥梁";
    else if (sc->arrow == SCENE_LAKESIDE) label = "湖畔";
    draw_text(layer, x + 32, y + 7, 46, 16, label, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
}

static void draw_crosswalk(lv_layer_t *layer, const ride_state_t *s) {
    if (!s->light_active) return;
    int depth = s->light_progress;
    int y = road_y(depth, s);
    int cx = center_x(depth, s);
    int half = bike_outer(depth);
    int stripe_h = 1 + depth * 4 / 1000;
    int width = half * 2;
    int left = cx - width / 2;
    int stripe_w = width / 9;
    for (int i = 0; i < 6; i++) {
        fill_rect(layer, left + i * (width / 6), y - stripe_h / 2,
                  stripe_w / 2, stripe_h, 0xF5F4E8, 0);
    }
}

static void draw_guardrails(lv_layer_t *layer, const ride_state_t *s, const scene_info_t *sc) {
    if (!sc || sc->biome != BIOME_HWY) return;
    if (sc->type == SCENE_BRIDGE && sc->amount > 80) return;
    /* The rail beam follows the same curved centerline as the pavement. */
    for (int d0 = 90; d0 < 1000; d0 += 110) {
        int d1 = d0 + 110;
        if (d1 > 1000) d1 = 1000;
        int y0 = road_y(d0, s);
        int y1 = road_y(d1, s);
        int c0 = center_x(d0, s);
        int c1 = center_x(d1, s);
        int o0 = bike_outer(d0) + sidewalk_width(d0) / 2;
        int o1 = bike_outer(d1) + sidewalk_width(d1) / 2;
        int rail_h0 = 4 + d0 * 13 / 1000;
        int rail_h1 = 4 + d1 * 13 / 1000;
        for (int side = -1; side <= 1; side += 2) {
            int x0 = c0 + side * o0;
            int x1 = c1 + side * o1;
            quad(layer,
                 x0 - 2, y0 - rail_h0,
                 x0 + 1, y0 - rail_h0,
                 x1 + 2, y1 - rail_h1,
                 x1 - 1, y1 - rail_h1, RAIL_DARK);
            quad(layer,
                 x0 - 1, y0 - rail_h0 - 2,
                 x0 + 1, y0 - rail_h0 - 2,
                 x1 + 1, y1 - rail_h1 - 2,
                 x1 - 1, y1 - rail_h1 - 2, RAIL_LT);
        }
    }

    /* Evenly spaced posts travel toward the player with the road. */
    int offset = (int)((s->road_scroll_q8 >> 8) % 68u);
    for (int i = 0; i < 15; i++) {
        int depth = 42 + i * 68 + offset;
        if (depth > 980) continue;
        int y = road_y(depth, s);
        int cx = center_x(depth, s);
        int outer = bike_outer(depth) + sidewalk_width(depth) / 2;
        int post_h = 4 + depth * 12 / 1000;
        int post_w = 1 + depth * 2 / 1000;
        for (int side = -1; side <= 1; side += 2) {
            int x = cx + side * outer;
            fill_rect(layer, x - post_w / 2, y - post_h, post_w, post_h, RAIL_DARK, 0);
            fill_rect(layer, x - post_w / 2, y - post_h, post_w, 2, RAIL_LT, 0);
        }
    }
}

static void draw_lakeside(lv_layer_t *layer, const ride_state_t *s) {
    int side = (s->seed & 4u) ? -1 : 1;
    for (int d0 = 0; d0 < 1000; d0 += 100) {
        int d1 = d0 + 100;
        if (d1 > 1000) d1 = 1000;
        int y0 = road_y(d0, s);
        int y1 = road_y(d1, s);
        int edge0 = center_x(d0, s) + side * (bike_outer(d0) + sidewalk_width(d0));
        int edge1 = center_x(d1, s) + side * (bike_outer(d1) + sidewalk_width(d1));
        if (side > 0)
            quad(layer, edge0, y0, VIEW_W, y0, VIEW_W, y1, edge1, y1, WATER_BLUE);
        else
            quad(layer, 0, y0, edge0, y0, edge1, y1, 0, y1, WATER_BLUE);
        int shore = side > 0 ? edge0 - 2 : edge0;
        int shore_next = side > 0 ? edge1 - 2 : edge1;
        quad(layer, shore, y0, shore + side * 2, y0,
             shore_next + side * 2, y1, shore_next, y1, 0xB8A77B);
    }

    /* Scattered glints and reeds create a shoreline without adding a large
     * texture that would consume the ESP32's limited image memory. */
    uint32_t offset = (s->road_scroll_q8 >> 8) % 170u;
    for (int i = 0; i < 7; i++) {
        int depth = (65 + i * 145 + (int)offset) % 980;
        int y = road_y(depth, s);
        int edge = center_x(depth, s) + side * (bike_outer(depth) + sidewalk_width(depth));
        int ripple = 3 + depth * 24 / 1000;
        int x = edge + side * (7 + depth * 18 / 1000);
        if (x < 0) x = 0;
        if (x + ripple > VIEW_W) x = VIEW_W - ripple;
        fill_rect_opa(layer, x, y, ripple, 1 + depth / 500, WATER_LT, 1, LV_OPA_70);
        if (i % 2 == 0 && depth > 170) {
            int reed_x = edge + side * (2 + depth * 3 / 1000);
            fill_rect(layer, reed_x, y - 5 - depth / 220, 1 + depth / 700,
                      5 + depth / 220, 0x547C4F, 0);
            triangle(layer, reed_x - 2, y - 5 - depth / 220,
                     reed_x + 1, y - 8 - depth / 220,
                     reed_x + 3, y - 4 - depth / 220, 0x789B53);
        }
    }
}

static void draw_city_lamps(lv_layer_t *layer, const ride_state_t *s) {
    static const uint16_t offsets[] = {170, 660, 1150, 1640};
    uint32_t travel = s->road_scroll_q8 / 40u;
    for (int i = 0; i < 4; i++) {
        uint32_t depth = (travel + offsets[i]) % 1900u;
        if (depth < 70u || depth > 980u) continue;
        int d = (int)depth;
        int y = road_y(d, s);
        int cx = center_x(d, s);
        int outer = bike_outer(d) + sidewalk_width(d) / 2 + 2;
        int pole_h = 6 + d * 28 / 1000;
        int pole_w = 1 + d / 500;
        for (int side = -1; side <= 1; side += 2) {
            int x = cx + side * outer;
            if (x < 2 || x > VIEW_W - 2) continue;
            int arm = side < 0 ? 1 : -1;
            fill_rect(layer, x - pole_w / 2, y - pole_h, pole_w, pole_h, 0x40565B, 0);
            fill_rect(layer, x - pole_w / 2 - 2, y - pole_h, pole_w + 4, 2 + d / 500,
                      0xE4C978, LV_RADIUS_CIRCLE);
            fill_rect_opa(layer, x + arm * (pole_w + 1) - 2, y - pole_h - 1,
                          4 + d / 500, 2 + d / 600, 0xFFF0B1, 2, LV_OPA_40);
        }
    }
}

static void draw_city_building(lv_layer_t *layer, const ride_state_t *s,
                               int depth, int side, int variant) {
    int y = road_y(depth, s);
    int cx = center_x(depth, s);
    int width = 8 + depth * 21 / 1000;
    int height = 10 + depth * 48 / 1000;
    int side_w = 2 + depth * 3 / 1000;
    int gap = 3 + depth / 300;
    int inner = cx + side * (bike_outer(depth) + sidewalk_width(depth) + gap);
    int left = side < 0 ? inner - width : inner;
    int top = y - height;
    static const uint32_t front[] = {0x778C93, 0x899693, 0x687D88, 0x9B9990};
    static const uint32_t shade[] = {0x536A73, 0x657775, 0x495F6C, 0x777D7A};
    uint32_t facade = front[variant & 3];
    uint32_t side_color = shade[variant & 3];

    fill_rect(layer, left, top, width, height, facade, 0);
    if (side < 0) {
        quad(layer, left, top + 2, left + side_w, top,
             left + side_w, y, left, y, side_color);
    } else {
        quad(layer, left + width - side_w, top,
             left + width, top + 2, left + width, y,
             left + width - side_w, y, side_color);
    }
    fill_rect(layer, left - 1, top, width + 2, 2 + depth / 500, 0xC2C5B8, 0);

    int window_w = width >= 20 ? 3 : 2;
    int window_h = height >= 30 ? 4 : 3;
    int step_x = window_w + 3;
    int step_y = window_h + 4;
    uint32_t glass = (variant & 1) ? 0xC3D7D5 : 0xE6D9A7;
    for (int wy = top + 5; wy + window_h < y - 3; wy += step_y) {
        for (int wx = left + 3; wx + window_w < left + width - 3; wx += step_x) {
            fill_rect(layer, wx, wy, window_w, window_h, glass, 0);
            fill_rect(layer, wx, wy + window_h, window_w, 1, 0x546C72, 0);
        }
    }
    if ((variant & 1) == 0 && height > 28) {
        int antenna_x = side < 0 ? left + width - 5 : left + 4;
        fill_rect(layer, antenna_x, top - 5, 1, 5, 0x586A6B, 0);
    }
}

static void draw_rural_house(lv_layer_t *layer, const ride_state_t *s,
                             int depth, int side, int variant) {
    int y = road_y(depth, s);
    int cx = center_x(depth, s);
    int width = 10 + depth * 19 / 1000;
    int height = 8 + depth * 26 / 1000;
    int gap = 4 + depth / 300;
    int inner = cx + side * (bike_outer(depth) + sidewalk_width(depth) + gap);
    int left = side < 0 ? inner - width : inner;
    int top = y - height;
    static const uint32_t walls[] = {0xD8CBAA, 0xC8D3BE, 0xD7BFA5};
    static const uint32_t roofs[] = {0x8D5547, 0x66594A, 0x9A674D};
    uint32_t wall = walls[variant % 3];

    fill_rect(layer, left, top + 5, width, height - 5, wall, 0);
    /* A shaded gable face gives the small house a clear 3D roof line. */
    triangle(layer, left - 2, top + 6, left + width / 2, top - 3,
             left + width + 2, top + 6, roofs[variant % 3]);
    fill_rect(layer, left + width / 2 - 2, top + height / 2,
              4, height / 2, 0x795F4D, 0);
    int window = depth > 560 ? 4 : 3;
    fill_rect(layer, left + 3, top + 9, window, window, 0x91B7B0, 0);
    fill_rect(layer, left + width - window - 3, top + 9,
              window, window, 0x91B7B0, 0);
    fill_rect(layer, left + 2, y - 2, width - 4, 2, 0x84745D, 0);
}

static void draw_rural_fence(lv_layer_t *layer, const ride_state_t *s,
                             int depth, int side) {
    int y = road_y(depth, s);
    int cx = center_x(depth, s);
    int outer = bike_outer(depth) + sidewalk_width(depth) + 3 + depth * 2 / 1000;
    int span = 5 + depth * 13 / 1000;
    int height = 2 + depth * 6 / 1000;
    int first = cx + side * outer;
    int x0 = side < 0 ? first - span : first;
    int post_w = 1 + depth / 700;
    int rail_y = y - height;
    fill_rect(layer, x0, rail_y, span, post_w, 0x8A7355, 0);
    fill_rect(layer, x0, y - post_w - 1, span, post_w, 0xA58A65, 0);
    for (int p = 0; p <= 3; p++) {
        int px = x0 + p * span / 3;
        fill_rect(layer, px, rail_y - 1, post_w, height + 2, 0x765F49, 0);
    }
}

static void draw_side_people(lv_layer_t *layer, const ride_state_t *s,
                             int biome, uint32_t travel) {
    static const uint16_t home_offsets[] = {240, 800, 1370};
    static const uint16_t city_offsets[] = {180, 520, 900, 1240, 1580};
    const uint16_t *offsets = biome == BIOME_CITY ? city_offsets : home_offsets;
    int count = biome == BIOME_CITY ? 5 : 3;
    uint32_t ring = biome == BIOME_CITY ? 1900u : 1700u;
    for (int i = 0; i < count; i++) {
        uint32_t depth = (travel + offsets[i]) % ring;
        if (depth > 930u || depth < 120u) continue;
        int d = (int)depth;
        int y = road_y(d, s);
        int cx = center_x(d, s);
        int outer = bike_outer(d);
        int sw = sidewalk_width(d);
        int dest_w = 7 + d * 13 / 1000;
        int cap = sw * 70 / 100;
        if (cap < 5) cap = 5;
        if (dest_w > cap) dest_w = cap;
        for (int side = -1; side <= 1; side += 2) {
            int x = cx + side * (outer + sw / 2 + 1 + d * 2 / 1000);
            if (x < 5 || x > VIEW_W - 5) continue;
            int dist = x - cx;
            if (dist < 0) dist = -dist;
            if (dist <= outer + 1) continue;
            draw_art(layer, &art_ride_side_person, x, y, dest_w, side > 0);
        }
    }
}

static void draw_city_blocks(lv_layer_t *layer, const ride_state_t *s, uint32_t travel) {
    static const uint16_t offsets[] = {240, 600, 980, 1360, 1710};
    for (int i = 0; i < 5; i++) {
        uint32_t depth = (travel + offsets[i]) % 2050u;
        if (depth < 250u || depth > 920u) continue;
        int d = (int)depth;
        draw_city_building(layer, s, d, (i & 1) ? 1 : -1, i);
        /* A second, shorter block on the opposite side creates layered depth. */
        int rear_depth = d > 570 ? d - 190 : d + 160;
        if (rear_depth >= 270 && rear_depth <= 890)
            draw_city_building(layer, s, rear_depth, (i & 1) ? -1 : 1, i + 2);
    }
}

static void draw_roadside(lv_layer_t *layer, const ride_state_t *s) {
    scene_info_t sc = scene_of(s);
    if (sc.type == SCENE_BRIDGE && sc.amount > 80) return;
    if (sc.type == SCENE_LAKESIDE) draw_lakeside(layer, s);
    if (sc.biome == BIOME_HWY) draw_guardrails(layer, s, &sc);
    uint32_t travel = s->road_scroll_q8 / 40u;
    if (sc.biome == BIOME_CITY) {
        draw_city_blocks(layer, s, travel);
        draw_city_lamps(layer, s);
        draw_side_people(layer, s, BIOME_CITY, travel);
        return;
    }
    if (sc.type == SCENE_LAKESIDE) return;
    static const uint16_t tree_off[4] = {130, 470, 850, 1190};
    for (int i = 0; i < 4; i++) {
        uint32_t depth = (travel + tree_off[i]) % 1450u;
        if (depth > 960u || depth < 70u) continue;
        int y = road_y((int)depth, s);
        int cx = center_x((int)depth, s);
        int outer = bike_outer((int)depth);
        int sw = sidewalk_width((int)depth);
        int dest_w = 10 + (int)depth * 20 / 1000;
        for (int side = -1; side <= 1; side += 2) {
            int x = cx + side * (outer + sw * 2 / 3 + (int)depth * 2 / 1000 + i);
            int dist;
            if (x < 4 || x > VIEW_W - 4) continue;
            dist = x - cx;
            if (dist < 0) dist = -dist;
            if (dist < outer + 2) continue;
            draw_art(layer, &art_ride_tree, x, y, dest_w, 0);
        }
    }
    if (sc.biome == BIOME_HOME) {
        static const uint16_t house_offsets[] = {320, 910, 1480};
        for (int i = 0; i < 3; i++) {
            uint32_t depth = (travel + house_offsets[i]) % 1900u;
            if (depth < 280u || depth > 900u) continue;
            int d = (int)depth;
            int side = (i & 1) ? 1 : -1;
            draw_rural_house(layer, s, d, side, i);
            if (d > 410 && d < 780)
                draw_rural_fence(layer, s, d - 120, -side);
        }
        draw_side_people(layer, s, BIOME_HOME, travel);
    }
}

static void draw_oncoming_traffic(lv_layer_t *layer, const ride_state_t *s) {
    static const uint16_t offsets[2][3] = {{140, 760, 1390}, {440, 1060, 1690}};
    uint32_t travel = s->road_scroll_q8 / 32u;
    for (int lane = 0; lane < 2; lane++) {
        for (int car = 0; car < 3; car++) {
            uint32_t depth = (travel + offsets[lane][car]) % 1900u;
            if (depth > 1000u || depth < 35u) continue;
            int scale = 20 + (int)depth * 100 / 1000;
            int y = road_y((int)depth, s);
            int x = road_lane_center(lane, (int)depth, s);
            int dest_w = 10 + scale * 28 / 100;
            int cap = motor_lane_width((int)depth) * 70 / 100;
            if (cap < 4) cap = 4;
            if (dest_w > cap) dest_w = cap;
            draw_art(layer, &art_ride_oncoming, x, y, dest_w, 0);
        }
    }
}

static void draw_same_direction_traffic(lv_layer_t *layer, const ride_state_t *s) {
    if (s->mode == RIDE_MODE_ROUTE) return;
    for (int i = 0; i < RIDE_NPC_COUNT; i++) {
        const ride_npc_t *npc = &s->traffic[i];
        int depth = (int)(npc->depth_q8 >> 8);
        if (depth < 35 || depth > 960) continue;
        int x = lane_center((int)npc->lane_visual_q8, depth, s);
        int y = road_y(depth, s);
        int dest_w = 8 + depth * 20 / 1000;
        int cap = player_facility_width(depth, s) * 75 / 100;
        if (cap < 5) cap = 5;
        if (dest_w > cap) dest_w = cap;
        const lv_image_dsc_t *npc_art = npc->vehicle == VEH_WALK ? &art_ride_side_person :
                                        npc->vehicle == VEH_BIKE ? &art_ride_bike : &art_ride_car;
        draw_art(layer, npc_art, x, y, dest_w, 0);
        if (npc->vehicle == VEH_CAR && depth > 260 && (i & 1) == 0) {
            int lamp = 1 + depth * 2 / 1000;
            fill_rect(layer, x - dest_w / 3, y - 3, lamp, lamp, 0xFF3B3B, 0);
            fill_rect(layer, x + dest_w / 3 - lamp, y - 3, lamp, lamp, 0xFF3B3B, 0);
        }
    }
}

static void draw_signal(lv_layer_t *layer, const ride_state_t *s) {
    if (!s->light_active) return;
    int depth = s->light_progress;
    int y = road_y(depth, s);
    int x = center_x(depth, s) + bike_outer(depth) + sidewalk_width(depth) / 2;
    int dest_w = 10 + depth * 22 / 1000;
    draw_art(layer, &art_ride_light, x, y, dest_w, 0);
    int dest_h = art_ride_light.header.h * dest_w / art_ride_light.header.w;
    int top = y - dest_h;
    int radius = dest_w * 3 / 28;
    if (radius < 1) radius = 1;
    uint32_t lamp[3] = {0x3A4548, 0x3A4548, 0x3A4548};
    ride_light_color_t c = ride_logic_light_color(s);
    if (c == RIDE_LIGHT_RED) lamp[0] = HUD_RED;
    else if (c == RIDE_LIGHT_YELLOW) lamp[1] = HUD_GOLD;
    else lamp[2] = HUD_GREEN;
    static const int lamp_cy[3] = {6, 15, 24};
    for (int i = 0; i < 3; i++) {
        int ly = top + dest_h * lamp_cy[i] / 48;
        fill_rect(layer, x - radius, ly - radius, radius * 2, radius * 2, lamp[i], radius);
    }
}

static void draw_crossing_person(lv_layer_t *layer, const ride_state_t *s,
                                 int lane, int depth, int y, int scale) {
    int cx = center_x(depth, s);
    int outer = bike_outer(depth) + sidewalk_width(depth);
    /* Alternate start side from seed so the walker can come from either curb
     * and face the direction of motion. Collision still uses hazard_lane. */
    int from_right = (int)((s->seed ^ (uint32_t)s->hazard_lane ^ (uint32_t)s->hazard_kind) & 1u);
    int road_edge = from_right ? (cx + outer) : (cx - outer);
    int target = lane_center(lane * 256, depth, s);
    int crossing_q8 = clampi(depth * 256 / 700, 0, 256);
    int x = road_edge + (target - road_edge) * crossing_q8 / 256;
    int dest_w = 6 + scale * 10 / 100;
    int cap = 4 + sidewalk_width(depth) * 55 / 100;
    if (dest_w > cap) dest_w = cap;
    if (dest_w < 6) dest_w = 6;
    int flip = (target < road_edge) ? 1 : 0; /* art faces right */
    draw_art(layer, &art_ride_cross_person, x, y, dest_w, flip);
}

static void draw_hazard(lv_layer_t *layer, const ride_state_t *s) {
    if (!s->hazard_active) return;
    int depth = s->hazard_progress;
    int y = road_y(depth, s);
    int x = lane_center((int)s->hazard_lane * 256, depth, s);
    int scale = 20 + depth * 105 / 1000;
    int w = cap_to_facility(6 + scale * 17 / 100, depth, s);
    int h = 8 + scale * 24 / 100;
    int fh = player_facility_width(depth, s);
    if (h > fh) h = fh;
    if (s->hazard_kind == RIDE_HAZARD_WORK) {
        int group = fh * 70 / 100;
        if (group < 8) group = 8;
        int cone_w = group / 4;
        if (cone_w < 3) cone_w = 3;
        int bar_w = group - cone_w;
        if (bar_w < 5) bar_w = 5;
        /* Cones sit inside the group, not in the neighbouring facility. */
        draw_art(layer, &art_ride_barrier, x, y, bar_w, 0);
        draw_art(layer, &art_ride_cone, x - group / 2 + cone_w / 2, y + 1, cone_w, 0);
        draw_art(layer, &art_ride_cone, x + group / 2 - cone_w / 2, y + 1, cone_w, 0);
    } else if (s->hazard_kind == RIDE_HAZARD_CROSSING_PERSON) {
        draw_crossing_person(layer, s, (int)s->hazard_lane, depth, y, scale);
    } else if (s->hazard_kind == RIDE_HAZARD_PERSON) {
        int dest_w = cap_to_facility(8 + scale * 12 / 100, depth, s);
        /* Standing person in the player's facility, facing the street (left). */
        draw_art(layer, &art_ride_cross_person, x, y, dest_w, 1);
    } else if (s->hazard_kind == RIDE_HAZARD_PUDDLE) {
        fill_rect(layer, x - w / 2, y - h / 4, w, h / 3, 0x70B8C8, LV_RADIUS_CIRCLE);
    } else if (s->hazard_kind == RIDE_HAZARD_DEBRIS) {
        fill_rect(layer, x - w / 2, y - h / 3, w / 2, h / 2, 0xB37B4D, 2);
        fill_rect(layer, x + 1, y - h / 4, w / 3, h / 3, 0xD5A45F, 1);
        fill_rect(layer, x - w / 2 + 1, y + h / 6, w - 2, 2, 0x59656A, 1);
    } else if (s->hazard_kind == RIDE_HAZARD_POTHOLE) {
        int dest_w = cap_to_facility(10 + scale * 24 / 100, depth, s);
        draw_art(layer, &art_ride_pothole, x, y, dest_w, 0);
    } else if (s->hazard_kind == RIDE_HAZARD_VEHICLE_DOOR) {
        fill_rect(layer, x - w / 2, y - h / 2, w, h, 0x6F8FA0, 3);
        fill_rect(layer, x - w / 3, y - h / 3, w * 2 / 3, h / 4, 0xB8D6D8, 2);
        int door = w / 3;
        if (x + w / 2 + door > x + fh / 2) door = fh / 2 - w / 2;
        if (door < 2) door = 2;
        triangle(layer, x + w / 3, y, x + w / 2 + door, y - h / 3,
                 x + w / 2 + door, y + h / 3, 0xDCA261);
    } else {
        fill_rect(layer, x - w / 2, y - h / 2, w, h, s->vehicle == VEH_CAR ? 0x698EA2 : 0xDF7653, 3);
        fill_rect(layer, x - w / 3, y - h / 3, w * 2 / 3, h / 4, 0xB8D6D8, 2);
        fill_rect(layer, x - w / 2, y + h / 3, w / 4, 2 + scale / 70, 0xFFD76E, 1);
        fill_rect(layer, x + w / 4, y + h / 3, w / 4, 2 + scale / 70, 0xFFD76E, 1);
    }
}

static void draw_player(lv_layer_t *layer, const ride_state_t *s, uint16_t pedal_blend_q8) {
    int x = lane_center(s->lane_visual_q8, 850, s);
    const int ground_y = 276;
    const lv_image_dsc_t *art = &art_ride_car;
    int dest_w = PLAYER_DEST_CAR;
    if (s->vehicle == VEH_BIKE) {
        art = &art_ride_bike;
        dest_w = PLAYER_DEST_BIKE;
    } else if (s->vehicle == VEH_WALK) {
        art = &art_ride_walk;
        dest_w = PLAYER_DEST_WALK;
    }
    int shadow_w = dest_w * 3 / 4 + 4;
    fill_rect(layer, x - shadow_w / 2, ground_y - 2, shadow_w, 7, 0x22333A, LV_RADIUS_CIRCLE);
    int lean = s->lane_lean_q8;
    if (lean > 40 || lean < -40) {
        int dir = lean < 0 ? -1 : 1;
        int trail_x = x - dir * (dest_w / 2 + 3);
        fill_rect_opa(layer, trail_x - 5, ground_y + 2, 7, 2, 0x7FE2D2, 1, LV_OPA_40);
        fill_rect_opa(layer, trail_x - 8, ground_y + 6, 5, 2, 0x7FE2D2, 1, LV_OPA_20);
    }
    int max_lean_tenths = s->vehicle == VEH_BIKE ? 65 :
                          s->vehicle == VEH_WALK ? 28 : 22;
    int rotation = lean * max_lean_tenths / 256;
    draw_art_pose(layer, art, x, ground_y, dest_w, 0, rotation);
    if (s->vehicle == VEH_CAR && pedal_blend_q8 >= 128u) {
        int dest_h = art->header.h * dest_w / art->header.w;
        int top = ground_y - dest_h;
        fill_rect(layer, x - dest_w / 3, top + dest_h * 30 / 64, 4, 6, 0xFF2638, 1);
        fill_rect(layer, x + dest_w / 3 - 4, top + dest_h * 30 / 64, 4, 6, 0xFF2638, 1);
    } else if (s->vehicle == VEH_CAR && (lean > 40 || lean < -40)) {
        int dest_h = art->header.h * dest_w / art->header.w;
        int top = ground_y - dest_h;
        int side_x = x + (lean < 0 ? -1 : 1) * (dest_w / 3 + 1);
        fill_rect_opa(layer, side_x - 2, top + dest_h * 30 / 64, 4, 4,
                      0xFFD35A, 1, LV_OPA_70);
    } else if (s->vehicle != VEH_CAR &&
               (s->brake_down || s->decelerate_down || s->stopped_at_light)) {
        fill_rect(layer, x - 9, ground_y - 8, 5, 3, HUD_RED, 1);
        fill_rect(layer, x + 4, ground_y - 8, 5, 3, HUD_RED, 1);
    }
}

static int police_scale(int value, int scale) {
    int scaled = (value * scale + 50) / 100;
    return scaled < 1 ? 1 : scaled;
}

static void draw_police_car_at(lv_layer_t *layer, int x, int y, int scale, bool blue_phase) {
#define PS(v) police_scale((v), scale)
    fill_rect(layer, x - PS(20), y + PS(7), PS(12), PS(7), 0x17252C, LV_RADIUS_CIRCLE);
    fill_rect(layer, x + PS(8), y + PS(7), PS(12), PS(7), 0x17252C, LV_RADIUS_CIRCLE);
    fill_rect(layer, x - PS(27), y - PS(5), PS(54), PS(15), 0xE9F0EB, PS(4));
    fill_rect(layer, x - PS(16), y - PS(12), PS(32), PS(10), 0xDCE8E7, PS(4));
    fill_rect(layer, x - PS(12), y - PS(10), PS(24), PS(7), 0x6093A4, PS(2));
    fill_rect(layer, x - PS(25), y + PS(1), PS(50), PS(4), 0x28597A, 0);
    fill_rect(layer, x - PS(22), y - PS(1), PS(5), PS(3), 0xFFF0A6, 1);
    fill_rect(layer, x + PS(17), y - PS(1), PS(5), PS(3), 0xFFF0A6, 1);
    fill_rect(layer, x - PS(10), y - PS(16), PS(20), PS(4), 0x263843, 1);
    fill_rect(layer, x - PS(9), y - PS(15), PS(8), PS(3),
              blue_phase ? 0x398CFF : 0xF04E53, 1);
    fill_rect(layer, x + PS(1), y - PS(15), PS(8), PS(3),
              blue_phase ? 0xF04E53 : 0x398CFF, 1);
#undef PS
}

static void draw_police_car(lv_layer_t *layer, bool blue_phase) {
    draw_police_car_at(layer, VIEW_W / 2, 221, 100, blue_phase);
}

static void draw_scene(lv_event_t *event) {
    if (lv_event_get_code(event) != LV_EVENT_DRAW_MAIN) return;
    ride_view_t *view = lv_event_get_user_data(event);
    const ride_state_t *s = view ? view->state : NULL;
    lv_layer_t *layer = lv_event_get_layer(event);
    if (!view || !s || !layer) return;
    scene_info_t sc = scene_of(s);
    draw_skyline(layer, s);
    draw_trapezoid(layer, s);
    draw_bridge(layer, s, &sc);
    draw_roadside(layer, s);
    draw_oncoming_traffic(layer, s);
    draw_same_direction_traffic(layer, s);
    draw_crosswalk(layer, s);
    draw_hazard(layer, s);
    draw_signal(layer, s);
    if (s->police_warning_ms && !s->police_response) {
        int depth = 520;
        int side = (s->seed & 8u) ? -1 : 1;
        int x = center_x(depth, s) + side *
                (bike_outer(depth) + sidewalk_width(depth) + 8);
        draw_police_car_at(layer, x, road_y(depth, s), 52, view->police_blue);
    }
    if (s->police_response) draw_police_car(layer, view->police_blue);
    draw_player(layer, s, view->pedal_blend_q8);
    if (s->collision_flash_ms) fill_rect(layer, 92, 122, 56, 8, 0xE85D4C, 4);
    if (s->violation_flash_ms) fill_rect(layer, 77, 114, 86, 8, 0xEF5D54, 4);
    draw_hud_arrow(layer, &sc);
}


static lv_obj_t *new_label(lv_obj_t *parent, int x, int y, int w, int h,
                           const char *text, uint32_t color, lv_text_align_t align) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_size(label, w, h);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &font_ui_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, align, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(label, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(label, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(label, 0, 0);
    lv_obj_set_style_pad_left(label, 1, 0);
    lv_obj_set_style_pad_right(label, 1, 0);
    lv_obj_set_style_pad_top(label, 1, 0);
    lv_obj_set_style_pad_bottom(label, 1, 0);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_SCROLLABLE);
    return label;
}

static lv_obj_t *panel(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color, int radius) {
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

static int status_code(const ride_state_t *s) {
    if (s->end_reason == RIDE_END_WORK_ZONE_CRASH ||
        s->end_reason == RIDE_END_TRAFFIC_CRASH) return 11;
    if (s->finished) return 7;
    if (s->police_warning_ms) return 12;
    if (s->speed_kmh_x10 > s->speed_limit_kmh_x10) return 13;
    if (s->overtake_flash_ms) return 14;
    if (s->stopped_at_light) {
        ride_light_color_t c = ride_logic_light_color(s);
        return c == RIDE_LIGHT_GREEN ? 5 : c == RIDE_LIGHT_YELLOW ? 6 : 4;
    }
    if (s->violation_flash_ms) return 8;
    if (s->collision_flash_ms) return 9;
    if (s->light_active) return ride_logic_light_color(s) == RIDE_LIGHT_RED ? 2 : 3;
    if ((s->brake_down || s->decelerate_down) &&
        s->speed_kmh_x10 < s->cruise_speed_kmh_x10) return 1;
    if (s->hazard_active) return 10;
    if (s->traffic_follow_braking) return 16;
    if (s->mode == RIDE_MODE_RACE) return 15;
    return 0;
}

static const char *status_text_for(int code) {
    switch (code) {
    case 1: return "制动中";
    case 2: return "前方红灯";
    case 3: return "前方路口";
    case 4: return "等待绿灯";
    case 5: return "绿灯起步";
    case 6: return "等待绿灯";
    case 7: return "到达公司";
    case 8: return "闯灯";
    case 9: return "碰撞";
    case 10: return "请绕行";
    case 11: return "施工碰撞";
    case 12: return "警察提醒：请减速";
    case 13: return "超过限速";
    case 14: return "成功超车";
    case 15: return "比赛模式";
    case 16: return "前车较慢·跟车减速";
    default: return "道路畅通";
    }
}

static const char *hazard_text_for(uint8_t kind) {
    switch (kind) {
    case RIDE_HAZARD_WORK: return "道路施工";
    case RIDE_HAZARD_PERSON: return "注意行人";
    case RIDE_HAZARD_CROSSING_PERSON: return "行人横穿";
    case RIDE_HAZARD_PUDDLE: return "路面积水";
    case RIDE_HAZARD_DEBRIS: return "散落物";
    case RIDE_HAZARD_POTHOLE: return "前方坑洼";
    case RIDE_HAZARD_VEHICLE_DOOR: return "车辆开门";
    default: return "前车靠近";
    }
}

void ride_view_create(ride_view_t *view, lv_obj_t *parent, const ride_state_t *state) {
    if (!view || !parent || !state) return;
    memset(view, 0, sizeof(*view));
    view->state = state;
    view->last_distance_m = UINT32_MAX;
    view->last_elapsed_sec = UINT32_MAX;
    view->last_light_remaining_sec = UINT32_MAX;
    view->last_speed_x10 = INT32_MIN;
    view->last_speed_limit_x10 = INT32_MIN;
    view->last_speed_color = UINT32_MAX;
    view->last_status_code = -1;
    view->last_light_color = -1;
    view->last_overtakes = UINT8_MAX;
    view->total_m = state->total_m;

    view->paint = lv_obj_create(parent);
    lv_obj_set_pos(view->paint, 0, 0);
    lv_obj_set_size(view->paint, VIEW_W, VIEW_H);
    lv_obj_set_style_bg_opa(view->paint, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(view->paint, 0, 0);
    lv_obj_set_style_radius(view->paint, 0, 0);
    lv_obj_set_style_pad_all(view->paint, 0, 0);
    lv_obj_remove_flag(view->paint, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(view->paint, draw_scene, LV_EVENT_DRAW_MAIN, view);

    panel(parent, 6, 4, 228, 48, HUD_DARK, 8);
    view->distance_title_label = new_label(parent, 12, 6, 66, 16,
                                           "剩余路程", 0xC5DDE0, LV_TEXT_ALIGN_LEFT);
    view->distance_label = new_label(parent, 12, 22, 68, 24, "17.5 km", 0xFFFFFF, LV_TEXT_ALIGN_LEFT);

    view->speed_arc = lv_arc_create(parent);
    lv_obj_set_pos(view->speed_arc, 81, 3);
    lv_obj_set_size(view->speed_arc, 62, 47);
    lv_arc_set_range(view->speed_arc, 0,
                     state->cruise_speed_kmh_x10 + state->cruise_speed_kmh_x10 / 2);
    lv_arc_set_bg_angles(view->speed_arc, 200, 340);
    lv_arc_set_angles(view->speed_arc, 200, 340);
    lv_arc_set_mode(view->speed_arc, LV_ARC_MODE_NORMAL);
    lv_arc_set_value(view->speed_arc, state->speed_kmh_x10);
    lv_obj_set_style_bg_opa(view->speed_arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(view->speed_arc, 0, LV_PART_MAIN);
    lv_obj_set_style_arc_width(view->speed_arc, 4, LV_PART_MAIN);
    lv_obj_set_style_arc_color(view->speed_arc, lv_color_hex(0x526A72), LV_PART_MAIN);
    lv_obj_set_style_arc_width(view->speed_arc, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(view->speed_arc, lv_color_hex(HUD_GREEN), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(view->speed_arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_border_width(view->speed_arc, 0, LV_PART_KNOB);
    lv_obj_remove_flag(view->speed_arc, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    new_label(parent, 86, 6, 52, 14, "速度", 0xC5DDE0, LV_TEXT_ALIGN_CENTER);
    view->speed_label = new_label(parent, 87, 19, 50, 20, "42", 0xFFFFFF, LV_TEXT_ALIGN_CENTER);
    view->speed_limit_label = new_label(parent, 83, 36, 58, 14,
                                        "限速42", 0xD5E6E8, LV_TEXT_ALIGN_CENTER);

    panel(parent, 151, 7, 77, 42, 0x15232C, 7);
    new_label(parent, 155, 8, 69, 16, "打卡时间", 0xC5DDE0, LV_TEXT_ALIGN_CENTER);
    view->clock_label = new_label(parent, 154, 24, 71, 20, "08:30", 0xFFFFFF, LV_TEXT_ALIGN_CENTER);

    panel(parent, 8, 54, 224, 5, 0x1A2A30, 2);
    view->progress_bar = panel(parent, 8, 54, 1, 5, HUD_GREEN, 2);
    view->status_bg = panel(parent, 45, 61, 150, 20, 0x0B181F, 9);
    view->status_label = new_label(parent, 49, 62, 142, 18, "道路畅通", 0xFFFFFF, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(view->status_bg, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(view->status_label, LV_OBJ_FLAG_HIDDEN);

    /* Light countdown sits on the right so it does not cover the scene arrow. */
    view->light_countdown_bg = panel(parent, 150, 84, 82, 28, HUD_DARK, 7);
    view->light_countdown_label = new_label(parent, 152, 88, 78, 20, "红灯 0秒", 0xFFFFFF, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(view->light_countdown_bg, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(view->light_countdown_label, LV_OBJ_FLAG_HIDDEN);

    view->accident_bg = panel(parent, 48, 120, 144, 22, 0x6A242A, 8);
    view->accident_label = new_label(parent, 52, 122, 136, 18,
                                     "警察到场", 0xFFFFFF, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(view->accident_bg, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(view->accident_label, LV_OBJ_FLAG_HIDDEN);

    ride_view_update(view, state);
}

void ride_view_update(ride_view_t *view, const ride_state_t *state) {
    if (!view || !view->paint || !state) return;
    view->state = state;
    if (state->police_response || state->police_warning_ms) {
        if (++view->police_blink_tick >= 4u) {
            view->police_blink_tick = 0;
            view->police_blue = !view->police_blue;
        }
        lv_label_set_text(view->accident_label,
                         state->police_response ? "警察到场" : "超速·警察提醒减速");
        lv_obj_remove_flag(view->accident_bg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(view->accident_label, LV_OBJ_FLAG_HIDDEN);
    } else {
        view->police_blink_tick = 0;
        view->police_blue = false;
        lv_obj_add_flag(view->accident_bg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(view->accident_label, LV_OBJ_FLAG_HIDDEN);
    }
    uint16_t pedal_target = (state->brake_down || state->decelerate_down ||
                             state->stopped_at_light) ? 256u : 0u;
    if (view->pedal_blend_q8 < pedal_target) {
        uint16_t step = (uint16_t)(pedal_target - view->pedal_blend_q8);
        view->pedal_blend_q8 += step > 64u ? 64u : step;
    } else if (view->pedal_blend_q8 > pedal_target) {
        uint16_t step = (uint16_t)(view->pedal_blend_q8 - pedal_target);
        view->pedal_blend_q8 -= step > 64u ? 64u : step;
    }
    uint32_t elapsed = ride_logic_elapsed_sec(state);
    uint32_t d = state->mode == RIDE_MODE_ROUTE
                     ? state->distance_left_m
                     : state->distance_traveled_m;
    if (d != view->last_distance_m) {
        lv_label_set_text(view->distance_title_label,
                          state->mode == RIDE_MODE_ROUTE ? "剩余路程" :
                          state->mode == RIDE_MODE_RACE ? "比赛里程" : "行驶里程");
        if (d >= 1000u) {
            snprintf(view->distance_text, sizeof(view->distance_text), "%u.%u km",
                     (unsigned)(d / 1000u), (unsigned)((d % 1000u) / 100u));
        } else {
            snprintf(view->distance_text, sizeof(view->distance_text), "%u m", (unsigned)d);
        }
        lv_label_set_text_static(view->distance_label, view->distance_text);
        view->last_distance_m = d;
        int width;
        if (state->mode != RIDE_MODE_ROUTE)
            width = (int)((d % 5000u) * 224u / 5000u);
        else
            width = view->total_m ? (int)((uint64_t)(view->total_m - d) * 224u / view->total_m) : 224;
        if (width < 1) width = 1;
        lv_obj_set_width(view->progress_bar, width);
    }
    if (elapsed != view->last_elapsed_sec) {
        char clock[16];
        game_format_clock((int)elapsed, clock, sizeof(clock));
        snprintf(view->clock_text, sizeof(view->clock_text), "%s", clock);
        lv_label_set_text_static(view->clock_label, view->clock_text);
        view->last_elapsed_sec = elapsed;
    }
    if (state->speed_kmh_x10 != view->last_speed_x10) {
        int speed_x10 = state->speed_kmh_x10;
        if (speed_x10 < 0) speed_x10 = 0;
        if (speed_x10 % 10)
            snprintf(view->speed_text, sizeof(view->speed_text), "%d.%d",
                     speed_x10 / 10, speed_x10 % 10);
        else
            snprintf(view->speed_text, sizeof(view->speed_text), "%d", speed_x10 / 10);
        lv_label_set_text_static(view->speed_label, view->speed_text);
        lv_arc_set_value(view->speed_arc, speed_x10);
        view->last_speed_x10 = state->speed_kmh_x10;
    }
    if (state->speed_limit_kmh_x10 != view->last_speed_limit_x10) {
        int speed_limit = (int)((state->speed_limit_kmh_x10 + 5) / 10);
        snprintf(view->speed_limit_text, sizeof(view->speed_limit_text), "限速%d",
                 speed_limit);
        lv_label_set_text_static(view->speed_limit_label, view->speed_limit_text);
        view->last_speed_limit_x10 = state->speed_limit_kmh_x10;
    }
    uint32_t speed_color = (state->end_reason == RIDE_END_WORK_ZONE_CRASH ||
                            state->end_reason == RIDE_END_TRAFFIC_CRASH ||
                            state->speed_kmh_x10 > state->speed_limit_kmh_x10) ? HUD_RED :
                           (state->brake_down || state->decelerate_down ||
                            state->stopped_at_light) ? HUD_GOLD : HUD_GREEN;
    if (speed_color != view->last_speed_color) {
        lv_obj_set_style_arc_color(view->speed_arc, lv_color_hex(speed_color), LV_PART_INDICATOR);
        view->last_speed_color = speed_color;
    }
    if (state->light_active) {
        ride_light_color_t light = ride_logic_light_color(state);
        uint32_t remaining = ride_logic_light_remaining_sec(state);
        if (remaining != view->last_light_remaining_sec || (int)light != view->last_light_color) {
            const char *name = light == RIDE_LIGHT_RED ? "红灯" :
                               light == RIDE_LIGHT_YELLOW ? "黄灯" : "绿灯";
            snprintf(view->light_countdown_text, sizeof(view->light_countdown_text),
                     "%s %u秒", name, (unsigned)remaining);
            lv_label_set_text_static(view->light_countdown_label, view->light_countdown_text);
            uint32_t color = light == RIDE_LIGHT_RED ? HUD_RED :
                             light == RIDE_LIGHT_YELLOW ? HUD_GOLD : HUD_GREEN;
            lv_obj_set_style_bg_color(view->light_countdown_bg, lv_color_hex(color), 0);
            lv_obj_set_style_text_color(view->light_countdown_label,
                                        lv_color_hex(light == RIDE_LIGHT_YELLOW ? 0x28343A : 0xFFFFFF), 0);
            view->last_light_remaining_sec = remaining;
            view->last_light_color = (int)light;
        }
        lv_obj_remove_flag(view->light_countdown_bg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(view->light_countdown_label, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(view->light_countdown_bg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(view->light_countdown_label, LV_OBJ_FLAG_HIDDEN);
        view->last_light_remaining_sec = UINT32_MAX;
        view->last_light_color = -1;
    }
    int code = status_code(state);
    if (code != view->last_status_code ||
        (code == 15 && state->overtakes != view->last_overtakes)) {
        if (code == 0) {
            lv_obj_add_flag(view->status_bg, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(view->status_label, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (code == 10) snprintf(view->status_text, sizeof(view->status_text), "%s",
                                      hazard_text_for(state->hazard_kind));
            else if (code == 15) snprintf(view->status_text, sizeof(view->status_text),
                                          "比赛·超车 %u", (unsigned)state->overtakes);
            else snprintf(view->status_text, sizeof(view->status_text), "%s", status_text_for(code));
            lv_label_set_text_static(view->status_label, view->status_text);
            uint32_t color = code == 2 || code == 4 || code == 8 || code == 9 || code == 11 ? HUD_RED :
                             code == 5 || code == 7 ? HUD_GREEN :
                             code == 10 ? 0xC48A2A : HUD_TEAL;
            lv_obj_set_style_bg_color(view->status_bg, lv_color_hex(color), 0);
            lv_obj_remove_flag(view->status_bg, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(view->status_label, LV_OBJ_FLAG_HIDDEN);
        }
        view->last_status_code = code;
    }
        view->last_overtakes = state->overtakes;
    const lv_area_t dirty_area = {.x1 = 0, .y1 = 58, .x2 = VIEW_W - 1, .y2 = VIEW_H - 1};
    (void)lv_obj_invalidate_area(view->paint, &dirty_area);
}
