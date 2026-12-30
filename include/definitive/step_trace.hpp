#pragma once

#include <algorithm>
#include <charconv>
#include <concepts>
#include <cstdint>
#include <istream>
#include <optional>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace def {

// Order-dependent digest of the values a game chooses. Widen every value first, so the result does not depend
// on the platform's integer sizes, padding or pointers. It finds accidental differences, nothing more.
class Digest {
    std::uint64_t hash_ = 14695981039346656037ULL;

  public:
    template <class T>
        requires(std::integral<T> || std::is_enum_v<T>)
    void add(T value) {
        hash_ = (hash_ ^ static_cast<std::uint64_t>(value)) * 1099511628211ULL;
        hash_ ^= hash_ >> 32;
    }
    std::uint64_t value() const { return hash_; }
};

// One text line per committed game step: its number, then one digest per named channel. Any diff tool finds the
// first difference. A run that dies leaves a usable trace without the final "end" line.
class StepTraceWriter {
    std::ostream& out_;
    std::size_t channels_;
    std::uint64_t steps_ = 0;

  public:
    static std::string header(std::string_view identity, std::span<const std::string_view> channels) {
        if (identity.empty() || channels.empty())
            throw std::invalid_argument("a step trace needs an identity and channels");
        std::string result = "def-steps-1 ";
        const auto name = [&](std::string_view text) {
            for (const char c : text)
                if (c <= 0x20 || c > 0x7E)
                    throw std::invalid_argument("step trace names must be printable ASCII without spaces");
            result += text;
        };
        name(identity);
        for (const auto channel : channels) {
            if (channel.empty())
                throw std::invalid_argument("empty step trace channel");
            result += ' ';
            name(channel);
        }
        return result;
    }
    static std::string line(std::uint64_t step, std::span<const std::uint64_t> digests) {
        std::string result = std::to_string(step);
        for (const auto digest : digests) {
            char hex[17] = "0000000000000000";
            char text[16];
            const auto end = std::to_chars(text, text + 16, digest, 16).ptr;
            std::copy(text, end, hex + 16 - (end - text));
            result += ' ';
            result.append(hex, 16);
        }
        return result;
    }

    StepTraceWriter(std::ostream& out, std::string_view identity, std::span<const std::string_view> channels)
        : out_(out), channels_(channels.size()) {
        write(header(identity, channels));
    }
    void record(std::uint64_t step, std::span<const std::uint64_t> digests) {
        if (digests.size() != channels_)
            throw std::invalid_argument("step trace channel count");
        write(line(step, digests));
        ++steps_;
    }
    void finish() {
        write("end " + std::to_string(steps_));
        out_.flush();
        if (!out_)
            throw std::runtime_error("step trace write failed");
    }

  private:
    void write(const std::string& text) {
        out_ << text << '\n';
        if (!out_)
            throw std::runtime_error("step trace write failed");
    }
};

// Compares a run with a recorded trace while it runs. Every call returns the difference at that step, if any;
// the first one is where to look, later ones are usually its consequences.
class StepTraceReader {
    std::istream& in_;
    std::vector<std::string> channels_;
    std::uint64_t steps_ = 0;

  public:
    StepTraceReader(std::istream& in, std::string_view identity, std::span<const std::string_view> channels)
        : in_(in), channels_(channels.begin(), channels.end()) {
        const auto expected = StepTraceWriter::header(identity, channels);
        std::string text;
        if (!next(text) || text != expected)
            throw std::runtime_error("step trace belongs to another game, version or channel set: " + text);
    }
    std::uint64_t compared() const { return steps_; }

    std::optional<std::string> record(std::uint64_t step, std::span<const std::uint64_t> digests) {
        if (digests.size() != channels_.size())
            throw std::invalid_argument("step trace channel count");
        std::string text;
        if (!next(text) || text.starts_with("end "))
            return "step " + std::to_string(step) + ": the recorded run ended after " + std::to_string(steps_) + " steps";
        ++steps_;
        const auto actual = StepTraceWriter::line(step, digests);
        if (text == actual)
            return std::nullopt;
        const auto step_end = actual.find(' ');
        if (text.size() != actual.size() || text.compare(0, step_end, actual, 0, step_end) != 0)
            return "step " + std::to_string(step) + ": recorded as '" + text + "'";
        std::string result = "step " + std::to_string(step) + ":";
        for (std::size_t i = 0; i < channels_.size(); ++i)
            if (text.compare(step_end + 1 + 17 * i, 16, actual, step_end + 1 + 17 * i, 16) != 0)
                result += ' ' + channels_[i];
        return result;
    }
    std::optional<std::string> finish() {
        std::string text;
        if (!next(text))
            return "the recorded run was interrupted after " + std::to_string(steps_) + " steps";
        if (text != "end " + std::to_string(steps_))
            return "the recorded run continues after " + std::to_string(steps_) + " steps";
        return std::nullopt;
    }

  private:
    bool next(std::string& text) {
        if (!std::getline(in_, text)) {
            if (in_.bad())
                throw std::runtime_error("step trace read failed");
            return false;
        }
        if (text.ends_with('\r'))
            text.pop_back();
        return true;
    }
};

} // namespace def
