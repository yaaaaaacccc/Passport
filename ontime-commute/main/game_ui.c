#include "game_ui.h"
#include "ui_art.h"

#include "audio_beep.h"
#include "blufi_prov.h"
#include "cardid_sn.h"
#include "game_logic.h"
#include "gold_bank.h"
#include "input_queue.h"
#include "ride_logic.h"
#include "ride_view.h"
#include "wifi_sta.h"

#include "bsp_display.h"
#include "esp_timer.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(font_ui_14);

#define COL_BG 0xFFF6E8
#define COL_CARD 0xFFF6E8
#define COL_INK 0x5C3A1E
#define COL_DIM 0x8A6244
#define COL_ORANGE 0xFF8A1E
#define COL_GREEN 0x3CB371
#define COL_RED 0xE85D4C
#define COL_BLUE 0x2C6BED
#define APPEAL_ROUNDS 3
#define APPEAL_HITS_REQUIRED 2
#define APPEAL_GREEN_MIN 300
#define APPEAL_GREEN_MAX 700
#define APPEAL_PERIOD_MS 900
#define APPEAL_TRACK_X 20
#define APPEAL_TRACK_Y 150
#define APPEAL_TRACK_W 200

typedef enum {
    UI_MENU = 0,
    UI_HELP,
    UI_SETTINGS,
    UI_DEPART,
    UI_MODE,
    UI_PLAY,
    UI_PAUSE,
    UI_RESULT,
    UI_ACCIDENT,
} ui_screen_t;

static ui_screen_t s_screen;
static game_t s_game;
static int s_focus;
static int s_vehicle = VEH_CAR;
static int s_page;
static int s_rev;
static int s_built_rev = -1;
static ui_screen_t s_built_screen = (ui_screen_t)255;
static bool s_banked;
static ride_mode_t s_mode = RIDE_MODE_ENDLESS;
static int s_play_gesture_btn = -1;
static bool s_play_gesture_long;
static lv_obj_t *s_root;
static lv_timer_t *s_timer;
static ride_state_t s_ride;
static ride_view_t s_ride_view;
static int64_t s_ride_last_ms;
static int64_t s_police_display_until_ms;
static lv_obj_t *s_cards[4];
static int s_card_n;
static int64_t s_nav_ms;
static lv_obj_t *s_stage[3];
static lv_obj_t *s_veh_name;
static lv_obj_t *s_veh_stat;
static lv_obj_t *s_veh_hint;
static int s_accident_phase;
static int s_appeal_round;
static int s_appeal_hits;
static int64_t s_appeal_round_start_ms;
static const char *s_accident_note;
static const char *s_accident_status_text;
static lv_obj_t *s_accident_status;
static lv_obj_t *s_appeal_progress;
static lv_obj_t *s_appeal_marker;
static lv_obj_t *s_game_over_panel;
static lv_obj_t *s_game_over_title;
static lv_obj_t *s_game_over_detail;
static lv_obj_t *s_game_over_buttons[2];
static bool s_game_over_shown;

static void bind_font(lv_obj_t *obj);
static void paint_cards(void);

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

static void bind_font(lv_obj_t *obj) {
    static const lv_state_t states[] = {
        LV_STATE_DEFAULT, LV_STATE_FOCUSED, LV_STATE_PRESSED, LV_STATE_CHECKED, LV_STATE_DISABLED,
        LV_STATE_FOCUSED | LV_STATE_PRESSED, LV_STATE_CHECKED | LV_STATE_FOCUSED,
    };
    for (size_t s = 0; s < sizeof(states) / sizeof(states[0]); s++) {
        lv_obj_set_style_text_font(obj, &font_ui_14, LV_PART_MAIN | states[s]);
    }
}

static lv_obj_t *label_at(lv_obj_t *parent, int x, int y, int w, const char *text, uint32_t color) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_pos(l, x, y);
    if (w > 0) lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_color(l, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    bind_font(l);
    return l;
}

static lv_obj_t *make_card(lv_obj_t *parent, int x, int y, int w, int h, bool on) {
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_set_pos(c, x, y);
    lv_obj_set_size(c, w, h);
    lv_obj_set_style_bg_color(c, lv_color_hex(on ? COL_ORANGE : COL_CARD), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, 8, 0);
    lv_obj_set_style_border_width(c, 0, 0);
    lv_obj_set_style_pad_all(c, 2, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    return c;
}

static void open_screen(void) {
    lv_obj_t *old = s_root;
    s_root = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);
    lv_screen_load(s_root);
    if (old) lv_obj_delete(old);
    bind_font(s_root);
    s_card_n = 0;
    s_cards[0] = s_cards[1] = s_cards[2] = s_cards[3] = NULL;
    s_stage[0] = s_stage[1] = s_stage[2] = NULL;
    s_veh_name = s_veh_stat = s_veh_hint = NULL;
    s_accident_status = s_appeal_progress = s_appeal_marker = NULL;
    s_game_over_panel = s_game_over_title = s_game_over_detail = NULL;
    s_game_over_buttons[0] = s_game_over_buttons[1] = NULL;
}

static void footer(const char *text) {
    label_at(s_root, 16, 294, 208, text, COL_DIM);
}

