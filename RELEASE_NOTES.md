# ReNFS95 1.0.0

Native SDL2 port of *The Need for Speed* (1995, MS-DOS) for **Windows**, **Linux**, **PortMaster (aarch64)**, and **macOS** (build from source).

> **No original game data is included.** You must supply your own legal copy of the original 1995 *The Need for Speed* DOS CD (`TNFS.EXE`, `FRONTEND/`, `GAMEDATA/`, `SIMDATA/`), or a `.iso` / `.bin` / `.img` disc image.

## New Features

- **1995 DOS Release Support:** Runs the original 1995 *The Need for Speed* (`TNFS.EXE`) natively with SDL2.
- **New Features Submenu** (`Options → New Features`):
  - Custom window & fullscreen display resolutions
  - **Hi-Res 3D Rendering** (`Apply to Game`) — render the 3D race view at higher resolution
  - **Extend Screen / Hor+ Widescreen** — fills empty bottom space in outside-car view and extends the horizontal field of view
  - **3× Car Render Distance** — renders vehicles in 3D at three times the original distance
  - **Extended Scene / Road Draw Distance** — selectable `2×`, `3×`, or `4×` road and scenery draw distance
  - **Full Car Physics for AI** — drive opponents, police, and traffic using the player's full car physics model
- **First-Run Game Data Importer:**
  - Prompts on first launch to choose a **Folder / CD Drive** or an **ISO / BIN Image**
  - Built-in pure-C ISO 9660 / raw 2352-byte MODE1/MODE2 extractor (`.iso`, `.bin`, `.img`)
  - Copies only the required game files (`TNFS.EXE`, `FRONTEND/`, `GAMEDATA/`, `SIMDATA/`) with an SDL2 progress window and then launches the game
  - Automatically detects and extracts a disc image placed in `gamedata/` (ideal for PortMaster handhelds)
  - Also available via CLI: `./renfs95 --import <path>`

## Downloads

- **Windows (64-bit):** `renfs95-1.0.0-windows-x86_64.zip` — unpack and run `renfs95.exe` (`SDL2.dll` included).
- **Linux (x86-64):** `renfs95-1.0.0-linux-x86_64.tar.gz` — requires `glibc >= 2.14` and system `libSDL2-2.0.so.0` (optional `zenity` or `kdialog` for GUI pickers).
- **PortMaster (aarch64):** `renfs95-1.0.0-portmaster-aarch64.zip` — extract into your `ports/` directory and place your 1995 game files (or disc image) in `ports/renfs95/gamedata/`.
- **macOS:** `renfs95-1.0.0-macos-build.txt` — step-by-step instructions to build from source on Apple Silicon or Intel Macs.
- **Source Code:** `renfs95-1.0.0-src.tar.gz` — full C source (`src/`), `CMakeLists.txt`, `portmaster/` files, documentation, and GPL-3.0 `LICENSE`.

## Credits & Thanks

A huge thank you to **ItsDanik** and all contributors to **[ReNFS](https://github.com/ItsDanik/ReNFS)**!
ReNFS95 is built directly on top of the ReNFS source code, reverse-engineering work, and native SDL2 port architecture.

## License

Licensed under the **GNU General Public License v3.0** (`LICENSE`).
*The Need for Speed* is a trademark of Electronic Arts. This project is not affiliated with or endorsed by Electronic Arts.
