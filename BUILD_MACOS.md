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

Or import directly from the command line:

```sh
./build/renfs95 --import /path/to/nfs1995_cd_or_image
```

## Notes for macOS

- Fullscreen toggle: `Option+Return` or `Cmd+Return`.
- Quit: `Cmd+Q`.
- Function keys (`F1`–`F11`) may require holding `fn`.
- Settings and saves are stored in `~/Library/Application Support/renfs95/`.
- No original Electronic Arts game data is included with ReNFS95.
