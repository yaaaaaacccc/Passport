#include "ride_logic.h"

#include <stdio.h>
#include <string.h>

static int g_fails;

static void expect(int condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "FAIL %s\n", message);
        g_fails++;
    }
}

static void test_profiles_and_motion(void) {
    ride_state_t s;
    ride_logic_init(&s, VEH_CAR, GAME_DEFAULT_SEED);
    expect(s.total_m == 17500u && s.distance_left_m == 17500u, "car route is 17.5km");
    expect(s.speed_kmh_x10 == 420, "car starts at 42km/h");
    ride_logic_step(&s, 1000);
    expect(s.real_elapsed_ms == 1000u, "real frame time accumulates");
    expect(ride_logic_elapsed_sec(&s) == 20u, "game clock runs at 20x");
    expect(s.distance_left_m == 17266u || s.distance_left_m == 17267u,
           "car distance uses speed and 20x scale");

    ride_logic_init(&s, VEH_BIKE, GAME_DEFAULT_SEED);
    expect(s.total_m == 10000u && s.speed_kmh_x10 == 240, "e-bike profile");
    ride_logic_init(&s, VEH_WALK, GAME_DEFAULT_SEED);
    expect(s.total_m == 2000u && s.speed_kmh_x10 == 48, "walking profile");
}

static void test_controls_and_hazard(void) {
    ride_state_t s;
    ride_logic_init(&s, VEH_CAR, GAME_DEFAULT_SEED);
    expect(s.lane == RIDE_PLAYER_LANE_MAX && s.lane_visual_q8 == 768,
           "starts in the outer lane of the two same-direction lanes");
    ride_logic_input(&s, BTN_LEFT, true);
    expect(s.lane == RIDE_PLAYER_LANE_MIN, "left changes to the passing lane");
    ride_logic_input(&s, BTN_LEFT, true);
    expect(s.lane == RIDE_PLAYER_LANE_MIN, "cannot cross the center double-yellow line");
    ride_logic_input(&s, BTN_RIGHT, true);
    expect(s.lane == RIDE_PLAYER_LANE_MAX, "right returns to the outside lane");
    ride_logic_input(&s, BTN_RIGHT, true);
    expect(s.lane == RIDE_PLAYER_LANE_MAX, "right clamps at the curb-side lane");

    ride_logic_input(&s, BTN_OK, true);
    ride_logic_step(&s, 1000);
    expect(s.speed_kmh_x10 == 230, "holding confirm brakes using the car profile");
    ride_logic_input(&s, BTN_OK, false);
    ride_logic_step(&s, 1000);
    expect(s.speed_kmh_x10 == s.cruise_speed_kmh_x10, "releasing confirm restores cruising speed");

    s.hazard_active = true;
    s.hazard_lane = (uint8_t)s.lane;
    s.hazard_progress = 990;
    s.hazard_elapsed_ms = s.hazard_duration_ms * 99u / 100u;
    s.speed_kmh_x10 = s.cruise_speed_kmh_x10;
    ride_logic_step(&s, 100);
    expect(s.collisions == 1, "obstacle in player's lane collides on pass");
    expect(s.penalty_sec == 120u, "car collision adds two game minutes");
    expect(s.collision_flash_ms > 0, "collision starts a visible feedback flash");
}

