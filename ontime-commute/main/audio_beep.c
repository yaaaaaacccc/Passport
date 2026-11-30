#include "audio_beep.h"

#include "bsp_audio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <stddef.h>
#include <stdint.h>

static const char *TAG = "beep";

#define BEEP_RATE_HZ 8000u
#define BEEP_PCM_CAPACITY 1024u
#define BEEP_QUEUE_LENGTH 8u
typedef enum {
    BEEP_REQ_TONE = 0,
    BEEP_REQ_CUE,
} beep_req_kind_t;

typedef struct {
    int16_t hz;
    int16_t ms;
    uint8_t kind;
    uint8_t cue;
} beep_req_t;

typedef struct {
    uint16_t hz;
    uint16_t ms;
} beep_note_t;

static bool s_ready;
static int16_t s_pcm[BEEP_PCM_CAPACITY];
static QueueHandle_t s_q;

static bool play_tone(int hz, int ms) {
    if (!s_ready) return false;
    if (hz < 180) hz = 180;
    if (hz > 1800) hz = 1800;
    if (ms < 12) ms = 12;
    if (ms > 100) ms = 100;

    int samples = (int)(BEEP_RATE_HZ * (uint32_t)ms / 1000u);
    if (samples > (int)BEEP_PCM_CAPACITY) samples = (int)BEEP_PCM_CAPACITY;
    if (samples < 2) return false;

    uint32_t phase = 0;
    uint32_t phase_step = (uint32_t)(((uint64_t)(uint32_t)hz << 16) / BEEP_RATE_HZ);
    int attack = (int)(BEEP_RATE_HZ * 2u / 1000u);
    int release = (int)(BEEP_RATE_HZ * 4u / 1000u);
    if (attack < 1) attack = 1;
    if (release < 1) release = 1;
    const int32_t amplitude = 4200;

    for (int i = 0; i < samples; i++) {
        int32_t wave = phase < 32768u ? (int32_t)phase * 2 - 32768
                                      : 98303 - (int32_t)phase * 2;
        int32_t envelope = 32768;
        if (i < attack) envelope = (int32_t)i * 32768 / attack;
        if (i >= samples - release) {
            int32_t tail = (samples - i) * 32768 / release;
            if (tail < envelope) envelope = tail;
        }
        int32_t value = wave * amplitude / 32768;
        value = value * envelope / 32768;
        s_pcm[i] = (int16_t)value;
        phase = (phase + phase_step) & 0xFFFFu;
    }

    if (bsp_audio_write(s_pcm, (size_t)samples * sizeof(s_pcm[0])) != ESP_OK) {
        s_ready = false;
        return false;
    }
    return true;
}

static void play_sequence(const beep_note_t *notes, size_t count, uint16_t gap_ms) {
    for (size_t i = 0; i < count; i++) {
        play_tone(notes[i].hz, notes[i].ms);
        if (i + 1u < count && gap_ms) vTaskDelay(pdMS_TO_TICKS(gap_ms));
    }
}

