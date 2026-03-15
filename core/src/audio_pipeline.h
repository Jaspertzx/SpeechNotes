#pragma once

#include "audio_types.h"

#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

namespace speechnotes {

class StreamingResampler;

struct WindowSlice {
    std::vector<float> samples;
    std::size_t start_sample = 0;
    std::size_t end_sample = 0;
};

class AudioPipeline {
public:
    explicit AudioPipeline(int max_buffer_ms);
    ~AudioPipeline();

    void append(const AudioChunk & chunk);
    void clear();

    std::size_t total_samples() const;
    WindowSlice copy_window(std::size_t end_sample, std::size_t window_samples) const;

private:
    std::size_t max_buffer_samples_ = 0;
    mutable std::mutex mutex_;
    std::deque<float> samples_;
    std::size_t total_samples_ = 0;
    std::unique_ptr<StreamingResampler> resampler_;
};

} // namespace speechnotes
