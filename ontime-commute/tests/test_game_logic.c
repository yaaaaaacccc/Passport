#include "game_logic.h"

#include <stdio.h>
#include <string.h>

static int g_fails;

static void expect(int cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "FAIL %s\n", msg);
        g_fails++;
    }
}

static void dodge_plan(const uint8_t danger[3], int lane_at[3]) {
    int lane = 1;
    for (int w = 0; w < 3; w++) {
        if (lane == (int)danger[w]) lane += (lane == 0) ? 1 : -1;
        lane_at[w] = lane;
    }
}

static void play_dodge(game_t *g) {
    enc_script_t s = game_script(g);
    int lanes[3];
    dodge_plan(s.danger, lanes);
    enc_result_t r = game_resolve_dodge(g, lanes);
    expect(!r.failed, "dodge plan should be clean");
    game_commit(g, &r);
}

static void play_light_perfect(game_t *g) {
    enc_script_t s = game_script(g);
    enc_result_t r = game_resolve_light(g, s.go_ms, true);
    expect(r.perfect == 1, "light perfect");
    game_commit(g, &r);
}

static void play_police_ok(game_t *g) {
    enc_result_t r = game_resolve_police(g, 200, true, BTN_LEFT);
    expect(!r.failed, "police slow down");
    game_commit(g, &r);
}

static void drain(game_t *g) {
    int guard = 0;
    while (g->phase != PH_MAP && g->phase != PH_RESULT && guard++ < 8) {
        if (g->phase == PH_DODGE) play_dodge(g);
        else if (g->phase == PH_LIGHT) play_light_perfect(g);
        else if (g->phase == PH_POLICE) play_police_ok(g);
        else break;
    }
}

static int sum_deltas(const game_t *g) {
    int s = 0;
    for (int i = 0; i < g->delta_count; i++) s += g->deltas[i].sec;
    return s;
}

static void run_route(int veh, const int *edges, int nedge, score_t *score, game_t *out) {
    game_t g;
    game_init(&g, GAME_DEFAULT_SEED, veh);
    for (int i = 0; i < nedge; i++) {
        expect(g.phase == PH_MAP, "back on map before next edge");
        expect(game_choose_edge(&g, edges[i]) == 0, "edge accepted");
        drain(&g);
    }
    expect(g.phase == PH_RESULT, "reached result");
    expect(g.node == NODE_OFFICE, "at office");
    expect(sum_deltas(&g) == g.elapsed_sec, "clock is sum of deltas");
    game_score(&g, score);
    if (out) *out = g;
}

static int reachable(uint32_t seed) {
    typedef struct { int node, veh; } st;
    int seen[GAME_NODE_COUNT][GAME_VEH_COUNT] = {0};
    st q[64];
    int qh = 0, qt = 0;
    for (int v = 0; v < GAME_VEH_COUNT; v++) {
        q[qt++] = (st){NODE_HOME, v};
        seen[NODE_HOME][v] = 1;
    }
    int office = 0;
    while (qh < qt) {
        st cur = q[qh++];
        if (cur.node == NODE_OFFICE) {
            office++;
            continue;
        }
        game_t g;
        game_init(&g, seed, cur.veh);
        g.node = cur.node;
        g.departed = cur.node != NODE_HOME;
        g.phase = PH_MAP;
        choice_t ch[8];
        int n = game_choices(&g, ch, 8);
        for (int i = 0; i < n; i++) {
            int nv = cur.veh;
            int nn = cur.node;
            if (ch[i].kind == CHOICE_EDGE) {
                if (!game_edge_allowed(seed, ch[i].edge, cur.veh)) continue;
                nn = (ch[i].edge == EDGE_HOME_XINGFU) ? NODE_XINGFU :
                     (ch[i].edge == EDGE_XINGFU_GONGDI) ? NODE_GONGDI :
                     (ch[i].edge == EDGE_GONGDI_OFFICE) ? NODE_OFFICE :
                     (ch[i].edge == EDGE_HOME_XIANG) ? NODE_XIANG :
                     (ch[i].edge == EDGE_XIANG_OFFICE) ? NODE_OFFICE :
                     (ch[i].edge == EDGE_XINGFU_PARK) ? NODE_PARK :
                     (ch[i].edge == EDGE_PARK_XIANG) ? NODE_XIANG :
                     (ch[i].edge == EDGE_XINGFU_OFFICE) ? NODE_OFFICE : -1;
            } else if (ch[i].kind == CHOICE_SWITCH) {
                for (int v = 0; v < GAME_VEH_COUNT; v++) {
                    if (v == cur.veh) continue;
                    if (!seen[cur.node][v]) {
                        seen[cur.node][v] = 1;
                        q[qt++] = (st){cur.node, v};
                    }
                }
                continue;
            } else {
                continue;
            }
            if (nn < 0) continue;
            if (!seen[nn][nv]) {
                seen[nn][nv] = 1;
                q[qt++] = (st){nn, nv};
            }
        }
    }
    return office;
}

