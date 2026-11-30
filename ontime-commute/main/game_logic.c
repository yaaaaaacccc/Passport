#include "game_logic.h"

#include <stdio.h>
#include <string.h>

#define INF_SEC 1000000

typedef struct {
    uint8_t from;
    uint8_t to;
    int8_t minutes[GAME_VEH_COUNT];
    uint8_t dodge;
    uint16_t meters;
    const char *name;
    const char *route;
} edge_def_t;

// 主路合计 10.0 公里，分钟仍是策划表（汽车 14 / 自行车 21）。
// 捷径更短，步行 24 分钟、自行车 28 分钟。施工时汽车改走 7.2 公里绕行。
static const edge_def_t EDGES[GAME_EDGE_COUNT] = {
    {NODE_HOME, NODE_XINGFU, {4, 6, -1}, 1, 2900, "上高架", "主路"},
    {NODE_XINGFU, NODE_GONGDI, {6, 9, -1}, 0, 4300, "工地段", "主路"},
    {NODE_GONGDI, NODE_OFFICE, {4, 6, -1}, 0, 2800, "主路尾", "主路"},
    {NODE_HOME, NODE_XIANG, {-1, 12, 10}, 1, 2700, "小巷", "捷径"},
    {NODE_XIANG, NODE_OFFICE, {-1, 16, 14}, 1, 3700, "天桥", "捷径"},
    {NODE_XINGFU, NODE_PARK, {2, 2, -1}, 0, 800, "去停车场", "换乘"},
    {NODE_PARK, NODE_XIANG, {-1, 3, 4}, 0, 900, "出停车场", "换乘"},
    {NODE_XINGFU, NODE_OFFICE, {18, -1, -1}, 0, 7200, "高架绕行", "绕行"},
};

static const int NODE_POS[GAME_NODE_COUNT][2] = {
    {8, 8}, {8, 52}, {8, 96}, {160, 52}, {84, 52}, {84, 118},
};

static const char *const VEH_NAME[GAME_VEH_COUNT] = {"汽车", "电动车", "步行"};
static const char *const NODE_NAME[GAME_NODE_COUNT] = {
    "家", "幸福", "工地", "巷口", "停车", "公司",
};

static uint32_t mix_seed(uint32_t seed) {
    return seed * 2654435761u;
}

void game_level_flags(uint32_t seed, bool *construction, bool *police) {
    uint32_t x = mix_seed(seed);
    if (construction) *construction = ((x >> 4) & 3u) != 0u;
    if (police) *police = ((x >> 1) & 1u) != 0u;
}

static uint32_t rng_step(uint32_t *s) {
    *s = (*s) * 1664525u + 1013904223u;
    return *s;
}

void game_dodge_lanes(uint32_t seed, int edge, uint8_t out[3]) {
    uint32_t s = seed ^ ((uint32_t)edge * 0x9E3779B9u);
    for (int i = 0; i < 3; i++) out[i] = (uint8_t)(rng_step(&s) % 3u);
}

int game_edge_base_min(int edge, int veh) {
    if (edge < 0 || edge >= GAME_EDGE_COUNT) return -1;
    if (veh < 0 || veh >= GAME_VEH_COUNT) return -1;
    return EDGES[edge].minutes[veh];
}

static int construction_extra_min(uint32_t seed, int edge, int veh) {
    bool construction = false;
    game_level_flags(seed, &construction, NULL);
    if (!construction || edge != EDGE_XINGFU_GONGDI) return 0;
    if (veh == VEH_CAR) return -1;
    if (veh == VEH_BIKE) return GAME_BIKE_WORK_MIN;
    return 0;
}

int game_edge_estimate_sec(uint32_t seed, int edge, int veh) {
    int base = game_edge_base_min(edge, veh);
    if (base < 0) return -1;
    int extra = construction_extra_min(seed, edge, veh);
    if (extra < 0) return -1;
    return (base + extra) * 60;
}

bool game_edge_allowed(uint32_t seed, int edge, int veh) {
    return game_edge_estimate_sec(seed, edge, veh) >= 0;
}

int game_edge_meters(int edge) {
    if (edge < 0 || edge >= GAME_EDGE_COUNT) return 0;
    return EDGES[edge].meters;
}