static void play_cue(audio_cue_t cue) {
    static const beep_note_t move[] = {{760, 16}};
    static const beep_note_t select[] = {{840, 22}, {1120, 34}};
    static const beep_note_t lane_left[] = {{560, 18}, {720, 20}};
    static const beep_note_t lane_right[] = {{820, 18}, {980, 20}};
    static const beep_note_t brake[] = {{470, 22}};
    static const beep_note_t brake_release[] = {{690, 18}};
    static const beep_note_t hazard[] = {{1040, 18}, {1040, 18}};
    static const beep_note_t light[] = {{700, 18}, {700, 18}};
    static const beep_note_t stop[] = {{470, 24}, {330, 36}};
    static const beep_note_t go[] = {{720, 22}, {1080, 38}};
    static const beep_note_t collision[] = {{260, 36}, {190, 54}};
    static const beep_note_t violation[] = {{430, 30}, {250, 52}};
    static const beep_note_t on_time[] = {{690, 24}, {880, 26}, {1100, 42}};
    static const beep_note_t late[] = {{420, 30}, {310, 38}, {240, 48}};
    static const beep_note_t crash_car[] = {{300, 70}, {220, 90}, {180, 70}};
    static const beep_note_t crash_bike[] = {{980, 28}, {520, 55}, {260, 65}};
    static const beep_note_t crash_walk[] = {{620, 35}, {390, 42}, {250, 48}};
    static const beep_note_t ticket[] = {{520, 24}, {760, 38}};
    static const beep_note_t appeal_hit[] = {{920, 24}, {1180, 42}};
    static const beep_note_t appeal_miss[] = {{360, 42}, {280, 50}};

    switch (cue) {
    case AUDIO_CUE_MOVE: play_sequence(move, 1, 0); break;
    case AUDIO_CUE_SELECT: play_sequence(select, 2, 10); break;
    case AUDIO_CUE_LANE_LEFT: play_sequence(lane_left, 2, 8); break;
    case AUDIO_CUE_LANE_RIGHT: play_sequence(lane_right, 2, 8); break;
    case AUDIO_CUE_BRAKE: play_sequence(brake, 1, 0); break;
    case AUDIO_CUE_BRAKE_RELEASE: play_sequence(brake_release, 1, 0); break;
    case AUDIO_CUE_HAZARD: play_sequence(hazard, 2, 22); break;
    case AUDIO_CUE_LIGHT_APPROACH: play_sequence(light, 2, 26); break;
    case AUDIO_CUE_STOP: play_sequence(stop, 2, 12); break;
    case AUDIO_CUE_GO: play_sequence(go, 2, 10); break;
    case AUDIO_CUE_COLLISION: play_sequence(collision, 2, 12); break;
    case AUDIO_CUE_VIOLATION: play_sequence(violation, 2, 14); break;
    case AUDIO_CUE_RESULT_ON_TIME: play_sequence(on_time, 3, 12); break;
    case AUDIO_CUE_RESULT_LATE: play_sequence(late, 3, 12); break;
    case AUDIO_CUE_CRASH_CAR: play_sequence(crash_car, 3, 16); break;
    case AUDIO_CUE_CRASH_BIKE: play_sequence(crash_bike, 3, 14); break;
    case AUDIO_CUE_CRASH_WALK: play_sequence(crash_walk, 3, 14); break;
    case AUDIO_CUE_TICKET: play_sequence(ticket, 2, 12); break;
    case AUDIO_CUE_APPEAL_HIT: play_sequence(appeal_hit, 2, 10); break;
    case AUDIO_CUE_APPEAL_MISS: play_sequence(appeal_miss, 2, 12); break;
    default: break;
    }
}

void audio_beep_tone(int hz, int ms) {
    if (!s_q) return;
    beep_req_t req = {.hz = (int16_t)hz, .ms = (int16_t)ms, .kind = BEEP_REQ_TONE, .cue = 0};
    (void)xQueueSend(s_q, &req, 0);
}

void audio_beep_cue(audio_cue_t cue) {
    if (!s_q) return;
    beep_req_t req = {.hz = 0, .ms = 0, .kind = BEEP_REQ_CUE, .cue = (uint8_t)cue};
    (void)xQueueSend(s_q, &req, 0);
}

void audio_beep_boot(void) {
    s_q = xQueueCreate(BEEP_QUEUE_LENGTH, sizeof(beep_req_t));
    if (!s_q) return;
    if (bsp_audio_init() != ESP_OK || bsp_audio_set_format(BEEP_RATE_HZ, 16, 1) != ESP_OK) {
        ESP_LOGW(TAG, "音频未就绪，本局静音");
    } else {
        bsp_audio_set_volume(28);
        s_ready = true;
    }
    beep_req_t req;
    for (;;) {
        if (xQueueReceive(s_q, &req, portMAX_DELAY) == pdTRUE) {
            if (req.kind == BEEP_REQ_CUE) play_cue((audio_cue_t)req.cue);
            else play_tone(req.hz, req.ms);
        }
    }
}
