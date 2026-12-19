<p align="center">
  <img src="docs/banner.jpg" alt="Puzzle Fighter Turbo HD Recomp" width="640">
</p>

# Puzzle Fighter Turbo HD - ReXGlue Recomp

Native static recompilation of the Xbox 360 XBLA release of *Puzzle Fighter
Turbo HD* (the HD Remix of *Puzzle Fighter II*), built against the bundled
ReXGlue SDK in `..\rexglue\win-amd64`.

> **On the name:** the official XBLA listing for title ID `5841086E` is titled
> simply *"Puzzle Fighter HD"* - see `ArcadeInfo.xml` in the extracted game
> data, where every locale `TitleInfo` entry uses that name. The logo art and the
> Japanese release call it *Puzzle Fighter Turbo HD*. Both refer to this same
> recomp.

## Status

Working. The guest boots, initializes memory and input, and produces real
Xenos video output through the emulated GPU. See `out\shot.png` for a capture
of the running game (character select / attract intro).

Verified working end to end:

- 123 objects compiled and linked into `puzzlefighter.exe`
- 8,649 guest functions registered
- Clean run: no fatal errors, no stderr output
- DualSense gamepad input and menu navigation confirmed on hardware
- In-game screen size switching works
- Matches playable to completion

Note: on a hi-DPI desktop the window is sized in logical pixels (e.g. 1707x960
at 3840x2160 / 225% scaling). Non-16:9 window modes letterbox, which is
expected; the in-game screen scaling setting can be used if the bars bother you.

## Build

### Windows

```
cmake --build out\build\win-amd64-release
```

### Linux

Tested on Ubuntu 24.04 (x86-64). The game renders through Vulkan, so you need
a working Vulkan driver (Mesa RADV/ANV, or the NVIDIA proprietary driver).

1. Install the toolchain and the SDK's build dependencies:

   ```bash
   sudo apt install clang-20 lld-20 build-essential pkg-config cmake ninja-build git \
     ca-certificates autoconf nasm python3-venv \
     libgtk-3-dev libx11-xcb-dev libxss-dev libvulkan-dev \
     libwayland-dev libwayland-bin wayland-protocols libxkbcommon-dev libdecor-0-dev \
     libasound2-dev libpulse-dev libpipewire-0.3-dev
   ```

2. Build and install the ReXGlue SDK at the revision this project was
   generated with (`v0.10.0.24-dev.gbd833a2`) into `../rexglue/linux-amd64`,
   which is where the Linux presets look for it:

   ```bash
   git clone https://github.com/rexglue/rexglue-sdk ../rexglue-sdk
   cd ../rexglue-sdk
   git checkout bd833a2
   git submodule update --init --recursive --depth 1
   cmake --preset linux-amd64 -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 \
     -DCMAKE_CONFIGURATION_TYPES=Release -DCMAKE_DEFAULT_BUILD_TYPE=Release \
     -DCMAKE_CROSS_CONFIGS=Release -DCMAKE_DEFAULT_CONFIGS=Release \
     -DCMAKE_INSTALL_PREFIX="$PWD/../rexglue/linux-amd64"
   cmake --build out/build/linux-amd64 --config Release --target install
   cd -
   ```

   To use an SDK installed somewhere else, pass
   `-DCMAKE_PREFIX_PATH=/path/to/sdk` when configuring below.

3. Place the extracted game data next to this repository, exactly as on
   Windows (`../2B9E5C72730ECC3C082910C1530336A288DAA4F458_extracted/default.xex`).
   The build re-runs codegen against `default.xex`, so it must be there.
   To get it from your own console, see *Extracting the game package* below.

4. Configure and build:

   ```bash
   cmake --preset linux-amd64-release
   cmake --build out/build/linux-amd64-release
   ```

   This produces `out/build/linux-amd64-release/puzzlefighter` with
   `librexgpu-xenos.so` staged next to it.

Steps 2-4 (and extracting the package, below) are also wrapped up in one
script: with the package copied next to this repository, run
`tools/build-linux.sh`. It is safe to re-run and skips finished steps.

### Bazzite and other immutable distros (Distrobox)

Build inside an Ubuntu 24.04 Distrobox container and run the game on the
host. Distrobox shares your home directory, so the build output is visible
to both. Distrobox ships with Bazzite.

1. Put the repository and the game package side by side, e.g. in `~/git/`:

   ```
   ~/git/Puzzle-Fighter-II-HD-Recomp/
   ~/git/2B9E5C72730ECC3C082910C1530336A288DAA4F458
   ```

2. Create the container and enter it:

   ```bash
   distrobox create --name pf-build --image docker.io/library/ubuntu:24.04
   distrobox enter pf-build
   ```

