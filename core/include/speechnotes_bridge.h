#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum sn_transcriber_state {
    SN_TRANSCRIBER_STATE_IDLE = 0,
    SN_TRANSCRIBER_STATE_LOADING_MODEL = 1,
    SN_TRANSCRIBER_STATE_RUNNING = 2,
    SN_TRANSCRIBER_STATE_STOPPING = 3,
    SN_TRANSCRIBER_STATE_STOPPED = 4,
    SN_TRANSCRIBER_STATE_FAILED = 5,
} sn_transcriber_state;

typedef struct sn_transcriber_config {
    const char * model_path;
    const char * language;
    int step_ms;
    int window_ms;
    int overlap_ms;
    int max_buffer_ms;
    int max_tokens;
    int audio_context;
    int threads;
    bool translate;
    bool use_gpu;
    bool flash_attention;
    bool enable_vad;
    float vad_threshold;
} sn_transcriber_config;

typedef void (*sn_transcript_callback)(
    void * user_data,
    const char * text,
    double start_ms,
    double end_ms,
    bool is_final,
    double buffered_audio_ms,
    double inference_ms
);

typedef void (*sn_state_callback)(
    void * user_data,
    sn_transcriber_state state,
    const char * message
);

typedef struct sn_callbacks {
    void * user_data;
    sn_transcript_callback on_transcript;
    sn_state_callback on_state;
} sn_callbacks;

typedef struct sn_transcriber_handle sn_transcriber_handle;

sn_transcriber_handle * sn_transcriber_create(
    const sn_transcriber_config * config,
    const sn_callbacks * callbacks
);

void sn_transcriber_destroy(sn_transcriber_handle * handle);

bool sn_transcriber_start(sn_transcriber_handle * handle);
void sn_transcriber_flush(sn_transcriber_handle * handle);
void sn_transcriber_stop(sn_transcriber_handle * handle);

bool sn_transcriber_submit_audio(
    sn_transcriber_handle * handle,
    const float * samples,
    size_t frame_count,
    int sample_rate,
    int channels
);

bool sn_transcriber_is_running(const sn_transcriber_handle * handle);
const char * sn_transcriber_last_error(const sn_transcriber_handle * handle);

#ifdef __cplusplus
}
#endif
