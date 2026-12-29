# ReNFS95 1.1.1

Native SDL2 port of *The Need for Speed* (1995, MS-DOS) for **Windows**, **Linux**, **PortMaster (aarch64)**, and **macOS** (build from source).

> **No original game data is included.** You must supply your own legal copy of the original 1995 *The Need for Speed* DOS CD (`TNFS.EXE`, `FRONTEND/`, `GAMEDATA/`, `SIMDATA/`), or a `.iso` / `.bin` / `.img` disc image.

## What's New in 1.1.1

- **Apply All / Cancel All New Features Presets** (`Options → New Features`, Page 1/2) — added one-click **Apply all new features** (enables highest available resolution, widescreen, 3× car distance, 4× scene distance, full mirror view, keep dashboard view, mirror in all views, improved sky, full AI car physics, and Police PIT & Block) and **Cancel all new features** (resets all new features and sliders to original defaults). Moved **Improved Sky** to the top of Page 2/2.
- **Fullscreen by Default** — ReNFS95 now starts in fullscreen mode by default (`fullscreen 1`; toggle anytime with `Alt+Enter`).
- **Car Model Transparency Fix** — palette index 255 on car near/far 3D models is now always rendered transparent (`model.flags |= 4`), fixing opaque cutout artifacts on car textures.
- **Native Windows First-Run Setup Dialog** — replaced `SDL_ShowMessageBox` on Windows with a custom native Win32 setup dialog using the system message font, dynamic button sizing, keyboard navigation (`Enter`/`Esc`/`Tab`), and centered work-area placement so buttons and text never truncate.

## Full Feature Overview

- **1995 DOS Release Support:** Runs the original 1995 *The Need for Speed* (`TNFS.EXE`) natively with SDL2 — tracks, cars, head-to-head, single race, time trial, tournaments, police, traffic, replays, showcase, records, music, speech, English & German.
- **Smooth 60 FPS Interpolation** (toggle with `F11`).
- **Display & Visuals (`Options → New Features`, Page 1/2):**
  - One-click **Apply all new features** / **Cancel all new features** presets
  - Custom window & fullscreen resolutions with automatic Hi-Res 3D race and mirror rendering
  - Widescreen / Hor+ view, including 16:10 & 16:9 widescreen cockpit dashboard overlays with extended live rear-view mirrors for all 8 cars
  - 3× Car Render Distance
  - Extended Scene / Road Draw Distance (`2×`, `3×`, `4×`)
  - Full Mirror View (full forward/extended draw distance and hi-res rear-view mirror)
  - Keep Dashboard View (stay in cockpit view during crashes, flips, and spins with 360° rotated sky/horizon and 1995 `TNFS.EXE` upright-landing recovery; automatically enables `full_mirror`)
  - Mirror in All Views
- **Driving, AI, Traffic & Police (`Options → New Features`, Page 2/2):**
  - Improved Sky (upscaled horizon sky assets for all 14 tracks)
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

- **Windows (64-bit):** `renfs95-1.1.1-windows-x86_64.zip` — unpack and run `renfs95.exe` (`SDL2.dll` included).
- **Linux (x86-64):** `renfs95-1.1.1-linux-x86_64.tar.gz` — requires `glibc >= 2.14` and system `libSDL2-2.0.so.0` (optional `zenity` or `kdialog` for GUI pickers).
- **PortMaster (aarch64):** `renfs95-1.1.1-portmaster-aarch64.zip` — extract into your `ports/` directory and place your 1995 game files (or disc image) in `ports/renfs95/gamedata/`.
- **macOS:** `renfs95-1.1.1-macos-build.txt` — step-by-step instructions to build from source on Apple Silicon or Intel Macs.
- **Source Code:** `renfs95-1.1.1-src.tar.gz` — full C source (`src/`), widescreen dashboard overlays (`assets/dash/`), upscaled horizon sky assets (`assets/sky/`), tooling (`tools/`), `CMakeLists.txt`, `portmaster/` files, documentation, and GPL-3.0 `LICENSE`.

## Credits & Thanks

A huge thank you to **ItsDanik** and all contributors to **[ReNFS](https://github.com/ItsDanik/ReNFS)**!
ReNFS95 is built directly on top of the ReNFS source code, reverse-engineering work, and native SDL2 port architecture.

## License

Licensed under the **GNU General Public License v3.0** (`LICENSE`).
*The Need for Speed* is a trademark of Electronic Arts. This project is not affiliated with or endorsed by Electronic Arts.
