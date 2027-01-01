#pragma once

#include <array>
#include <cstdint>
#include <istream>
#include <initializer_list>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace def {

struct InputTapeIdentity {
    std::string game;
    std::string rules;
    std::string content;
    std::string start;
    bool operator==(const InputTapeIdentity&) const = default;
};

// domain/site and a/b/c are stable game-defined logical poll coordinates.
// value is a game-defined digital action or button mask, never a host key code.
struct InputTapePoll {
    std::uint64_t frame{};
    std::uint32_t ordinal{};
    std::uint8_t domain{};
    std::string site;
    std::uint32_t a{}, b{}, c{};
    std::uint8_t group{};
    std::uint32_t value{};
};

namespace input_tape_detail {
inline constexpr std::array<char, 8> magic{'D', 'E', 'I', 'N', 'P', 'T', '0', '1'};
inline constexpr std::uint16_t version = 1;
inline constexpr std::uint16_t header_size = 40;
inline std::uint64_t checksum(std::uint64_t hash, std::uint64_t frames, std::uint64_t count,
                              std::uint32_t metadata_size) {
    const std::array values{frames, count, static_cast<std::uint64_t>(metadata_size)};
    for (const auto value : values)
        for (unsigned shift = 0; shift < 64; shift += 8) {
            hash ^= static_cast<std::uint8_t>(value >> shift);
            hash *= 1099511628211ULL;
        }
    return hash;
}
} // namespace input_tape_detail

class InputTapeWriter {
    friend class InputTapeReader;

    static constexpr std::uint64_t max_video_frames = 100'000'000;
    static constexpr std::uint64_t max_polls = 16'000'000;
    static constexpr std::size_t max_site_bytes = 63;
    static constexpr std::size_t max_identity_field_bytes = 127;

  public:
    InputTapeWriter(std::ostream& output, const InputTapeIdentity& identity) : output_(output) {
        validate_identity(identity);
        const auto metadata = encode_identity(identity);
        metadata_size_ = metadata.size();
        output_.write(input_tape_detail::magic.data(), static_cast<std::streamsize>(input_tape_detail::magic.size()));
        raw<std::uint16_t>(input_tape_detail::version);
        raw<std::uint16_t>(input_tape_detail::header_size);
        raw<std::uint64_t>(0);
        raw<std::uint64_t>(0);
        raw<std::uint32_t>(static_cast<std::uint32_t>(metadata.size()));
        raw<std::uint64_t>(0);
        payload(metadata.data(), metadata.size());
        check_output();
    }

    InputTapeWriter(const InputTapeWriter&) = delete;
    InputTapeWriter& operator=(const InputTapeWriter&) = delete;

    void record(const InputTapePoll& poll) {
        if (finished_)
            throw std::logic_error("input tape writer already finished");
        validate_poll(poll);
        if (count_ >= max_polls)
            throw std::length_error("input tape poll limit exceeded");
        if (count_ && (poll.frame < last_frame_ ||
                       (poll.frame == last_frame_ && poll.ordinal <= last_ordinal_)))
            throw std::invalid_argument("input tape polls must be ordered within video frames");
        const auto bytes = encode_poll(poll);
        payload(bytes.data(), bytes.size());
        last_frame_ = poll.frame;
        last_ordinal_ = poll.ordinal;
        ++count_;
    }

    void finish(std::uint64_t video_frames) {
        if (finished_)
            throw std::logic_error("input tape writer already finished");
        if (video_frames > max_video_frames || (count_ && last_frame_ >= video_frames))
            throw std::invalid_argument("input tape video frame extent is invalid");
        output_.seekp(12, std::ios::beg);
        raw<std::uint64_t>(video_frames);
        raw<std::uint64_t>(count_);
        output_.seekp(28, std::ios::beg);
        raw<std::uint32_t>(static_cast<std::uint32_t>(metadata_size_));
        raw<std::uint64_t>(input_tape_detail::checksum(hash_, video_frames, count_,
                                                       static_cast<std::uint32_t>(metadata_size_)));
        output_.seekp(0, std::ios::end);
        output_.flush();
        check_output();
        finished_ = true;
    }

  private:
    static void validate_poll(const InputTapePoll& poll) {
        if (poll.site.empty() || poll.site.size() > max_site_bytes || poll.domain == 0)
            throw std::invalid_argument("input tape poll key is invalid");
        for (char raw_character : poll.site) {
            const auto ch = static_cast<unsigned char>(raw_character);
            if (ch < 0x21 || ch > 0x7E)
                throw std::invalid_argument("input tape poll site must be printable ASCII");
        }
        if (poll.frame >= max_video_frames)
            throw std::length_error("input tape frame limit exceeded");
    }

