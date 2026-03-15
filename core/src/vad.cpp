#include "vad.h"

#include <cmath>

namespace speechnotes {

bool has_speech_energy(const std::vector<float> & samples, float threshold) {
    if (samples.empty()) {
        return false;
    }

    double energy = 0.0;
    for (float sample : samples) {
        energy += static_cast<double>(sample) * static_cast<double>(sample);
    }

    const double rms = std::sqrt(energy / static_cast<double>(samples.size()));
    return rms >= static_cast<double>(threshold);
}

} // namespace speechnotes
