#pragma once

#include <cstddef>
#include <vector>

namespace speechnotes {

class StreamingResampler {
public:
    std::vector<float> convert(const float * samples, std::size_t frame_count, int sample_rate, int channels);
    void reset();

private:
    float mono_sample(const float * samples, std::size_t frame_index, int channels) const;

    std::vector<float> trailing_frame_;
    double next_position_ = 0.0;
    int sample_rate_ = 0;
    int channels_ = 0;
};

} // namespace speechnotes
