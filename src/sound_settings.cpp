#include <definitive/sound_settings.hpp>
#include <limits>

namespace def {
namespace {

struct Descriptor {
    SoundSetting setting;
    std::string_view label;
    float SoundLevels::*gain = nullptr;
};

constexpr Descriptor descriptors[] = {
    {SoundSetting::music, "Music", &SoundLevels::music},
    {SoundSetting::effects, "Sound effects", &SoundLevels::effects},
    {SoundSetting::mute, "Mute"},
    {SoundSetting::spatial, "Directional sound"},
    {SoundSetting::master, "Volume", &SoundLevels::master}
};

bool flag(SoundSetting setting, const SoundSettings& settings) {
    return setting == SoundSetting::mute ? settings.levels.mute : settings.spatial;
}

} // namespace

SettingRow sound_setting_row(SoundSetting setting, const SoundSettings& settings, bool available, bool bus_switch) {
    const auto& descriptor = descriptors[static_cast<std::size_t>(setting)];
    SettingRow row{std::string(descriptor.label), "Unavailable", available};
    if (available) {
        if (descriptor.gain && !bus_switch) {
            const auto gain = settings.levels.*descriptor.gain;
            const double limit = setting == SoundSetting::master ? std::numeric_limits<int>::max() : 100;
            const auto percent = std::isfinite(gain) ? std::lround(std::clamp(double(100 * gain), 0., limit)) : 0;
            row.value = std::to_string(percent) + "%";
        } else {
            const bool enabled = descriptor.gain ? settings.levels.*descriptor.gain > 0 : flag(setting, settings);
            row.value = enabled ? "On" : "Off";
        }
    }
    return row;
}

} // namespace def
