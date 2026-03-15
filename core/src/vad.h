#pragma once

#include <vector>

namespace speechnotes {

bool has_speech_energy(const std::vector<float> & samples, float threshold);

} // namespace speechnotes
