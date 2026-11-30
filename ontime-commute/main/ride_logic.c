#include "ride_logic.h"

#include <string.h>

typedef struct {
    uint32_t distance_m;
    int32_t cruise_x10;
    int32_t accel_x10_per_sec;
    int32_t brake_x10_per_sec;
    uint16_t lane_move_ms;
    uint16_t hazard_min_ms;
    uint16_t hazard_max_ms;
    uint16_t hazard_duration_ms;
    uint16_t warning_m;
    uint16_t light_approach_ms;
    uint8_t light_count;
    uint8_t collision_penalty_sec;
    uint8_t red_penalty_sec;
} ride_profile_t;

static const ride_profile_t PROFILES[GAME_VEH_COUNT] = {
    [VEH_CAR] = {17500, 420, 240, 190, 320, 1900, 2600, 2500, 60, 3800, 3, 120, 120},
    [VEH_BIKE] = {10000, 240, 300, 240, 200, 1600, 2200, 2200, 30, 4000, 2, 90, 90},
    [VEH_WALK] = {2000, 48, 120, 100, 250, 2300, 3100, 3000, 12, 4200, 2, 60, 60},
};

static uint32_t rng_next(ride_state_t *s) {
    uint32_t x = s->rng;
    if (x == 0) x = 0xA341316Cu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}

static const ride_profile_t *profile_of(const ride_state_t *s) {
    if (!s || s->vehicle < 0 || s->vehicle >= GAME_VEH_COUNT) return &PROFILES[VEH_CAR];
    return &PROFILES[s->vehicle];
}

static bool mode_is_endless(const ride_state_t *s) {
    return s && s->mode != RIDE_MODE_ROUTE;
}

uint32_t ride_logic_route_meters(int vehicle) {
    if (vehicle < 0 || vehicle >= GAME_VEH_COUNT) vehicle = VEH_CAR;
    return PROFILES[vehicle].distance_m;
}

int32_t ride_logic_cruise_speed_x10(int vehicle) {
    if (vehicle < 0 || vehicle >= GAME_VEH_COUNT) vehicle = VEH_CAR;
    return PROFILES[vehicle].cruise_x10;
}

uint32_t ride_logic_estimate_sec(int vehicle) {
    if (vehicle < 0 || vehicle >= GAME_VEH_COUNT) vehicle = VEH_CAR;
    return PROFILES[vehicle].distance_m * 36u / (uint32_t)PROFILES[vehicle].cruise_x10;
}

static void add_log(ride_state_t *s, int sec, reason_id_t reason) {
    if (s->log_count >= RIDE_LOG_MAX) return;
    ride_log_entry_t *entry = &s->log[s->log_count++];
    entry->sec = (int16_t)sec;
    entry->reason = (uint8_t)reason;
}

static void add_penalty(ride_state_t *s, int sec, reason_id_t reason) {
    if (sec < 0) sec = 0;
    s->penalty_sec += (uint32_t)sec;
    add_log(s, sec, reason);
}

static uint8_t light_trigger_percent(int vehicle, int index) {
    static const uint8_t car_pct[] = {24, 56, 82};
    static const uint8_t bike_pct[] = {34, 72};
    static const uint8_t walk_pct[] = {34, 72};
    if (vehicle == VEH_CAR) return car_pct[index < 3 ? index : 2];
    if (vehicle == VEH_WALK) return walk_pct[index < 2 ? index : 1];
    return bike_pct[index < 2 ? index : 1];
}

static uint32_t light_trigger_distance(const ride_state_t *s, int index) {
    uint32_t traveled = s->total_m * light_trigger_percent(s->vehicle, index) / 100u;
    return s->total_m - traveled;
}

static uint32_t hazard_wait_next(ride_state_t *s) {
    const ride_profile_t *p = profile_of(s);
    uint32_t span = (uint32_t)p->hazard_max_ms - p->hazard_min_ms + 1u;
    return p->hazard_min_ms + (span ? rng_next(s) % span : 0u);
}

