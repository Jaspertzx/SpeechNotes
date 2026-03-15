#include "resampler.h"

#include "audio_types.h"

#include <algorithm>
#include <cmath>

namespace speechnotes {

float StreamingResampler::mono_sample(const float * samples, std::size_t frame_index, int channels) const {
    const float * frame = samples + (frame_index * static_cast<std::size_t>(channels));
    float mixed = 0.0f;

    for (int channel = 0; channel < channels; ++channel) {
        mixed += frame[channel];
    }

    return mixed / static_cast<float>(channels);
}

std::vector<float> StreamingResampler::convert(
    const float * samples,
    std::size_t frame_count,
    int sample_rate,
    int channels
) {
    if (samples == nullptr || frame_count == 0 || sample_rate <= 0 || channels <= 0) {
        return {};
    }

    if (sample_rate != sample_rate_ || channels != channels_) {
        sample_rate_ = sample_rate;
        channels_ = channels;
        trailing_frame_.clear();
        next_position_ = 0.0;
    }

    const bool has_trailing = trailing_frame_.size() == static_cast<std::size_t>(channels);
    const std::size_t total_frames = frame_count + (has_trailing ? 1U : 0U);
    const double step = static_cast<double>(sample_rate_) / static_cast<double>(kWhisperSampleRate);

    auto sample_at = [&](std::size_t index) -> float {
        if (has_trailing && index == 0) {
            float mixed = 0.0f;
            for (float value : trailing_frame_) {
                mixed += value;
            }
            return mixed / static_cast<float>(channels_);
        }

        const std::size_t source_index = has_trailing ? index - 1U : index;
        return mono_sample(samples, source_index, channels_);
    };

    std::vector<float> converted;
    converted.reserve(static_cast<std::size_t>(std::ceil(static_cast<double>(frame_count) * kWhisperSampleRate / sample_rate_)) + 2U);

    while (next_position_ + 1.0 < static_cast<double>(total_frames)) {
        const auto left_index = static_cast<std::size_t>(next_position_);
        const auto right_index = std::min(left_index + 1U, total_frames - 1U);
        const float alpha = static_cast<float>(next_position_ - static_cast<double>(left_index));

        const float left_sample = sample_at(left_index);
        const float right_sample = sample_at(right_index);
        converted.push_back(left_sample + (right_sample - left_sample) * alpha);

        next_position_ += step;
    }

    trailing_frame_.assign(
        samples + ((frame_count - 1U) * static_cast<std::size_t>(channels_)),
        samples + (frame_count * static_cast<std::size_t>(channels_))
    );

    next_position_ -= static_cast<double>(total_frames - 1U);
    if (next_position_ < 0.0) {
        next_position_ = 0.0;
    }

    return converted;
}

void StreamingResampler::reset() {
    trailing_frame_.clear();
    next_position_ = 0.0;
    sample_rate_ = 0;
    channels_ = 0;
}

} // namespace speechnotes
