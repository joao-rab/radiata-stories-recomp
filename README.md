# Radiata Stories Recomp

> **AI disclosure**: this kit was developed with the help of artificial intelligence (AI).

Turns your own copy of *Radiata Stories* (PlayStation 2, **USA disc, SLUS-21262**) into a native PC program. The game's
code is recompiled to C++ on your computer and linked with the runtime of
[PS2Recomp-plus](https://github.com/joao-rab/PS2Recomp-plus). This repository contains no game code or data.

**Experimental:** expect bugs, and please report them in the issues of this repository.

## Features

- Widescreen up to 32:9, higher internal resolution, FSR 1, custom textures
- 60 fps battles (up to 120 fps), fast travel in town, faster cutscenes (experimental)
- Save states, fast forward, cheats, button remapping, optional screen effects

## Source layout

| Path | What it is |
| --- | --- |
| `kit/ps2recomp-plus.patch` | runtime changes on top of PS2Recomp-plus at `240c2b4` |
| `kit/setup/` | the Windows setup, the disc preparation tool and the kit build scripts |
| `kit/linux/` | the Linux program that prepares and plays the game |
| `kit/profile/` | the game's profile: hooks and mods |
| `kit/data/` | function lists (addresses and sizes) used by the recompiler |

## License

[GNU General Public License v3.0](LICENSE). Third-party notices are in `kit/licenses/`.
*Radiata Stories* belongs to its owners. Use your own legally obtained copy of the game.