int game_route_meters(uint32_t seed, int veh) {
    int dist[GAME_NODE_COUNT];
    int prev[GAME_NODE_COUNT];
    for (int i = 0; i < GAME_NODE_COUNT; i++) {
        dist[i] = INF_SEC;
        prev[i] = -1;
    }
    dist[NODE_HOME] = 0;
    for (int n = 0; n < GAME_NODE_COUNT; n++) {
        for (int e = 0; e < GAME_EDGE_COUNT; e++) {
            int w = game_edge_estimate_sec(seed, e, veh);
            if (w < 0) continue;
            int from = EDGES[e].from;
            int to = EDGES[e].to;
            if (dist[from] >= INF_SEC) continue;
            if (dist[from] + w < dist[to]) {
                dist[to] = dist[from] + w;
                prev[to] = e;
            }
        }
    }
    if (dist[NODE_OFFICE] >= INF_SEC) return -1;
    int sum = 0;
    int node = NODE_OFFICE;
    for (int guard = 0; guard < GAME_NODE_COUNT && node != NODE_HOME; guard++) {
        int edge = prev[node];
        if (edge < 0) break;
        sum += EDGES[edge].meters;
        node = EDGES[edge].from;
    }
    return sum;
}

int game_route_estimate_sec(uint32_t seed, int veh) {
    int dist[GAME_NODE_COUNT];
    for (int i = 0; i < GAME_NODE_COUNT; i++) dist[i] = INF_SEC;
    dist[NODE_HOME] = 0;
    for (int n = 0; n < GAME_NODE_COUNT; n++) {
        for (int e = 0; e < GAME_EDGE_COUNT; e++) {
            int w = game_edge_estimate_sec(seed, e, veh);
            if (w < 0) continue;
            int from = EDGES[e].from;
            int to = EDGES[e].to;
            if (dist[from] >= INF_SEC) continue;
            if (dist[from] + w < dist[to]) dist[to] = dist[from] + w;
        }
    }
    return dist[NODE_OFFICE] >= INF_SEC ? -1 : dist[NODE_OFFICE];
}

const char *game_vehicle_name(int veh) {
    if (veh < 0 || veh >= GAME_VEH_COUNT) return "";
    return VEH_NAME[veh];
}

const char *game_node_name(int node) {
    if (node < 0 || node >= GAME_NODE_COUNT) return "";
    return NODE_NAME[node];
}

const char *game_edge_name(int edge) {
    if (edge < 0 || edge >= GAME_EDGE_COUNT) return "";
    return EDGES[edge].name;
}

const char *game_edge_route(int edge) {
    if (edge < 0 || edge >= GAME_EDGE_COUNT) return "";
    return EDGES[edge].route;
}

uint8_t game_edge_events(uint32_t seed, int edge) {
    if (edge < 0 || edge >= GAME_EDGE_COUNT) return 0;
    bool construction = false;
    bool police = false;
    game_level_flags(seed, &construction, &police);
    uint8_t events = 0;
    if (EDGES[edge].dodge) events |= GAME_EDGE_EVENT_DODGE;
    if (construction && edge == EDGE_XINGFU_GONGDI) events |= GAME_EDGE_EVENT_CONSTRUCTION;
    if (police && edge == EDGE_HOME_XINGFU) events |= GAME_EDGE_EVENT_POLICE;
    return events;
}

const char *game_reason_label(int reason) {
    switch (reason) {
    case REASON_SEGMENT: return "路段";
    case REASON_TRANSFER: return "换车";
    case REASON_CONSTRUCTION: return "施工";
    case REASON_LIGHT_PERFECT: return "完美起步";
    case REASON_LIGHT_LATE: return "起步晚了";
    case REASON_LIGHT_RED: return "闯红灯";
    case REASON_DODGE_PERFECT: return "完美闪避";
    case REASON_DODGE_HIT: return "变道碰撞";
    case REASON_POLICE_OK: return "交警放行";
    case REASON_POLICE_FAIL: return "交警拦下";
    case REASON_ACCIDENT: return "施工路障事故";
    default: return "";
    }
}

void game_edge_tags(uint32_t seed, int edge, int veh, char *buf, size_t n) {
    if (!buf || n == 0) return;
    buf[0] = '\0';
    uint8_t events = game_edge_events(seed, edge);
    const char *parts[4];
    int count = 0;
    if (events & GAME_EDGE_EVENT_DODGE) parts[count++] = "加塞";
    if (events & GAME_EDGE_EVENT_CONSTRUCTION) {
        parts[count++] = (veh == VEH_CAR) ? "全幅封闭" : "施工";
    }
    if (events & GAME_EDGE_EVENT_POLICE) {
        parts[count++] = (veh == VEH_CAR) ? "交警" : "交警不影响";
    }
    if (count == 0) {
        snprintf(buf, n, "畅通");
        return;
    }
    size_t used = 0;
    for (int i = 0; i < count; i++) {
        int wrote = snprintf(buf + used, n - used, "%s%s", (i ? " · " : ""), parts[i]);
        if (wrote < 0 || (size_t)wrote >= n - used) {
            buf[n - 1] = '\0';
            return;
        }
        used += (size_t)wrote;
    }
}

