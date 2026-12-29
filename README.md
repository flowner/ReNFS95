# ReNFS95

*The Need for Speed* (Electronic Arts Canada, 1995, MS-DOS) running natively on **Windows**, **Linux**, **macOS** (build from source), and **PortMaster** (ARM64 handhelds), based on [ItsDanik/ReNFS](https://github.com/ItsDanik/ReNFS).

> **Important:** This release contains **no original game data** from Electronic Arts. You must supply your own legal copy of the original 1995 *The Need for Speed* DOS CD (folder, physical CD/DVD drive, or `.iso` / `.bin` / `.img` disc image).

## Screenshots

<table>
  <tr>
    <td width="50%" align="center">
      <img src="screenshots/gameplay_hd.png" alt="ReNFS95 HD Widescreen Gameplay" width="100%"/><br/>
      <b>HD Widescreen Gameplay</b>
    </td>
    <td width="50%" align="center">
      <img src="screenshots/gameplay_mirror.png" alt="ReNFS95 Overhead Camera with Live Rear-View Mirror" width="100%"/><br/>
      <b>Overhead Camera with Live Rear-View Mirror</b>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="screenshots/gameplay_police.jpg" alt="ReNFS95 Multi-Police Pursuit" width="100%"/><br/>
      <b>Multi-Police Pursuit (Up to 10 Police Cars)</b>
    </td>
    <td width="50%" align="center">
      <img src="screenshots/gameplay_traffic.png" alt="ReNFS95 High Traffic Density" width="100%"/><br/>
      <b>High Traffic Density (Up to 10×)</b>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="screenshots/new_features.png" alt="ReNFS95 New Features Menu Page 1" width="100%"/><br/>
      <b>New Features Menu (Page 1/2)</b>
    </td>
    <td width="50%" align="center">
      <img src="screenshots/new_features_p2.png" alt="ReNFS95 New Features Menu Page 2" width="100%"/><br/>
      <b>New Features Menu (Page 2/2)</b>
    </td>
  </tr>
</table>

## Features

- Native SDL2 port of the original 1995 *The Need for Speed* (`TNFS.EXE`) single-player game: tracks, cars, head-to-head, single race, time trial, tournaments, police, traffic, replays, showcase, records, music, speech, English & German.
- Smooth 60 FPS interpolation (toggle with `F11`).
- **New Features** submenu (Options → New Features, 2 pages):
  - **Page 1/2 — Display & Visuals:**
    - One-click **Apply all new features** / **Cancel all new features** presets
    - Custom window & fullscreen resolutions with automatic Hi-Res 3D race and mirror rendering
    - Extend Screen / Hor+ widescreen view, including 16:10 & 16:9 widescreen cockpit dashboard overlays with extended live rear-view mirrors for all 8 cars
    - 3× Car Render Distance
    - Extended Scene Draw Distance (2× / 3× / 4×)
    - Render Full Mirror View (full forward/extended draw distance and hi-res rear-view mirror)
    - Keep Dashboard View (stay in cockpit view during crashes, flips, and spins with 360° rotated sky/horizon)
    - Mirror in All Views (live rear-view mirror centered below the status bar in outside-car cameras)
  - **Page 2/2 — Driving, AI, Traffic & Police:**
    - Improved Sky (upscaled PackBits-compressed horizon sky textures for all 14 tracks)
    - Independent steering turn speed & return-to-center speed sliders (`10%`–`300%`)
    - Full car physics option for opponents, police, and traffic
    - Traffic density (`Off` / `0.1x`–`10.0x`, up to 60 simultaneous traffic cars; engine limit expanded to 80 cars)
    - Maximum police cars (`1`–`10`) with multi-police radar, nearest-siren Doppler audio, map dots, lightbars, and camera cycling
    - Police spawn frequency (`Off` / `0.1x`–`10.0x`) and police car speed (`0.75x`–`2.00x`)
    - Police PIT & Block mode (physical ramming/blocking tactics instead of automatic player slowdown)
- **Replay Format v2:** Saves and restores steering, AI, traffic, and police settings plus snapshots for up to 80 cars (backward-compatible with original 1995/SE and v1.0.0 replays).
- Built-in **first-run game data importer** supporting:
  - Game folder or mounted CD/DVD drive
  - Standard ISO 9660 (`.iso`) and raw 2352-byte MODE1/MODE2 CD images (`.bin`, `.img`)
  - Auto-detection of a disc image placed in the game folder or `gamedata/`
- Keyboard, gamepad, joystick, and force-feedback / rumble support.

## First-Run Game Data Import

When you launch `renfs95` for the first time and the original game files are not present:

1. A setup dialog asks whether to select a **Folder / CD Drive** or an **ISO / BIN Image**.
2. ReNFS95 validates that `TNFS.EXE` and `FRONTEND/ART/TITLE.QFS` exist in your source.
3. Only the required game data is copied/extracted into the current folder:
   - `TNFS.EXE`
   - `FRONTEND/`
   - `GAMEDATA/`
   - `SIMDATA/`
4. Once finished, the game launches immediately.

You can also run the importer from the command line:

```sh
./renfs95 --import /path/to/cd_or_image
```

Or place `TNFS.EXE`, `FRONTEND/`, `GAMEDATA/`, and `SIMDATA/` directly in the same folder as `renfs95` (or inside `gamedata/` / `cd_1995/`), or pass `-data <folder>`.

## Platforms

### Windows (64-bit)
Download `renfs95-1.1.2-windows-x86_64.zip`, unpack it, and double-click `renfs95.exe`. `SDL2.dll` is included.
On first run, select your 1995 game folder, CD/DVD drive, or `.iso`/`.bin`/`.img` image.

### Linux (x86-64)
Download `renfs95-1.1.2-linux-x86_64.tar.gz` and unpack it. Ensure SDL2 is installed:
- Debian / Ubuntu / Mint: `sudo apt install libsdl2-2.0-0`
- Fedora: `sudo dnf install SDL2`
- Arch: `sudo pacman -S sdl2`

Optional for GUI folder/image picker on first run: `zenity` or `kdialog` (otherwise the terminal prompt or manual placement in the folder works). Run `./renfs95`.

### macOS (Build from Source)
Prebuilt macOS binaries are not included in this release. See [BUILD_MACOS.md](BUILD_MACOS.md) for step-by-step instructions to build ReNFS95 on Apple Silicon or Intel Macs.

### PortMaster (aarch64)
Download `renfs95-1.1.2-portmaster-aarch64.zip` and extract its contents into your PortMaster `ports/` directory (so you have `ports/ReNFS95.sh` and `ports/renfs95/`).
Copy your 1995 *The Need for Speed* files (`TNFS.EXE`, `FRONTEND/`, `GAMEDATA/`, `SIMDATA/`) or a `.iso`/`.bin`/`.img` disc image into `ports/renfs95/gamedata/`. If you place a disc image there, ReNFS95 extracts it automatically on first launch.

## Controls

- **Menus:** Mouse, or Arrow keys + `Enter` + `Esc`
- **Fullscreen toggle:** `Alt+Enter` (macOS: `Option+Return` or `Cmd+Return`)
- **Driving** (configurable in Options → Controls):
  - `Left` / `Right`: Steer
  - `Up` / `Down`: Accelerate / Brake
  - `A` / `Z`: Gear up / Gear down
  - `Space`: Handbrake
  - `H`: Horn
  - `C`: Change camera
  - `M`: Map
- **Race shortcuts:** `Esc` pause menu, `P` pause, `F1` view size, `F2` detail, `F3` road distance, `F4` sky, `F5` sound, `F6` markers, `F7`/`F8` top bar, `F9` bumper view, `F11` smooth motion, `Shift+End` give up.

## Configuration

Settings, saves, and replays are stored in:
- **Linux:** `~/.config/renfs95/`
- **Windows:** `%APPDATA%\renfs95\`
- **macOS:** `~/Library/Application Support/renfs95/`
- **PortMaster:** `ports/renfs95/conf/`

Override with `-home <folder>` or `$RENFS_HOME`.

Key `renfs.cfg` options:
- `smooth 1` — 60 FPS motion interpolation
- `fullscreen 1` — start fullscreen (`1`, default) or windowed (`0`)
- `width 0`, `height 0` — custom resolution (`0` = original; non-zero also scales 3D race view)
- `extend_screen 0` — extended / Hor+ widescreen view with 16:10 & 16:9 widescreen dashboards (`1`)
- `car_render_dist 0` — 3× car render distance (`1`)
- `scene_dist 0` — road/scenery draw distance (`0`–`3`)
- `other_car_physics 0` — full physics for opponents/police/traffic (`1`)
- `traffic_density 10` — traffic multiplier in tenths (`0` = off, `10` = 1.0× normal, `100` = 10.0×)
- `max_police 1` — maximum simultaneous police cars (`1`–`10`)
- `police_freq 10` — police spawn frequency in tenths (`0` = off, `10` = 1.0× normal, `100` = 10.0×)
- `police_speed 100` — police speed percent (`75`–`200`, `100` = 1.00× normal)
- `police_natural_stop 0` — physical police PIT & Block tactics instead of auto-slowing player (`1`)
- `full_mirror 0` — render rear-view mirror at full forward distance (`1`)
- `keep_dash 0` — keep dashboard view during crashes/flips; enables `full_mirror` (`1`)
- `mirror_all_cameras 0` — show rear-view mirror in outside cameras below status bar (`1`)
- `improved_sky 0` — use upscaled horizon sky assets on all 14 tracks (`1`)
- `steer_turn_speed 100` — steering wheel turn speed percentage (`10`–`300`, `100` = original)
- `steer_return_speed 100` — steering wheel return-to-center speed percentage (`10`–`300`, `100` = original)
- `forcefeedback 100` — rumble / force feedback strength (`0`–`100`)

## Building from Source

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Dependencies: C11 compiler, CMake ≥ 3.16, SDL2 development headers, and `pkg-config` (optional if CMake finds SDL2 directly). On Windows (MinGW-w64), `comdlg32`, `shell32`, `ole32`, `user32`, and `gdi32` are linked automatically for native dialogs.

Widescreen cockpit dashboard overlays (`assets/dash/`) and upscaled horizon sky textures (`assets/sky/`) are loaded automatically from next to the binary or from the repository root.

Source code is in [`src/`](src/).

## Credits & Thanks

A huge thank you to **ItsDanik** and all contributors to **[ReNFS](https://github.com/ItsDanik/ReNFS)**! ReNFS95 is built directly on top of the ReNFS source code, reverse-engineering work, and native SDL2 port architecture.

## License

- Licensed under the **GNU General Public License v3.0** — see [LICENSE](LICENSE).
- Upstream project: **ReNFS** by ItsDanik and contributors — https://github.com/ItsDanik/ReNFS
- *The Need for Speed* is a trademark of Electronic Arts. This project is not affiliated with or endorsed by Electronic Arts.