static void start_hazard(ride_state_t *s) {
    static const uint8_t car_kinds[] = {
        RIDE_HAZARD_VEHICLE, RIDE_HAZARD_WORK, RIDE_HAZARD_PUDDLE,
        RIDE_HAZARD_DEBRIS, RIDE_HAZARD_POTHOLE, RIDE_HAZARD_CROSSING_PERSON,
    };
    static const uint8_t bike_kinds[] = {
        RIDE_HAZARD_VEHICLE, RIDE_HAZARD_WORK, RIDE_HAZARD_PERSON, RIDE_HAZARD_PUDDLE,
        RIDE_HAZARD_DEBRIS, RIDE_HAZARD_POTHOLE, RIDE_HAZARD_CROSSING_PERSON,
        RIDE_HAZARD_VEHICLE_DOOR,
    };
    static const uint8_t walk_kinds[] = {
        RIDE_HAZARD_PERSON, RIDE_HAZARD_WORK, RIDE_HAZARD_PUDDLE,
        RIDE_HAZARD_DEBRIS, RIDE_HAZARD_POTHOLE, RIDE_HAZARD_CROSSING_PERSON,
    };
    s->hazard_active = true;
    s->hazard_lane = (uint8_t)(RIDE_PLAYER_LANE_MIN + rng_next(s) %
                               (RIDE_PLAYER_LANE_MAX - RIDE_PLAYER_LANE_MIN + 1u));
    s->hazard_progress = 0;
    s->hazard_elapsed_ms = 0;
    s->hazard_progress_remainder = 0;
    s->hazard_impact_checked = false;
    s->hazard_collision = false;
    s->hazard_duration_ms = profile_of(s)->hazard_duration_ms;
    const uint8_t *kinds = car_kinds;
    size_t count = sizeof(car_kinds) / sizeof(car_kinds[0]);
    if (s->vehicle == VEH_BIKE) {
        kinds = bike_kinds;
        count = sizeof(bike_kinds) / sizeof(bike_kinds[0]);
    } else if (s->vehicle == VEH_WALK) {
        kinds = walk_kinds;
        count = sizeof(walk_kinds) / sizeof(walk_kinds[0]);
    }
    s->hazard_kind = kinds[rng_next(s) % count];
}

static void register_hazard_collision(ride_state_t *s) {
    const ride_profile_t *p = profile_of(s);
    if (s->collisions < UINT8_MAX) s->collisions++;
    s->collision_flash_ms = 1000;
    bool work_zone_crash = s->hazard_kind == RIDE_HAZARD_WORK;
    add_penalty(s, p->collision_penalty_sec,
                work_zone_crash ? REASON_ACCIDENT : REASON_DODGE_HIT);
    s->speed_kmh_x10 = s->cruise_speed_kmh_x10 *
                        (s->vehicle == VEH_CAR ? 45 : s->vehicle == VEH_BIKE ? 55 : 60) / 100;
    if (work_zone_crash || (mode_is_endless(s) && s->collisions >= 3u)) {
        s->end_reason = work_zone_crash ? RIDE_END_WORK_ZONE_CRASH : RIDE_END_TRAFFIC_CRASH;
        s->police_response = true;
        s->finished = true;
        s->speed_kmh_x10 = 0;
        s->brake_down = false;
        s->accelerate_down = false;
        s->decelerate_down = false;
        s->stopped_at_light = false;
    }
}

static void finish_hazard(ride_state_t *s) {
    bool crossing = s->hazard_kind == RIDE_HAZARD_CROSSING_PERSON;
    bool hit = crossing && s->hazard_impact_checked
                   ? s->hazard_collision
                   : s->hazard_lane == (uint8_t)s->lane;
    if (hit) {
        if (!(crossing && s->hazard_impact_checked)) register_hazard_collision(s);
    } else if (s->perfects < UINT8_MAX) {
        s->perfects++;
    }
    s->hazard_active = false;
    s->hazard_progress = 0;
    s->hazard_impact_checked = false;
    s->hazard_collision = false;
    s->hazard_wait_ms = 0;
    s->hazard_wait_required_ms = hazard_wait_next(s);
}

static void finish_light(ride_state_t *s) {
    ride_light_color_t color = ride_logic_light_color(s);
    if (color == RIDE_LIGHT_RED) {
        const ride_profile_t *p = profile_of(s);
        if (s->violations < UINT8_MAX) s->violations++;
        s->violation_flash_ms = 1200;
        add_penalty(s, p->red_penalty_sec, REASON_LIGHT_RED);
    } else if (s->light_stopped_once && s->perfects < UINT8_MAX) {
        s->perfects++;
    }
    s->light_active = false;
    s->stopped_at_light = false;
    s->light_stopped_once = false;
    s->light_progress = 0;
    s->light_index++;
    if (mode_is_endless(s)) {
        s->next_light_trigger_m = s->distance_traveled_m + 3200u;
    } else if (s->light_index < s->light_count) {
        s->next_light_trigger_m = light_trigger_distance(s, s->light_index);
    } else {
        s->next_light_trigger_m = 0;
    }
}

static void start_light(ride_state_t *s) {
    s->light_active = true;
    s->light_progress = 0;
    s->light_progress_remainder = 0;
    s->light_stopped_once = false;
    // The first intersection is intentionally red so the player can learn the stop/start loop.
    if (s->light_index == 0) s->light_phase_ms = RIDE_LIGHT_GREEN_MS + RIDE_LIGHT_YELLOW_MS;
    else s->light_phase_ms = (uint16_t)(rng_next(s) % RIDE_LIGHT_CYCLE_MS);
}

