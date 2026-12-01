#ifndef MW_KEYS_H
#define MW_KEYS_H

#include <stdint.h>

typedef enum {
    MW_RAW_NONE = 0,
    MW_RAW_UP   = 1,
    MW_RAW_DOWN = 2,
    MW_RAW_OK   = 3,
} mw_raw_key_t;

typedef enum {
    MW_EV_NONE = 0,
    MW_EV_UP_SHORT,
    MW_EV_UP_REPEAT,
    MW_EV_DOWN_SHORT,
    MW_EV_DOWN_REPEAT,
    MW_EV_OK_SHORT,
    MW_EV_OK_LONG,
} mw_key_event_t;

typedef struct {
    mw_raw_key_t cand;
    uint32_t cand_since;
    mw_raw_key_t active;
    uint32_t press_ms;
    uint32_t next_repeat_ms;
    uint8_t long_fired;
    uint8_t repeat_fired;
} mw_keys_t;

void mw_keys_init(mw_keys_t *k);
mw_raw_key_t mw_keys_decode_mv(int mv);
int mw_keys_sample(mw_keys_t *k, int mv, uint32_t now_ms,
                   mw_key_event_t *out, int max_out);

#endif
