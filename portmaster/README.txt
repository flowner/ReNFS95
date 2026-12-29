ReNFS95 1.1.2 for PortMaster (aarch64)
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

CONTROLS (native SDL2 gamepad; rebindable in Options -> Controls Setup)
  D-pad / Left stick : Steer / menu navigation
  A / B              : Confirm / Select in menus (customizable in-game)
  Start              : Back / Pause / Cancel rebind
  Select             : Map (when not rebound)
  L1 / R1            : Gear down / Gear up (default when not rebound)
  X                  : Change camera (default when not rebound)
  Y                  : Handbrake (default when not rebound)
  Note: Go to Options -> Controls Setup, highlight any control, press A/Enter
        (or click the binding area), and press the desired gamepad button,
        D-pad direction, trigger, analog stick axis, or keyboard key.
        Use Left/Right or click the row name to cycle Keyboard/Joystick/Mouse.

NEW FEATURES
  - Support for the original 1995 The Need for Speed DOS release (TNFS.EXE)
  - Two-page New Features submenu (Options -> New Features):
      Page 1/2 - Display & Visuals:
      * One-click Apply all / Cancel all new features presets
      * Custom window & fullscreen display resolutions with automatic Hi-Res
        3D race and mirror rendering
      * Extend Screen / Hor+ widescreen view, including 16:10 & 16:9 widescreen
        cockpit dashboard overlays with extended live rear-view mirrors
      * 3x Car Render Distance
      * Extended Scene / Road Draw Distance (2x / 3x / 4x)
      * Render Full Mirror View (full forward/extended draw distance and hi-res)
      * Keep Dashboard View (stay in cockpit view during crashes, flips, and
        spins with 360° rotated sky/horizon)
      * Mirror in All Views (rear-view mirror in outside-car cameras)
      Page 2/2 - Driving, AI, Traffic & Police:
      * Improved Sky (upscaled horizon sky assets for all 14 tracks)
      * Steering turn speed & return-to-center speed sliders (10%-300%)
      * Full Car Physics for opponents, police, and traffic
      * Traffic density (Off / 0.1x-10.0x, up to 60 simultaneous traffic cars)
      * Maximum police cars (1-10) with multi-police radar, nearest-siren
        Doppler audio, map indicators, and camera cycling
      * Police frequency (Off / 0.1x-10.0x) and police car speed (0.75x-2.00x)
      * Police PIT & Block mode (physical pursuit/blocking tactics)
  - Replay Format v2 (stores gameplay/traffic/police/steering settings and up
    to 80 cars; backward-compatible with original and v1.0.0 replays)
  - Widescreen & hi-res Hor+ frustum culling fixes
  - Built-in first-run game data importer with automatic extraction of
    a .iso / .bin / .img disc image placed in ports/renfs95/gamedata/

CONFIG & SAVES
  Stored in ports/renfs95/conf/ (renfs.cfg, saves, replays).

CREDITS & THANKS
  A huge thank you to ItsDanik and all contributors to ReNFS
  (https://github.com/ItsDanik/ReNFS)! ReNFS95 is built directly on top
  of the ReNFS source code.

LICENCE
  GPL-3.0 (LICENSE.txt). SDL2 is provided by the system/PortMaster runtime.
  Upstream: https://github.com/ItsDanik/ReNFS
  The Need for Speed is a trademark of Electronic Arts.