static void init_traffic(ride_state_t *s) {
    static const uint16_t depth[] = {250, 470, 700};
    static const uint8_t lane[] = {3, 2, 3};
    uint32_t type_offset = rng_next(s) % GAME_VEH_COUNT;
    for (int i = 0; i < RIDE_NPC_COUNT; i++) {
        ride_npc_t *npc = &s->traffic[i];
        npc->depth_q8 = (uint32_t)depth[i] * 256u;
        npc->lane = lane[i];
        npc->vehicle = (vehicle_t)((i + type_offset) % GAME_VEH_COUNT);
        npc->lane_visual_q8 = (uint16_t)((uint16_t)lane[i] * 256u);
        npc->lane_move_from_q8 = npc->lane_visual_q8;
        int spread = s->mode == RIDE_MODE_RACE ? 45 : 38;
        int base = s->mode == RIDE_MODE_RACE ? 78 : 56;
        npc->speed_kmh_x10 = s->speed_limit_kmh_x10 *
                             (base + (int)(rng_next(s) % (uint32_t)spread)) / 100;
        if (npc->speed_kmh_x10 < 1) npc->speed_kmh_x10 = 1;
    }
}

void ride_logic_init_mode(ride_state_t *s, int vehicle, uint32_t seed, ride_mode_t mode) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    if (vehicle < 0 || vehicle >= GAME_VEH_COUNT) vehicle = VEH_CAR;
    if (mode < RIDE_MODE_ROUTE || mode > RIDE_MODE_RACE) mode = RIDE_MODE_ENDLESS;
    if (seed == 0) seed = GAME_DEFAULT_SEED;
    const ride_profile_t *p = &PROFILES[vehicle];
    s->vehicle = (vehicle_t)vehicle;
    s->mode = mode;
    s->seed = seed;
    s->rng = seed ^ 0x9E3779B9u;
    if (s->rng == 0) s->rng = 0xA341316Cu;
    s->total_m = p->distance_m;
    s->distance_left_m = mode_is_endless(s) ? 0 : p->distance_m;
    s->cruise_speed_kmh_x10 = p->cruise_x10;
    s->speed_limit_kmh_x10 = p->cruise_x10;
    s->speed_kmh_x10 = p->cruise_x10;
    s->accel_x10_per_sec = p->accel_x10_per_sec;
    s->brake_x10_per_sec = p->brake_x10_per_sec;
    s->lane = RIDE_PLAYER_LANE_MAX;
    s->lane_visual_q8 = (uint16_t)(RIDE_PLAYER_LANE_MAX * 256u);
    s->lane_move_from_q8 = s->lane_visual_q8;
    s->lane_move_duration_ms = p->lane_move_ms;
    s->light_count = p->light_count;
    s->next_light_trigger_m = mode_is_endless(s) ? 3200u : light_trigger_distance(s, 0);
    s->hazard_wait_required_ms = mode_is_endless(s) ? 800u : 1300u;
    init_traffic(s);
}

void ride_logic_init(ride_state_t *s, int vehicle, uint32_t seed) {
    ride_logic_init_mode(s, vehicle, seed, RIDE_MODE_ROUTE);
}

ride_light_color_t ride_logic_light_color(const ride_state_t *s) {
    if (!s || !s->light_active) return RIDE_LIGHT_GREEN;
    uint32_t phase = s->light_phase_ms % RIDE_LIGHT_CYCLE_MS;
    if (phase < RIDE_LIGHT_GREEN_MS) return RIDE_LIGHT_GREEN;
    phase -= RIDE_LIGHT_GREEN_MS;
    if (phase < RIDE_LIGHT_YELLOW_MS) return RIDE_LIGHT_YELLOW;
    return RIDE_LIGHT_RED;
}

uint32_t ride_logic_light_remaining_sec(const ride_state_t *s) {
    if (!s || !s->light_active) return 0;
    uint32_t phase = s->light_phase_ms % RIDE_LIGHT_CYCLE_MS;
    uint32_t remaining_ms;
    if (phase < RIDE_LIGHT_GREEN_MS) remaining_ms = RIDE_LIGHT_GREEN_MS - phase;
    else if (phase < RIDE_LIGHT_GREEN_MS + RIDE_LIGHT_YELLOW_MS)
        remaining_ms = RIDE_LIGHT_GREEN_MS + RIDE_LIGHT_YELLOW_MS - phase;
    else remaining_ms = RIDE_LIGHT_CYCLE_MS - phase;
    return (remaining_ms + 999u) / 1000u;
}

uint32_t ride_logic_elapsed_sec(const ride_state_t *s) {
    if (!s) return 0;
    return (s->real_elapsed_ms * RIDE_TIME_SCALE) / 1000u + s->penalty_sec;
}