static const char *stars_of(int n) {
    if (n >= 3) return "★★★";
    if (n == 2) return "★★";
    if (n == 1) return "★";
    return "无星";
}

static void net_line(char *buf, size_t n) {
    if (blufi_prov_running()) {
        snprintf(buf, n, "配网 %s", blufi_device_name());
        return;
    }
    if (wifi_is_connected()) {
        char ssid[33];
        char ip[16];
        wifi_copy_ssid(ssid, sizeof(ssid));
        wifi_copy_ip(ip, sizeof(ip));
        snprintf(buf, n, "已连 %s %s", ssid, ip);
        return;
    }
    snprintf(buf, n, "网络 %s", wifi_state_text());
}

static void go(ui_screen_t screen) {
    s_screen = screen;
    s_focus = 0;
    s_page = 0;
    s_rev++;
}

static void start_run(void) {
    ride_logic_init_mode(&s_ride, s_vehicle, GAME_DEFAULT_SEED, s_mode);
    s_banked = false;
    s_accident_note = NULL;
    s_accident_status_text = "选择事故处理方式";
    s_accident_phase = 0;
    s_appeal_round = 0;
    s_appeal_hits = 0;
    s_police_display_until_ms = 0;
    s_play_gesture_btn = -1;
    s_play_gesture_long = false;
    s_game_over_shown = false;
    s_ride_last_ms = now_ms();
    audio_beep_cue(AUDIO_CUE_SELECT);
    go(UI_PLAY);
}

static int appeal_cursor_position(int64_t now) {
    int64_t elapsed = now - s_appeal_round_start_ms;
    if (elapsed < 0) elapsed = 0;
    int phase = (int)(elapsed % APPEAL_PERIOD_MS);
    int half = APPEAL_PERIOD_MS / 2;
    if (phase <= half) return phase * 1000 / half;
    return (APPEAL_PERIOD_MS - phase) * 1000 / half;
}

static void update_appeal_gauge(int64_t now) {
    if (s_screen != UI_ACCIDENT || s_accident_phase != 1 || !s_appeal_marker) return;
    int position = appeal_cursor_position(now);
    int x = APPEAL_TRACK_X + position * (APPEAL_TRACK_W - 6) / 1000;
    lv_obj_set_x(s_appeal_marker, x);
}

static int clamp_focus(int count) {
    if (count < 1) return 0;
    if (s_focus < 0) s_focus = 0;
    if (s_focus >= count) s_focus = count - 1;
    return s_focus;
}

static lv_obj_t *sprite(lv_obj_t *parent, int x, int y, const lv_image_dsc_t *dsc) {
    lv_obj_t *img = lv_image_create(parent);
    lv_image_set_src(img, dsc);
    lv_obj_set_pos(img, x, y);
    lv_obj_set_style_bg_opa(img, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(img, 0, 0);
    lv_obj_set_style_pad_all(img, 0, 0);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_SCROLLABLE);
    return img;
}

static lv_obj_t *candy_button(lv_obj_t *parent, int x, int y, int w, int h, const char *text, bool on) {
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, lv_color_hex(on ? COL_ORANGE : 0xFFD7A8), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, h / 2, 0);
    lv_obj_set_style_border_width(b, 3, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0xC46A12), 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *l = label_at(b, 0, (h - 16) / 2, w, text, on ? 0xFFF8EE : COL_INK);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return b;
}

static void build_menu(void) {
    open_screen();
    sprite(s_root, 0, 0, &art_menu);
    lv_obj_t *title = make_card(s_root, 36, 10, 168, 26, true);
    lv_obj_t *tl = label_at(title, 0, 4, 164, "无尽公路", COL_INK);
    lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *clock = make_card(s_root, 156, 42, 72, 28, false);
    label_at(clock, 8, 5, 56, "08:30", COL_INK);
    int focus = clamp_focus(3);
    s_cards[0] = candy_button(s_root, 24, 262, 192, 40, "开始驾驶", focus == 0);
    s_cards[1] = candy_button(s_root, 24, 228, 88, 28, "玩法", focus == 1);
    s_cards[2] = candy_button(s_root, 128, 228, 88, 28, "设置", focus == 2);
    s_card_n = 3;
}

static void build_help(void) {
    open_screen();
    label_at(s_root, 16, 16, 208, "怎么玩", COL_INK);
    label_at(s_root, 16, 42, 208,
             "短按上/下：左右变道。\n"
             "长按上键：持续加速；长按下键：持续减速。\n"
             "确认键按住制动，在红灯前停下。\n"
             "停稳后等待绿灯，再按确认起步。\n"
             "确认键长按暂停。\n"
             "超速会招来警车提醒，车流可被超车。\n"
             "连续碰撞三次或撞施工封挡结束本局。\n"
             "结束后可直接重开或返回主菜单。\n"
             "长按确认暂停。",
             COL_INK);
    footer("确认返回");
}

