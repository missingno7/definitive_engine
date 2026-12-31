# Empires adoption

- `portable/client/main.cpp:18` and `portable/client/host.cpp:188` already
  use `def::sdl::Runtime` and `def::sdl::run`. The touch and puzzle comparisons
  at `portable/tests/dos_route/touch_client_proof.inc:30,83` already use
  `def::sdl::capture_png` and inherit the shared SDL readback.
- `portable/client/options.cpp:43–45` can use `def::select_pack_command` in
  place of the repeated cardinality check in the active pack branch. Carry
  the selected command to the host and use `def::run_pack_command` for the
  three standard operations. Keep tape-specific reference construction and
  first-start checks.
- `portable/client/storage.cpp:68–85,111–125` already uses the shared JSON
  writer and atomic file replacement. Keep the legacy dotted keys, import
  order at `portable/client/startup.cpp:105–122` and the two native payloads.