3. Inside it, install the dependencies (the `sudo apt install` line from
   step 1 above, after `sudo apt update`), then build:

   ```bash
   cd ~/git/Puzzle-Fighter-II-HD-Recomp
   tools/build-linux.sh
   ```

   The first run builds the SDK, which takes a while.

4. Leave the container (`exit`) and run the game on the host, which has
   your GPU driver:

   ```bash
   cd ~/git/Puzzle-Fighter-II-HD-Recomp
   tools/run.sh
   ```

   If it fails to start on the host, run it from inside the container
   instead, after `sudo apt install mesa-vulkan-drivers` there (with an
   NVIDIA GPU, create the container with `--nvidia`).

## Extracting the game package

On an Xbox 360 the game is a single content package:

```
Hdd1:\Content\0000000000000000\5841086E\000D0000\2B9E5C72730ECC3C082910C1530336A288DAA4F458
```

(If it is not there, look under the profile folders, `Hdd1:\Content\E0000...`,
or the same path on `Usb0:`.) If a folder named the same as the file with
`.data` on the end sits beside it, copy that too and keep it next to the file.

Copy the file to the folder that holds this repository, then build and run the
bundled extractor. It uses the SDK's own package reader and needs only the
configure step, not the game data:

```bash
cmake --preset linux-amd64-release
cmake --build out/build/linux-amd64-release --target extract_package
out/build/linux-amd64-release/extract_package \
  ../2B9E5C72730ECC3C082910C1530336A288DAA4F458 \
  ../2B9E5C72730ECC3C082910C1530336A288DAA4F458_extracted
```

It prints each file as it goes and warns if no `default.xex` came out at the
top level. On ARM64, use the `linux-arm64-release` preset and build directory.

## Run

### Windows

```
.\tools\run.ps1                 # interactive, 1280x720
.\tools\run.ps1 -Resolution 720p
.\tools\run.ps1 -Fullscreen
.\tools\run.ps1 -Seconds 40 -Shot    # timed run, writes out\shot.png
```

### Linux

```bash
tools/run.sh                         # interactive, 1280x720 window
tools/run.sh --resolution 720p
tools/run.sh --fullscreen
tools/run.sh --seconds 40 --shot     # timed run, writes out/shot.png (needs xdotool + ImageMagick)
```

The scripts use the `linux-arm64-release` build directory on ARM64 machines
and `linux-amd64-release` otherwise. `PF_GAME_ROOT` and `PF_BUILD_DIR`
override the game data and build directories. `tools/bringup.sh` is the Linux version of `tools/bringup.ps1`
(set `REXGLUE` to the SDK's `bin/rexglue` if it is not on `PATH`).

`tools\run_detached.cmd [seconds]` runs the same thing in a detached process,
useful when the capture timer would otherwise outlive an interactive shell.

The two launch settings that matter are both baked into `run.ps1`:

- `--gpu_plugin xenos` - selects the Xenos emulation plugin. The plugin is
  loaded at runtime, never linked, so CMake's `TARGET_RUNTIME_DLLS` does not
  pick it up; `rexglue_setup_target(... GPU_PLUGINS xenos)` only stages the DLL
  next to the executable.
- `--game_data_root "<path>"` - the path contains spaces and **must** stay
  quoted, otherwise the guest parses it as several arguments and comes up
  against a wrong (and non-existent) data root.

## Notes

`puzzlefighter_overrides.toml` holds guest entry points that the static scanner
misses. Each is reachable only via a computed branch, so codegen classifies it
as a tail-call chunk of the preceding function and merges it away; the guest then
traps at dispatch. Declaring the address as its own function (`parent = 0`)
forces a real entry.

The game reports the full XBLA license. The SDK's `license_mask` defaults to
0, which the game reads as the trial ("Unlock Full Game" in the main menu,
Training Mode locked), so `PuzzleFighterApp::OnPreSetup` sets every license
bit unless `--license_mask` is given on the command line or in a config file.

"Return to Arcade" ends the process. The game exits to the dashboard through
`XamLoaderLaunchTitle` or `XamLoaderTerminateTitle`; the pinned SDK only stops
the game's threads there, leaving the window open on a dead frame.
`src/title_exit.cpp` defines both functions in the project, which takes
precedence over the SDK's exports, and hard-exits the way closing the window
does. No SDK change is needed, so prebuilt SDKs work too.

Local multiplayer works with a controller per player. The game expects every
player who joins to have a signed-in profile, and the pinned SDK signs in
player 1 only. `src/local_profiles.cpp` (the same technique as the exit fix)
signs in a local profile named "Player N" for slots 2 to 4 once a controller
has been connected there; player 1 is unchanged. Menus follow the controller
that pressed Start on the title screen, as on the console, so the first
controller to press Start is player 1. Players are numbered in the order the
controllers connected.
