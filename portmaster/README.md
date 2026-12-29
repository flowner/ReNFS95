## Notes

**ReNFS95** is a native SDL2 port of *The Need for Speed* (1995, MS-DOS), built directly on top of [ReNFS](https://github.com/ItsDanik/ReNFS).

A huge thank you to **ItsDanik** and all contributors to [ReNFS](https://github.com/ItsDanik/ReNFS) for creating the reverse-engineered engine that makes this port possible!

*No original game data is included.*

### Installation

1. Copy your own 1995 *The Need for Speed* DOS CD files into `ports/renfs95/gamedata/`:
   - `TNFS.EXE`
   - `FRONTEND/`
   - `GAMEDATA/`
   - `SIMDATA/`
   
   Alternatively, place a `.iso`, `.bin`, or `.img` disc image of the 1995 CD into `ports/renfs95/gamedata/` — ReNFS95 will automatically extract it on first launch.
2. Launch **ReNFS95** from PortMaster.

Configuration, saves, and replays are stored in `ports/renfs95/conf/`.

*The Need for Speed is a trademark of Electronic Arts. ReNFS95 is licensed under GPL-3.0 (`licenses/LICENSE.renfs95`).*

## Controls

ReNFS95 uses native SDL2 gamepad input. All controls can be rebound in **Options → Controls Setup**.

| Button | Action |
|--|--|
| D-Pad / Left Stick | Steer / Menu navigation |
| A | Confirm / Select in menus (horn in-game, rebindable) |
| B | Confirm / Select in menus (map in-game, rebindable) |
| X | Change camera (rebindable) |
| Y | Handbrake (rebindable) |
| L1 | Gear down (rebindable) |
| R1 | Gear up (rebindable) |
| L2 | Brake (rebindable) |
| R2 | Accelerate (rebindable) |
| Select | Map (when not rebound) |
| Start | Back / Pause / Cancel rebind |

## Compile

Requires CMake 3.16+, a C11 compiler, and SDL2 development files.

```bash
git clone https://github.com/flowner/ReNFS95.git
cd ReNFS95
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```
