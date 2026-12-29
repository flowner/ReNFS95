# ReNFS95 1.1.0

Native SDL2 port of *The Need for Speed* (1995, MS-DOS) for **Windows**, **Linux**, **PortMaster (aarch64)**, and **macOS** (build from source).

> **No original game data is included.** You must supply your own legal copy of the original 1995 *The Need for Speed* DOS CD (`TNFS.EXE`, `FRONTEND/`, `GAMEDATA/`, `SIMDATA/`), or a `.iso` / `.bin` / `.img` disc image.

## What's New in 1.1.0

- **Two-Page New Features Submenu** (`Options → New Features`) — reorganized into **Page 1/2 (Display & Visuals)** and **Page 2/2 (Driving, AI, Traffic & Police)** with interactive sliders and mouse/keyboard navigation.
- **Improved Sky (`improved_sky`)** — upscaled PackBits-compressed horizon sky textures (`assets/sky/*.hsky`, generated via `tools/make_upscaled_sky.py`) for all 14 tracks with automatic palette remapping and tinting for crisp horizons at high resolutions.
- **Mirror in All Views (`mirror_all_cameras`)** — displays a live rear-view mirror centered below the top status bar in outside-car cameras, rendered from the driver-seat camera.
- **Customizable Steering Speeds (`steer_turn_speed`, `steer_return_speed`)** — independent `10%`–`300%` sliders for steering wheel turn speed and return-to-center speed.
- **Traffic Density (`traffic_density`)** — scalable from `Off` (`0.0x`) up to `10.0x` normal density. The engine's simultaneous car limit has been expanded from 12 to 80, supporting up to 60 traffic vehicles on the road at once.
- **Multi-Police & Pursuit Customization:**
  - **Maximum Police Cars (`max_police`, `1`–`10`)** — up to 10 simultaneous police cruisers with multi-police radar detector, nearest-siren Doppler audio, flashing map indicators, lightbars, and camera cycling across active cruisers.
  - **Police Frequency (`police_freq`, `Off` / `0.0x`–`10.0x`)** — adjusts police spawn frequency along open-road tracks, including synthetic spawns above `1.0x`.
  - **Police Car Speed (`police_speed`, `0.75x`–`2.00x`)** — scales police speed, acceleration, grip, and traction control in both original and full-physics AI modes.
  - **Police PIT & Block (`police_natural_stop`)** — replaces automatic player slowdown with physical pursuit tactics: police PIT/ram, pull ahead to brake and block, carry heavier collision mass, and issue tickets/warnings only once the player is physically slowed or wrecked nearby.
- **Replay Format v2** — replays (`REPLAY.RPL`) now record and restore all gameplay, steering, traffic, and police settings plus snapshots for up to 80 cars, while remaining backward-compatible with original 1995/SE and v1.0.0 replays.
- **Widescreen & Hi-Res Rendering Fixes** — fixed Hor+ horizontal frustum culling for roadside 3D models and vehicles so they no longer pop out near screen edges, scaled road quad guard bounds for hi-res rendering, and fixed mirror visibility and yaw handling in outside views.

## Full Feature Overview

- **1995 DOS Release Support:** Runs the original 1995 *The Need for Speed* (`TNFS.EXE`) natively with SDL2 — tracks, cars, head-to-head, single race, time trial, tournaments, police, traffic, replays, showcase, records, music, speech, English & German.
- **Smooth 60 FPS Interpolation** (toggle with `F11`).
- **Display & Visuals (`Options → New Features`, Page 1/2):**
  - Custom window & fullscreen resolutions with automatic Hi-Res 3D race and mirror rendering
  - Widescreen / Hor+ view, including 16:10 & 16:9 widescreen cockpit dashboard overlays with extended live rear-view mirrors for all 8 cars
  - 3× Car Render Distance
  - Extended Scene / Road Draw Distance (`2×`, `3×`, `4×`)
  - Full Mirror View (full forward/extended draw distance and hi-res rear-view mirror)
  - Keep Dashboard View (stay in cockpit view during crashes, flips, and spins with 360° rotated sky/horizon and 1995 `TNFS.EXE` upright-landing recovery; automatically enables `full_mirror`)
  - Mirror in All Views
  - Improved Sky (upscaled horizon sky assets for all 14 tracks)
- **Driving, AI, Traffic & Police (`Options → New Features`, Page 2/2):**
  - Steering turn speed & return-to-center speed sliders (`10%`–`300%`)
  - Improved AI Car Physics (drive opponents, police, and traffic with the player's full car physics model)
  - Traffic density (`Off` / `0.1x`–`10.0x`)
  - Maximum police cars (`1`–`10`), police frequency (`Off` / `0.1x`–`10.0x`), police car speed (`0.75x`–`2.00x`), and Police PIT & Block mode
- **First-Run Game Data Importer:**
  - Prompts on first launch to choose a **Folder / CD Drive** or an **ISO / BIN Image**
  - Built-in pure-C ISO 9660 / raw 2352-byte MODE1/MODE2 extractor (`.iso`, `.bin`, `.img`)
  - Copies only the required game files (`TNFS.EXE`, `FRONTEND/`, `GAMEDATA/`, `SIMDATA/`) with an SDL2 progress window and then launches the game
  - Automatically detects and extracts a disc image placed in `gamedata/` (ideal for PortMaster handhelds)
  - Also available via CLI: `./renfs95 --import <path>`
- Keyboard, gamepad, joystick, and force-feedback / rumble support.

## Downloads

- **Windows (64-bit):** `renfs95-1.1.0-windows-x86_64.zip` — unpack and run `renfs95.exe` (`SDL2.dll` included).
- **Linux (x86-64):** `renfs95-1.1.0-linux-x86_64.tar.gz` — requires `glibc >= 2.14` and system `libSDL2-2.0.so.0` (optional `zenity` or `kdialog` for GUI pickers).
- **PortMaster (aarch64):** `renfs95-1.1.0-portmaster-aarch64.zip` — extract into your `ports/` directory and place your 1995 game files (or disc image) in `ports/renfs95/gamedata/`.
- **macOS:** `renfs95-1.1.0-macos-build.txt` — step-by-step instructions to build from source on Apple Silicon or Intel Macs.
- **Source Code:** `renfs95-1.1.0-src.tar.gz` — full C source (`src/`), widescreen dashboard overlays (`assets/dash/`), upscaled horizon sky assets (`assets/sky/`), tooling (`tools/`), `CMakeLists.txt`, `portmaster/` files, documentation, and GPL-3.0 `LICENSE`.

## Credits & Thanks

A huge thank you to **ItsDanik** and all contributors to **[ReNFS](https://github.com/ItsDanik/ReNFS)**!
ReNFS95 is built directly on top of the ReNFS source code, reverse-engineering work, and native SDL2 port architecture.

## License

Licensed under the **GNU General Public License v3.0** (`LICENSE`).
*The Need for Speed* is a trademark of Electronic Arts. This project is not affiliated with or endorsed by Electronic Arts.
