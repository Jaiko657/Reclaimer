# EcoReclaimer

A 2D tile-based game built on a custom C99 engine (ECS + lightweight 2D
collision) with a procedural dungeon generator, AI agents, and a swappable
rendering backend. Authored as a final-year project.

Content is authored in [Tiled](https://www.mapeditor.org/) (`assets/maps/*.tmx`)
and as text-based entity prefabs (`assets/prefabs/*.ent`).

## Dependencies

Runtime / build:

- C99 compiler (`gcc` or `clang`)
- `git`, `make`
- Raylib backend: X11 + OpenGL development headers
- OpenGL backend: GLFW 3 + OpenGL development headers
- Headless backend: no graphical dependencies

Vendored under `third_party/` and built by `nob_deps`:

- [raylib](https://github.com/raysan5/raylib) — windowing, input, rendering (default backend)
- [xml.c](https://github.com/MichaelJWelsh/xml.c) — TMX parsing
- [Unity](https://github.com/ThrowTheSwitch/Unity) — C unit-test framework (tests only)
- [stb](https://github.com/nothings/stb) — image / utility headers
- `nob.h` — single-header C build helper used by all build drivers

Debian / Ubuntu:

```bash
sudo apt install build-essential git make \
    libgl1-mesa-dev libx11-dev libxrandr-dev libxi-dev \
    libxcursor-dev libxinerama-dev libxxf86vm-dev libasound2-dev \
    libglfw3-dev
```

Fedora:

```bash
sudo dnf install gcc make git mesa-libGL-devel libX11-devel \
    libXrandr-devel libXi-devel libXcursor-devel libXinerama-devel \
    alsa-lib-devel glfw-devel
```

## Building

### 1. Build vendored dependencies (one-time)

```bash
cc -O2 -o third_party/nob_deps third_party/dependencies_build.c
./third_party/nob_deps
```

This initialises submodules, applies local patches, and builds raylib, xml.c,
and Unity into `third_party/*/build`.

### 2. Build the build driver

```bash
cc -O2 -o nob src/build.c
```

### 3. Build the game

```bash
./nob              # default raylib backend, release flags
./nob --debug      # debug flags + overlays (preferred for local dev)
./nob --headless   # no window — for CI / simulation
./nob --opengl     # GLFW + OpenGL 3.3 backend (no raylib)
```

| Flag          | Output binary             | Backend           |
| ------------- | ------------------------- | ----------------- |
| _(default)_   | `build/src/game`          | raylib            |
| `--headless`  | `build/src/game_headless` | headless (no GUI) |
| `--opengl`    | `build/src/game_gl`       | GLFW + OpenGL 3.3 |

`--debug` and `--release` are orthogonal and can be combined with any backend.

Backend sources live in `src/backends/<backend>/` and must implement the
required platform edge (`gfx`, `input`, `input_tables`, `platform`, `time`,
`backend_init`); `src/build.c` validates and selects them at compile time.

### Run

```bash
./build/src/game
./build/src/game_headless
./build/src/game_gl
```

### Debug-build CLI arguments

Debug builds expose extra startup flags (parsed in
`src/engine/debug/engine_debug_args/`). These are mainly useful for headless
runs, scripted tests, and reproducing seeds.

| Flag                          | Argument         | Effect                                                                                |
| ----------------------------- | ---------------- | ------------------------------------------------------------------------------------- |
| `--ticks N`                   | positive int     | Stop the headless loop after `N` simulation ticks.                                    |
| `--seconds S`                 | positive float   | Stop after `S` seconds of simulated time (60 Hz fixed timestep).                      |
| `--seed VALUE`                | string           | Override the procedural-generation seed for this run.                                 |
| `--custom-tmx PATH`           | TMX file path    | Load `PATH` instead of the default startup map.                                       |
| `--cmd "..."`                 | debug command    | Queue a debug-console command to run after content load. Repeatable (up to 64).       |
| `--input-record PATH`         | file path        | Record input to `PATH` (non-headless backends only).                                  |
| `--input-replay PATH`         | file path        | Replay recorded input from `PATH`.                                                    |
| `--debug-level LEVEL`         | `trace`…`fatal` / `0`–`5` | Set logger level at startup.                                                 |
| `--debug-categories-on CSV`   | comma list / `all` | Allow-list logger categories.                                                       |
| `--debug-categories-off CSV`  | comma list / `all` | Deny-list logger categories.                                                        |
| `--set-work-dir PATH`         | dir path         | Switch the process working directory before subsystem init.                           |

Examples:

```bash
# 10-second headless smoke test on a specific map and seed
./build/src/game_headless --seconds 10 --seed 42 --custom-tmx assets/maps/start.tmx

# 600-tick run, dump verbose AI logs only
./build/src/game_headless --ticks 600 \
    --debug-level trace --debug-categories-on AI,NAV --debug-categories-off all

# Run two debug-console commands at startup, then quit after 2s
./build/src/game --seconds 2 --cmd "run spawn thief 12 8" --cmd "run name_entity_map_log"
```

## Testing

### Unit tests

```bash
cc -O2 -o nob_unit_tests tests/framework/unit/build_unit.c
./nob_unit_tests --run                              # build + run
./nob_unit_tests --run --junit                      # emit JUnit XML
./nob_unit_tests --run --group tests_input          # subset
./nob_unit_tests --coverage                         # gcov under build/tests/coverage
```

JUnit reports: `build/tests/junit/unit/*.xml`.

### Integration tests

Drive `game_headless` through a scripted harness that restarts the game per
script for isolation.

```bash
cc -O2 -o nob_integration_tests tests/game/integration/build_integration.c
./nob_integration_tests --run                       # against game_headless
./nob_integration_tests --run --head                # against game_debug
./nob_integration_tests --run --junit
./nob_integration_tests --run --group door_tests
```

JUnit reports: `build/tests/junit/integration/*.xml`.

### Stress / performance

```bash
cc -O2 -o nob_stress_tests   tests/game/stress/build_stress.c
cc -O2 -o nob_proc_gen_perf  tests/game/stress/build_proc_gen_perf.c
./nob_stress_tests --run        # navigation stress harness
./nob_proc_gen_perf --run       # procedural-generation benchmark
```

`tests/game/stress/sweep_cpu_quota.sh` sweeps CPU quotas under `systemd-run`
for low-power simulation (see `raspberry-pi-stress-test-sim.md`).

## Continuous integration

GitLab CI (`.gitlab-ci.yml` → `tests/ci/.gitlab-ci.yml`) runs against
`gcc:14`. Each pipeline:

1. Builds `nob`, `nob_unit_tests`, `nob_integration_tests`.
2. Builds the headless debug game (`./nob --debug --headless`).
3. Runs the unit and integration suites with `--junit`, publishing the XML
   reports as job artifacts.

## Controls

| Action           | Key                            |
| ---------------- | ------------------------------ |
| Move             | `WASD` / arrow keys            |
| Interact         | `E`                            |
| Use Tool         | `F`                            |
| Screenshot       | `Print Screen` → `screenshots/`|

Debug-build extras: F1-12: can be rebound

## Repository layout

```
src/
  main.c              entry point
  build.c             nob-based build driver
  engine/             core engine (ecs, renderer, tiled, world, services, …)
  game/               gameplay (ai, perception, ui, prefabs, systems, …)
  backends/           raylib | headless | opengl
assets/               maps, tilesets, prefabs, images, effects
tests/
  framework/          unit + integration + junit harness code
  game/               unit, integration, and stress test suites
  ci/                 GitLab CI definitions
third_party/          vendored deps + nob.h + dependencies_build.c
```

## License

This project is released under the [MIT License](LICENSE). Vendored
third-party code under `third_party/` retains its own upstream licensing
(raylib — zlib, xml.c — MIT, Unity — MIT, stb — MIT/Unlicense, nob.h — MIT).

## Engine notes

- Fixed 60 Hz simulation tick decoupled from render framerate.
- ECS with SoA component storage and phase-based scheduling
  (`PHASE_INPUT`, `PHASE_PHYSICS`, `PHASE_SIM_*`, `PHASE_PRESENT`,
  `PHASE_RENDER`).
- Custom 2D collision: kinematic intent velocities, per-tile 4×4 sub-tile
  bitmasks, merged static colliders, dynamic tiles (e.g. doors) tracked
  separately.
- Procedural dungeon pipeline (`src/game/services/procedural_generation/`)
  in distinct phases: generation → structural fixups → area metadata →
  Tiled emission.
- Platform edges (window, input, timing, filesystem) live behind the
  backend interface so the core engine remains portable C99.