    template <class Integer> void raw(Integer value) {
        std::array<char, sizeof(Integer)> bytes{};
        for (std::size_t i = 0; i < bytes.size(); ++i)
            bytes[i] = static_cast<char>((value >> (i * 8)) & 0xFFu);
        output_.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }

    void payload(const char* bytes, std::size_t size) {
        output_.write(bytes, static_cast<std::streamsize>(size));
        for (std::size_t i = 0; i < size; ++i) {
            hash_ ^= static_cast<std::uint8_t>(bytes[i]);
            hash_ *= 1099511628211ULL;
        }
        check_output();
    }

    void check_output() {
        if (!output_)
            throw std::runtime_error("input tape write failed");
    }

    static void validate_identity(const InputTapeIdentity& identity) {
        std::size_t total = 0;
        for (const auto* field : {&identity.game, &identity.rules, &identity.content, &identity.start}) {
            if (field->empty() || field->size() > max_identity_field_bytes)
                throw std::invalid_argument("input tape identity field length is invalid");
            total += field->size();
        }
        if (total + 8 > 512)
            throw std::invalid_argument("input tape identity is too large");
    }

    static std::string encode_identity(const InputTapeIdentity& identity) {
        std::string result;
        for (const auto* field : {&identity.game, &identity.rules, &identity.content, &identity.start}) {
            result.push_back(static_cast<char>(field->size() & 0xFFu));
            result.push_back(static_cast<char>((field->size() >> 8) & 0xFFu));
            result += *field;
        }
        return result;
    }

    static void append_integer(std::string& bytes, std::uint64_t value, std::size_t width) {
        for (std::size_t i = 0; i < width; ++i)
            bytes.push_back(static_cast<char>((value >> (i * 8)) & 0xFFu));
    }

    static std::string encode_poll(const InputTapePoll& poll) {
        std::string bytes;
        bytes.reserve(32 + poll.site.size());
        append_integer(bytes, poll.frame, 8);
        append_integer(bytes, poll.ordinal, 4);
        append_integer(bytes, poll.domain, 1);
        append_integer(bytes, poll.group, 1);
        append_integer(bytes, poll.site.size(), 1);
        append_integer(bytes, 0, 1);
        append_integer(bytes, poll.a, 4);
        append_integer(bytes, poll.b, 4);
        append_integer(bytes, poll.c, 4);
        append_integer(bytes, poll.value, 4);
        bytes += poll.site;
        return bytes;
    }

    std::ostream& output_;
    std::uint64_t hash_ = 14695981039346656037ULL;
    std::uint64_t count_ = 0, last_frame_ = 0;
    std::uint32_t last_ordinal_ = 0;
    std::size_t metadata_size_ = 0;
    bool finished_ = false;
};

class InputTapeReader {
  public:
    explicit InputTapeReader(std::istream& input) : input_(input) {
        std::array<char, 8> magic{};
        read_raw(magic.data(), magic.size());
        if (magic != input_tape_detail::magic ||
            read_integer<std::uint16_t>() != input_tape_detail::version ||
            read_integer<std::uint16_t>() != input_tape_detail::header_size)
            throw std::runtime_error("unsupported input tape header");
        video_frames_ = read_integer<std::uint64_t>();
        count_ = read_integer<std::uint64_t>();
        metadata_size_ = read_integer<std::uint32_t>();
        expected_hash_ = read_integer<std::uint64_t>();
        if (video_frames_ > InputTapeWriter::max_video_frames || count_ > InputTapeWriter::max_polls ||
            metadata_size_ > 512)
            throw std::runtime_error("input tape header exceeds supported limits");
        std::string metadata(metadata_size_, '\0');
        read_raw(metadata.data(), metadata.size());
        hash_payload(metadata.data(), metadata.size());
        decode_identity(metadata);
    }

    const InputTapeIdentity& identity() const { return identity_; }
    std::uint64_t video_frames() const { return video_frames_; }
    std::uint64_t consumed() const { return consumed_; }

    std::uint32_t read(const InputTapePoll& expected) {
        if (consumed_ >= count_)
            throw std::runtime_error("input tape exhausted");
        if (!pending_)
            pending_ = read_poll();
        if (!same_key(pending_->poll, expected))
            throw std::runtime_error("input tape poll mismatch at record " + std::to_string(consumed_));
        hash_payload(pending_->bytes.data(), pending_->bytes.size());
        const auto value = pending_->poll.value;
        pending_.reset();
        ++consumed_;
        return value;
    }

