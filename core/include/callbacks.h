#pragma once

#include "audio_types.h"

#include <functional>
#include <string>

namespace speechnotes {

enum class TranscriberState {
    idle,
    loading_model,
    running,
    stopping,
    stopped,
    failed,
};

using TranscriptCallback = std::function<void(const TranscriptEvent &)>;
using StateCallback = std::function<void(TranscriberState, const std::string &)>;

struct TranscriberCallbacks {
    TranscriptCallback on_transcript;
    StateCallback on_state;
};

} // namespace speechnotes
