DCaSTaway, X7 Game's fork
=========================

The Atari ST core of [X7 Game](https://github.com/MarsInsanity/X7Game), a
firmware for the R36SX handheld (MIPS 74Kc at 900 MHz, one core). It is
[angree/sf2000-atarist-emulator](https://github.com/angree/sf2000-atarist-emulator)
at `6904752`, made for Linux and RetroArch and for many more games. Every
change is a commit of its own that says why.

## What is different

* **Disks:** it reads `.ipf` files, which are exact copies of the original
  disks with their copy protection, and a `.zip` with all the disks of a game
  (`x7disks.c`). Of the 307 `.ipf` games tried, 304 run.
* **TOS:** your own goes into RetroArch's system folder as `tos.rom` or
  `tos.img`. Without one the free EmuTOS 1.4 starts. The core looks for it in
  `/usr/share/castaway/etos192uk.img`; the file is in `emutos-192k-1.4.zip` from
  [EmuTOS](https://emutos.sourceforge.io/).
* **Closer to the real machine:** the 68000's exceptions, bus errors where
  nothing answers, the video address, the palette, and disk reads that take as
  long as the disk needs.
* **Save states** also hold which disk is in the drive and where its heads are.

## Building

    make -f Makefile.libretro platform=unix CC=mipsel-linux-gcc CXX=mipsel-linux-g++

makes `castaway_libretro.so`. It needs zlib. The original's builds for the
SF2000 and the GB300 have not been tried with these changes.

`x7disks.c` is BSD-3-Clause (its IPF reader is MAME's), the rest is GPL-2.0 or
later. The original's readme follows.

------------------------------------------------------------------------------

# Atari ST Emulator for SF2000/GB300

First Atari ST emulator with CPU speed boost that doesn't break music/sound timing!

Port of DCaSTaway to SF2000 and GB300 handheld consoles using libretro API.

## Features

- Atari ST emulation (68000 CPU via FAME core)
- **Save States** - save and load game progress via libretro API
- CPU Boost - run games faster while music plays at correct speed
- 320x200 low-res mode (PAL 50Hz)
- Overscan support (320x240 for demos/cracktros)
- Joystick support
- .ST and .MSA disk image support

## Why This Emulator?

Most emulators that speed up CPU also speed up music/sound, making it play too fast. This port solves that problem by separating CPU timing from MFP timer timing. The MFP 68901 chip (which controls sound timing) runs at real 2.4576 MHz regardless of CPU speed boost.

## Installation

### SF2000
1. Copy `core_87000000` to `/cores/st/` on SD card
2. Copy `tos.rom` (Atari ST TOS ROM) to `/bios/`. Recommended version - TOS 1.04 UK.
3. Put .st/.msa disk images in `/ROMS/ST/`

### GB300
Same as SF2000.

## Building from Source

### Requirements
- WSL (Windows Subsystem for Linux)
- MIPS toolchain: `/tmp/mips32-mti-elf/2019.09-03-2/`
- One of the following multicore frameworks:
  - sf2000_multicore_official (madcock)
  - gb300_multicore (madcock)
  - sf2000_multicore (Trademarked69/FrogUI)

### Build Scripts

Four build scripts are provided for different platforms:

| Script | Platform | Framework |
|--------|----------|-----------|
| `build_sf2000_mc.bat` | SF2000 | madcock multicore |
| `build_gb300_mc.bat` | GB300 | madcock multicore |
| `build_sf2000_frogui.bat` | SF2000 | FrogUI multicore |
| `build_gb300_frogui.bat` | GB300 | FrogUI multicore |

Simply addjust paths and run the appropriate .bat file for your target platform.

## Version History

### v033 (Current)
- Added **Save States** support (libretro `retro_serialize`/`retro_unserialize`)
- Saves full emulator state: CPU, FDC, MFP, ACIA, Video, DMA, Sound, Blitter, IKBD, RAM
- Added build scripts for 4 different platforms (SF2000/GB300 x Official/FrogUI)

### v032
- Fixed CPU Boost + music timing (first emulator to do this!)
- Fixed overscan display (320x240 demos now work correctly)

### v031
- MFP timer fix attempt

### v030
- Added CPU Boost feature

### v001
- Initial working build

## Technical Details

### Save States
Save states capture the complete emulator state including:
- 68000 CPU: all registers (D0-D7, A0-A7), PC, SR, ASP, interrupt state
- FDC: floppy disk controller state
- MFP 68901: timers, interrupt controllers
- ACIA: serial port state
- Video: shifter address, palette, sync/shift mode
- DMA: controller state
- PSG: sound chip registers
- Blitter: all blitter registers
- IKBD: keyboard/mouse/joystick state
- RAM: full 1MB memory (uncompressed)

### CPU Boost Without Breaking Sound
The key innovation: MFP timer cycles are compensated separately from CPU cycles.

```
mfp_cycles = emu_cycleco * mfp_base_hsync / emu_hsync_add
```

- When no boost: mfp_cycles = emu_cycleco (unchanged)
- With 2x boost: mfp_cycles = emu_cycleco / 2

This keeps music at correct tempo while CPU runs faster.

### Overscan
- Standard Atari ST: 320x200 with borders
- Overscan mode: 320x240 full screen
- Used by demos and cracktros for full-screen effects

## Credits

- Original DCaSTaway by Chui, Ron and others
- Original Castaway by Joachim Hoenig
- FAME 68000 CPU core
- SF2000/GB300 multicore projects

## License

GPL v2 - See LICENSE file
