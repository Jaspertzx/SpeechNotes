#pragma once

#include <string>

namespace speechnotes {

class DiarizationClient {
public:
    virtual ~DiarizationClient() = default;

    virtual void submit_window(const std::string & transcript_text, double start_ms, double end_ms) = 0;
};

class NullDiarizationClient final : public DiarizationClient {
public:
    void submit_window(const std::string &, double, double) override {}
};

} // namespace speechnotes
