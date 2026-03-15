#pragma once

#include "audio_types.h"

#include <string>
#include <vector>

struct whisper_context;

namespace speechnotes {

struct WhisperResult {
    std::string text;
    double start_ms = 0.0;
    double end_ms = 0.0;
    double inference_ms = 0.0;
};

class WhisperEngine {
public:
    WhisperEngine();
    ~WhisperEngine();

    WhisperEngine(const WhisperEngine &) = delete;
    WhisperEngine & operator=(const WhisperEngine &) = delete;

    bool initialize(const StreamingConfig & config, std::string * error_message);
    WhisperResult transcribe(
        const std::vector<float> & samples,
        double start_ms,
        double end_ms,
        std::string * error_message
    );
    void shutdown();

private:
    whisper_context * context_ = nullptr;
    StreamingConfig config_;
};

} // namespace speechnotes
