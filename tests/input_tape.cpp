#include "definitive/input_tape.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

template <class Function> void rejects(Function&& function, const char* message) {
    bool failed = false;
    try {
        function();
    } catch (const std::exception&) {
        failed = true;
    }
    require(failed, message);
}

def::InputTapePoll poll(std::uint64_t frame, std::uint32_t ordinal, std::uint8_t domain,
                        std::string site, std::uint32_t a, std::uint32_t b, std::uint32_t c,
                        std::uint8_t group, std::uint32_t value) {
    return {frame, ordinal, domain, std::move(site), a, b, c, group, value};
}

const def::InputTapeIdentity identity{"test/game", "rules-3", "content-sha", "level:2"};
const std::vector<def::InputTapePoll> records{
    poll(0, 0, 1, "gameplay", 1, 8, 0, 0, 9),
    poll(0, 1, 1, "gameplay", 1, 8, 1, 1, 130),
    poll(0, 2, 2, "script-owner", 1, 4, 2, 0, 17),
    poll(0, 3, 3, "modal", 1, 1, 8, 0, 23),
    poll(0, 4, 4, "modal", 1, 2, 0, 1, 24),
    poll(2, 0, 1, "pause", 2, 9, 0, 0, 3),
};

std::string encode() {
    std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
    def::InputTapeWriter writer(stream, identity);
    for (const auto& item : records) writer.record(item);
    writer.finish(3);
    return stream.str();
}

void complete_read(def::InputTapeReader& reader) {
    for (const auto& item : records)
        require(reader.read(item) == item.value, "input tape value changed");
    reader.finish();
}

void complete_read_expect_checksum(def::InputTapeReader& reader) {
    for (const auto& item : records)
        require(reader.read(item) == item.value, "corrupt header changed input value");
    rejects([&] { reader.finish(); }, "changed video frame count passed checksum");
}
}

int main() try {
    const auto bytes = encode();
    require(bytes.size() < 1024, "input tape is not compact");
    {
        std::istringstream input(bytes, std::ios::binary);
        def::InputTapeReader reader(input);
        require(reader.identity() == identity, "input tape identity changed");
        require(reader.video_frames() == 3, "video frame count changed");
        auto wrong = records.front();
        wrong.site = "wrong-site";
        rejects([&] { (void)reader.read(wrong); }, "wrong poll accepted");
        require(reader.consumed() == 0, "mismatched poll consumed a record");
        complete_read(reader);
    }
    {
        std::string changed = bytes;
        changed[12] = 4;
        std::istringstream input(changed, std::ios::binary);
        def::InputTapeReader reader(input);
        complete_read_expect_checksum(reader);
    }
    {
        std::string truncated = bytes.substr(0, bytes.size() - 1);
        std::istringstream input(truncated, std::ios::binary);
        def::InputTapeReader reader(input);
        for (std::size_t i = 0; i + 1 < records.size(); ++i)
            require(reader.read(records[i]) == records[i].value, "truncated input changed early record");
        rejects([&] { (void)reader.read(records.back()); }, "truncated poll accepted");
    }
    {
        const auto trailing = bytes + "unexpected";
        std::istringstream input(trailing, std::ios::binary);
        def::InputTapeReader reader(input);
        for (const auto& item : records) (void)reader.read(item);
        rejects([&] { reader.finish(); }, "trailing bytes accepted");
    }
    {
        std::stringstream output(std::ios::in | std::ios::out | std::ios::binary);
        def::InputTapeWriter writer(output, identity);
        writer.record(records[0]);
        rejects([&] { writer.record(records[0]); }, "unordered poll accepted");
    }
    {
        std::stringstream output(std::ios::in | std::ios::out | std::ios::binary);
        def::InputTapeWriter writer(output, identity);
        rejects([&] { writer.record(poll(0, 0, 1, std::string(64, 'x'), 0, 0, 0, 0, 0)); },
                "oversized poll site accepted");
    }
    std::cout << "Input tape round trip, logical addressing, bounds and corruption checks passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << "Input tape test failed: " << error.what() << '\n';
    return 1;
}