void ride_logic_input(ride_state_t *s, int button, bool down) {
    if (!s || s->finished) return;
    if (button == BTN_LEFT || button == BTN_RIGHT) {
        if (!down) return;
        int8_t old_lane = s->lane;
        if (button == BTN_LEFT && s->lane > (int8_t)RIDE_PLAYER_LANE_MIN) s->lane--;
        if (button == BTN_RIGHT && s->lane < (int8_t)RIDE_PLAYER_LANE_MAX) s->lane++;
        if (s->lane != old_lane) {
            /* A new input can redirect an in-progress move without snapping
             * the vehicle back to the previous lane center. */
            s->lane_move_from_q8 = s->lane_visual_q8;
            s->lane_move_elapsed_ms = 0;
            s->lane_lean_q8 = 0;
        }
        return;
    }
    if (button != BTN_OK) return;
    if (!down) {
        s->brake_down = false;
        return;
    }
    if (s->stopped_at_light) {
        if (ride_logic_light_color(s) == RIDE_LIGHT_GREEN) {
            s->stopped_at_light = false;
            s->brake_down = false;
            s->light_stopped_once = true;
            s->light_progress = 900;
            s->speed_kmh_x10 = 0;
        }
        return;
    }
    s->brake_down = true;
}

void ride_logic_throttle(ride_state_t *s, int direction, bool down) {
    if (!s || s->finished) return;
    if (direction > 0) s->accelerate_down = down;
    else if (direction < 0) s->decelerate_down = down;
}

static void update_speed(ride_state_t *s, uint32_t dt_ms) {
    if (s->stopped_at_light) {
        s->speed_kmh_x10 = 0;
        s->speed_remainder = 0;
        return;
    }
    int32_t max_speed = s->speed_limit_kmh_x10 + s->speed_limit_kmh_x10 / 2;
    int32_t target = (s->brake_down || s->decelerate_down) ? 0 :
                     s->accelerate_down ? max_speed : s->cruise_speed_kmh_x10;
    int32_t difference = target - s->speed_kmh_x10;
    if (difference == 0) {
        s->speed_remainder = 0;
        return;
    }
    int32_t rate = difference < 0 ? s->brake_x10_per_sec : s->accel_x10_per_sec;
    uint64_t numerator = (uint64_t)rate * dt_ms + s->speed_remainder;
    int32_t change = (int32_t)(numerator / 1000u);
    s->speed_remainder = (uint32_t)(numerator % 1000u);
    if (change == 0) return;
    if (difference < 0) {
        if (change > -difference) change = -difference;
        s->speed_kmh_x10 -= change;
    } else {
        if (change > difference) change = difference;
        s->speed_kmh_x10 += change;
    }
}

static uint32_t isqrt_u32(uint32_t value) {
    uint32_t result = 0;
    uint32_t bit = 1u << 30;
    while (bit > value) bit >>= 2;
    while (bit != 0) {
        if (value >= result + bit) {
            value -= result + bit;
            result = (result >> 1) + bit;
        } else {
            result >>= 1;
        }
        bit >>= 2;
    }
    return result;
}

/* Ease off when catching a slower same-lane car. This models a safe following
 * distance, while lane changes still let the player overtake deliberately. */
static void update_traffic_following(ride_state_t *s, uint32_t dt_ms) {
    s->traffic_follow_braking = false;
    if (!mode_is_endless(s) || dt_ms == 0) return;

    const uint32_t player_depth_q8 = 850u * 256u;
    const uint32_t safety_gap = 32u;
    for (int i = 0; i < RIDE_NPC_COUNT; i++) {
        const ride_npc_t *npc = &s->traffic[i];
        if (npc->lane != (uint8_t)s->lane || npc->depth_q8 >= player_depth_q8 ||
            s->speed_kmh_x10 <= npc->speed_kmh_x10) continue;

        uint32_t gap = (player_depth_q8 - npc->depth_q8) >> 8;
        uint32_t usable_gap = gap > safety_gap ? gap - safety_gap : 0u;
        uint64_t safe_sq = (uint64_t)usable_gap * (uint32_t)s->brake_x10_per_sec * 3600u / 1000u;
        uint32_t safe_closing = isqrt_u32(safe_sq > UINT32_MAX ? UINT32_MAX : (uint32_t)safe_sq);
        int32_t closing = s->speed_kmh_x10 - npc->speed_kmh_x10;
        if ((uint32_t)closing <= safe_closing) continue;

        uint32_t decel = (uint32_t)s->brake_x10_per_sec * dt_ms / 1000u;
        if (decel == 0u) decel = 1u;
        int32_t target_speed = npc->speed_kmh_x10 + (int32_t)safe_closing;
        int32_t stepped_speed = s->speed_kmh_x10 - (int32_t)decel;
        s->speed_kmh_x10 = stepped_speed < target_speed ? target_speed : stepped_speed;
        if (s->speed_kmh_x10 < npc->speed_kmh_x10) s->speed_kmh_x10 = npc->speed_kmh_x10;
        s->speed_remainder = 0;
        s->traffic_follow_braking = true;
    }
}

