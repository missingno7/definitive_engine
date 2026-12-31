# Rayman adoption

- `tests/observer/presenter_capture.cpp:74–84` can use
  `def::sdl::read_pixels(renderer, &pixels, SDL_PIXELFORMAT_RGB24)`. Keep the
  pre-read scale/position checks, the expected shape check, and the per-row
  bytes written by the capture immediately below it.
- `src/platform/host.cpp:100–124,148–175` can put the existing
  `def::sdl::Runtime` on the owner thread if the desktop and headless paths
  can keep the current lifetime. Preserve `SDL_Init` failure status at the C
  boundary. The short video probe at line 125 takes a subsystem reference of
  its own. Presenter-thread teardown and the wait/report policy at line 428
  keep their existing ordering.
- `src/platform/run_log.cpp:34` already opens the shared `RunLog`. The C
  `printf` bridge above it is the adapter for the native callers.
