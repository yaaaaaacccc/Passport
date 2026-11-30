#include "yzx_bg_asset.h"
#include "yzx_color.h"
#include "yzx_config.h"
#include "yzx_draw.h"
#include "yzx_session.h"

#include <string.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t g_frame[YZX_SCREEN_W * YZX_SCREEN_H];

static void render(const yzx_view_t *view)
{
    const uint16_t *bg = view->phase == YZX_BURNED ? yzx_bg_burned : yzx_bg_desk;
    memcpy(g_frame, bg, sizeof g_frame);
    yzx_surf_t surf = {
        .px = g_frame,
        .stride = YZX_SCREEN_W,
        .w = YZX_SCREEN_W,
        .h = YZX_SCREEN_H,
        .y0 = 0,
    };
    yzx_draw_dynamic(&surf, view);
}

static int write_ppm(const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        perror(path);
        return 1;
    }
    fprintf(fp, "P6\n%d %d\n255\n", YZX_SCREEN_W, YZX_SCREEN_H);
    for (int i = 0; i < YZX_SCREEN_W * YZX_SCREEN_H; i++) {
        uint8_t r, g, b;
        yzx_unpack565(g_frame[i], &r, &g, &b);
        unsigned char rgb[3] = {r, g, b};
        if (fwrite(rgb, 1, 3, fp) != 3) {
            fclose(fp);
            return 1;
        }
    }
    fclose(fp);
    return 0;
}

static void click(yzx_session_t *s, yzx_key_id key)
{
    yzx_key_event_t ev = {key, YZX_EV_CLICK};
    yzx_session_on_key(s, ev);
}

static yzx_view_t make_view(const char *name, uint32_t anim_override, int use_override)
{
    yzx_session_t s;
    yzx_session_init(&s);
    yzx_session_sync(&s, 0);
    uint32_t duration = (uint32_t)YZX_DEFAULT_MINUTES * 60u * 1000u;
    uint32_t remain_1236 = (12u * 60u + 36u) * 1000u;

    if (strcmp(name, "cold") == 0 || strcmp(name, "idle") == 0) {
        /* 待燃：满香，25 分钟。 */
    } else if (strcmp(name, "setting") == 0) {
        click(&s, YZX_KEY_OK);
    } else if (strcmp(name, "ignite") == 0) {
        click(&s, YZX_KEY_OK);
        click(&s, YZX_KEY_OK);
        yzx_session_tick(&s, YZX_IGNITE_MS / 2u);
    } else if (strcmp(name, "burning") == 0 || strcmp(name, "paused") == 0) {
        click(&s, YZX_KEY_OK);
        click(&s, YZX_KEY_OK);
        yzx_session_tick(&s, YZX_IGNITE_MS + (duration - remain_1236));
        if (strcmp(name, "paused") == 0) {
            click(&s, YZX_KEY_OK);
            yzx_session_tick(&s, YZX_IGNITE_MS + (duration - remain_1236) + YZX_PAUSE_FADE_MS);
        }
    } else if (strcmp(name, "burned") == 0) {
        click(&s, YZX_KEY_OK);
        click(&s, YZX_KEY_OK);
        yzx_session_tick(&s, YZX_IGNITE_MS + duration);
        yzx_session_tick(&s, YZX_IGNITE_MS + duration + YZX_BURNOUT_SMOKE_MS);
    } else {
        fprintf(stderr, "未知画面: %s\n", name);
        exit(2);
    }

    yzx_view_t view;
    yzx_session_view(&s, &view);
    if (use_override) {
        view.anim_ms = anim_override;
    }
    return view;
}

static int emit_unused(const char *path)
{
    (void)path;
    fprintf(stderr, "背景改由 tools/convert_assets.py 从源图生成。\n");
    return 2;
}

static int usage(void)
{
    fprintf(stderr,
            "用法:\n"
            "  preview emit-rle <yzx_bg_rle.c>\n"
            "  preview ppm <cold|setting|ignite|burning|paused|burned> <out.ppm> [anim_ms]\n"
            "  preview frames <目录> <帧数>\n");
    return 2;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        return usage();
    }
    if (strcmp(argv[1], "emit-rle") == 0) {
        return emit_unused(argv[2]);
    }
    if (strcmp(argv[1], "ppm") == 0) {
        if (argc < 4) {
            return usage();
        }
        int use_override = argc >= 5;
        uint32_t anim = use_override ? (uint32_t)strtoul(argv[4], 0, 10) : 0;
        yzx_view_t view = make_view(argv[2], anim, use_override);
        render(&view);
        return write_ppm(argv[3]);
    }
    if (strcmp(argv[1], "frames") == 0 || strcmp(argv[1], "ignite-frames") == 0) {
        if (argc < 4) {
            return usage();
        }
        int frames = atoi(argv[3]);
        if (frames < 2) {
            return usage();
        }
        int ignite = strcmp(argv[1], "ignite-frames") == 0;
        yzx_view_t view = make_view(ignite ? "ignite" : "burning", 0, 0);
        for (int i = 0; i < frames; i++) {
            char path[512];
            snprintf(path, sizeof path, "%s/frame_%03d.ppm", argv[2], i);
            if (ignite) {
                view.phase = YZX_IGNITING;
                view.ignite_ms = (uint32_t)((uint64_t)i * YZX_IGNITE_MS / (uint32_t)(frames - 1));
                view.anim_ms = view.ignite_ms;
                view.remaining_ms = view.duration_ms;
            } else {
                view.phase = YZX_BURNING;
                view.anim_ms = (uint32_t)((uint64_t)i * YZX_SMOKE_LOOP_MS / (uint32_t)frames);
            }
            render(&view);
            if (write_ppm(path)) {
                return 1;
            }
        }
        printf("frames %d\n", frames);
        return 0;
    }
    return usage();
}