static void build_settings(void) {
    open_screen();
    label_at(s_root, 16, 16, 208, "设置", COL_INK);
    char sn[48] = {0};
    char hw[32] = {0};
    if (cardid_read(sn, sizeof(sn), hw, sizeof(hw)) != ESP_OK || !sn[0]) {
        snprintf(sn, sizeof(sn), "未读取");
    }
    if (!hw[0]) snprintf(hw, sizeof(hw), "未知");
    char line[96];
    snprintf(line, sizeof(line), "序列号\n%s", sn);
    label_at(s_root, 16, 44, 208, line, COL_INK);
    snprintf(line, sizeof(line), "硬件 %s", hw);
    label_at(s_root, 16, 96, 208, line, COL_DIM);
    net_line(line, sizeof(line));
    label_at(s_root, 16, 122, 208, line, COL_INK);
    snprintf(line, sizeof(line), "广播 %s", blufi_prov_running() ? blufi_device_name() : "未开启");
    label_at(s_root, 16, 160, 208, line, COL_DIM);
    label_at(s_root, 16, 190, 208, "官方绑定不可用。串口 help，或 prov 配网。", COL_INK);

    int focus = clamp_focus(2);
    s_cards[0] = candy_button(s_root, 56, 235, 128, 34, "返回", focus == 0);
    s_card_n = 1;
    label_at(s_root, 16, 268, 208, "震动：硬件未配置", COL_DIM);
    footer("确认返回");
}

static const char *veh_stars(int v) {
    if (v == VEH_CAR) return "★★★★★";
    if (v == VEH_BIKE) return "★★★";
    return "★";
}

