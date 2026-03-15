#include "speechnotes_bridge.h"

#include "transcriber.h"

#include <memory>
#include <string>

namespace {

sn_transcriber_state to_c_state(speechnotes::TranscriberState state) {
    switch (state) {
        case speechnotes::TranscriberState::idle:
            return SN_TRANSCRIBER_STATE_IDLE;
        case speechnotes::TranscriberState::loading_model:
            return SN_TRANSCRIBER_STATE_LOADING_MODEL;
        case speechnotes::TranscriberState::running:
            return SN_TRANSCRIBER_STATE_RUNNING;
        case speechnotes::TranscriberState::stopping:
            return SN_TRANSCRIBER_STATE_STOPPING;
        case speechnotes::TranscriberState::stopped:
            return SN_TRANSCRIBER_STATE_STOPPED;
        case speechnotes::TranscriberState::failed:
            return SN_TRANSCRIBER_STATE_FAILED;
    }

    return SN_TRANSCRIBER_STATE_FAILED;
}

speechnotes::StreamingConfig to_cpp_config(const sn_transcriber_config & config) {
    speechnotes::StreamingConfig cpp_config;
    cpp_config.model_path = config.model_path != nullptr ? config.model_path : "";
    cpp_config.language = config.language != nullptr ? config.language : "en";
    cpp_config.step_ms = config.step_ms > 0 ? config.step_ms : cpp_config.step_ms;
    cpp_config.window_ms = config.window_ms > 0 ? config.window_ms : cpp_config.window_ms;
    cpp_config.overlap_ms = config.overlap_ms >= 0 ? config.overlap_ms : cpp_config.overlap_ms;
    cpp_config.max_buffer_ms = config.max_buffer_ms > 0 ? config.max_buffer_ms : cpp_config.max_buffer_ms;
    cpp_config.max_tokens = config.max_tokens >= 0 ? config.max_tokens : cpp_config.max_tokens;
    cpp_config.audio_context = config.audio_context >= 0 ? config.audio_context : cpp_config.audio_context;
    cpp_config.threads = config.threads;
    cpp_config.translate = config.translate;
    cpp_config.use_gpu = config.use_gpu;
    cpp_config.flash_attention = config.flash_attention;
    cpp_config.enable_vad = config.enable_vad;
    cpp_config.vad_threshold = config.vad_threshold > 0.0f ? config.vad_threshold : cpp_config.vad_threshold;
    return cpp_config;
}

} // namespace

struct sn_transcriber_handle {
    sn_callbacks callbacks {};
    std::unique_ptr<speechnotes::Transcriber> transcriber;
    std::string last_error_cache;
};

sn_transcriber_handle * sn_transcriber_create(
    const sn_transcriber_config * config,
    const sn_callbacks * callbacks
) {
    if (config == nullptr) {
        return nullptr;
    }

    auto * handle = new sn_transcriber_handle();
    if (callbacks != nullptr) {
        handle->callbacks = *callbacks;
    }

    auto cpp_config = to_cpp_config(*config);
    speechnotes::TranscriberCallbacks cpp_callbacks;

    cpp_callbacks.on_transcript = [handle](const speechnotes::TranscriptEvent & event) {
        if (handle->callbacks.on_transcript == nullptr) {
            return;
        }

        handle->callbacks.on_transcript(
            handle->callbacks.user_data,
            event.text.c_str(),
            event.start_ms,
            event.end_ms,
            event.is_final,
            event.metrics.buffered_audio_ms,
            event.metrics.inference_ms
        );
    };

    cpp_callbacks.on_state = [handle](speechnotes::TranscriberState state, const std::string & message) {
        if (state == speechnotes::TranscriberState::failed) {
            handle->last_error_cache = message;
        }

        if (handle->callbacks.on_state == nullptr) {
            return;
        }

        handle->callbacks.on_state(handle->callbacks.user_data, to_c_state(state), message.c_str());
    };

    handle->transcriber = std::make_unique<speechnotes::Transcriber>(cpp_config, cpp_callbacks);
    return handle;
}

void sn_transcriber_destroy(sn_transcriber_handle * handle) {
    if (handle == nullptr) {
        return;
    }

    handle->transcriber.reset();
    delete handle;
}

bool sn_transcriber_start(sn_transcriber_handle * handle) {
    if (handle == nullptr || handle->transcriber == nullptr) {
        return false;
    }

    const bool started = handle->transcriber->start();
    if (!started) {
        handle->last_error_cache = handle->transcriber->last_error();
    }
    return started;
}

void sn_transcriber_flush(sn_transcriber_handle * handle) {
    if (handle == nullptr || handle->transcriber == nullptr) {
        return;
    }

    handle->transcriber->flush();
}

void sn_transcriber_stop(sn_transcriber_handle * handle) {
    if (handle == nullptr || handle->transcriber == nullptr) {
        return;
    }

    handle->transcriber->stop();
}

bool sn_transcriber_submit_audio(
    sn_transcriber_handle * handle,
    const float * samples,
    size_t frame_count,
    int sample_rate,
    int channels
) {
    if (handle == nullptr || handle->transcriber == nullptr || samples == nullptr || frame_count == 0) {
        return false;
    }

    return handle->transcriber->submit_audio({
        samples,
        frame_count,
        sample_rate,
        channels,
    });
}

bool sn_transcriber_is_running(const sn_transcriber_handle * handle) {
    if (handle == nullptr || handle->transcriber == nullptr) {
        return false;
    }

    return handle->transcriber->is_running();
}

const char * sn_transcriber_last_error(const sn_transcriber_handle * handle) {
    if (handle == nullptr || handle->transcriber == nullptr) {
        return "";
    }

    auto * mutable_handle = const_cast<sn_transcriber_handle *>(handle);
    mutable_handle->last_error_cache = mutable_handle->transcriber->last_error();
    return mutable_handle->last_error_cache.c_str();
}
