#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace speechnotes {

constexpr int kWhisperSampleRate = 16000;

struct AudioChunk {
    const float * samples = nullptr;
    std::size_t frame_count = 0;
    int sample_rate = 0;
    int channels = 1;
};

struct EngineMetrics {
    double buffered_audio_ms = 0.0;
    double inference_ms = 0.0;
    double window_start_ms = 0.0;
    double window_end_ms = 0.0;
};

struct TranscriptEvent {
    std::string text;
    double start_ms = 0.0;
    double end_ms = 0.0;
    bool is_final = false;
    EngineMetrics metrics;
};

struct StreamingConfig {
    std::string model_path;
    std::string language = "en";
    int step_ms = 1500;
    int window_ms = 6000;
    int overlap_ms = 250;
    int max_buffer_ms = 30000;
    int max_tokens = 32;
    int audio_context = 0;
    int threads = 0;
    bool translate = false;
    bool use_gpu = true;
    bool flash_attention = true;
    bool enable_vad = true;
    float vad_threshold = 0.008f;
};

} // namespace speechnotes