static void bump(game_t *g) {
    g->epoch++;
}

static void clock_apply(game_t *g, int sec, reason_id_t reason, int edge) {
    g->elapsed_sec += sec;
    if (g->delta_count >= GAME_DELTA_MAX) return;
    delta_t *d = &g->deltas[g->delta_count++];
    d->sec = (int16_t)sec;
    d->reason = (uint8_t)reason;
    d->edge = (uint8_t)(edge < 0 ? 0xFF : edge);
}

static int window_ms(const game_t *g, int base) {
    if (!g->assist) return base;
    return base * GAME_ASSIST_NUM / GAME_ASSIST_DEN;
}

static bool edge_has_police(const game_t *g, int edge) {
    // 交警挂在主路入口。汽车会遇到三选一；自行车和步行不受罚，只显示预告。
    return g->police && edge == EDGE_HOME_XINGFU && g->vehicle == VEH_CAR;
}

static void finish_edge(game_t *g) {
    int edge = g->pending_edge;
    int to = EDGES[edge].to;
    g->node = to;
    g->departed = true;
    if (to == NODE_OFFICE) g->phase = PH_RESULT;
    else if (to == NODE_XINGFU || to == NODE_GONGDI || to == NODE_XIANG) g->phase = PH_LIGHT;
    else g->phase = PH_MAP;
    bump(g);
}

void game_init(game_t *g, uint32_t seed, int veh) {
    memset(g, 0, sizeof(*g));
    g->seed = seed ? seed : GAME_DEFAULT_SEED;
    g->vehicle = veh;
    g->node = NODE_HOME;
    g->pending_edge = -1;
    g->phase = PH_MAP;
    game_level_flags(g->seed, &g->construction, &g->police);
    g->epoch = 1;
}

int game_choices(const game_t *g, choice_t *out, int max) {
    int n = 0;
    if (g->phase != PH_MAP || max <= 0) return 0;
    for (int e = 0; e < GAME_EDGE_COUNT && n < max; e++) {
        if (EDGES[e].from != g->node) continue;
        if (!game_edge_allowed(g->seed, e, g->vehicle)) continue;
        out[n].kind = CHOICE_EDGE;
        out[n].edge = e;
        n++;
    }
    if (g->departed && (g->node == NODE_HOME || g->node == NODE_PARK) && n < max) {
        out[n].kind = CHOICE_SWITCH;
        out[n].edge = -1;
        n++;
    }
    if (!g->departed && g->node == NODE_HOME && n < max) {
        out[n].kind = CHOICE_BACK;
        out[n].edge = -1;
        n++;
    }
    return n;
}

int game_choose_edge(game_t *g, int edge) {
    if (g->phase != PH_MAP) return -1;
    if (edge < 0 || edge >= GAME_EDGE_COUNT) return -1;
    if (EDGES[edge].from != g->node) return -1;
    int est = game_edge_estimate_sec(g->seed, edge, g->vehicle);
    if (est < 0) return -1;
    int base = game_edge_base_min(edge, g->vehicle);
    int extra = construction_extra_min(g->seed, edge, g->vehicle);
    if (extra < 0) extra = 0;
    clock_apply(g, base * 60, REASON_SEGMENT, edge);
    if (extra > 0) clock_apply(g, extra * 60, REASON_CONSTRUCTION, edge);
    g->pending_edge = edge;
    if (EDGES[edge].dodge) g->phase = PH_DODGE;
    else if (edge_has_police(g, edge)) g->phase = PH_POLICE;
    else finish_edge(g);
    if (g->phase != PH_MAP && g->phase != PH_RESULT) bump(g);
    return 0;
}

int game_switch_vehicle(game_t *g, int veh) {
    if (g->phase != PH_MAP) return -1;
    if (veh < 0 || veh >= GAME_VEH_COUNT) return -1;
    if (g->node != NODE_HOME && g->node != NODE_PARK) return -1;
    if (!g->departed) return -1;
    if (veh == g->vehicle) return 0;
    clock_apply(g, GAME_TRANSFER_SEC, REASON_TRANSFER, 0xFF);
    g->vehicle = veh;
    bump(g);
    return 0;
}