int main(void) {
    bool construction = false, police = false;
    game_level_flags(GAME_DEFAULT_SEED, &construction, &police);
    expect(construction, "seed has full construction");
    expect(police, "seed has police");
    expect((game_edge_events(GAME_DEFAULT_SEED, EDGE_HOME_XINGFU) &
            (GAME_EDGE_EVENT_DODGE | GAME_EDGE_EVENT_POLICE)) ==
               (GAME_EDGE_EVENT_DODGE | GAME_EDGE_EVENT_POLICE),
           "home to junction exposes dodge and police events");
    expect(game_edge_events(GAME_DEFAULT_SEED, EDGE_XINGFU_GONGDI) & GAME_EDGE_EVENT_CONSTRUCTION,
           "worksite edge exposes construction event");
    expect(game_edge_events(GAME_DEFAULT_SEED, -1) == 0, "invalid edge has no events");

    int car_est = game_route_estimate_sec(GAME_DEFAULT_SEED, VEH_CAR);
    int bike_est = game_route_estimate_sec(GAME_DEFAULT_SEED, VEH_BIKE);
    int walk_est = game_route_estimate_sec(GAME_DEFAULT_SEED, VEH_WALK);
    expect(game_edge_meters(EDGE_HOME_XINGFU) + game_edge_meters(EDGE_XINGFU_GONGDI) +
               game_edge_meters(EDGE_GONGDI_OFFICE) == 10000,
           "main road is 10 km");
    expect(game_edge_meters(EDGE_HOME_XIANG) + game_edge_meters(EDGE_XIANG_OFFICE) == 6400,
           "shortcut is 6.4 km");
    expect(game_route_meters(GAME_DEFAULT_SEED, VEH_BIKE) == 10000, "bike route 10 km");
    expect(game_route_meters(GAME_DEFAULT_SEED, VEH_WALK) == 6400, "walk route 6.4 km");
    expect(game_route_meters(GAME_DEFAULT_SEED, VEH_CAR) == 10100, "car detour about 10 km");
    expect(car_est == 22 * 60, "car estimate 22 min");
    expect(bike_est == 23 * 60, "bike estimate 23 min");
    expect(walk_est == 24 * 60, "walk estimate 24 min");
    expect(car_est != bike_est && bike_est != walk_est, "estimates differ");
    expect(!game_edge_allowed(GAME_DEFAULT_SEED, EDGE_XINGFU_GONGDI, VEH_CAR), "car blocked by works");
    expect(!game_edge_allowed(GAME_DEFAULT_SEED, EDGE_HOME_XIANG, VEH_CAR), "car cannot take alley");
    expect(!game_edge_allowed(GAME_DEFAULT_SEED, EDGE_HOME_XINGFU, VEH_WALK), "walk cannot take main");
    expect(game_edge_estimate_sec(GAME_DEFAULT_SEED, EDGE_XINGFU_GONGDI, VEH_BIKE) == 11 * 60,
           "bike pays 2 min for works");

    const int car_edges[] = {EDGE_HOME_XINGFU, EDGE_XINGFU_OFFICE};
    const int bike_edges[] = {EDGE_HOME_XINGFU, EDGE_XINGFU_GONGDI, EDGE_GONGDI_OFFICE};
    const int walk_edges[] = {EDGE_HOME_XIANG, EDGE_XIANG_OFFICE};
    score_t cs, bs, ws;
    game_t cg, bg, wg;
    run_route(VEH_CAR, car_edges, 2, &cs, &cg);
    run_route(VEH_BIKE, bike_edges, 3, &bs, &bg);
    run_route(VEH_WALK, walk_edges, 2, &ws, &wg);
    expect(cs.on_time && cs.stars == 3, "car perfect is 3 stars");
    expect(bs.on_time && bs.stars == 3, "bike perfect is 3 stars");
    expect(ws.on_time && ws.stars == 3, "walk perfect is 3 stars");
    expect(cs.badge_ontime && cs.badge_clean && cs.badge_safe, "car badges");
    expect(cg.elapsed_sec != bg.elapsed_sec && bg.elapsed_sec != wg.elapsed_sec, "times differ");

    game_t late;
    game_init(&late, GAME_DEFAULT_SEED, VEH_WALK);
    expect(game_choose_edge(&late, EDGE_HOME_XIANG) == 0, "late alley");
    enc_script_t ds = game_script(&late);
    int bad[3] = {ds.danger[0], ds.danger[1], ds.danger[2]};
    enc_result_t hit = game_resolve_dodge(&late, bad);
    expect(hit.failed && hit.collision == 3, "three hits");
    game_commit(&late, &hit);
    expect(late.phase == PH_LIGHT, "light after dodge");
    enc_result_t slow = game_resolve_light(&late, 99999, true);
    expect(slow.failed && slow.reason == REASON_LIGHT_LATE, "late light");
    game_commit(&late, &slow);
    expect(game_choose_edge(&late, EDGE_XIANG_OFFICE) == 0, "bridge");
    ds = game_script(&late);
    int bad2[3] = {ds.danger[0], ds.danger[1], ds.danger[2]};
    hit = game_resolve_dodge(&late, bad2);
    game_commit(&late, &hit);
    expect(late.phase == PH_RESULT, "late still settles");
    expect(late.elapsed_sec > GAME_BUDGET_SEC, "actually late");
    score_t ls;
    game_score(&late, &ls);
    expect(!ls.on_time && ls.stars == 0, "no stars when late");
    expect(ls.gold >= 0 && ls.gold == 20 + 3 * late.perfects - late.fines, "late gold");
    expect(ls.late_line && ls.late_line[0], "late reason exists");
    expect(strstr(ls.late_line, "示例") == NULL, "late line has no placeholder word");
    expect(sum_deltas(&late) == late.elapsed_sec, "late clock sums");

    game_t assist;
    game_init(&assist, GAME_DEFAULT_SEED, VEH_WALK);
    game_choose_edge(&assist, EDGE_HOME_XIANG);
    play_dodge(&assist);
    enc_result_t red = game_resolve_light(&assist, 0, true);
    expect(red.reason == REASON_LIGHT_RED, "early is red light");
    game_commit(&assist, &red);
    game_choose_edge(&assist, EDGE_XIANG_OFFICE);
    enc_script_t before = game_script(&assist);
    int miss[3] = {before.danger[0], before.danger[1], before.danger[2]};
    enc_result_t miss_r = game_resolve_dodge(&assist, miss);
    game_commit(&assist, &miss_r);
    expect(assist.assist, "assist after two failures");
    expect(assist.phase == PH_RESULT, "assist run still ends");
    assist.phase = PH_LIGHT;
    enc_script_t wide = game_script(&assist);
    expect(wide.window_ms == GAME_LIGHT_WINDOW_MS * GAME_ASSIST_NUM / GAME_ASSIST_DEN,
           "window widened 20 percent");

    game_t sw;
    game_init(&sw, GAME_DEFAULT_SEED, VEH_CAR);
    expect(game_choose_edge(&sw, EDGE_HOME_XINGFU) == 0, "to junction");
    drain(&sw);
    expect(game_choose_edge(&sw, EDGE_XINGFU_PARK) == 0, "to park");
    expect(sw.phase == PH_MAP && sw.node == NODE_PARK, "parked");
    expect(game_choose_edge(&sw, EDGE_PARK_XIANG) != 0, "car cannot leave park alley");
    expect(game_switch_vehicle(&sw, VEH_WALK) == 0, "switch to walk");
    expect(sw.elapsed_sec > 0, "transfer costs time");
    int before_sw = sw.elapsed_sec;
    expect(game_choose_edge(&sw, EDGE_PARK_XIANG) == 0, "walk leaves park");
    drain(&sw);
    expect(game_choose_edge(&sw, EDGE_XIANG_OFFICE) == 0, "walk to office");
    drain(&sw);
    expect(sw.phase == PH_RESULT, "switch route finishes");
    expect(sw.elapsed_sec > before_sw, "later edges add time");

    expect(reachable(GAME_DEFAULT_SEED) == GAME_VEH_COUNT, "each vehicle can reach office");

    game_t stuck;
    game_init(&stuck, GAME_DEFAULT_SEED, VEH_CAR);
    expect(game_choose_edge(&stuck, EDGE_HOME_XIANG) != 0, "reject illegal edge");
    expect(stuck.elapsed_sec == 0, "rejected edge does not spend time");

    printf("seed %u construction=%d police=%d\n", GAME_DEFAULT_SEED, construction, police);
    printf("estimate car=%d bike=%d walk=%d sec\n", car_est, bike_est, walk_est);
    printf("perfect car=%d bike=%d walk=%d sec stars %d %d %d gold %d %d %d\n",
           cg.elapsed_sec, bg.elapsed_sec, wg.elapsed_sec, cs.stars, bs.stars, ws.stars,
           cs.gold, bs.gold, ws.gold);
    printf("late elapsed=%d gold=%d line=%s\n", late.elapsed_sec, ls.gold, ls.late_line);
    for (int e = 0; e < GAME_EDGE_COUNT; e++) {
        uint8_t lanes[3];
        if (e != EDGE_HOME_XINGFU && e != EDGE_HOME_XIANG && e != EDGE_XIANG_OFFICE) continue;
        game_dodge_lanes(GAME_DEFAULT_SEED, e, lanes);
        int plan[3];
        dodge_plan(lanes, plan);
        printf("dodge edge %s danger %u %u %u plan-lane %d %d %d\n",
               game_edge_name(e), lanes[0], lanes[1], lanes[2], plan[0], plan[1], plan[2]);
    }

    if (g_fails) {
        fprintf(stderr, "%d failed\n", g_fails);
        return 1;
    }
    printf("ok\n");
    return 0;
}
