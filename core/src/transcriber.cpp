#include "transcriber.h"

#include "audio_pipeline.h"
#include "transcript_assembler.h"
#include "vad.h"
#include "whisper_engine.h"

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

namespace speechnotes {

namespace {

std::size_t ms_to_samples(int duration_ms) {
    return static_cast<std::size_t>((static_cast<double>(duration_ms) / 1000.0) * kWhisperSampleRate);
}

} // namespace

class Transcriber::Impl {
public:
    Impl(StreamingConfig config, TranscriberCallbacks callbacks)
        : config_(std::move(config)),
          callbacks_(std::move(callbacks)),
          pipeline_(config_.max_buffer_ms) {}

    bool start() {
        {
            std::lock_guard<std::mutex> lock(control_mutex_);
            if (running_) {
                return true;
            }

            last_error_.clear();
        }

        emit_state(TranscriberState::loading_model, "Loading whisper model");

        std::string error;
        if (!engine_.initialize(config_, &error)) {
            set_error(error);
            emit_state(TranscriberState::failed, error);
            return false;
        }

        {
            std::lock_guard<std::mutex> lock(control_mutex_);
            assembler_.reset();
            next_end_sample_ = 0;
            stop_requested_ = false;
            flush_requested_ = false;
            running_ = true;
        }

        worker_ = std::thread([this] {
            worker_loop();
        });

        emit_state(TranscriberState::running, "Listening");
        return true;
    }

    void flush() {
        {
            std::lock_guard<std::mutex> lock(control_mutex_);
            if (!running_) {
                return;
            }

            flush_requested_ = true;
        }
        control_cv_.notify_all();
    }

    void stop() {
        bool should_join = false;
        {
            std::lock_guard<std::mutex> lock(control_mutex_);
            if (!running_) {
                return;
            }

            stop_requested_ = true;
            flush_requested_ = true;
            should_join = true;
        }

        emit_state(TranscriberState::stopping, "Stopping transcription");
        control_cv_.notify_all();
        if (should_join && worker_.joinable()) {
            worker_.join();
        }

        {
            std::lock_guard<std::mutex> lock(control_mutex_);
            running_ = false;
            stop_requested_ = false;
            flush_requested_ = false;
        }

        engine_.shutdown();
        emit_state(TranscriberState::stopped, "Stopped");
    }

    bool submit_audio(const AudioChunk & chunk) {
        {
            std::lock_guard<std::mutex> lock(control_mutex_);
            if (!running_) {
                return false;
            }
        }

        pipeline_.append(chunk);
        control_cv_.notify_all();
        return true;
    }

    bool is_running() const {
        std::lock_guard<std::mutex> lock(control_mutex_);
        return running_;
    }

    std::string last_error() const {
        std::lock_guard<std::mutex> lock(control_mutex_);
        return last_error_;
    }

private:
    void worker_loop() {
        const std::size_t step_samples = std::max<std::size_t>(1, ms_to_samples(config_.step_ms));
        const std::size_t window_samples = std::max<std::size_t>(step_samples, ms_to_samples(config_.window_ms));

        while (true) {
            std::size_t total_samples = 0;
            std::size_t end_sample = 0;
            bool final_pass = false;

            {
                std::unique_lock<std::mutex> lock(control_mutex_);
                control_cv_.wait(lock, [&] {
                    total_samples = pipeline_.total_samples();

                    if (stop_requested_ && total_samples <= next_end_sample_) {
                        return true;
                    }

                    if (flush_requested_ && total_samples > next_end_sample_) {
                        return true;
                    }

                    return total_samples >= next_end_sample_ + step_samples;
                });

                total_samples = pipeline_.total_samples();

                if (stop_requested_ && total_samples <= next_end_sample_) {
                    break;
                }

                if (total_samples >= next_end_sample_ + step_samples) {
                    end_sample = next_end_sample_ + step_samples;
                    next_end_sample_ = end_sample;
                    final_pass = false;
                } else if (flush_requested_ && total_samples > next_end_sample_) {
                    end_sample = total_samples;
                    next_end_sample_ = end_sample;
                    final_pass = true;
                    flush_requested_ = false;
                } else {
                    continue;
                }
            }

            auto slice = pipeline_.copy_window(end_sample, window_samples);
            if (slice.samples.empty()) {
                continue;
            }

            if (config_.enable_vad && !final_pass && !has_speech_energy(slice.samples, config_.vad_threshold)) {
                continue;
            }

            std::string error;
            const double start_ms = static_cast<double>(slice.start_sample) * 1000.0 / static_cast<double>(kWhisperSampleRate);
            const double end_ms_value = static_cast<double>(slice.end_sample) * 1000.0 / static_cast<double>(kWhisperSampleRate);
            auto result = engine_.transcribe(slice.samples, start_ms, end_ms_value, &error);

            if (!error.empty()) {
                set_error(error);
                emit_state(TranscriberState::failed, error);
                break;
            }

            auto event = assembler_.merge(result, final_pass);
            event.metrics.buffered_audio_ms = static_cast<double>(total_samples > end_sample ? total_samples - end_sample : 0) * 1000.0 / static_cast<double>(kWhisperSampleRate);
            event.metrics.inference_ms = result.inference_ms;
            event.metrics.window_start_ms = start_ms;
            event.metrics.window_end_ms = end_ms_value;

            if (callbacks_.on_transcript) {
                callbacks_.on_transcript(event);
            }

            if (final_pass) {
                break;
            }
        }
    }

    void emit_state(TranscriberState state, const std::string & message) {
        if (callbacks_.on_state) {
            callbacks_.on_state(state, message);
        }
    }

    void set_error(const std::string & error) {
        std::lock_guard<std::mutex> lock(control_mutex_);
        last_error_ = error;
    }

    StreamingConfig config_;
    TranscriberCallbacks callbacks_;
    AudioPipeline pipeline_;
    WhisperEngine engine_;
    TranscriptAssembler assembler_;

    mutable std::mutex control_mutex_;
    std::condition_variable control_cv_;
    std::thread worker_;

    std::size_t next_end_sample_ = 0;
    bool running_ = false;
    bool stop_requested_ = false;
    bool flush_requested_ = false;
    std::string last_error_;
};

Transcriber::Transcriber(StreamingConfig config, TranscriberCallbacks callbacks)
    : impl_(std::make_unique<Impl>(std::move(config), std::move(callbacks))) {}

Transcriber::~Transcriber() {
    impl_->stop();
}

bool Transcriber::start() {
    return impl_->start();
}

void Transcriber::flush() {
    impl_->flush();
}

void Transcriber::stop() {
    impl_->stop();
}

bool Transcriber::submit_audio(const AudioChunk & chunk) {
    return impl_->submit_audio(chunk);
}

bool Transcriber::is_running() const {
    return impl_->is_running();
}

std::string Transcriber::last_error() const {
    return impl_->last_error();
}

} // namespace speechnotes