static void test_signal_and_arrival(void) {
    ride_state_t s;
    ride_logic_init(&s, VEH_WALK, GAME_DEFAULT_SEED);
    s.light_active = true;
    s.light_progress = 300;
    s.light_phase_ms = RIDE_LIGHT_GREEN_MS + RIDE_LIGHT_YELLOW_MS;
    expect(ride_logic_light_color(&s) == RIDE_LIGHT_RED, "first red phase is visible");
    s.speed_kmh_x10 = 1;
    ride_logic_input(&s, BTN_OK, true);
    ride_logic_step(&s, 100);
    expect(s.stopped_at_light, "braking to a stop in the red approach zone parks the player");
    expect(s.speed_kmh_x10 == 0, "stopped-at-light speed is zero");
    ride_logic_input(&s, BTN_OK, false);
    ride_logic_step(&s, RIDE_LIGHT_RED_MS + 1000u);
    expect(ride_logic_light_color(&s) == RIDE_LIGHT_GREEN, "signal cycles while distance is frozen");
    ride_logic_input(&s, BTN_OK, true);
    expect(!s.stopped_at_light && s.light_stopped_once, "confirm starts only after green");
    ride_logic_input(&s, BTN_OK, false);
    ride_logic_step(&s, 500);
    expect(!s.light_active, "player passes the signal after green start");
    expect(s.perfects > 0, "clean green-light departure is credited");

    ride_logic_init(&s, VEH_CAR, GAME_DEFAULT_SEED);
    s.distance_left_m = 1;
    ride_logic_step(&s, 100);
    expect(s.finished && s.distance_left_m == 0, "distance zero completes the ride");
    game_t result;
    ride_logic_export_result(&s, &result);
    expect(result.phase == PH_RESULT && result.node == NODE_OFFICE, "arrival exports to the existing result screen");
    expect(result.elapsed_sec == (int)ride_logic_elapsed_sec(&s), "result clock matches ride state");
}

static void test_lane_spawn_and_light_countdown(void) {
    static const vehicle_t vehicles[] = {VEH_CAR, VEH_BIKE, VEH_WALK};
    for (size_t i = 0; i < sizeof(vehicles) / sizeof(vehicles[0]); i++) {
        ride_state_t s;
        ride_logic_init(&s, vehicles[i], GAME_DEFAULT_SEED);
        s.hazard_wait_ms = s.hazard_wait_required_ms;
        ride_logic_step(&s, 1);
        expect(s.hazard_active && s.hazard_lane >= RIDE_PLAYER_LANE_MIN &&
               s.hazard_lane <= RIDE_PLAYER_LANE_MAX,
               "spawned obstacle stays in the player's direction for each vehicle");
    }

    ride_state_t s;
    ride_logic_init(&s, VEH_CAR, GAME_DEFAULT_SEED);
    s.light_active = true;
    s.light_phase_ms = 0;
    expect(ride_logic_light_remaining_sec(&s) == 5u, "green countdown rounds up");
    s.light_phase_ms = RIDE_LIGHT_GREEN_MS - 1u;
    expect(ride_logic_light_remaining_sec(&s) == 1u, "last green second remains visible");
    s.light_phase_ms = RIDE_LIGHT_GREEN_MS;
    expect(ride_logic_light_remaining_sec(&s) == 2u, "yellow countdown rounds up");
    s.light_phase_ms = RIDE_LIGHT_GREEN_MS + RIDE_LIGHT_YELLOW_MS - 1u;
    expect(ride_logic_light_remaining_sec(&s) == 1u, "last yellow second remains visible");
    s.light_phase_ms = RIDE_LIGHT_GREEN_MS + RIDE_LIGHT_YELLOW_MS;
    expect(ride_logic_light_remaining_sec(&s) == 5u, "red countdown begins at five seconds");
    s.light_phase_ms = RIDE_LIGHT_CYCLE_MS - 1u;
    expect(ride_logic_light_remaining_sec(&s) == 1u, "last red second remains visible");
    s.light_active = false;
    expect(ride_logic_light_remaining_sec(&s) == 0u, "inactive signal has no countdown");
}

static void vehicle_expect(int condition, vehicle_t vehicle, const char *detail) {
    char message[128];
    snprintf(message, sizeof(message), "%s: %s", game_vehicle_name(vehicle), detail);
    expect(condition, message);
}