static uint32_t effective_movement_ms(ride_state_t *s, uint32_t dt_ms) {
    if (s->stopped_at_light || s->speed_kmh_x10 <= 0 || s->cruise_speed_kmh_x10 <= 0) return 0;
    uint64_t numerator = (uint64_t)dt_ms * (uint32_t)s->speed_kmh_x10 + s->movement_remainder;
    uint32_t movement = (uint32_t)(numerator / (uint32_t)s->cruise_speed_kmh_x10);
    s->movement_remainder = (uint32_t)(numerator % (uint32_t)s->cruise_speed_kmh_x10);
    return movement;
}

static void update_lane_visual(ride_state_t *s, uint32_t dt_ms) {
    uint16_t target = (uint16_t)((uint16_t)s->lane * 256u);
    int32_t difference = (int32_t)target - s->lane_move_from_q8;
    uint32_t duration = s->lane_move_duration_ms;
    if (duration == 0u) duration = 1u;
    if (difference == 0) {
        s->lane_visual_q8 = target;
        s->lane_lean_q8 = 0;
        s->lane_move_elapsed_ms = 0;
        s->lane_move_from_q8 = target;
        return;
    }

    uint32_t elapsed = (uint32_t)s->lane_move_elapsed_ms + dt_ms;
    if (elapsed > duration) elapsed = duration;
    s->lane_move_elapsed_ms = (uint16_t)elapsed;
    uint32_t t = elapsed * 256u / duration;
    uint32_t eased = t * t * (768u - 2u * t) / 65536u;
    int32_t visual = (int32_t)s->lane_move_from_q8 + difference * (int32_t)eased / 256;
    if (visual < 0) visual = 0;
    if (visual > UINT16_MAX) visual = UINT16_MAX;
    s->lane_visual_q8 = (uint16_t)visual;

    if (elapsed >= duration) {
        s->lane_visual_q8 = target;
        s->lane_move_from_q8 = target;
        s->lane_move_elapsed_ms = 0;
        s->lane_lean_q8 = 0;
    } else {
        uint32_t lean = 4u * t * (256u - t) / 256u;
        int direction = difference < 0 ? -1 : 1;
        s->lane_lean_q8 = (int16_t)(direction * (int)(lean > 256u ? 256u : lean));
    }
}

static void update_hazard(ride_state_t *s, uint32_t movement_ms) {
    if (movement_ms == 0 || s->light_active) return;
    if (!s->hazard_active) {
        s->hazard_wait_ms += movement_ms;
        if (s->hazard_wait_ms >= s->hazard_wait_required_ms) start_hazard(s);
        return;
    }
    if (s->hazard_duration_ms == 0) s->hazard_duration_ms = 1;
    s->hazard_elapsed_ms += movement_ms;
    s->hazard_progress = (uint16_t)(s->hazard_elapsed_ms >= s->hazard_duration_ms
                                        ? 1000u
                                        : s->hazard_elapsed_ms * 1000u / s->hazard_duration_ms);
    if (s->hazard_kind == RIDE_HAZARD_CROSSING_PERSON && !s->hazard_impact_checked &&
        s->hazard_progress >= 600u) {
        s->hazard_impact_checked = true;
        s->hazard_collision = s->hazard_lane == (uint8_t)s->lane;
        if (s->hazard_collision) register_hazard_collision(s);
    }
    if (s->hazard_progress >= 1000u) finish_hazard(s);
}

static void respawn_traffic(ride_state_t *s, ride_npc_t *npc) {
    bool placed = false;
    uint8_t spawn_lane = RIDE_PLAYER_LANE_MIN;
    uint32_t spawn_depth = 100u;
    for (int attempt = 0; attempt < 24 && !placed; attempt++) {
        spawn_lane = (uint8_t)(RIDE_PLAYER_LANE_MIN + rng_next(s) % 2u);
        spawn_depth = 90u + rng_next(s) % 230u;
        placed = true;
        for (int i = 0; i < RIDE_NPC_COUNT; i++) {
            const ride_npc_t *other = &s->traffic[i];
            if (other == npc || other->lane != spawn_lane) continue;
            uint32_t other_depth = other->depth_q8 >> 8;
            uint32_t gap = other_depth > spawn_depth ? other_depth - spawn_depth
                                                      : spawn_depth - other_depth;
            if (gap < 145u) {
                placed = false;
                break;
            }
        }
    }
    if (!placed) {
        /* Keep respawns near the horizon so they cannot pop into a close pass. */
        spawn_lane = (uint8_t)(RIDE_PLAYER_LANE_MIN + rng_next(s) % 2u);
        spawn_depth = 80u;
    }
    npc->depth_q8 = spawn_depth * 256u;
    npc->lane = spawn_lane;
    npc->vehicle = (vehicle_t)(rng_next(s) % GAME_VEH_COUNT);
    npc->lane_visual_q8 = (uint16_t)((uint16_t)npc->lane * 256u);
    npc->lane_move_from_q8 = npc->lane_visual_q8;
    npc->lane_move_elapsed_ms = 0;
    int spread = s->mode == RIDE_MODE_RACE ? 45 : 38;
    int base = s->mode == RIDE_MODE_RACE ? 78 : 56;
    npc->speed_kmh_x10 = s->speed_limit_kmh_x10 *
                         (base + (int)(rng_next(s) % (uint32_t)spread)) / 100;
    if (npc->speed_kmh_x10 < 1) npc->speed_kmh_x10 = 1;
    npc->depth_remainder = 0;
}