static void show_vehicle(int v) {
    if (v < 0 || v >= GAME_VEH_COUNT) v = 0;
    s_focus = v;
    for (int i = 0; i < GAME_VEH_COUNT; i++) {
        if (!s_stage[i]) continue;
        if (i == v) lv_obj_remove_flag(s_stage[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_stage[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (s_veh_name) lv_label_set_text(s_veh_name, game_vehicle_name(v));
    int speed = (int)ride_logic_cruise_speed_x10(v);
    char line[64];
    snprintf(line, sizeof(line), "%s", veh_stars(v));
    if (s_veh_stat) lv_label_set_text(s_veh_stat, line);
    snprintf(line, sizeof(line), "巡航 %d.%d km/h", speed / 10, speed % 10);
    if (s_veh_hint) lv_label_set_text(s_veh_hint, line);
}

static void build_depart(void) {
    open_screen();
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0xFFF3E0), 0);
    lv_obj_t *title = make_card(s_root, 28, 8, 184, 28, true);
    lv_obj_t *tl = label_at(title, 0, 5, 180, "选择交通工具", COL_INK);
    lv_obj_set_style_text_align(tl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t *card = lv_obj_create(s_root);
    lv_obj_set_pos(card, 28, 44);
    lv_obj_set_size(card, 184, 168);
    lv_obj_set_style_bg_color(card, lv_color_hex(0xFFF6E8), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 16, 0);
    lv_obj_set_style_border_width(card, 3, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(0xE7C48A), 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    candy_button(s_root, 4, 100, 28, 28, "<", true);
    candy_button(s_root, 208, 100, 28, 28, ">", true);
    const lv_image_dsc_t *arts[3] = {&art_car, &art_bike, &art_walk};
    for (int v = 0; v < 3; v++) {
        int x = (184 - (int)arts[v]->header.w) / 2;
        int y = (150 - (int)arts[v]->header.h) / 2;
        if (y < 4) y = 4;
        s_stage[v] = sprite(card, x, y, arts[v]);
    }
    s_veh_name = label_at(s_root, 16, 218, 208, "汽车", COL_INK);
    lv_obj_set_style_text_align(s_veh_name, LV_TEXT_ALIGN_CENTER, 0);
    s_veh_stat = label_at(s_root, 16, 236, 208, "★★★★★", COL_ORANGE);
    lv_obj_set_style_text_align(s_veh_stat, LV_TEXT_ALIGN_CENTER, 0);
    s_veh_hint = label_at(s_root, 16, 254, 208, "预估 22 分", COL_INK);
    lv_obj_set_style_text_align(s_veh_hint, LV_TEXT_ALIGN_CENTER, 0);
    candy_button(s_root, 28, 276, 184, 36, "确定出发", true);
    show_vehicle(clamp_focus(GAME_VEH_COUNT));
}

static void build_mode(void) {
    open_screen();
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0xFFF3E0), 0);
    lv_obj_t *banner = make_card(s_root, 28, 10, 184, 30, true);
    lv_obj_t *title = label_at(banner, 0, 6, 180, "选择游戏模式", COL_INK);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    s_cards[0] = candy_button(s_root, 16, 66, 208, 62, "无尽公路  ·  挑战最远里程", s_focus == 0);
    s_cards[1] = candy_button(s_root, 16, 140, 208, 62, "比赛模式  ·  超越前方车流", s_focus == 1);
    s_card_n = 2;
    char line[48];
    snprintf(line, sizeof(line), "交通工具：%s", game_vehicle_name(s_vehicle));
    label_at(s_root, 16, 218, 208, line, COL_DIM);
    candy_button(s_root, 28, 250, 184, 38, "确认出发", true);
    footer("左右选模式  确认开始");
}

static void build_ride(void) {
    open_screen();
    ride_view_create(&s_ride_view, s_root, &s_ride);
    s_game_over_panel = lv_obj_create(s_root);
    lv_obj_set_pos(s_game_over_panel, 18, 120);
    lv_obj_set_size(s_game_over_panel, 204, 112);
    lv_obj_set_style_bg_color(s_game_over_panel, lv_color_hex(0x14232B), 0);
    lv_obj_set_style_bg_opa(s_game_over_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_game_over_panel, 10, 0);
    lv_obj_set_style_border_width(s_game_over_panel, 0, 0);
    lv_obj_set_style_pad_all(s_game_over_panel, 0, 0);
    lv_obj_remove_flag(s_game_over_panel, LV_OBJ_FLAG_SCROLLABLE);
    s_game_over_title = label_at(s_root, 28, 132, 184, "本局结束", 0xFFFFFF);
    lv_obj_set_style_text_align(s_game_over_title, LV_TEXT_ALIGN_CENTER, 0);
    s_game_over_detail = label_at(s_root, 28, 158, 184, "里程 0.0 km", 0xD5E6E8);
    lv_obj_set_style_text_align(s_game_over_detail, LV_TEXT_ALIGN_CENTER, 0);
    s_game_over_buttons[0] = candy_button(s_root, 22, 190, 94, 32, "重新开始", true);
    s_game_over_buttons[1] = candy_button(s_root, 124, 190, 94, 32, "返回菜单", false);
    lv_obj_add_flag(s_game_over_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_game_over_title, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_game_over_detail, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_game_over_buttons[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_game_over_buttons[1], LV_OBJ_FLAG_HIDDEN);
}

static void show_game_over_overlay(void) {
    if (s_game_over_shown || !s_game_over_panel) return;
    const char *title = s_ride.mode == RIDE_MODE_RACE ? "比赛结束" : "无尽挑战结束";
    if (s_ride.end_reason == RIDE_END_WORK_ZONE_CRASH) title = "施工事故·本局结束";
    lv_label_set_text(s_game_over_title, title);
    char line[56];
    snprintf(line, sizeof(line), "里程 %lu.%lu km  超车 %u",
             (unsigned long)(s_ride.distance_traveled_m / 1000u),
             (unsigned long)((s_ride.distance_traveled_m % 1000u) / 100u),
             (unsigned)s_ride.overtakes);
    lv_label_set_text(s_game_over_detail, line);
    lv_obj_remove_flag(s_game_over_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_game_over_title, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_game_over_detail, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_game_over_buttons[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_game_over_buttons[1], LV_OBJ_FLAG_HIDDEN);
    s_cards[0] = s_game_over_buttons[0];
    s_cards[1] = s_game_over_buttons[1];
    s_card_n = 2;
    s_focus = 0;
    s_game_over_shown = true;
    paint_cards();
}

static void build_pause(void) {
    open_screen();
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0xFFF3E0), 0);
    lv_obj_t *banner = make_card(s_root, 28, 56, 184, 30, true);
    lv_obj_t *title = label_at(banner, 0, 6, 180, "游戏暂停", COL_INK);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    label_at(s_root, 16, 102, 208, "本局进度已暂停。返回主菜单将放弃本局。", COL_INK);
    int focus = clamp_focus(2);
    s_cards[0] = candy_button(s_root, 24, 166, 192, 42, "继续游戏", focus == 0);
    s_cards[1] = candy_button(s_root, 24, 220, 192, 42, "返回主菜单", focus == 1);
    s_card_n = 2;
    footer("左右选择  确认执行");
}

static void build_accident(void) {
    open_screen();
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0xFFF3E0), 0);
    lv_obj_t *banner = make_card(s_root, 28, 8, 184, 28, true);
    lv_obj_t *title = label_at(banner, 0, 5, 180, "事故处理", COL_INK);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);

    if (s_accident_phase == 0) {
        char line[48];
        snprintf(line, sizeof(line), "警察已到场  当前金币 %lu", (unsigned long)gold_bank_get());
        label_at(s_root, 16, 46, 208, line, COL_DIM);
        int focus = clamp_focus(3);
        s_cards[0] = candy_button(s_root, 14, 82, 212, 42, "交罚单 · 10金币", focus == 0);
        s_cards[1] = candy_button(s_root, 14, 134, 212, 42, "迟到申诉 · 时机挑战", focus == 1);
        s_cards[2] = candy_button(s_root, 14, 186, 212, 42, "接受处罚", focus == 2);
        s_card_n = 3;
        s_accident_status = label_at(s_root, 16, 244, 208,
                                     s_accident_status_text ? s_accident_status_text : "左右选择，确认操作",
                                     COL_INK);
        footer("左右选择  确认操作");
        return;
    }

    label_at(s_root, 16, 48, 208, "三次机会，按确认停在绿色区。命中两次即可申诉成功。", COL_INK);
    lv_obj_t *track = lv_obj_create(s_root);
    lv_obj_set_pos(track, APPEAL_TRACK_X, APPEAL_TRACK_Y);
    lv_obj_set_size(track, APPEAL_TRACK_W, 20);
    lv_obj_set_style_bg_color(track, lv_color_hex(0xD9C7AC), 0);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(track, 6, 0);
    lv_obj_set_style_border_width(track, 0, 0);
    lv_obj_set_style_pad_all(track, 0, 0);
    lv_obj_remove_flag(track, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *zone = lv_obj_create(s_root);
    lv_obj_set_pos(zone, APPEAL_TRACK_X + APPEAL_GREEN_MIN * APPEAL_TRACK_W / 1000,
                   APPEAL_TRACK_Y + 2);
    lv_obj_set_size(zone, (APPEAL_GREEN_MAX - APPEAL_GREEN_MIN) * APPEAL_TRACK_W / 1000, 16);
    lv_obj_set_style_bg_color(zone, lv_color_hex(COL_GREEN), 0);
    lv_obj_set_style_bg_opa(zone, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(zone, 4, 0);
    lv_obj_set_style_border_width(zone, 0, 0);
    lv_obj_remove_flag(zone, LV_OBJ_FLAG_SCROLLABLE);
    s_appeal_marker = lv_obj_create(s_root);
    lv_obj_set_pos(s_appeal_marker, APPEAL_TRACK_X, APPEAL_TRACK_Y - 5);
    lv_obj_set_size(s_appeal_marker, 6, 30);
    lv_obj_set_style_bg_color(s_appeal_marker, lv_color_hex(COL_RED), 0);
    lv_obj_set_style_bg_opa(s_appeal_marker, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_appeal_marker, 3, 0);
    lv_obj_set_style_border_width(s_appeal_marker, 1, 0);
    lv_obj_set_style_border_color(s_appeal_marker, lv_color_hex(COL_INK), 0);
    lv_obj_remove_flag(s_appeal_marker, LV_OBJ_FLAG_SCROLLABLE);

    char line[48];
    snprintf(line, sizeof(line), "第 %d / %d 次：确认键定格", s_appeal_round + 1, APPEAL_ROUNDS);
    s_accident_status = label_at(s_root, 16, 194, 208, line, COL_INK);
    snprintf(line, sizeof(line), "已命中 %d 次（至少 %d 次成功）", s_appeal_hits, APPEAL_HITS_REQUIRED);
    s_appeal_progress = label_at(s_root, 16, 220, 208, line, COL_DIM);
    footer("确认：定格  左：重来  右：放弃");
    update_appeal_gauge(now_ms());
}

static void build_result(void) {
    open_screen();
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0xFFF3E0), 0);
    bool work_zone_crash = s_ride.end_reason == RIDE_END_WORK_ZONE_CRASH;
    score_t sc;
    game_score(&s_game, &sc);
    if (!s_banked) {
        gold_bank_add((uint32_t)sc.gold);
        s_banked = true;
        audio_beep_cue(sc.on_time ? AUDIO_CUE_RESULT_ON_TIME : AUDIO_CUE_RESULT_LATE);
    }
    if (!work_zone_crash) sprite(s_root, 16, 28, &art_cheer);
    lv_obj_t *banner = make_card(s_root, 28, 6, 184, 26, true);
    const char *title = work_zone_crash ? "事故终止 · 警察到场" :
                        sc.on_time ? "准点打卡" : "迟到了";
    lv_obj_t *bl = label_at(banner, 0, 4, 180, title, COL_INK);
    lv_obj_set_style_text_align(bl, LV_TEXT_ALIGN_CENTER, 0);
    char line[96];
    snprintf(line, sizeof(line), "%s  总分 %d", stars_of(sc.stars), sc.total_capped);
    lv_obj_t *score = label_at(s_root, 90, 40, 140, line, COL_ORANGE);
    (void)score;
    snprintf(line, sizeof(line), "时间%d 安全%d", sc.time_score, sc.safety);
    label_at(s_root, 90, 62, 140, line, COL_INK);
    snprintf(line, sizeof(line), "合规%d 流畅%d", sc.compliance, sc.flow);
    label_at(s_root, 90, 80, 140, line, COL_INK);
    snprintf(line, sizeof(line), "金币 +%d", sc.gold);
    label_at(s_root, 90, 100, 140, line, COL_ORANGE);
    if (work_zone_crash && s_accident_note)
        label_at(s_root, 16, 124, 208, s_accident_note, COL_INK);
    else if (!sc.on_time && sc.late_line)
        label_at(s_root, 16, 124, 208, sc.late_line, COL_INK);
    int per = 3;
    int pages = (s_game.delta_count + per - 1) / per;
    if (pages < 1) pages = 1;
    if (s_page >= pages) s_page = pages - 1;
    if (s_page < 0) s_page = 0;
    int y = 146;
    int elapsed = 0;
    for (int i = 0; i < s_game.delta_count && y < 230; i++) {
        elapsed += s_game.deltas[i].sec;
        if (i < s_page * per || i >= s_page * per + per) continue;
        char when[16], delta[16];
        game_format_clock(elapsed, when, sizeof(when));
        game_format_delta(s_game.deltas[i].sec, delta, sizeof(delta));
        snprintf(line, sizeof(line), "%s %s %s", when, delta, game_reason_label(s_game.deltas[i].reason));
        label_at(s_root, 8, y, 224, line, COL_DIM);
        y += 18;
    }
    int focus = clamp_focus(3);
    s_cards[0] = candy_button(s_root, 8, 236, 70, 28, "下一条", focus == 0);
    s_cards[1] = candy_button(s_root, 8, 270, 108, 36, "再玩一次", focus == 1);
    s_cards[2] = candy_button(s_root, 124, 270, 108, 36, "返回", focus == 2);
    s_card_n = 3;
}

