# br_physics

A C library for Bike Race (Top Free Games, Android 8.33.0). It reads the game's data from your own
APK and simulates its bike physics and race rules bit-exactly, float for float. It is the physics behind the Bike Race module of
[FrameTee-BR](https://github.com/spooklol/frametee/tree/br-engine).

The game's files are not included; the library reads them from an APK you provide.

## Building

Needs a C11 compiler and CMake 3.21+.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

Never build with `-ffast-math` or FMA contraction: the physics relies on exact float results. The
CMake file sets this up (`-ffp-contract=off -fno-fast-math -fexcess-precision=standard`).

## Tools

```sh
# once: the levels and bikes from your APK (or every APK of a split install)
./build/br_import data base.apk split_config.arm64_v8a.apk split_config.xxhdpi.apk

# ride World 15 Level 3 (levels count from 0) on the Ultra Bike, throttle held
./build/br_run data 15 2 --bike 14
```

## Example

```c
#include <br_physics/br_data.h>
#include <br_physics/br_import.h>

char err[256];
br_import_apks(apks, apk_count, "data", NULL, err, sizeof err); /* once */
br_data_load_bikes("data", err, sizeof err);

br_track track;
br_data_load_level("data", 1, 0, &track, err, sizeof err);

br_bike bike;
br_bike_spawn(&bike, &track, br_bike_find_type(14)); /* Ultra */
int frames = 0;
while (!bike.crashed && !bike.finished) {
  br_input in = {.throttle = true, .tilt = 0.0f};
  br_frame(&bike, &track, &in); /* one frame, 1/60 s */
  frames++;
}
/* bike.finished: br_race_time(frames) is the time the game shows */
br_track_free(&track);
```

`br_bike` is plain data: copying it is a savestate. `tilt` is the game's value, -0.5 to 0.5
(`br_tilt_from_degrees` converts a phone angle).

The API is documented in `include/br_physics/`: `br_sim.h` (physics), `br_import.h` (reading the APK),
`br_data.h` (loading what the import wrote). The files are described in
[docs/data-format.md](docs/data-format.md), the import in [docs/import.md](docs/import.md).

Not in the game, for testing: custom bikes (`br_custom_*`), the phase ability (a bike that passes
through lines while the ability input is on) and per-bike tuning (`br_bike_tuning`). Bikes that do
not use them ride exactly as in the game.

## Verification

The physics matches the real game bit for bit on 33 runs with 27 bikes, compared against the game's
own state traced on an Android emulator. The import gives all 208 tracks byte-identical to tracks
dumped from the running game. See [docs/status.md](docs/status.md).

## License

AGPL-3.0, see [LICENSE](LICENSE).

Not affiliated with or endorsed by Top Free Games. Bike Race is their game and their trademark.
