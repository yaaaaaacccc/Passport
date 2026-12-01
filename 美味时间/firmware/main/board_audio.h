#ifndef BOARD_AUDIO_H
#define BOARD_AUDIO_H

#include "esp_err.h"
#include "mw_session.h"

esp_err_t board_audio_init(void);
void board_audio_play_sfx(mw_sound_t sfx);
void board_audio_set_alarm(int active);

#endif