static void build_current(void) {
    if (s_screen == UI_MENU) build_menu();
    else if (s_screen == UI_HELP) build_help();
    else if (s_screen == UI_SETTINGS) build_settings();
    else if (s_screen == UI_DEPART) build_depart();
    else if (s_screen == UI_MODE) build_mode();
    else if (s_screen == UI_PLAY) build_ride();
    else if (s_screen == UI_PAUSE) build_pause();
    else if (s_screen == UI_ACCIDENT) build_accident();
    else if (s_screen == UI_RESULT) build_result();
}

static void refresh(void) {
    if (s_built_screen == s_screen && s_built_rev == s_rev) return;
    build_current();
    s_built_screen = s_screen;
    s_built_rev = s_rev;
}

static void paint_cards(void) {
    for (int i = 0; i < s_card_n; i++) {
        if (!s_cards[i]) continue;
        lv_obj_set_style_bg_color(s_cards[i], lv_color_hex(i == s_focus ? COL_ORANGE : COL_CARD), 0);
    }
}

static void handle_appeal_attempt(void) {
    int position = appeal_cursor_position(now_ms());
    bool hit = position >= APPEAL_GREEN_MIN && position <= APPEAL_GREEN_MAX;
    if (hit) {
        s_appeal_hits++;
        audio_beep_cue(AUDIO_CUE_APPEAL_HIT);
    } else {
        audio_beep_cue(AUDIO_CUE_APPEAL_MISS);
    }
    s_appeal_round++;

    char line[64];
    snprintf(line, sizeof(line), "第 %d 次：%s", s_appeal_round, hit ? "命中绿区" : "错过绿区");
    if (s_accident_status) lv_label_set_text(s_accident_status, line);
    if (s_appeal_round >= APPEAL_ROUNDS) {
        if (s_appeal_hits >= APPEAL_HITS_REQUIRED) {
            gold_bank_add(10);
            s_accident_note = "申诉成功：获得 10 金币";
            audio_beep_cue(AUDIO_CUE_SELECT);
        } else {
            s_accident_note = "申诉失败：未获得补偿";
        }
        go(UI_RESULT);
        return;
    }

    s_appeal_round_start_ms = now_ms();
    snprintf(line, sizeof(line), "已命中 %d 次（至少 %d 次成功）", s_appeal_hits, APPEAL_HITS_REQUIRED);
    if (s_appeal_progress) lv_label_set_text(s_appeal_progress, line);
}

