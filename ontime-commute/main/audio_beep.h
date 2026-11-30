#pragma once

#include <stdbool.h>

typedef enum {
    AUDIO_CUE_MOVE = 0,
    AUDIO_CUE_SELECT,
    AUDIO_CUE_LANE_LEFT,
    AUDIO_CUE_LANE_RIGHT,
    AUDIO_CUE_BRAKE,
    AUDIO_CUE_BRAKE_RELEASE,
    AUDIO_CUE_HAZARD,
    AUDIO_CUE_LIGHT_APPROACH,
    AUDIO_CUE_STOP,
    AUDIO_CUE_GO,
    AUDIO_CUE_COLLISION,
    AUDIO_CUE_VIOLATION,
    AUDIO_CUE_RESULT_ON_TIME,
    AUDIO_CUE_RESULT_LATE,
    AUDIO_CUE_CRASH_CAR,
    AUDIO_CUE_CRASH_BIKE,
    AUDIO_CUE_CRASH_WALK,
    AUDIO_CUE_TICKET,
    AUDIO_CUE_APPEAL_HIT,
    AUDIO_CUE_APPEAL_MISS,
} audio_cue_t;

void audio_beep_cue(audio_cue_t cue);
void audio_beep_tone(int hz, int ms);
void audio_beep_boot(void);
