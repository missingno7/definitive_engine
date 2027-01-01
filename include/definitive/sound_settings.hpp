#pragma once

#include "settings_rows.hpp"
#include "sound_stream.hpp"

namespace def {

struct SoundSettings {
    SoundLevels levels;
    bool spatial = true;
};

enum class SoundSetting { music, effects, mute, spatial, master };

// Use switches for clients that store only on/off per bus.
// The master row uses the caller's existing volume storage.
SettingRow sound_setting_row(SoundSetting setting, const SoundSettings& settings,
                             bool available = true, bool bus_switch = false);

} // namespace def