static void traffic_change_lane(ride_npc_t *npc, uint8_t lane) {
    if (npc->lane == lane) return;
    npc->lane_move_from_q8 = npc->lane_visual_q8;
    npc->lane = lane;
    npc->lane_move_elapsed_ms = 0;
}

static void relocate_traffic_to_gap(ride_state_t *s, ride_npc_t *npc,
                                    int forbidden_lane) {
    static const uint16_t candidate_depths[] = {
        80, 160, 240, 320, 400, 480, 560, 640, 720, 800, 880,
    };
    uint8_t best_lane = RIDE_PLAYER_LANE_MIN;
    uint16_t best_depth = candidate_depths[0];
    uint32_t best_clearance = 0;
    uint32_t best_motion = UINT32_MAX;
    for (uint8_t lane = RIDE_PLAYER_LANE_MIN; lane <= RIDE_PLAYER_LANE_MAX; lane++) {
        if ((int)lane == forbidden_lane) continue;
        for (size_t d = 0; d < sizeof(candidate_depths) / sizeof(candidate_depths[0]); d++) {
            uint16_t depth = candidate_depths[d];
            if (lane == (uint8_t)s->lane && depth >= 520u) continue;
            uint32_t clearance = UINT32_MAX;
            for (int i = 0; i < RIDE_NPC_COUNT; i++) {
                const ride_npc_t *other = &s->traffic[i];
                if (other == npc || other->lane != lane) continue;
                uint32_t other_depth = other->depth_q8 >> 8;
                uint32_t gap = other_depth > depth ? other_depth - depth : depth - other_depth;
                if (gap < clearance) clearance = gap;
            }
            uint32_t motion = npc->depth_q8 > (uint32_t)depth * 256u
                                  ? npc->depth_q8 - (uint32_t)depth * 256u
                                  : (uint32_t)depth * 256u - npc->depth_q8;
            if (clearance > best_clearance ||
                (clearance == best_clearance && motion < best_motion)) {
                best_lane = lane;
                best_depth = depth;
                best_clearance = clearance;
                best_motion = motion;
            }
        }
    }
    npc->depth_q8 = (uint32_t)best_depth * 256u;
    npc->depth_remainder = 0;
    traffic_change_lane(npc, best_lane);
}

static void update_npc_lane_visual(ride_npc_t *npc, uint32_t dt_ms) {
    const uint32_t duration_ms = 260u;
    uint16_t target_q8 = (uint16_t)((uint16_t)npc->lane * 256u);
    if (npc->lane_visual_q8 == target_q8) {
        npc->lane_move_from_q8 = target_q8;
        npc->lane_move_elapsed_ms = 0;
        return;
    }
    uint32_t elapsed = (uint32_t)npc->lane_move_elapsed_ms + dt_ms;
    if (elapsed > duration_ms) elapsed = duration_ms;
    npc->lane_move_elapsed_ms = (uint16_t)elapsed;
    uint32_t t = elapsed * 256u / duration_ms;
    uint32_t eased = t * t * (768u - 2u * t) / 65536u;
    int32_t difference = (int32_t)target_q8 - npc->lane_move_from_q8;
    int32_t visual = (int32_t)npc->lane_move_from_q8 + difference * (int32_t)eased / 256;
    if (visual < 0) visual = 0;
    if (visual > UINT16_MAX) visual = UINT16_MAX;
    npc->lane_visual_q8 = (uint16_t)visual;
    if (elapsed >= duration_ms) {
        npc->lane_visual_q8 = target_q8;
        npc->lane_move_from_q8 = target_q8;
        npc->lane_move_elapsed_ms = 0;
    }
}

/* NPCs react to an active road hazard. If the only alternate lane is occupied
 * or currently contains the player, let the NPC rejoin farther up the road. */