enc_script_t game_script(const game_t *g) {
    enc_script_t s;
    memset(&s, 0, sizeof(s));
    s.kind = (int)g->phase;
    if (g->phase == PH_LIGHT) {
        s.go_ms = GAME_LIGHT_GO_MS;
        s.window_ms = window_ms(g, GAME_LIGHT_WINDOW_MS);
        s.timeout_ms = s.go_ms + s.window_ms + GAME_LIGHT_LATE_GRACE_MS;
    } else if (g->phase == PH_POLICE) {
        s.window_ms = window_ms(g, GAME_POLICE_WINDOW_MS);
        s.timeout_ms = s.window_ms;
        s.correct_btn = BTN_LEFT;
    } else if (g->phase == PH_DODGE) {
        s.wave_count = 3;
        int react = window_ms(g, GAME_DODGE_REACT_MS);
        s.window_ms = react;
        game_dodge_lanes(g->seed, g->pending_edge, s.danger);
        for (int i = 0; i < 3; i++) {
            s.wave_show_ms[i] = 400 + i * 1000;
            s.wave_resolve_ms[i] = s.wave_show_ms[i] + react;
        }
        s.timeout_ms = s.wave_resolve_ms[2] + 250;
    }
    return s;
}

static void note_fail(game_t *g, bool failed) {
    if (failed) {
        g->consec_fail++;
        if (g->consec_fail >= GAME_ASSIST_AFTER) g->assist = true;
    } else {
        g->consec_fail = 0;
    }
}

enc_result_t game_resolve_light(const game_t *g, int press_ms, bool pressed) {
    enc_script_t s = game_script(g);
    enc_result_t r;
    memset(&r, 0, sizeof(r));
    int lo = s.go_ms - s.window_ms;
    int hi = s.go_ms + s.window_ms;
    if (!pressed || press_ms > hi) {
        r.delta_sec = GAME_LIGHT_LATE_SEC;
        r.reason = REASON_LIGHT_LATE;
        r.failed = true;
    } else if (press_ms < lo) {
        r.violation = 1;
        r.reason = REASON_LIGHT_RED;
        r.failed = true;
    } else {
        r.delta_sec = GAME_LIGHT_PERFECT_SEC;
        r.perfect = 1;
        r.reason = REASON_LIGHT_PERFECT;
    }
    return r;
}

enc_result_t game_resolve_police(const game_t *g, int press_ms, bool pressed, int btn) {
    enc_script_t s = game_script(g);
    enc_result_t r;
    memset(&r, 0, sizeof(r));
    if (pressed && press_ms <= s.timeout_ms && btn == s.correct_btn) {
        r.reason = REASON_POLICE_OK;
        r.perfect = 1;
    } else {
        r.delta_sec = GAME_POLICE_FAIL_SEC;
        r.violation = 1;
        r.fine = GAME_POLICE_FINE;
        r.reason = REASON_POLICE_FAIL;
        r.failed = true;
    }
    return r;
}

enc_result_t game_resolve_dodge(const game_t *g, const int lane_at[3]) {
    enc_script_t s = game_script(g);
    enc_result_t r;
    memset(&r, 0, sizeof(r));
    int hits = 0;
    for (int i = 0; i < s.wave_count; i++) {
        int lane = lane_at ? lane_at[i] : 1;
        if (lane < 0) lane = 0;
        if (lane > 2) lane = 2;
        if (lane == (int)s.danger[i]) hits++;
    }
    if (hits == 0) {
        r.delta_sec = GAME_DODGE_PERFECT_SEC;
        r.perfect = 1;
        r.reason = REASON_DODGE_PERFECT;
    } else {
        r.delta_sec = hits * GAME_DODGE_HIT_SEC;
        r.collision = hits;
        r.reason = REASON_DODGE_HIT;
        r.failed = true;
    }
    return r;
}

void game_commit(game_t *g, const enc_result_t *result) {
    if (!result) return;
    if (g->phase != PH_DODGE && g->phase != PH_POLICE && g->phase != PH_LIGHT) return;
    clock_apply(g, result->delta_sec, result->reason, g->pending_edge);
    g->violations += result->violation;
    g->collisions += result->collision;
    g->perfects += result->perfect;
    g->fines += result->fine;
    note_fail(g, result->failed);
    phase_t was = g->phase;
    if (was == PH_DODGE && edge_has_police(g, g->pending_edge)) {
        g->phase = PH_POLICE;
        bump(g);
        return;
    }
    if (was == PH_LIGHT) {
        g->phase = PH_MAP;
        bump(g);
        return;
    }
    finish_edge(g);
}