static void test_collision_rules_by_vehicle(void) {
    static const struct {
        vehicle_t vehicle;
        uint8_t penalty_sec;
        int slow_percent;
    } cases[] = {
        {VEH_CAR, 120, 45},
        {VEH_BIKE, 90, 55},
        {VEH_WALK, 60, 60},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        ride_state_t s;
        const vehicle_t vehicle = cases[i].vehicle;
        ride_logic_init(&s, vehicle, GAME_DEFAULT_SEED);
        s.hazard_active = true;
        s.hazard_lane = (uint8_t)s.lane;
        s.hazard_duration_ms = 100;
        s.speed_kmh_x10 = s.cruise_speed_kmh_x10;
        ride_logic_step(&s, 100);

        vehicle_expect(s.collisions == 1, vehicle, "same-lane obstacle is detected on pass");
        vehicle_expect(s.penalty_sec == cases[i].penalty_sec, vehicle, "collision time penalty matches profile");
        vehicle_expect(s.speed_kmh_x10 == s.cruise_speed_kmh_x10 * cases[i].slow_percent / 100,
                       vehicle, "collision slowdown matches profile");
        vehicle_expect(s.collision_flash_ms > 0, vehicle, "collision feedback flash is raised");

        ride_logic_init(&s, vehicle, GAME_DEFAULT_SEED);
        s.hazard_active = true;
        s.hazard_lane = (uint8_t)RIDE_PLAYER_LANE_MIN;
        s.hazard_duration_ms = 100;
        ride_logic_step(&s, 100);
        vehicle_expect(s.collisions == 0 && s.penalty_sec == 0,
                       vehicle, "changing lane avoids the obstacle");
        vehicle_expect(s.perfects == 1, vehicle, "clean avoidance is credited");
    }
}

static void test_signal_rules_by_vehicle(void) {
    static const struct {
        vehicle_t vehicle;
        uint8_t red_penalty_sec;
    } cases[] = {
        {VEH_CAR, 120},
        {VEH_BIKE, 90},
        {VEH_WALK, 60},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        ride_state_t s;
        const vehicle_t vehicle = cases[i].vehicle;
        ride_logic_init(&s, vehicle, GAME_DEFAULT_SEED);
        s.light_active = true;
        s.light_progress = 300;
        s.light_phase_ms = RIDE_LIGHT_GREEN_MS + RIDE_LIGHT_YELLOW_MS;
        s.speed_kmh_x10 = 1;
        s.brake_down = true;
        uint32_t distance_before_stop = s.distance_left_m;
        ride_logic_step(&s, 100);
        vehicle_expect(s.stopped_at_light && s.speed_kmh_x10 == 0,
                       vehicle, "braking in the red approach zone stops the player");
        vehicle_expect(s.distance_left_m == distance_before_stop && s.violations == 0,
                       vehicle, "red-light stop freezes distance without a violation");

        ride_logic_input(&s, BTN_OK, false);
        ride_logic_step(&s, 5200);
        vehicle_expect(ride_logic_light_color(&s) == RIDE_LIGHT_GREEN,
                       vehicle, "waiting advances the stopped signal to green");
        ride_logic_input(&s, BTN_OK, true);
        vehicle_expect(!s.stopped_at_light && s.light_stopped_once,
                       vehicle, "confirm resumes only after green");
        ride_logic_input(&s, BTN_OK, false);
        s.speed_kmh_x10 = s.cruise_speed_kmh_x10;
        ride_logic_step(&s, 500);
        vehicle_expect(!s.light_active && s.violations == 0 && s.perfects == 1,
                       vehicle, "clean green-light restart passes without a violation");

        ride_logic_init(&s, vehicle, GAME_DEFAULT_SEED);
        s.light_active = true;
        s.light_progress = 990;
        s.light_phase_ms = 0;
        s.speed_kmh_x10 = s.cruise_speed_kmh_x10;
        ride_logic_step(&s, 100);
        vehicle_expect(!s.light_active && s.violations == 0 && s.penalty_sec == 0,
                       vehicle, "crossing on green is legal");

        ride_logic_init(&s, vehicle, GAME_DEFAULT_SEED);
        s.light_active = true;
        s.light_progress = 990;
        s.light_phase_ms = RIDE_LIGHT_GREEN_MS + 100;
        s.speed_kmh_x10 = s.cruise_speed_kmh_x10;
        ride_logic_step(&s, 100);
        vehicle_expect(!s.light_active && s.violations == 0 && s.penalty_sec == 0,
                       vehicle, "yellow crossing is not treated as a red-light violation");

        ride_logic_init(&s, vehicle, GAME_DEFAULT_SEED);
        s.light_active = true;
        s.light_progress = 990;
        s.light_phase_ms = RIDE_LIGHT_GREEN_MS + RIDE_LIGHT_YELLOW_MS + 2000;
        s.speed_kmh_x10 = s.cruise_speed_kmh_x10;
        ride_logic_step(&s, 100);
        vehicle_expect(!s.light_active && s.violations == 1,
                       vehicle, "crossing on red raises exactly one violation");
        vehicle_expect(s.penalty_sec == cases[i].red_penalty_sec && s.violation_flash_ms > 0,
                       vehicle, "red-light penalty and feedback match profile");
    }
}

