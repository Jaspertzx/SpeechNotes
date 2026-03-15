#include "whisper_engine.h"

#include "ggml-backend.h"
#include "whisper.h"

#include <chrono>
#include <filesystem>
#include <mutex>
#include <sstream>
#include <thread>

namespace speechnotes {

namespace {

int default_threads(int configured_threads) {
    if (configured_threads > 0) {
        return configured_threads;
    }

    const auto concurrency = std::thread::hardware_concurrency();
    return std::max(1, std::min(4, static_cast<int>(concurrency == 0 ? 1 : concurrency)));
}

std::string trim_copy(const std::string & value) {
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }

    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1U);
}

} // namespace

WhisperEngine::WhisperEngine() = default;

WhisperEngine::~WhisperEngine() {
    shutdown();
}

bool WhisperEngine::initialize(const StreamingConfig & config, std::string * error_message) {
    shutdown();

    if (!std::filesystem::exists(config.model_path)) {
        if (error_message != nullptr) {
            *error_message = "Whisper model not found at " + config.model_path;
        }
        return false;
    }

    static std::once_flag backend_once;
    std::call_once(backend_once, [] {
        ggml_backend_load_all();
    });

    whisper_context_params context_params = whisper_context_default_params();
    context_params.use_gpu = config.use_gpu;
    context_params.flash_attn = config.flash_attention;

    context_ = whisper_init_from_file_with_params(config.model_path.c_str(), context_params);
    if (context_ == nullptr) {
        if (error_message != nullptr) {
            *error_message = "Failed to initialize whisper.cpp context";
        }
        return false;
    }

    config_ = config;
    return true;
}

WhisperResult WhisperEngine::transcribe(
    const std::vector<float> & samples,
    double start_ms,
    double end_ms,
    std::string * error_message
) {
    WhisperResult result;
    result.start_ms = start_ms;
    result.end_ms = end_ms;

    if (context_ == nullptr) {
        if (error_message != nullptr) {
            *error_message = "Whisper engine is not initialized";
        }
        return result;
    }

    if (samples.empty()) {
        return result;
    }

    whisper_full_params params = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    params.print_progress = false;
    params.print_realtime = false;
    params.print_special = false;
    params.print_timestamps = false;
    params.translate = config_.translate;
    params.no_context = true;
    params.no_timestamps = true;
    params.single_segment = true;
    params.max_tokens = config_.max_tokens;
    params.audio_ctx = config_.audio_context;
    params.n_threads = default_threads(config_.threads);
    params.language = config_.language.empty() ? "en" : config_.language.c_str();
    params.detect_language = config_.language.empty() || config_.language == "auto";
    params.temperature_inc = 0.0f;

    const auto started_at = std::chrono::steady_clock::now();
    const int rc = whisper_full(context_, params, samples.data(), static_cast<int>(samples.size()));
    const auto finished_at = std::chrono::steady_clock::now();

    result.inference_ms = std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(finished_at - started_at).count();

    if (rc != 0) {
        if (error_message != nullptr) {
            *error_message = "whisper_full failed with code " + std::to_string(rc);
        }
        return result;
    }

    std::ostringstream buffer;
    const int segment_count = whisper_full_n_segments(context_);
    for (int index = 0; index < segment_count; ++index) {
        const char * text = whisper_full_get_segment_text(context_, index);
        if (text == nullptr) {
            continue;
        }

        if (buffer.tellp() > 0) {
            buffer << ' ';
        }
        buffer << trim_copy(text);
    }

    result.text = trim_copy(buffer.str());
    return result;
}

void WhisperEngine::shutdown() {
    if (context_ != nullptr) {
        whisper_free(context_);
        context_ = nullptr;
    }
}

} // namespace speechnotes