static const char *late_line_for(const game_t *g, int reason) {
    switch (reason) {
    case REASON_CONSTRUCTION: return "工地路口的锥桶比同事还多";
    case REASON_LIGHT_LATE: return "绿灯只亮了一下，我按在了空气里";
    case REASON_LIGHT_RED: return "不是我闯灯，是灯先动的手";
    case REASON_DODGE_HIT: return "加塞的车比老板的消息还突然";
    case REASON_POLICE_FAIL: return "交警让我把早高峰重新排了一遍";
    case REASON_ACCIDENT: return "撞上施工路障，警察到场处理";
    case REASON_TRANSFER: return "扫码开锁的时间够开一段会了";
    default:
        if (g->vehicle == VEH_WALK) return "腿是自己的，时间是公司的";
        if (g->vehicle == VEH_CAR) return "高架绕路比早高峰还绕";
        return "这条路比闹钟诚实";
    }
}

void game_score(const game_t *g, score_t *out) {
    memset(out, 0, sizeof(*out));
    out->on_time = !g->failed && g->elapsed_sec <= GAME_BUDGET_SEC;
    out->remain_sec = out->on_time ? (GAME_BUDGET_SEC - g->elapsed_sec) : 0;
    int capped = out->remain_sec > 600 ? 600 : out->remain_sec;
    out->time_score = (40 * capped) / 600;
    if (out->on_time) {
        int early = (out->remain_sec / 60) * 2;
        if (early > 10) early = 10;
        out->time_score += early;
    }
    out->safety = 30 - 6 * g->collisions;
    if (out->safety < 0) out->safety = 0;
    out->compliance = 30 - 8 * g->violations;
    if (out->compliance < 0) out->compliance = 0;
    out->flow = g->perfects * 2;
    if (out->flow > 10) out->flow = 10;
    out->total = out->time_score + out->safety + out->compliance + out->flow;
    out->total_capped = out->total > 100 ? 100 : out->total;
    if (!out->on_time) out->stars = 0;
    else if (out->total >= GAME_STAR3) out->stars = 3;
    else if (out->total >= GAME_STAR2) out->stars = 2;
    else out->stars = 1;
    out->gold = g->failed ? 0 : 20 + 10 * out->stars + 3 * g->perfects - g->fines;
    if (out->gold < 0) out->gold = 0;
    out->badge_ontime = out->on_time;
    out->badge_clean = g->violations == 0;
    out->badge_safe = g->collisions == 0;
    if (g->failed) {
        out->late_line = late_line_for(g, REASON_ACCIDENT);
    } else if (!out->on_time) {
        int worst = -1;
        int worst_sec = 0;
        for (int i = 0; i < g->delta_count; i++) {
            if (g->deltas[i].sec > worst_sec) {
                worst_sec = g->deltas[i].sec;
                worst = g->deltas[i].reason;
            }
        }
        out->late_line = late_line_for(g, worst);
    }
}

void game_format_clock(int elapsed_sec, char *out, size_t n) {
    int t = GAME_START_HOUR * 3600 + GAME_START_MIN * 60 + elapsed_sec;
    if (t < 0) t = 0;
    int h = t / 3600;
    int m = (t % 3600) / 60;
    int s = t % 60;
    int remain = GAME_BUDGET_SEC - elapsed_sec;
    if (remain < 60 && remain > -90) snprintf(out, n, "%02d:%02d:%02d", h, m, s);
    else snprintf(out, n, "%02d:%02d", h, m);
}

void game_format_delta(int sec, char *out, size_t n) {
    int sign = sec < 0 ? -1 : 1;
    int a = sec < 0 ? -sec : sec;
    snprintf(out, n, "%s%d:%02d", sign < 0 ? "-" : "+", a / 60, a % 60);
}

void game_format_remain(int elapsed_sec, char *out, size_t n) {
    int r = GAME_BUDGET_SEC - elapsed_sec;
    if (r >= 0) snprintf(out, n, "剩 %d 分", r / 60);
    else snprintf(out, n, "超 %d 分", ((-r) + 59) / 60);
}

int game_node_x(int node) {
    if (node < 0 || node >= GAME_NODE_COUNT) return 0;
    return NODE_POS[node][0];
}

int game_node_y(int node) {
    if (node < 0 || node >= GAME_NODE_COUNT) return 0;
    return NODE_POS[node][1];
}

bool game_node_transfer(int node) {
    return node == NODE_HOME || node == NODE_PARK;
}