static void avoid_hazard_traffic(ride_state_t *s) {
    if (!s->hazard_active || s->hazard_progress >= 960u) return;
    for (int i = 0; i < RIDE_NPC_COUNT; i++) {
        ride_npc_t *npc = &s->traffic[i];
        if (npc->lane != s->hazard_lane || npc->depth_q8 < 70u * 256u) continue;
        relocate_traffic_to_gap(s, npc, (int)s->hazard_lane);
    }
}

static void separate_traffic(ride_state_t *s) {
    const uint32_t min_gap_q8 = 112u * 256u;
    for (int i = 0; i < RIDE_NPC_COUNT; i++) {
        for (int j = i + 1; j < RIDE_NPC_COUNT; j++) {
            ride_npc_t *a = &s->traffic[i];
            ride_npc_t *b = &s->traffic[j];
            if (a->lane != b->lane) continue;
            uint32_t gap = a->depth_q8 > b->depth_q8 ? a->depth_q8 - b->depth_q8
                                                      : b->depth_q8 - a->depth_q8;
            if (gap >= min_gap_q8) continue;

            ride_npc_t *farther = a->depth_q8 < b->depth_q8 ? a : b;
            relocate_traffic_to_gap(s, farther, -1);
        }
    }
}

static void update_traffic(ride_state_t *s, uint32_t dt_ms) {
    if (!mode_is_endless(s) || dt_ms == 0) return;
    avoid_hazard_traffic(s);
    separate_traffic(s);
    for (int i = 0; i < RIDE_NPC_COUNT; i++) {
        ride_npc_t *npc = &s->traffic[i];
        update_npc_lane_visual(npc, dt_ms);
        int32_t relative_speed = s->speed_kmh_x10 - npc->speed_kmh_x10;
        int64_t numerator = (int64_t)relative_speed * dt_ms * 256 + npc->depth_remainder;
        int32_t delta_q8 = (int32_t)(numerator / 1800);
        npc->depth_remainder = (int32_t)(numerator % 1800);
        int64_t next = (int64_t)npc->depth_q8 + delta_q8;
        if (next < 0) next = 0;
        npc->depth_q8 = (uint32_t)next;

        if (npc->depth_q8 >= 850u * 256u && npc->lane == (uint8_t)s->lane &&
            relative_speed > 0) {
            uint8_t active_hazard_kind = s->hazard_kind;
            s->hazard_kind = RIDE_HAZARD_VEHICLE;
            register_hazard_collision(s);
            s->hazard_kind = active_hazard_kind;
            if (s->finished) return;
            respawn_traffic(s, npc);
            continue;
        }
        if (npc->depth_q8 >= 980u * 256u) {
            if (npc->lane != (uint8_t)s->lane && s->overtakes < UINT8_MAX) {
                s->overtakes++;
                s->overtake_flash_ms = 900;
            }
            respawn_traffic(s, npc);
        } else if (npc->depth_q8 < 60u * 256u) {
            /* Faster traffic has pulled away into the distance. */
            npc->depth_q8 = 120u * 256u;
            npc->depth_remainder = 0;
            if (npc->lane == (uint8_t)s->lane)
                traffic_change_lane(npc, (uint8_t)(npc->lane == RIDE_PLAYER_LANE_MIN
                                                       ? RIDE_PLAYER_LANE_MAX
                                                       : RIDE_PLAYER_LANE_MIN));
        }
    }
}

static void update_speed_police(ride_state_t *s, uint32_t dt_ms) {
    if (s->police_warning_ms > dt_ms) s->police_warning_ms -= (uint16_t)dt_ms;
    else s->police_warning_ms = 0;
    if (s->overtake_flash_ms > dt_ms) s->overtake_flash_ms -= (uint16_t)dt_ms;
    else s->overtake_flash_ms = 0;
    if (s->police_cooldown_ms > dt_ms) s->police_cooldown_ms -= dt_ms;
    else s->police_cooldown_ms = 0;

    if (!mode_is_endless(s) || s->speed_kmh_x10 <= s->speed_limit_kmh_x10 ||
        s->stopped_at_light) {
        s->speeding_ms = 0;
        return;
    }
    s->speeding_ms += dt_ms;
    if (s->speeding_ms >= 1600u && s->police_cooldown_ms == 0u) {
        s->police_warning_ms = 2400u;
        s->police_cooldown_ms = 9000u;
        s->speeding_ms = 0;
        if (s->violations < UINT8_MAX) s->violations++;
        if (s->fines < UINT8_MAX) s->fines++;
        s->violation_flash_ms = 1400u;
    }
}