static void on_click(int btn) {
    if (s_screen == UI_PLAY) return;
    if (s_screen == UI_PAUSE) {
        if (btn == BTN_LEFT || btn == BTN_RIGHT) {
            s_focus = (s_focus + 1) % 2;
            audio_beep_cue(AUDIO_CUE_MOVE);
            paint_cards();
        } else if (s_focus == 0) {
            audio_beep_cue(AUDIO_CUE_SELECT);
            s_ride_last_ms = now_ms();
            go(UI_PLAY);
        } else {
            audio_beep_cue(AUDIO_CUE_SELECT);
            go(UI_MENU);
        }
        return;
    }
    if (s_screen == UI_ACCIDENT) {
        if (s_accident_phase == 0) {
            if (btn == BTN_LEFT || btn == BTN_RIGHT) {
                s_focus = (s_focus + (btn == BTN_LEFT ? 2 : 1)) % 3;
                audio_beep_cue(AUDIO_CUE_MOVE);
                paint_cards();
                return;
            }
            if (s_focus == 0) {
                if (gold_bank_spend(10)) {
                    audio_beep_cue(AUDIO_CUE_TICKET);
                    s_accident_note = "罚单缴清：金币 -10";
                    go(UI_RESULT);
                } else {
                    audio_beep_cue(AUDIO_CUE_VIOLATION);
                    s_accident_status_text = "金币不足，试试迟到申诉";
                    if (s_accident_status) lv_label_set_text(s_accident_status, s_accident_status_text);
                }
            } else if (s_focus == 1) {
                audio_beep_cue(AUDIO_CUE_SELECT);
                s_accident_phase = 1;
                s_appeal_round = 0;
                s_appeal_hits = 0;
                s_appeal_round_start_ms = now_ms();
                s_rev++;
            } else {
                audio_beep_cue(AUDIO_CUE_SELECT);
                s_accident_note = "接受处罚：事故结算完成";
                go(UI_RESULT);
            }
            return;
        }

        if (btn == BTN_LEFT) {
            s_appeal_round = 0;
            s_appeal_hits = 0;
            s_appeal_round_start_ms = now_ms();
            if (s_accident_status) lv_label_set_text(s_accident_status, "重新开始：第 1 次定格");
            if (s_appeal_progress) lv_label_set_text(s_appeal_progress, "已命中 0 次（至少 2 次成功）");
        } else if (btn == BTN_RIGHT) {
            s_accident_phase = 0;
            s_accident_status_text = "申诉已取消，可交罚单或接受处罚";
            s_focus = 1;
            s_rev++;
        } else {
            handle_appeal_attempt();
        }
        return;
    }
    if (s_screen == UI_MENU) {
        if (btn == BTN_LEFT) {
            s_focus = (s_focus + 2) % 3;
            audio_beep_cue(AUDIO_CUE_MOVE);
        } else if (btn == BTN_RIGHT) {
            s_focus = (s_focus + 1) % 3;
            audio_beep_cue(AUDIO_CUE_MOVE);
        } else {
            audio_beep_cue(AUDIO_CUE_SELECT);
            if (s_focus == 0) go(UI_DEPART);
            else if (s_focus == 1) go(UI_HELP);
            else go(UI_SETTINGS);
            return;
        }
        paint_cards();
        return;
    }
    if (s_screen == UI_HELP) {
        if (btn == BTN_OK) {
            audio_beep_cue(AUDIO_CUE_SELECT);
            go(UI_MENU);
        }
        return;
    }
    if (s_screen == UI_SETTINGS) {
        if (btn == BTN_LEFT || btn == BTN_RIGHT) {
            s_focus = 0;
            audio_beep_cue(AUDIO_CUE_MOVE);
            paint_cards();
        } else {
            audio_beep_cue(AUDIO_CUE_SELECT);
            go(UI_MENU);
        }
        return;
    }
    if (s_screen == UI_DEPART) {
        if (btn == BTN_LEFT) {
            show_vehicle((s_focus + GAME_VEH_COUNT - 1) % GAME_VEH_COUNT);
            audio_beep_cue(AUDIO_CUE_MOVE);
        } else if (btn == BTN_RIGHT) {
            show_vehicle((s_focus + 1) % GAME_VEH_COUNT);
            audio_beep_cue(AUDIO_CUE_MOVE);
        } else {
            s_vehicle = clamp_focus(GAME_VEH_COUNT);
            go(UI_MODE);
            s_focus = (int)(s_mode == RIDE_MODE_RACE);
        }
        return;
    }
    if (s_screen == UI_MODE) {
        if (btn == BTN_LEFT || btn == BTN_RIGHT) {
            s_focus = (s_focus + 1) % 2;
            audio_beep_cue(AUDIO_CUE_MOVE);
            paint_cards();
        } else {
            s_mode = s_focus == 1 ? RIDE_MODE_RACE : RIDE_MODE_ENDLESS;
            start_run();
        }
        return;
    }
    if (s_screen == UI_RESULT) {
        if (btn == BTN_LEFT) {
            s_focus = (s_focus + 2) % 3;
            audio_beep_cue(AUDIO_CUE_MOVE);
        } else if (btn == BTN_RIGHT) {
            s_focus = (s_focus + 1) % 3;
            audio_beep_cue(AUDIO_CUE_MOVE);
        } else if (s_focus == 0) {
            s_page++;
            audio_beep_cue(AUDIO_CUE_SELECT);
        } else if (s_focus == 1) {
            start_run();
            return;
        } else {
            audio_beep_cue(AUDIO_CUE_SELECT);
            go(UI_MENU);
            return;
        }
        s_rev++;
        return;
    }
}

