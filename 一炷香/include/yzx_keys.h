#ifndef YZX_KEYS_H
#define YZX_KEYS_H

#include <stdint.h>

typedef enum {
    YZX_KEY_NONE = 0,
    YZX_KEY_UP,
    YZX_KEY_DOWN,
    YZX_KEY_OK
} yzx_key_id;

typedef enum {
    YZX_EV_CLICK = 1,
    YZX_EV_LONG,
    YZX_EV_REPEAT
} yzx_key_kind;

typedef struct {
    yzx_key_id key;
    yzx_key_kind kind;
} yzx_key_event_t;

typedef struct {
    uint8_t synced;
    yzx_key_id stable;
    yzx_key_id candidate;
    uint32_t candidate_since;
    uint32_t pressed_since;
    uint32_t repeat_since;
    uint8_t long_sent;
} yzx_keys_t;

/* 电压窗口与官方 BSP 一致，上界不含：松开约为 3300mV，不是低电平 GPIO。 */
yzx_key_id yzx_key_from_mv(int mv);

void yzx_keys_init(yzx_keys_t *keys);

/* 返回写入 out 的事件数。now_ms 是可回绕的单调毫秒。失败电压传负数。 */
int yzx_keys_sample(yzx_keys_t *keys, int mv, uint32_t now_ms,
                    yzx_key_event_t *out, int max_out);

#endif
