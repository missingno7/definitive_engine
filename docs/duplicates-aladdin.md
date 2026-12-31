# Aladdin adoption

- `src/shell/main.cpp:263–291` can use `def::run_pack_command` for export and
  for a check of one directory. Keep Aladdin's generated layers and its
  combined report for multi-directory checks. Preserve command order, the
  non-SDL rejection for `--check-pack`, and exit code 2 for a bad entry.
- `src/shell/main.cpp:293–312` can call `def::append_pack_layers` for the
  directories returned by `app::pack_directories` with the existing `PACK`
  stderr formatter. Keep pack usage accounting and catalog lifetime.
- `src/platform/platform.cpp:253` already reads XRGB with `def::sdl::read_frame`.
  It picks up the shared SDL surface readback without a caller change. Keep
  the ROM discovery order at `src/shell/main.cpp:244–260` and the input/replay
  cuts in the outer loop at `src/shell/main.cpp:622`.
