# Minesweeper XP — CHAOS EDITION 💥

A native Win32 C++ remake of the classic Windows XP Minesweeper — single source file,
no frameworks, no dependencies, pixel-faithful retro look **plus a chain-explosion
death animation**.

![size](https://img.shields.io/badge/exe%20size-~110%20KB-brightgreen)

## Download

Grab the ready-to-run binary: **[`minesweeper.exe`](minesweeper.exe)** (~110 KB,
fully statically linked and UPX-packed). It runs on any Windows 10/11 x64 machine —
no runtime DLLs, no installer, nothing to install.

Or play-check the marketing site: https://minesweeper.greendoubt.org

## What makes it "Chaos Edition"

When you hit a mine, the board does not just show red dots:

- **Chain Reaction™** — the detonated mine blasts a 4-tile crater. Every cell,
  number and flag inside the radius is thrown into the air with real physics
  (gravity, wall/floor bounces, spinning pieces that settle into heaps).
- **Delayed sympathetic detonations** — mines caught in a blast (flagged or not)
  explode in turn, with a visible fuse: they blink red/yellow before going off.
  One random caught mine detonates next; the rest are appended to the queue, so
  the whole board burns down in a readable chain of explosions.
- **Blast flash** — the whole explosion radius flashes red/yellow for a moment.
- **Emotional Smiley Engine™** — after the loss the smiley is dead, but every new
  blast briefly switches it back to the "ooh" face, like a click during play.
- **Post-game cleanup blasts** — once the chain has burnt out, clicking the field
  triggers smaller 2-tile explosions that scatter the fallen wreckage again.

Otherwise it plays like 2001 intended: mines placed after the first click (first
click and its neighbours are always safe), flood fill, chording, question marks,
three difficulties + custom field, fastest-times records per difficulty stored in
`HKCU\Software\MinesweeperXP`, and a hand-drawn XP-style menu and dialogs.

## Building

Any MinGW-w64 g++:

```bat
g++.exe -std=c++17 -mwindows -DUNICODE -D_UNICODE -Os -s -static minesweeper.cpp -o minesweeper.exe -lgdi32 -luser32 -ladvapi32
```

Optionally compress:

```bat
upx --best minesweeper.exe
```

> **Do not drop `-static`**: without it the exe links MinGW runtime DLLs
> (`libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll`) dynamically and
> will not start on machines without MinGW.

## Source layout

One file, ~1900 lines, mirroring the classic structure:

| Part | What it does |
|---|---|
| sprite art tables | pixel patterns recreated from XP reference screenshots (tiles, LED digits, faces, mines, flags) |
| `Sprites` | builds all bitmaps as 32bpp DIB sections at startup, incl. red/yellow blink fuse tiles |
| `Board` | pure winmine rules: deferred mine placement, flood fill, chording, marks, win detection |
| `ChaosSimulation` | the loss animation: blast impulses, detonation queue with fuses, physics + settling |
| `XpLayout` / painting | the chrome: counters, smiley, sunken board, double-buffered paint |
| menu / dialogs | hand-drawn XP menu bar + popups, custom field, congratulations, fastest-times |

## License

MIT.
