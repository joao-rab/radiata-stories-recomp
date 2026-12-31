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
- Optional thread for the VU1 (Menu > System), for more speed in heavy scenes

## Installing

**Windows 10/11 x64:** extract the whole ZIP and open `RadiataStories.exe` (the installer). Choose your ISO and an install folder. The
compiler (MinGW-w64) is downloaded if needed. About 8 GB free and a Vulkan GPU are required. Keep the ISO where it is:
the game reads it while you play.

**Linux x86-64:** you need g++ 12 or newer (`sudo apt install g++-12`, or your distribution's `gcc`) and a Vulkan
driver. Then:

```bash
chmod +x RadiataStories-*.AppImage
./RadiataStories-*.AppImage --prepare --game=/path/to/your.iso
./RadiataStories-*.AppImage
```

The game goes to `~/.local/share/radiata-stories-recomp`. The Linux build has not been tested with the game yet.

**RecompLauncher:** add the extracted Windows ZIP or Linux folder and use Easy Setup.

## Reporting a problem

Attach `logs/log.txt` from the folder of the game; if you have opened the game again since, `logs/log-1.txt` is the session
before. It lists your PC, the options in use, crashes and slow frames.

## Source layout

| Path | What it is |
| --- | --- |
| `kit/setup/` | the Windows setup, the disc preparation tool and the kit build scripts |
| `kit/linux/` | the Linux program that prepares and plays the game |
| `kit/profile/` | the game's profile: hooks and mods |
| `kit/build-runtime.sh` | builds SDL3, PS2Recomp-plus (at the commit it names) and the kit folder |
| `.github/workflows/` | builds the Windows ZIP, the AppImage and the tarball |
| `kit/data/` | function lists (addresses and sizes) used by the recompiler |

## License

[GNU General Public License v3.0](LICENSE). Third-party notices are in `kit/licenses/`.
*Radiata Stories* belongs to its owners. Use your own legally obtained copy of the game.