    void finish() {
        if (pending_ || consumed_ != count_)
            throw std::runtime_error("input tape has unconsumed polls");
        if (input_tape_detail::checksum(hash_, video_frames_, count_, metadata_size_) != expected_hash_)
            throw std::runtime_error("input tape checksum mismatch");
        char trailing{};
        input_.read(&trailing, 1);
        if (input_.gcount() != 0)
            throw std::runtime_error("input tape has trailing data");
        if (!input_.eof())
            throw std::runtime_error("input tape read failed");
    }

  private:
    struct Pending {
        InputTapePoll poll;
        std::string bytes;
    };

    template <class Integer> Integer read_integer() {
        std::array<unsigned char, sizeof(Integer)> bytes{};
        read_raw(reinterpret_cast<char*>(bytes.data()), bytes.size());
        std::uint64_t value = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i)
            value |= static_cast<std::uint64_t>(bytes[i]) << (i * 8);
        return static_cast<Integer>(value);
    }

    void read_raw(char* data, std::size_t size) {
        input_.read(data, static_cast<std::streamsize>(size));
        if (!input_)
            throw std::runtime_error("truncated input tape");
    }

    void hash_payload(const char* data, std::size_t size) {
        for (std::size_t i = 0; i < size; ++i) {
            hash_ ^= static_cast<std::uint8_t>(data[i]);
            hash_ *= 1099511628211ULL;
        }
    }

    void decode_identity(std::string_view bytes) {
        std::array<std::string*, 4> fields{&identity_.game, &identity_.rules, &identity_.content, &identity_.start};
        std::size_t at = 0;
        for (auto* field : fields) {
            if (at + 2 > bytes.size())
                throw std::runtime_error("truncated input tape identity");
            const auto encoded_length = static_cast<std::uint8_t>(bytes[at]) |
                                        (static_cast<std::uint16_t>(static_cast<std::uint8_t>(bytes[at + 1])) << 8);
            const auto length = static_cast<std::size_t>(encoded_length);
            at += 2;
            if (length == 0 || length > InputTapeWriter::max_identity_field_bytes || length > bytes.size() - at)
                throw std::runtime_error("invalid input tape identity field");
            field->assign(bytes.substr(at, length));
            at += length;
        }
        if (at != bytes.size())
            throw std::runtime_error("input tape identity has trailing bytes");
    }

    Pending read_poll() {
        Pending pending;
        pending.bytes.resize(32);
        read_raw(pending.bytes.data(), pending.bytes.size());
        const auto size = static_cast<std::uint8_t>(pending.bytes[14]);
        if (size == 0 || size > InputTapeWriter::max_site_bytes || pending.bytes[15] != 0)
            throw std::runtime_error("invalid input tape record header");
        pending.bytes.resize(32 + size);
        read_raw(pending.bytes.data() + 32, size);
        auto integer = [&](std::size_t at, std::size_t width) {
            std::uint64_t value = 0;
            for (std::size_t i = 0; i < width; ++i)
                value |= std::uint64_t(static_cast<std::uint8_t>(pending.bytes[at + i])) << (8 * i);
            return value;
        };
        pending.poll.frame = integer(0, 8);
        pending.poll.ordinal = static_cast<std::uint32_t>(integer(8, 4));
        pending.poll.domain = static_cast<std::uint8_t>(integer(12, 1));
        pending.poll.group = static_cast<std::uint8_t>(integer(13, 1));
        pending.poll.site.assign(pending.bytes.data() + 32, size);
        pending.poll.a = static_cast<std::uint32_t>(integer(16, 4));
        pending.poll.b = static_cast<std::uint32_t>(integer(20, 4));
        pending.poll.c = static_cast<std::uint32_t>(integer(24, 4));
        pending.poll.value = static_cast<std::uint32_t>(integer(28, 4));
        InputTapeWriter::validate_poll(pending.poll);
        if (pending.poll.frame >= video_frames_)
            throw std::runtime_error("input tape poll is outside its video frame count");
        return pending;
    }

    static bool same_key(const InputTapePoll& a, const InputTapePoll& b) {
        return a.frame == b.frame && a.ordinal == b.ordinal && a.domain == b.domain && a.site == b.site &&
               a.a == b.a && a.b == b.b && a.c == b.c && a.group == b.group;
    }

    std::istream& input_;
    InputTapeIdentity identity_;
    std::uint64_t video_frames_{}, count_{}, consumed_{}, expected_hash_{};
    std::uint32_t metadata_size_{};
    std::uint64_t hash_ = 14695981039346656037ULL;
    std::optional<Pending> pending_;
};

} // namespace def
