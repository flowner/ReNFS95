# Building ReNFS95 on macOS

Prebuilt macOS binaries are not distributed in this release. You can easily build ReNFS95 yourself on both **Apple Silicon (arm64)** and **Intel (x86_64)** Macs.

## 1. Install Build Tools

Install Xcode Command Line Tools (if not already installed):

```sh
xcode-select --install
```

Install CMake, pkg-config, and SDL2 using [Homebrew](https://brew.sh/):

```sh
brew install cmake pkg-config sdl2
```

## 2. Clone or Unpack the Source

From the repository root (the folder containing `CMakeLists.txt` and `src/`):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The compiled binary will be at `build/renfs95`.

## 3. Run ReNFS95

```sh
./build/renfs95
```

On the first run, ReNFS95 opens a native macOS dialog asking you to choose your original 1995 *The Need for Speed* folder, mounted CD/DVD drive, or `.iso` / `.bin` / `.img` disc image. It copies only the required files (`TNFS.EXE`, `FRONTEND/`, `GAMEDATA/`, `SIMDATA/`) into the current working directory and then launches the game.

You can also run from a dedicated game folder:

```sh
mkdir -p ~/Games/ReNFS95
cd ~/Games/ReNFS95
/path/to/build/renfs95
```

Widescreen dashboard overlays (`assets/dash/`) and upscaled horizon sky assets (`assets/sky/`) are found automatically when running `./build/renfs95` from the repository. If you move the `renfs95` binary to another folder, copy `assets/` alongside it.

Or import directly from the command line:

```sh
./build/renfs95 --import /path/to/nfs1995_cd_or_image
```

## New Features

- Support for the original 1995 *The Need for Speed* DOS release (`TNFS.EXE`)
- **New Features** submenu (`Options → New Features`, 2 pages):
  - **Page 1/2 — Display & Visuals:**
    - One-click **Apply all new features** / **Cancel all new features** presets
    - Custom window & fullscreen display resolutions with automatic Hi-Res 3D race and mirror rendering
    - Extend Screen / Hor+ widescreen view, including 16:10 & 16:9 widescreen cockpit dashboard overlays with extended live rear-view mirrors for all 8 cars
    - 3× Car Render Distance
    - Extended Scene / Road Draw Distance (2× / 3× / 4×)
    - Render Full Mirror View (full forward/extended draw distance and hi-res rear-view mirror)
    - Keep Dashboard View (stay in cockpit view during crashes, flips, and spins with 360° rotated sky/horizon)
    - Mirror in All Views (live rear-view mirror centered below the status bar in outside-car cameras)
  - **Page 2/2 — Driving, AI, Traffic & Police:**
    - Improved Sky (upscaled horizon sky assets for all 14 tracks)
    - Independent steering turn speed & return-to-center speed sliders (`10%`–`300%`)
    - Full Car Physics for opponents, police, and traffic
    - Traffic density (`Off` / `0.1x`–`10.0x`, up to 60 simultaneous traffic cars)
    - Maximum police cars (`1`–`10`), police frequency (`Off` / `0.1x`–`10.0x`), police car speed (`0.75x`–`2.00x`), and Police PIT & Block tactics
- Replay Format v2 (saves/restores settings and snapshots for up to 80 cars; backward-compatible with original and v1.0.0 replays)
- Widescreen & hi-res Hor+ frustum culling fixes for roadside models, vehicles, and road quads
- Built-in first-run game data importer (Folder, CD/DVD drive, or `.iso`/`.bin`/`.img` disc image) with progress bar and automatic extraction for PortMaster

## Notes for macOS

- Fullscreen toggle: `Option+Return` or `Cmd+Return`.
- Quit: `Cmd+Q`.
- Function keys (`F1`–`F11`) may require holding `fn`.
- Settings and saves are stored in `~/Library/Application Support/renfs95/`.
- No original Electronic Arts game data is included with ReNFS95.

## Credits & Thanks

A huge thank you to **ItsDanik** and all contributors to **[ReNFS](https://github.com/ItsDanik/ReNFS)**! ReNFS95 is built directly on top of the ReNFS source code.

Licensed under GPL-3.0 (`LICENSE`). *The Need for Speed* is a trademark of Electronic Arts.
