# Nintendo Switch port (homebrew)

Builds `pinball-fantasies-encore.nro` for hbmenu with devkitPro (devkitA64 + libnx).

- Mesa GLES/EGL for Switch is expected in `portlibs/` (`include/`, `lib/`): the
  `switch-mesa` and `switch-libdrm_nouveau` packages from devkitPro, extracted locally.
- `romfs/` holds the GLES 3.1 shaders and the font packed into the NRO.
- Build: `make` (needs `DEVKITPRO`).
- Game data: the original DOS files go in `/switch/pinball-fantasies-encore/fantasy/`
  on the SD card (not included, as with the PC version).
- Controls: menu L/R/ZL/ZR = tables 1-4, X = options, A = Enter, Y = Space,
  B/Minus = Esc, Plus = quit. In game: L/R (ZL/ZR) flippers, D-pad Down = plunger,
  A = start, X = tilt, Plus = pause.
