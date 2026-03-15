#include "transcript_assembler.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>

namespace speechnotes {

namespace {

std::string trim_copy(const std::string & value) {
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }

    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1U);
}

std::vector<std::string> split_words(const std::string & value) {
    std::istringstream input(value);
    std::vector<std::string> tokens;
    std::string token;

    while (input >> token) {
        tokens.push_back(token);
    }

    return tokens;
}

std::string lower_copy(const std::string & value) {
    std::string lowered = value;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return lowered;
}

std::string join_words(const std::vector<std::string> & words) {
    std::ostringstream output;
    for (std::size_t index = 0; index < words.size(); ++index) {
        if (index > 0) {
            output << ' ';
        }
        output << words[index];
    }
    return output.str();
}

} // namespace

TranscriptEvent TranscriptAssembler::merge(const WhisperResult & result, bool is_final) {
    const auto normalized_text = trim_copy(result.text);

    if (!normalized_text.empty()) {
        if (merged_text_.empty()) {
            merged_text_ = normalized_text;
        } else {
            const auto existing_words = split_words(merged_text_);
            const auto incoming_words = split_words(normalized_text);

            std::size_t overlap = 0;
            const std::size_t max_overlap = std::min<std::size_t>(existing_words.size(), incoming_words.size());

            for (std::size_t candidate = max_overlap; candidate > 0; --candidate) {
                bool matches = true;
                for (std::size_t index = 0; index < candidate; ++index) {
                    if (lower_copy(existing_words[existing_words.size() - candidate + index]) != lower_copy(incoming_words[index])) {
                        matches = false;
                        break;
                    }
                }

                if (matches) {
                    overlap = candidate;
                    break;
                }
            }

            std::vector<std::string> merged_words = existing_words;
            merged_words.insert(merged_words.end(), incoming_words.begin() + static_cast<std::ptrdiff_t>(overlap), incoming_words.end());
            merged_text_ = join_words(merged_words);
        }
    }

    TranscriptEvent event;
    event.text = merged_text_;
    event.start_ms = result.start_ms;
    event.end_ms = result.end_ms;
    event.is_final = is_final;
    return event;
}

void TranscriptAssembler::reset() {
    merged_text_.clear();
}

} // namespace speechnotes
