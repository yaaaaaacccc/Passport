#include "mw_config.h"
#include "mw_draw.h"
#include "mw_session.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void render_ppm(const char *path, const mw_view_t *v)
{
    uint16_t strip[MW_SCREEN_W * MW_STRIP_H];
    FILE *f = fopen(path, "wb");
    if (!f) {
        perror(path);
        exit(1);
    }
    fprintf(f, "P6\n%d %d\n255\n", MW_SCREEN_W, MW_SCREEN_H);
    uint8_t rgb[MW_SCREEN_W * 3];

    for (int y = 0; y < MW_SCREEN_H; y += MW_STRIP_H) {
        int h = (y + MW_STRIP_H <= MW_SCREEN_H) ? MW_STRIP_H : (MW_SCREEN_H - y);
        mw_surf_t surf = {
            .px = strip,
            .stride = MW_SCREEN_W,
            .w = MW_SCREEN_W,
            .h = h,
            .y0 = y,
        };
        mw_draw_strip(&surf, v);
        for (int row = 0; row < h; row++) {
            for (int x = 0; x < MW_SCREEN_W; x++) {
                uint16_t p = strip[row * MW_SCREEN_W + x];
                uint8_t r = (uint8_t)(((p >> 11) & 0x1Fu) * 255u / 31u);
                uint8_t g = (uint8_t)(((p >> 5) & 0x3Fu) * 255u / 63u);
                uint8_t b = (uint8_t)((p & 0x1Fu) * 255u / 31u);
                rgb[x * 3 + 0] = r;
                rgb[x * 3 + 1] = g;
                rgb[x * 3 + 2] = b;
            }
            fwrite(rgb, 1, sizeof(rgb), f);
        }
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    const char *dir = (argc > 1) ? argv[1] : "preview-frames";
    char path[256];
    mw_view_t v;

    /* 01 Idle */
    mw_session_t s;
    mw_session_init(&s);
    s.anim_ms = 400;
    mw_session_view(&s, &v);
    snprintf(path, sizeof(path), "%s/01_idle.ppm", dir);
    render_ppm(path, &v);

    /* 02 Custom (Minutes active) */
    s.screen = MW_SCR_CUSTOM;
    s.edit_min = 6;
    s.edit_sec = 0;
    s.edit_field = 0;
    mw_session_view(&s, &v);
    snprintf(path, sizeof(path), "%s/02_custom.ppm", dir);
    render_ppm(path, &v);

    /* 03 Running (04:28 / 06:00) */
    s.screen = MW_SCR_RUNNING;
    s.preset_idx = 0;
    s.total_ms = 360000u;
    s.remaining_ms = 268000u;
    s.anim_ms = 1200;
    mw_session_view(&s, &v);
    snprintf(path, sizeof(path), "%s/03_running.ppm", dir);
    render_ppm(path, &v);

    /* 04 Warning (00:18) */
    s.screen = MW_SCR_WARNING;
    s.total_ms = 360000u;
    s.remaining_ms = 18000u;
    s.anim_ms = 650;
    mw_session_view(&s, &v);
    snprintf(path, sizeof(path), "%s/04_warning.ppm", dir);
    render_ppm(path, &v);

    /* 05 Paused (04:28) */
    s.screen = MW_SCR_PAUSED;
    s.total_ms = 360000u;
    s.remaining_ms = 268000u;
    s.anim_ms = 350;
    mw_session_view(&s, &v);
    snprintf(path, sizeof(path), "%s/05_paused.ppm", dir);
    render_ppm(path, &v);

    /* 06 Finished (00:00) */
    s.screen = MW_SCR_FINISHED;
    s.total_ms = 360000u;
    s.remaining_ms = 0u;
    s.anim_ms = 420;
    mw_session_view(&s, &v);
    snprintf(path, sizeof(path), "%s/06_finished.ppm", dir);
    render_ppm(path, &v);

    printf("Rendered all 6 screens to %s/\n", dir);
    return 0;
}
