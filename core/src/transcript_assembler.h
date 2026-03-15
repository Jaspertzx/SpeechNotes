#pragma once

#include "audio_types.h"
#include "whisper_engine.h"

#include <string>

namespace speechnotes {

class TranscriptAssembler {
public:
    TranscriptEvent merge(const WhisperResult & result, bool is_final);
    void reset();

private:
    std::string merged_text_;
};

} // namespace speechnotes
