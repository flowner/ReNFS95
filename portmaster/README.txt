ReNFS95 1.0.0 for PortMaster (aarch64)
=====================================

Native SDL2 port of The Need for Speed (1995, MS-DOS), based on ReNFS.

NO ORIGINAL GAME DATA IS INCLUDED.

INSTALL
  1. Extract this archive into your PortMaster ports/ directory so you have:
       ports/ReNFS95.sh
       ports/renfs95/
  2. Copy your own 1995 The Need for Speed CD files into ports/renfs95/gamedata/:
       TNFS.EXE
       FRONTEND/
       GAMEDATA/
       SIMDATA/
     OR place a .iso / .bin / .img disc image of the 1995 CD into:
       ports/renfs95/gamedata/
     If a disc image is found on first launch, ReNFS95 extracts it automatically.
  3. Launch ReNFS95 from PortMaster.

CONTROLS (gptokeyb default)
  D-pad / Left stick : Steer / menu navigation
  A / R2             : Accelerate
  B / L2             : Brake
  L1 / R1            : Gear down / Gear up
  X                  : Change camera
  Y                  : Handbrake
  L3                 : Horn
  R3                 : Pause
  Start              : Enter / Confirm
  Select             : Map

CONFIG & SAVES
  Stored in ports/renfs95/conf/ (renfs.cfg, saves, replays).

LICENCE
  GPL-3.0 (LICENSE.txt). SDL2 is provided by the system/PortMaster runtime.
  Based on ReNFS: https://github.com/ItsDanik/ReNFS
  The Need for Speed is a trademark of Electronic Arts.