static void test_random_event_selection(void) {
    static const bool expected[GAME_VEH_COUNT][RIDE_HAZARD_VEHICLE_DOOR + 1] = {
        [VEH_CAR] = {true, true, false, true, true, true, true, false},
        [VEH_BIKE] = {true, true, true, true, true, true, true, true},
        [VEH_WALK] = {false, true, true, true, true, true, true, false},
    };
    bool seen[GAME_VEH_COUNT][RIDE_HAZARD_VEHICLE_DOOR + 1] = {{false}};

    for (int vehicle = 0; vehicle < GAME_VEH_COUNT; vehicle++) {
        for (uint32_t seed = 1; seed <= 256; seed++) {
            ride_state_t s;
            ride_logic_init(&s, vehicle, seed);
            s.hazard_wait_ms = s.hazard_wait_required_ms;
            ride_logic_step(&s, 1);
            expect(s.hazard_active, "seeded event appears after its wait interval");
            expect(s.hazard_kind <= RIDE_HAZARD_VEHICLE_DOOR, "event kind stays in enum range");
            if (s.hazard_kind <= RIDE_HAZARD_VEHICLE_DOOR)
                seen[vehicle][s.hazard_kind] = true;
        }
        for (int kind = 0; kind <= RIDE_HAZARD_VEHICLE_DOOR; kind++) {
            vehicle_expect(seen[vehicle][kind] == expected[vehicle][kind], (vehicle_t)vehicle,
                           "seed sweep covers exactly this vehicle's configured event pool");
        }
    }
}

static void test_crossing_person_impact_window(void) {
    static const vehicle_t vehicles[] = {VEH_CAR, VEH_BIKE, VEH_WALK};
    static const uint8_t penalties[] = {120, 90, 60};

    for (size_t i = 0; i < sizeof(vehicles) / sizeof(vehicles[0]); i++) {
        ride_state_t s;
        ride_logic_init(&s, vehicles[i], GAME_DEFAULT_SEED);
        s.hazard_active = true;
        s.hazard_kind = RIDE_HAZARD_CROSSING_PERSON;
        s.hazard_lane = (uint8_t)s.lane;
        s.hazard_duration_ms = 1000;
        s.hazard_elapsed_ms = 500;
        s.hazard_progress = 500;
        ride_logic_step(&s, 200);
        vehicle_expect(s.hazard_impact_checked && s.hazard_collision && s.collisions == 1,
                       vehicles[i], "same-lane crossing is resolved at the encounter point");
        vehicle_expect(s.penalty_sec == penalties[i], vehicles[i],
                       "crossing collision uses the vehicle profile penalty");

        s.hazard_elapsed_ms = s.hazard_duration_ms;
        ride_logic_step(&s, 100);
        vehicle_expect(!s.hazard_active && s.collisions == 1, vehicles[i],
                       "crossing collision is counted only once when the event exits");

        ride_logic_init(&s, vehicles[i], GAME_DEFAULT_SEED);
        s.hazard_active = true;
        s.hazard_kind = RIDE_HAZARD_CROSSING_PERSON;
        s.hazard_lane = RIDE_PLAYER_LANE_MIN;
        s.hazard_duration_ms = 1000;
        s.hazard_elapsed_ms = 500;
        s.hazard_progress = 500;
        ride_logic_step(&s, 200);
        vehicle_expect(s.hazard_impact_checked && !s.hazard_collision && s.collisions == 0,
                       vehicles[i], "lane change avoids the crossing impact window");
        s.lane = (int8_t)RIDE_PLAYER_LANE_MIN;
        s.hazard_elapsed_ms = s.hazard_duration_ms;
        ride_logic_step(&s, 100);
        vehicle_expect(!s.hazard_active && s.collisions == 0 && s.perfects == 1,
                       vehicles[i], "safe crossing remains safe after the pedestrian passes");
    }
}

