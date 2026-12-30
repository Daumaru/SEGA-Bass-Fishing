=========================
SEGA Bass Fishing (Steam)
=========================

Restores the 16-slot (4x4) Dreamcast tackle box and cut lures, brings
back controller vibration, and fixes analog stick and trigger controls.

Features:
- 16-slot (4x4) Tackle Box grid and restored Yukawa (32 fish) and
  Segata (36 fish) secret lure unlocks in Original mode.
- Optional setting to start with all lures unlocked.
- Full 0-255 analog trigger range without dual-trigger snap, no forced
  D-pad on the left stick, and an 8% left-stick deadzone.
- Restored Dreamcast vibration over XInput, which can also be toggled
  using the in-game Vibration setting.

Install:
1. Download the 32-bit (x86) Ultimate-ASI-Loader.zip from:
   https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases
2. Extract dinput8.dll into your SEGA Bass Fishing folder (next to
   "SEGA Bass Fishing.exe").
3. Copy Bass.asi and Bass.ini into the same folder.

Note for Linux / Steam Deck:
If the mod doesn't load under Proton, set Steam Launch Options to:
  WINEDLLOVERRIDES="dinput8=n,b" %command%

Supported Version:
  SEGA Bass Fishing.exe (Steam, 32-bit x86, 16,505,872 bytes)
  SHA-256: b547d0fe8b797a272ae43b139bae1b8d38e788d4b81965b76cebdf16a0c625e6

Configuration:
Edit Bass.ini to toggle any feature. If Bass.ini is deleted, a default
one is created automatically when the game starts.
