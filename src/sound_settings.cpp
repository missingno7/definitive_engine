#include <definitive/sound_settings.hpp>
#include <limits>

namespace def {
namespace {

struct Descriptor {
    SoundSetting setting;
    std::string_view key, label;
    float SoundLevels::*gain = nullptr;
};

constexpr Descriptor descriptors[] = {
    {SoundSetting::music, "music_volume", "Music", &SoundLevels::music},
    {SoundSetting::effects, "effects_volume", "Sound effects", &SoundLevels::effects},
    {SoundSetting::mute, "mute", "Mute"},
    {SoundSetting::spatial, "spatial_audio", "Directional sound"},
    {SoundSetting::master, "", "Volume", &SoundLevels::master}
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

void write_sound_settings(SettingsJsonWriter& json, const SoundSettings& settings) {
    for (const auto& descriptor : descriptors) {
        if (descriptor.key.empty())
            continue;
        if (descriptor.gain)
            json.add(descriptor.key, std::to_string(settings.levels.*descriptor.gain), false);
        else
            json.add(descriptor.key, flag(descriptor.setting, settings) ? "true" : "false", false);
    }
}

bool read_sound_settings(const SettingsJson& json, SoundSettings& settings) {
    if (!json.warning.empty())
        return false;
    auto next = settings;
    for (const auto& field : json.members) {
        for (const auto& descriptor : descriptors) {
            if (descriptor.key.empty() || field.key != descriptor.key)
                continue;
            if (descriptor.gain) {
                double gain = 0;
                if (field.kind != JsonKind::number || !parse_setting_number(field.raw_value, gain) ||
                    !(gain >= 0 && gain <= 1))
                    return false;
                next.levels.*descriptor.gain = float(gain);
            } else {
                if (field.kind != JsonKind::boolean)
                    return false;
                (descriptor.setting == SoundSetting::mute ? next.levels.mute : next.spatial) = field.raw_value == "true";
            }
        }
    }
    settings = next;
    return true;
}

} // namespace def