static void test_work_zone_crash_ends_all_vehicle_runs(void) {
    static const vehicle_t vehicles[] = {VEH_CAR, VEH_BIKE, VEH_WALK};
    static const uint8_t penalties[] = {120, 90, 60};

    for (size_t i = 0; i < sizeof(vehicles) / sizeof(vehicles[0]); i++) {
        ride_state_t s;
        ride_logic_init(&s, vehicles[i], GAME_DEFAULT_SEED);
        s.hazard_active = true;
        s.hazard_kind = RIDE_HAZARD_WORK;
        s.hazard_lane = (uint8_t)s.lane;
        s.hazard_duration_ms = 100;
        s.speed_kmh_x10 = s.cruise_speed_kmh_x10;
        uint32_t distance_before = s.distance_left_m;
        ride_logic_step(&s, 100);

        vehicle_expect(s.finished && s.end_reason == RIDE_END_WORK_ZONE_CRASH,
                       vehicles[i], "hitting roadwork barricade ends the run immediately");
        vehicle_expect(s.police_response && s.speed_kmh_x10 == 0,
                       vehicles[i], "police response starts and vehicle stops after crash");
        vehicle_expect(s.collisions == 1 && s.penalty_sec == penalties[i],
                       vehicles[i], "crash is recorded once with vehicle-specific penalty");
        vehicle_expect(s.distance_left_m == distance_before,
                       vehicles[i], "distance no longer advances after fatal roadwork collision");

        game_t result;
        score_t score;
        ride_logic_export_result(&s, &result);
        game_score(&result, &score);
        vehicle_expect(result.failed && !score.on_time && score.gold == 0 && score.stars == 0,
                       vehicles[i], "accident result cannot be scored as a successful commute");
        vehicle_expect(score.late_line && strstr(score.late_line, "警察") != NULL,
                       vehicles[i], "accident settlement explains police response");

        ride_logic_init(&s, vehicles[i], GAME_DEFAULT_SEED);
        s.hazard_active = true;
        s.hazard_kind = RIDE_HAZARD_WORK;
        s.hazard_lane = RIDE_PLAYER_LANE_MIN;
        s.hazard_duration_ms = 100;
        ride_logic_step(&s, 100);
        vehicle_expect(!s.finished && !s.police_response && s.collisions == 0,
                       vehicles[i], "changing lane safely avoids roadwork and police response");
    }
}

int main(void) {
    test_profiles_and_motion();
    test_controls_and_hazard();
    test_signal_and_arrival();
    test_lane_spawn_and_light_countdown();
    test_collision_rules_by_vehicle();
    test_signal_rules_by_vehicle();
    test_random_event_selection();
    test_crossing_person_impact_window();
    test_work_zone_crash_ends_all_vehicle_runs();
    if (g_fails) {
        fprintf(stderr, "%d ride logic checks failed\n", g_fails);
        return 1;
    }
    puts("ride logic ok");
    return 0;
}
