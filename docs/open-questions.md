# Open questions

| Place | Constraint and evidence | Class |
| --- | --- | --- |
| `src/settings_file.cpp` on Vita and Switch | Replacement removes the old file before renaming. A failed rename or an interruption in that interval can lose a player's settings or save. The settings file test exercises the console branch and preserves the old file on a failed write. A target run is needed to verify whether either filesystem now supports replacing by rename. | Technical limit |
| `src/sdl_audio_output.cpp` during mobile suspension | The SDL event watch can suspend playback before the host polls. The dummy driver checks app pause, queue clearing and resume. The audited build did not exercise device freeze, restart or output loss on a phone. | Unverified on device |
| `include/definitive/sdl_framebuffer.hpp` | Readback compares software rendering across three output sizes and viewport changes. Other renderers use a full clear. A hardware comparison would be needed to change that path. | Technical limit |
| `include/definitive/input_tape.hpp` and recorder publication | The shared tape API writes to a caller-owned stream. Only one inspected recorder needs to publish without replacing an existing file. That recorder still owns the file claim and publication. | Service boundary |
| `include/definitive/pack_terrain.hpp` and `music_stream.hpp` | Pack choices and music cursors refer to a live pack generation. Callers must recreate or retire them with that generation. Terrain tests exercise a new epoch, and music tests exercise a fully owned decoder and a disappearing file. | Borrowed lifetime |
