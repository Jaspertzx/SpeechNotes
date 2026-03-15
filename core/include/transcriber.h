#pragma once

#include "audio_types.h"
#include "callbacks.h"

#include <memory>
#include <string>

namespace speechnotes {

class Transcriber {
public:
    explicit Transcriber(StreamingConfig config, TranscriberCallbacks callbacks = {});
    ~Transcriber();

    Transcriber(const Transcriber &) = delete;
    Transcriber & operator=(const Transcriber &) = delete;

    bool start();
    void flush();
    void stop();

    bool submit_audio(const AudioChunk & chunk);
    bool is_running() const;
    std::string last_error() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace speechnotes
