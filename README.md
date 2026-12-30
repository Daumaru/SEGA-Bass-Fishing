# SEGA Bass Fishing (Steam) - Bass.asi

Restores the 16-slot (4x4) Dreamcast tackle box and cut lures, brings back controller vibration, and fixes analog stick and trigger controls.

## Features

- **16-Slot Tackle Box & Secret Lures** - Expands the Tackle Box from 14 slots to a 4x4 (16-slot) grid, adjusts the A/B button prompt positions, and restores the Hidekazu Yukawa (32 fish) and Segata Sanshiro (36 fish) unlocks in Original mode.
- **Unlock All Lures** - Optional setting to start with all 16 lures unlocked in Original and Practice, or all lures unlocked in Original, Practice, and Arcade.
- **Full Analog Controls** - Restores the full 0-255 analog trigger range (removing the 170/85 cap and dual-trigger snap), stops the left stick from acting like a D-pad, and lowers the left-stick deadzone from 24% to 8%.
- **Dreamcast Vibration** - Restores Dreamcast vibration over XInput (lure splash, fish tension/fighting, and menu vibration tests). Can also be toggled using the in-game **Vibration** setting, which saves back to `Bass.ini`.

## Install

1. Download the 32-bit (x86) `Ultimate-ASI-Loader.zip` from [Ultimate ASI Loader Releases](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases).
2. Extract `dinput8.dll` into your `SEGA Bass Fishing` folder (next to `SEGA Bass Fishing.exe`).
3. Download `SEGA Bass Fishing.zip` from [Releases](../../releases) and copy `Bass.asi` and `Bass.ini` into the same folder.

**Note for Linux / Steam Deck:** If the mod doesn't load under Proton, set Steam Launch Options to:
```
WINEDLLOVERRIDES="dinput8=n,b" %command%
```

## Supported Version

- `SEGA Bass Fishing.exe` (Steam, 32-bit x86, 16,505,872 bytes)
- SHA-256: `b547d0fe8b797a272ae43b139bae1b8d38e788d4b81965b76cebdf16a0c625e6`

## Configuration (`Bass.ini`)

If `Bass.ini` is missing, a default one is created automatically when the game starts.

```ini
[Settings]
; 0 = Original 14-slot Tackle Box grid and disabled secret lure unlocks
; 1 = Expanded 16-slot Tackle Box grid and restored Yukawa & Segata unlocks
lure_grid=1

; 0 = Unlock all lures normally through progression
; 1 = All 16 lures unlocked from the start (Original and Practice)
; 2 = All lures unlocked from the start (Original, Practice, and Arcade)
unlock_lures=0

; 0 = Original capped triggers and dual-trigger digital snap
; 1 = Full analog trigger range without dual-trigger snap
analog=1

; 0 = Original disabled vibration
; 1 = Restored Dreamcast vibration (syncs with the in-game Vibration setting)
rumble=1
```

## Building from Source

Builds `release/Bass.asi` with no extra runtime dependencies (`KERNEL32.dll` only).

### Linux (MinGW-w64)

Install 32-bit `mingw-w64` (`mingw-w64-gcc` on Arch, `g++-mingw-w64-i686` on Debian/Ubuntu, `mingw32-gcc-c++` on Fedora) and `make`, then run:

```bash
make win
```

### Windows (MSYS2 MINGW32)

Install [MSYS2](https://www.msys2.org/), open the **MSYS2 MINGW32** terminal, install the compiler (`pacman -S mingw-w64-i686-gcc make`), and run:

```bash
make WIN_CXX=g++ win
```

Or compile directly with 32-bit MinGW-w64 `g++` without `make`:

```cmd
g++ -Os -fno-builtin -fno-exceptions -fno-rtti -fno-ident -s -nostdlib -nodefaultlibs -shared -e _DllMain@12 -Wl,--no-insert-timestamp src/windows/main.cpp src/windows/lures.cpp src/windows/controller.cpp -lkernel32 -o release/Bass.asi
```
