#pragma once

#include "game_balance.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    VEH_CAR = 0,
    VEH_BIKE = 1,
    VEH_WALK = 2,
} vehicle_t;

typedef enum {
    NODE_HOME = 0,
    NODE_XINGFU,
    NODE_GONGDI,
    NODE_XIANG,
    NODE_PARK,
    NODE_OFFICE,
} node_id_t;

typedef enum {
    EDGE_HOME_XINGFU = 0,
    EDGE_XINGFU_GONGDI,
    EDGE_GONGDI_OFFICE,
    EDGE_HOME_XIANG,
    EDGE_XIANG_OFFICE,
    EDGE_XINGFU_PARK,
    EDGE_PARK_XIANG,
    EDGE_XINGFU_OFFICE,
} edge_id_t;

typedef enum {
    GAME_EDGE_EVENT_DODGE = 1u << 0,
    GAME_EDGE_EVENT_CONSTRUCTION = 1u << 1,
    GAME_EDGE_EVENT_POLICE = 1u << 2,
} game_edge_event_t;

typedef enum {
    REASON_SEGMENT = 0,
    REASON_TRANSFER,
    REASON_CONSTRUCTION,
    REASON_LIGHT_PERFECT,
    REASON_LIGHT_LATE,
    REASON_LIGHT_RED,
    REASON_DODGE_PERFECT,
    REASON_DODGE_HIT,
    REASON_POLICE_OK,
    REASON_POLICE_FAIL,
    REASON_ACCIDENT,
} reason_id_t;

typedef enum {
    PH_MAP = 0,
    PH_DODGE,
    PH_POLICE,
    PH_LIGHT,
    PH_RESULT,
} phase_t;

typedef enum {
    CHOICE_EDGE = 0,
    CHOICE_SWITCH,
    CHOICE_BACK,
} choice_kind_t;

typedef struct {
    choice_kind_t kind;
    int edge;
} choice_t;

typedef struct {
    int16_t sec;
    uint8_t reason;
    uint8_t edge;
} delta_t;

typedef struct {
    int kind;
    int go_ms;
    int window_ms;
    int timeout_ms;
    int wave_show_ms[3];
    int wave_resolve_ms[3];
    int wave_count;
    uint8_t danger[3];
    int correct_btn;
} enc_script_t;

typedef struct {
    int delta_sec;
    int violation;
    int collision;
    int perfect;
    int fine;
    reason_id_t reason;
    bool failed;
} enc_result_t;

typedef struct {
    uint32_t seed;
    int vehicle;
    int node;
    int pending_edge;
    phase_t phase;
    bool departed;
    bool construction;
    bool police;
    bool failed;
    bool assist;
    int consec_fail;
    int elapsed_sec;
    int violations;
    int collisions;
    int perfects;
    int fines;
    int delta_count;
    uint16_t epoch;
    delta_t deltas[GAME_DELTA_MAX];
} game_t;

typedef struct {
    int time_score;
    int safety;
    int compliance;
    int flow;
    int total;
    int total_capped;
    int stars;
    int gold;
    int remain_sec;
    bool on_time;
    bool badge_ontime;
    bool badge_clean;
    bool badge_safe;
    const char *late_line;
} score_t;

void game_level_flags(uint32_t seed, bool *construction, bool *police);
int game_edge_base_min(int edge, int veh);
int game_edge_estimate_sec(uint32_t seed, int edge, int veh);
int game_edge_meters(int edge);
bool game_edge_allowed(uint32_t seed, int edge, int veh);
int game_route_estimate_sec(uint32_t seed, int veh);
int game_route_meters(uint32_t seed, int veh);
void game_dodge_lanes(uint32_t seed, int edge, uint8_t out[3]);

const char *game_vehicle_name(int veh);
const char *game_node_name(int node);
const char *game_edge_name(int edge);
const char *game_edge_route(int edge);
const char *game_reason_label(int reason);
uint8_t game_edge_events(uint32_t seed, int edge);
void game_edge_tags(uint32_t seed, int edge, int veh, char *buf, size_t n);

void game_init(game_t *g, uint32_t seed, int veh);
int game_choices(const game_t *g, choice_t *out, int max);
int game_choose_edge(game_t *g, int edge);
int game_switch_vehicle(game_t *g, int veh);

enc_script_t game_script(const game_t *g);
enc_result_t game_resolve_light(const game_t *g, int press_ms, bool pressed);
enc_result_t game_resolve_police(const game_t *g, int press_ms, bool pressed, int btn);
enc_result_t game_resolve_dodge(const game_t *g, const int lane_at[3]);
void game_commit(game_t *g, const enc_result_t *result);

void game_score(const game_t *g, score_t *out);
void game_format_clock(int elapsed_sec, char *out, size_t n);
void game_format_delta(int sec, char *out, size_t n);
void game_format_remain(int elapsed_sec, char *out, size_t n);

int game_node_x(int node);
int game_node_y(int node);
bool game_node_transfer(int node);
