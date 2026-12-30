# Caprice32 4.2.0 for ARAnyM, Falcon/CT60 and FireBee

This is a port of the Amstrad CPC emulator Caprice32 4.2.0 (SDL 1.2): built for FreeMiNT/TOS with
68020-60 code (`CAP32.PRG`) and ColdFire V4e code for the FireBee
(`CAP32V4E.PRG`). The original sources are in `orig/`.

## Build

    make -f Makefile.atari          both programs
    make -f Makefile.atari 020      CAP32.PRG only
    make -f Makefile.atari v4e      CAP32V4E.PRG only

Result: `dist/` with both programs, `CAP32.CFG`, `README.TXT` (kept in
`atari/`, since `clean` removes `dist`), `ROM/` (copied from `rom/` for testing; leave it out of releases), `DISK/`,
`SNAP/`, `TAPE/`.

SDL comes from `~/Develop/atari-mint-sdl/sdl-install/m68020-60` and `m5475` (upstream
SDL-1.2 with the GEM message hook). Use `SDL_PREFIX=<dir>` to pick another build.
With an SDL build that lacks `SDL_AtariGem_SetMessageHook`, the program still
runs, only without a menu bar (the hook is a weak symbol).

## Usage

In a multitasking environment, the emulator operates with windows and a menu bar.
These are the keyboard shortcuts: 

| Key        | Function                                   |
|------------|--------------------------------------------|
| Control+O  | Open disk (.dsk), snapshot (.sna), tape (.cdt/.voc) or .zip |
| Control+Q  | Quit                                       |
| Alt+Return | Window / full screen (also F1)             |
| F2         | Frameskip: none, 1, 2, 3, auto            |
| F3         | On-screen CPC keyboard                     |
| F5         | Reset                                      |
| F9         | Speed limit on/off                         |
| F10        | Show speed                                 |
| Control+F3 | Tape play/stop                             |
| Control+F8 | Cursor keys + Z/X as joystick              |


The on-screen keyboard (CPC 464 layout, as in the libretro core) takes mouse
clicks; the cursor keys select a key, Return or Space press it, all other keys
still reach the CPC. SHIFT and CTRL latch until the next key. The keyboard is part
of the CPC view, sitting below the output.

A loaded tape starts with PLAY pressed, so `RUN"` loads at once. For a .zip the
first .dsk/.sna/.cdt/.voc in the archive is used. Disk changes are written back to the
image (always as an extended DSK) when the drive motor stops, on a disk change
and on exit, by way of a `.$$$` file. Read-only files and disks out of a .zip
are write protected in the CPC.

`CAP32.CFG`, section `[video]`: `frameskip=0..3` frames, `4` = auto. Auto skips
while the emulation falls behind real time, at most 4 frames in a row.

## Drag & drop with auto start

A .dsk, .sna, .cdt, .voc or .zip file dropped on the window (AP_DRAGDROP or
VA_DRAGACCWIND), sent with VA_START, or given on the command line resets the
CPC, is loaded and started:

- disk: `RUN"name` for the first directory entry that is not hidden, in the
  order .BAS, no extension, .BIN. Without one, `|CPM` for a system format disk,
  else `CAT`.
- tape: `|TAPE`, `RUN"`, then a key.
- snapshot: runs as it is.

Typing starts 3 seconds after the reset; a key press cancels it. File / Load
in the menu still only inserts the file. The window, VA_START and command line
parts work under MiNT/MagiC with the GEM video driver; the command line also
works without it.

Each file opened (menu, drop, VA_START, command line) is reported to a
Document History server (DHST cookie), which can send it back with VA_START.

Options / Machine (submenu) switches between CPC 464, 664 and 6128: the ROM is
loaded and the CPC reset. `model` in `CAP32.CFG` sets the one at start.

Below the picture (and the keyboard) a status bar shows drive A, drive B and
the tape, light blue when something is inserted and grey when empty. A click on an icon
opens the file selector for that drive or the tape; it inserts only, without
reset or auto start.

File / Open recent lists the last 8 files (`recent.c`, C, needs CF-Lib), kept
in `CAP32.INF` beside the program. Picking one works like Open: no reset, a
disk goes into drive A.

## Port notes

- Big-endian fixes: mode maps and prerender constants in `crtc.c`, 24 bpp output,
  little-endian file data via `RD_LE16/32` / `WR_LE16/32` (`cap32.h`) in
  `tape.c` and the zip/snapshot/disk code of `cap32.cpp`.
- `video.cpp`: OpenGL plugins out with `-DNO_OPENGL`; palette changes clear the
  screen (8 bpp border).
- `atari.c` (included by `cap32.cpp`): keyboard via scancode + Keytbl (alt tables
  only with the _AKP cookie), IKBD hook (XBRA `CP32`, `atari_ikbd.S`) in the GEM
  window for exact press/release, OSD messages, frameskip timing, GEM menu,
  file selector.
- `video_init` is split; `video_set_mode` switches window/full screen without
  `SDL_QuitSubSystem`, which would call `appl_exit` under the GEM driver and
  remove the menu bar. Under xbios the file selector runs between
  `video_shutdown` and `video_init`. SDL's GEM driver installs its own empty
  menu bar in full screen and removes it on the way back, so `atari.c` puts
  the Caprice32 menu bar in again after returning to the window.
- FireBee: same sources; only the cache flush after copying the IKBD handler
  differs (`cpushl` over all lines instead of `cpusha`/CACR). The handler in
  `atari_ikbd.S` uses only instructions both CPUs have.
- Speed (2026-12-23), `crtc.c`: most CRTC microseconds only count, so
  `find_quiet()` works out how many follow without an event and they are taken
  in one step (`crtc_free` in the Z80 loop if nothing is visible). `crtc_sync()`
  brings the counters up to date and must be called before CRTC state is read
  or a CRTC register is written from outside. A cell (one microsecond of
  picture) is only drawn if its bytes, mode, palette or border colour changed;
  `flip_changed()` (`video.cpp`) sends only changed lines to the screen for the
  styles 0 to 3. Code that draws into `back_surface` must call
  `crtc_invalidate()` for its lines, as `print()` does.
- The speed limiter keeps a fixed 20 ms rhythm (it used to add every delay to
  the next picture and ran at about 84 %).
- `atari_vkbd.c`: on-screen keyboard. `video_extra` (`video.cpp`) keeps
  lines free below the picture; the panel is painted onto the screen surface
  when it changes. A pressed key stays in the matrix for at least 3 pictures.
- `iSkipRender` (`crtc.c`) skips rendering and the flip for skipped frames.
- The zip temp file is `cap32tmp.dat` in the program folder (`tmpnam` gives
  `/tmp`, which TOS lacks).
- Config readers now close the file (the leak made ROM loading fail).
- Sound is off in the shipped config; audio still needs endian work (`psg.c`).

## Status

FireBee is untested. On a Falcon, anything below a CT60 is probably too
slow for this emulator.