static void update_light(ride_state_t *s, uint32_t dt_ms, uint32_t movement_ms) {
    if (!s->light_active) return;
    s->light_phase_ms = (uint16_t)(((uint32_t)s->light_phase_ms + dt_ms) % RIDE_LIGHT_CYCLE_MS);
    if (s->stopped_at_light) return;
    if (movement_ms > 0) {
        const ride_profile_t *p = profile_of(s);
        uint64_t numerator = (uint64_t)movement_ms * 1000u + s->light_progress_remainder;
        uint32_t change = (uint32_t)(numerator / p->light_approach_ms);
        s->light_progress_remainder = (uint32_t)(numerator % p->light_approach_ms);
        uint32_t next = (uint32_t)s->light_progress + change;
        s->light_progress = (uint16_t)(next > 1000u ? 1000u : next);
    }
    if (s->brake_down && ride_logic_light_color(s) == RIDE_LIGHT_RED &&
        s->light_progress >= 120u && s->speed_kmh_x10 <= 5) {
        s->stopped_at_light = true;
        s->light_stopped_once = true;
        s->speed_kmh_x10 = 0;
    }
    if (s->light_progress >= 1000u) finish_light(s);
}

static void update_distance_and_scroll(ride_state_t *s, uint32_t dt_ms) {
    if (s->finished || s->stopped_at_light || s->speed_kmh_x10 <= 0 ||
        (!mode_is_endless(s) && s->distance_left_m == 0)) return;
    uint64_t numerator = (uint64_t)(uint32_t)s->speed_kmh_x10 * dt_ms * RIDE_TIME_SCALE +
                         s->distance_remainder;
    uint32_t delta_m = (uint32_t)(numerator / 36000u);
    s->distance_remainder = (uint32_t)(numerator % 36000u);
    if (!mode_is_endless(s) && delta_m >= s->distance_left_m) {
        s->distance_traveled_m += s->distance_left_m;
        s->distance_left_m = 0;
        s->finished = true;
        s->end_reason = RIDE_END_ARRIVED;
        s->speed_kmh_x10 = 0;
        s->hazard_active = false;
        s->light_active = false;
        return;
    }
    s->distance_traveled_m += delta_m;
    if (!mode_is_endless(s)) s->distance_left_m -= delta_m;
    uint64_t scroll = (uint64_t)dt_ms * (uint32_t)s->speed_kmh_x10 * 256u;
    scroll /= (uint32_t)s->cruise_speed_kmh_x10 * 20u;
    s->road_scroll_q8 += (uint32_t)scroll;
}

void ride_logic_step(ride_state_t *s, uint32_t dt_ms) {
    if (!s || s->finished || dt_ms == 0) return;
    s->real_elapsed_ms += dt_ms;
    if (s->collision_flash_ms > dt_ms) s->collision_flash_ms -= (uint16_t)dt_ms;
    else s->collision_flash_ms = 0;
    if (s->violation_flash_ms > dt_ms) s->violation_flash_ms -= (uint16_t)dt_ms;
    else s->violation_flash_ms = 0;

    update_speed(s, dt_ms);
    update_lane_visual(s, dt_ms);
    update_traffic_following(s, dt_ms);
    uint32_t movement_ms = effective_movement_ms(s, dt_ms);
    update_speed_police(s, dt_ms);
    update_traffic(s, dt_ms);
    if (s->finished) return;

    bool light_due = mode_is_endless(s)
                         ? s->distance_traveled_m >= s->next_light_trigger_m
                         : s->light_index < s->light_count &&
                               s->distance_left_m <= s->next_light_trigger_m;
    if (!s->light_active && light_due && !s->hazard_active) {
        start_light(s);
    }

    if (s->light_active) update_light(s, dt_ms, movement_ms);
    else update_hazard(s, movement_ms);
    if (s->finished) return;
    update_distance_and_scroll(s, dt_ms);
}

void ride_logic_export_result(const ride_state_t *s, game_t *g) {
    if (!s || !g) return;
    game_init(g, s->seed, s->vehicle);
    g->vehicle = s->vehicle;
    g->phase = PH_RESULT;
    g->node = NODE_OFFICE;
    g->departed = true;
    g->failed = s->end_reason == RIDE_END_WORK_ZONE_CRASH;
    g->elapsed_sec = (int)ride_logic_elapsed_sec(s);
    g->collisions = s->collisions;
    g->violations = s->violations;
    g->perfects = s->perfects;
    g->fines = s->fines;
    g->delta_count = 0;

    uint32_t base_sec = (s->real_elapsed_ms * RIDE_TIME_SCALE) / 1000u;
    if (base_sec > INT16_MAX) base_sec = INT16_MAX;
    g->deltas[g->delta_count++] = (delta_t){(int16_t)base_sec, REASON_SEGMENT, 0xFF};
    for (int i = 0; i < s->log_count && g->delta_count < GAME_DELTA_MAX; i++) {
        const ride_log_entry_t *entry = &s->log[i];
        g->deltas[g->delta_count++] = (delta_t){entry->sec, entry->reason, 0xFF};
    }
}
