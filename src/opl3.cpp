#include "definitive/opl3.hpp"
#include "chip.h"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#ifdef DEF_PLAYER_EMBED_OPL3
#include "definitive/windows_resource.hpp"
#include <filesystem>
#include <string>
#endif

namespace def {

#ifdef DEF_PLAYER_EMBED_OPL3
namespace {
class ChipLibrary {
    HMODULE library_{};
    std::wstring temporary_;

    template<class Function> Function entry(const char* name) {
        auto address = GetProcAddress(library_, name);
        if (!address) throw std::runtime_error("The OPL3 library is missing a required entry");
        return reinterpret_cast<Function>(address);
    }

    void load_default() {
        const auto bytes = windows::resource(110);
        if (bytes.empty()) throw std::runtime_error("The built-in OPL3 library is missing");
        wchar_t folder[MAX_PATH], file[MAX_PATH];
        const auto length = GetTempPathW(MAX_PATH, folder);
        if (!length || length >= MAX_PATH || !GetTempFileNameW(folder, L"opl", 0, file))
            throw std::runtime_error("Could not open private temporary storage for sound");
        temporary_ = file;
        const auto handle = CreateFileW(file, GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING,
                                        FILE_ATTRIBUTE_TEMPORARY, nullptr);
        if (handle == INVALID_HANDLE_VALUE) throw std::runtime_error("Could not open the built-in OPL3 library");
        DWORD written{};
        const auto ok = WriteFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
        CloseHandle(handle);
        if (!ok || written != bytes.size()) throw std::runtime_error("Could not prepare the built-in OPL3 library");
        library_ = LoadLibraryExW(file, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    }

public:
    decltype(&nuked_opl3_create) create;
    decltype(&nuked_opl3_destroy) destroy;
    decltype(&nuked_opl3_reset) reset;
    decltype(&nuked_opl3_write) write;
    decltype(&nuked_opl3_stereo) stereo;

    ChipLibrary() {
        try {
            std::wstring exe(32768, L'\0');
            const auto length = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
            if (!length || length == exe.size()) throw std::runtime_error("Could not locate the player");
            exe.resize(length);
            const auto replacement = std::filesystem::path(exe).parent_path() / L"libdefinitive_nuked_opl3.dll";
            if (std::filesystem::is_regular_file(replacement))
                library_ = LoadLibraryExW(replacement.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            else
                load_default();
            if (!library_) throw std::runtime_error("Could not open the OPL3 library");
            create = entry<decltype(create)>("nuked_opl3_create");
            destroy = entry<decltype(destroy)>("nuked_opl3_destroy");
            reset = entry<decltype(reset)>("nuked_opl3_reset");
            write = entry<decltype(write)>("nuked_opl3_write");
            stereo = entry<decltype(stereo)>("nuked_opl3_stereo");
        } catch (...) {
            close();
            throw;
        }
    }

    ~ChipLibrary() { close(); }

private:
    void close() {
        if (library_) FreeLibrary(library_);
        if (!temporary_.empty()) DeleteFileW(temporary_.c_str());
    }
};

const ChipLibrary& chip_library() {
    static const ChipLibrary library;
    return library;
}
}
#define OPL_CALL(name) chip_library().name
#else
#define OPL_CALL(name) nuked_opl3_##name
#endif

void Opl3::Destroy::operator()(nuked_opl3* chip) const {
    OPL_CALL(destroy)(chip);
}

Opl3::Opl3(std::uint32_t rate) : chip_(OPL_CALL(create)()) {
    if (!chip_) {
        throw std::bad_alloc();
    }
    reset(rate);
}

void Opl3::reset(std::uint32_t rate) {
    if (!OPL_CALL(reset)(chip_.get(), rate)) {
        throw std::invalid_argument("unsupported OPL3 sample rate");
    }
    events_.clear();
    frame_ = 0;
}

void Opl3::write(std::uint16_t reg, std::uint8_t value, Write mode) {
    if (reg > 0x1ff) {
        throw std::invalid_argument("OPL3 register is out of range");
    }
    OPL_CALL(write)(chip_.get(), reg, value, mode == Write::buffered);
}

void Opl3::write_at(std::uint64_t frame, std::uint16_t reg, std::uint8_t value, Write mode) {
    if (frame < frame_ || reg > 0x1ff) {
        throw std::invalid_argument("OPL3 register or output frame is out of range");
    }
    const auto position = std::upper_bound(events_.begin(), events_.end(), frame,
        [](auto time, const Event& event) { return time < event.frame; });
    events_.insert(position, Event{frame, reg, value, mode});
}

void Opl3::render_stereo(std::span<std::int16_t> interleaved) {
    if (interleaved.size() % 2 != 0) {
        throw std::invalid_argument("OPL3 stereo requires pairs of samples");
    }
    while (!interleaved.empty()) {
        while (!events_.empty() && events_.front().frame == frame_) {
            const auto event = events_.front();
            events_.pop_front();
            write(event.reg, event.value, event.mode);
        }
        constexpr auto max_frames = std::numeric_limits<std::uint32_t>::max() / 4;
        auto frames = std::min<std::uint64_t>(interleaved.size() / 2, max_frames);
        if (!events_.empty()) {
            frames = std::min(frames, events_.front().frame - frame_);
        }
        OPL_CALL(stereo)(chip_.get(), interleaved.data(), static_cast<std::uint32_t>(frames));
        frame_ += frames;
        interleaved = interleaved.subspan(static_cast<std::size_t>(frames) * 2);
    }
}

void Opl3::render_mono(std::span<std::int16_t> samples) {
    std::array<std::int16_t, 512> stereo;
    while (!samples.empty()) {
        const auto frames = std::min(samples.size(), stereo.size() / 2);
        render_stereo(std::span(stereo).first(frames * 2));
        for (std::size_t i = 0; i < frames; ++i) {
            samples[i] = static_cast<std::int16_t>((int(stereo[2 * i]) + stereo[2 * i + 1]) / 2);
        }
        samples = samples.subspan(frames);
    }
}

}