static void on_tick(lv_timer_t *timer) {
    (void)timer;
    input_ev_t ev;
    while (input_pop(&ev)) {
        if (s_screen == UI_PLAY) {
            if (s_ride.finished) {
                if (!s_game_over_shown || ev.press != 1) continue;
                if (ev.btn == BTN_LEFT || ev.btn == BTN_RIGHT) {
                    s_focus = (s_focus + 1) % 2;
                    audio_beep_cue(AUDIO_CUE_MOVE);
                    paint_cards();
                } else if (s_focus == 0) {
                    start_run();
                } else {
                    audio_beep_cue(AUDIO_CUE_SELECT);
                    go(UI_MENU);
                }
                continue;
            }
            if (ev.btn == BTN_LEFT || ev.btn == BTN_RIGHT) {
                if (ev.press == 1) {
                    s_play_gesture_btn = ev.btn;
                    s_play_gesture_long = false;
                } else if (ev.press == 2 && s_play_gesture_btn == ev.btn) {
                    s_play_gesture_long = true;
                    ride_logic_throttle(&s_ride, ev.btn == BTN_LEFT ? 1 : -1, true);
                } else if (ev.press == 0 && s_play_gesture_btn == ev.btn) {
                    if (s_play_gesture_long) {
                        ride_logic_throttle(&s_ride, ev.btn == BTN_LEFT ? 1 : -1, false);
                    } else {
                        int8_t old_lane = s_ride.lane;
                        ride_logic_input(&s_ride, ev.btn, true);
                        if (s_ride.lane != old_lane)
                            audio_beep_cue(ev.btn == BTN_LEFT ? AUDIO_CUE_LANE_LEFT : AUDIO_CUE_LANE_RIGHT);
                    }
                    s_play_gesture_btn = -1;
                    s_play_gesture_long = false;
                }
                continue;
            }
            if (ev.press == 2 && ev.btn == BTN_OK) {
                ride_logic_input(&s_ride, BTN_OK, false);
                ride_logic_throttle(&s_ride, 1, false);
                ride_logic_throttle(&s_ride, -1, false);
                s_focus = 0;
                audio_beep_cue(AUDIO_CUE_SELECT);
                go(UI_PAUSE);
                continue;
            }
            int8_t old_lane = s_ride.lane;
            bool old_brake = s_ride.brake_down;
            bool old_stopped = s_ride.stopped_at_light;
            ride_logic_input(&s_ride, ev.btn, ev.press != 0);
            if (ev.press && s_ride.lane != old_lane) {
                audio_beep_cue(ev.btn == BTN_LEFT ? AUDIO_CUE_LANE_LEFT : AUDIO_CUE_LANE_RIGHT);
            }
            if (ev.btn == BTN_OK) {
                if (ev.press && old_stopped && !s_ride.stopped_at_light && s_ride.light_stopped_once)
                    audio_beep_cue(AUDIO_CUE_GO);
                else if (ev.press && !old_brake && s_ride.brake_down)
                    audio_beep_cue(AUDIO_CUE_BRAKE);
                else if (!ev.press && old_brake && !s_ride.brake_down)
                    audio_beep_cue(AUDIO_CUE_BRAKE_RELEASE);
            }
            continue;
        }
        if (ev.press != 1) continue;
        int64_t now = now_ms();
        if (now - s_nav_ms < 200) continue;
        s_nav_ms = now;
        on_click(ev.btn);
    }
    if (s_screen == UI_PLAY) {
        refresh();
        int64_t now = now_ms();
        int64_t elapsed = now - s_ride_last_ms;
        s_ride_last_ms = now;
        if (elapsed < 0) elapsed = 0;
        if (elapsed > 120) elapsed = 120;
        uint8_t old_collisions = s_ride.collisions;
        uint8_t old_violations = s_ride.violations;
        bool old_hazard = s_ride.hazard_active;
        bool old_light = s_ride.light_active;
        bool old_stopped = s_ride.stopped_at_light;
        ride_logic_step(&s_ride, (uint32_t)elapsed);
        if (s_ride.collisions != old_collisions) {
            if (s_ride.end_reason == RIDE_END_WORK_ZONE_CRASH) {
                audio_cue_t cue = s_ride.vehicle == VEH_CAR ? AUDIO_CUE_CRASH_CAR :
                                  s_ride.vehicle == VEH_BIKE ? AUDIO_CUE_CRASH_BIKE :
                                  AUDIO_CUE_CRASH_WALK;
                audio_beep_cue(cue);
            } else {
                audio_beep_cue(AUDIO_CUE_COLLISION);
            }
        }
        if (s_ride.violations != old_violations) audio_beep_cue(AUDIO_CUE_VIOLATION);
        if (!old_light && s_ride.light_active) audio_beep_cue(AUDIO_CUE_LIGHT_APPROACH);
        if (!old_stopped && s_ride.stopped_at_light) audio_beep_cue(AUDIO_CUE_STOP);
        if (!old_hazard && s_ride.hazard_active) audio_beep_cue(AUDIO_CUE_HAZARD);
        if (s_ride.finished && s_ride.police_response &&
            s_ride.mode != RIDE_MODE_ROUTE && s_game_over_shown) {
            ride_view_update(&s_ride_view, &s_ride);
        } else if (s_ride.finished && s_ride.police_response) {
            ride_view_update(&s_ride_view, &s_ride);
            if (s_police_display_until_ms == 0)
                s_police_display_until_ms = now + 1800;
            else if (now >= s_police_display_until_ms) {
                s_police_display_until_ms = 0;
                if (s_ride.mode == RIDE_MODE_ROUTE) {
                    ride_logic_export_result(&s_ride, &s_game);
                    s_accident_phase = 0;
                    s_accident_note = NULL;
                    s_accident_status_text = "选择事故处理方式";
                    go(UI_ACCIDENT);
                } else {
                    show_game_over_overlay();
                }
            }
        } else if (s_ride.finished) {
            if (s_ride.mode == RIDE_MODE_ROUTE) {
                ride_logic_export_result(&s_ride, &s_game);
                go(UI_RESULT);
            } else {
                show_game_over_overlay();
            }
        } else {
            s_police_display_until_ms = 0;
            ride_view_update(&s_ride_view, &s_ride);
        }
    }
    if (s_screen == UI_ACCIDENT) update_appeal_gauge(now_ms());
    refresh();
}

void ui_start(void) {
    lv_display_t *disp = lv_display_get_default();
    lv_theme_t *theme = lv_theme_default_init(disp, lv_color_hex(COL_ORANGE), lv_color_hex(COL_BLUE),
                                              false, &font_ui_14);
    if (theme) lv_display_set_theme(disp, theme);
    s_screen = UI_MENU;
    // About 30 FPS; simulation still uses measured elapsed time in on_tick.
    s_timer = lv_timer_create(on_tick, 33, NULL);
    refresh();
}
