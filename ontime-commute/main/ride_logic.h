#pragma once

#include "game_logic.h"

#include <stdbool.h>
#include <stdint.h>

#define RIDE_TIME_SCALE 20u
#define RIDE_LIGHT_CYCLE_MS 10500u
#define RIDE_LIGHT_GREEN_MS 4500u
#define RIDE_LIGHT_YELLOW_MS 1200u
#define RIDE_LIGHT_RED_MS 4800u
#define RIDE_LOG_MAX (GAME_DELTA_MAX - 1)
#define RIDE_LANE_COUNT 4u
#define RIDE_PLAYER_LANE_MIN 2u
#define RIDE_PLAYER_LANE_MAX 3u
#define RIDE_NPC_COUNT 3u

typedef enum {
    RIDE_MODE_ROUTE = 0,
    RIDE_MODE_ENDLESS,
    RIDE_MODE_RACE,
} ride_mode_t;

typedef struct {
    uint32_t depth_q8;
    int32_t depth_remainder;
    int32_t speed_kmh_x10;
    vehicle_t vehicle;
    uint8_t lane;
    uint16_t lane_visual_q8;
    uint16_t lane_move_from_q8;
    uint16_t lane_move_elapsed_ms;
} ride_npc_t;

typedef enum {
    RIDE_LIGHT_GREEN = 0,
    RIDE_LIGHT_YELLOW,
    RIDE_LIGHT_RED,
} ride_light_color_t;

typedef enum {
    RIDE_END_NONE = 0,
    RIDE_END_ARRIVED,
    RIDE_END_WORK_ZONE_CRASH,
    RIDE_END_TRAFFIC_CRASH,
} ride_end_reason_t;

typedef enum {
    RIDE_HAZARD_VEHICLE = 0,
    RIDE_HAZARD_WORK,
    RIDE_HAZARD_PERSON,
    RIDE_HAZARD_PUDDLE,
    RIDE_HAZARD_DEBRIS,
    RIDE_HAZARD_POTHOLE,
    RIDE_HAZARD_CROSSING_PERSON,
    RIDE_HAZARD_VEHICLE_DOOR,
} ride_hazard_kind_t;

typedef struct {
    int16_t sec;
    uint8_t reason;
} ride_log_entry_t;

typedef struct {
    vehicle_t vehicle;
    ride_mode_t mode;
    uint32_t seed;
    uint32_t rng;

    uint32_t total_m;
    uint32_t distance_left_m;
    uint32_t distance_traveled_m;
    uint32_t real_elapsed_ms;
    uint32_t penalty_sec;
    uint32_t distance_remainder;
    uint32_t movement_remainder;
    uint32_t road_scroll_q8;

    int32_t speed_kmh_x10;
    int32_t cruise_speed_kmh_x10;
    int32_t speed_limit_kmh_x10;
    int32_t accel_x10_per_sec;
    int32_t brake_x10_per_sec;
    uint32_t speed_remainder;
    int8_t lane;
    uint16_t lane_visual_q8;
    uint16_t lane_move_from_q8;
    uint16_t lane_move_elapsed_ms;
    uint16_t lane_move_duration_ms;
    int16_t lane_lean_q8;

    bool brake_down;
    bool accelerate_down;
    bool decelerate_down;
    bool traffic_follow_braking;
    bool stopped_at_light;
    bool light_stopped_once;
    bool finished;
    bool police_response;
    ride_end_reason_t end_reason;
    uint32_t speeding_ms;
    uint32_t police_cooldown_ms;
    uint16_t police_warning_ms;
    uint8_t overtakes;
    uint16_t overtake_flash_ms;
    ride_npc_t traffic[RIDE_NPC_COUNT];

    uint8_t light_count;
    uint8_t light_index;
    bool light_active;
    uint16_t light_progress;
    uint16_t light_phase_ms;
    uint32_t next_light_trigger_m;
    uint32_t light_progress_remainder;

    bool hazard_active;
    uint8_t hazard_lane;
    uint8_t hazard_kind;
    uint16_t hazard_progress;
    uint32_t hazard_elapsed_ms;
    uint32_t hazard_progress_remainder;
    bool hazard_impact_checked;
    bool hazard_collision;
    uint32_t hazard_wait_ms;
    uint32_t hazard_wait_required_ms;
    uint16_t hazard_duration_ms;

    uint16_t collision_flash_ms;
    uint16_t violation_flash_ms;
    uint8_t collisions;
    uint8_t violations;
    uint8_t perfects;
    uint8_t fines;
    uint8_t log_count;
    ride_log_entry_t log[RIDE_LOG_MAX];
} ride_state_t;

void ride_logic_init(ride_state_t *state, int vehicle, uint32_t seed);
void ride_logic_init_mode(ride_state_t *state, int vehicle, uint32_t seed, ride_mode_t mode);
uint32_t ride_logic_route_meters(int vehicle);
int32_t ride_logic_cruise_speed_x10(int vehicle);
uint32_t ride_logic_estimate_sec(int vehicle);
void ride_logic_input(ride_state_t *state, int button, bool down);
void ride_logic_throttle(ride_state_t *state, int direction, bool down);
void ride_logic_step(ride_state_t *state, uint32_t dt_ms);
ride_light_color_t ride_logic_light_color(const ride_state_t *state);
uint32_t ride_logic_light_remaining_sec(const ride_state_t *state);
uint32_t ride_logic_elapsed_sec(const ride_state_t *state);
void ride_logic_export_result(const ride_state_t *state, game_t *game);
