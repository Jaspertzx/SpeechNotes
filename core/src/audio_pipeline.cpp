#include "audio_pipeline.h"

#include "resampler.h"

#include <algorithm>
#include <memory>

namespace speechnotes {

namespace {

std::size_t ms_to_samples(int duration_ms) {
    return static_cast<std::size_t>((static_cast<double>(duration_ms) / 1000.0) * kWhisperSampleRate);
}

} // namespace

AudioPipeline::AudioPipeline(int max_buffer_ms)
    : max_buffer_samples_(std::max<std::size_t>(ms_to_samples(max_buffer_ms), ms_to_samples(5000))),
      resampler_(std::make_unique<StreamingResampler>()) {}

AudioPipeline::~AudioPipeline() = default;

void AudioPipeline::append(const AudioChunk & chunk) {
    if (chunk.samples == nullptr || chunk.frame_count == 0 || chunk.sample_rate <= 0 || chunk.channels <= 0) {
        return;
    }

    auto converted = resampler_->convert(chunk.samples, chunk.frame_count, chunk.sample_rate, chunk.channels);
    if (converted.empty()) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    for (float sample : converted) {
        samples_.push_back(sample);
    }
    total_samples_ += converted.size();

    while (samples_.size() > max_buffer_samples_) {
        samples_.pop_front();
    }
}

void AudioPipeline::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    samples_.clear();
    total_samples_ = 0;
    resampler_->reset();
}

std::size_t AudioPipeline::total_samples() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return total_samples_;
}

WindowSlice AudioPipeline::copy_window(std::size_t end_sample, std::size_t window_samples) const {
    std::lock_guard<std::mutex> lock(mutex_);

    if (samples_.empty()) {
        return {};
    }

    const std::size_t earliest_sample = total_samples_ - samples_.size();
    const std::size_t bounded_end = std::min(end_sample, total_samples_);
    const std::size_t desired_start = bounded_end > window_samples ? bounded_end - window_samples : 0;
    const std::size_t start_sample = std::max(desired_start, earliest_sample);

    if (bounded_end <= start_sample) {
        return {};
    }

    const std::size_t count = bounded_end - start_sample;
    const std::size_t offset = start_sample - earliest_sample;

    WindowSlice slice;
    slice.start_sample = start_sample;
    slice.end_sample = bounded_end;
    slice.samples.reserve(count);

    for (std::size_t index = 0; index < count; ++index) {
        slice.samples.push_back(samples_[offset + index]);
    }

    return slice;
}

} // namespace speechnotes
