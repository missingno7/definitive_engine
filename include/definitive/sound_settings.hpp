#pragma once

#include "settings_json.hpp"
#include "settings_rows.hpp"
#include "sound_stream.hpp"

namespace def {

struct SoundSettings {
    SoundLevels levels;
    bool spatial = true;
};

enum class SoundSetting { music, effects, mute, spatial };

// Use switches for clients that store only on/off per bus.
SettingRow sound_setting_row(SoundSetting setting, const SoundSettings& settings,
                             bool available = true, bool bus_switch = false);

// These fields can be embedded in the client's existing SettingsFile JSON.
// The field decoder consumes recognized members only and validates before assignment.
void write_sound_settings(SettingsJsonWriter& json, const SoundSettings& settings);
bool read_sound_settings(const SettingsJson& json, SoundSettings& settings);

} // namespace def
