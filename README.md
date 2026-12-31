# Radiata Stories Recomp

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
[![Ko-fi](https://img.shields.io/badge/Ko--fi-Support%20me-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/joaorab)

![Radiata Stories running in widescreen at a higher internal resolution](docs/town.jpg)

> **AI disclosure** — This kit was developed with the help of artificial intelligence (AI).

Build a native Windows or Linux version of *Radiata Stories* from your own PlayStation 2 disc image. The recompiler translates the game's code into C++, your PC compiles it, and [PS2Recomp-plus](https://github.com/joao-rab/PS2Recomp-plus) provides the runtime, Vulkan graphics, sound and controls.

**The mods are built in:** 60 fps battles and up to 120 fps, true widescreen up to 32:9, fast travel in town, faster cutscenes, button remapping and switches for the screen effects. See [Mods](#mods).

This kit supports the **USA release** (`SLUS-21262`). It contains no game code, disc image or save files.

> **Experimental** — Expect bugs, and please [report them](https://github.com/joao-rab/radiata-stories-recomp/issues).

[Requirements](#requirements) · [Mods](#mods) · [Installing](#installing) · [RecompLauncher](#recomplauncher) · [Linux](#linux-x86-64) · [Install folder](#the-install-folder) · [Graphics](#graphics-and-performance) · [Shortcuts](#shortcuts) · [Fast forward](#fast-forward) · [Textures](#textures) · [Cheats](#cheats) · [Saves](#saves-and-save-states) · [Reporting a problem](#reporting-a-problem) · [Command line](#command-line) · [Building](#building-from-source) · [Credits](#credits)

## Requirements

| Item | What you need |
| --- | --- |
| System | Windows 10 or 11 x64, or Linux x86-64 with glibc 2.35 or newer |
| Processor | AVX2 is strongly recommended. Without it, the VU programs run in a much slower interpreter. |
| Graphics | A Vulkan-capable GPU and current drivers |
| Game | Your own USA copy (`SLUS-21262`) as an `.iso`. Keep the file in place: the game reads it while you play. |
| Compiler | Windows: MinGW-w64, which the setup downloads if needed. Linux: g++ 12 or newer. |
| Storage | About 8 GB free while the game is being built |

## Mods

All of them come with the game and can be changed while you play. Press **Esc** or **F1** and open **Settings**.

| Mod | Where | What it does |
| --- | --- | --- |
| **60 fps battles** | Always on | The original game holds its battles at 30 fps. Here they run at 60, at the right speed. |
| **Frame rate** | Display | Monitor, 60, 90 or 120 fps. The game keeps its speed. **Monitor** follows your screen and gives the smoothest motion. |
| **Widescreen** | Display → Picture shape | 4:3, 16:9, 21:9, 32:9 or Fill. The camera shows more to the sides instead of stretching the scene. |
| **Fast travel in town** | Radiata Stories | On the town map, put the quill on a glowing mark and press Cross to go there. |
| **Faster cutscenes** (experimental) | Radiata Stories | Press Triangle during a scene to play it 8 times faster, and again to go back. |
| **Button remapping** | Controls | Choose the buttons for kick, talk, cancel and menu, and for attack, guard, Volty Blow and the battle menu. |
| **Progressive scan** | Radiata Stories | Starts the game in its own 480p mode, normally hidden behind Cross and Triangle at startup. |

### Screen effects

Each one can be switched off in the **Radiata Stories** tab for a cleaner picture. All effects are on by default, as in the original.

| Option | What it takes away |
| --- | --- |
| No depth of field | The blur on the far background, seen mostly in cutscenes |
| No glare | The soft glow around bright areas |
| No afterimage | The trace each frame leaves in the next one |
| No fog | The color the distance fades into. Places meant to be hazy look different. |

### Good to know

- 90 and 120 fps cost the processor much more, and a few things that count frames may run fast. On a 75 Hz screen, use **Monitor** rather than 90.
- Menus and the HUD are stretched in widescreen.
- If a scene gets stuck in a loop while sped up, press Triangle to go back to normal speed. If it happens often, turn the option off and use fast forward.

## Installing

1. Download the Windows x64 ZIP from [Releases](https://github.com/joao-rab/radiata-stories-recomp/releases), or use the artifact of a successful [PC kits run](https://github.com/joao-rab/radiata-stories-recomp/actions/workflows/build.yml). Extract the full package. An Actions artifact has the ZIP inside it.
2. Open **RadiataStories.exe**, the installer. Keep the `kit` folder beside it.
3. Choose your ISO and an install folder, and click **Install**. The compiler is downloaded and checked if you don't have one.
4. Play with `radiata.exe` in the install folder.

To update, close the game and install the new version over the same folder. Your settings, memory cards, save states and textures stay.

## RecompLauncher

Add the extracted Windows package or the Linux build to [RecompLauncher](https://recomplauncher.com) and choose **Easy Setup**. Select your USA ISO. The game is built under the launcher's data folder.

The [manifest](recomplauncher.json) exposes picture shape, window mode, VSync, internal resolution, FSR 1 and volume. The mods are in the game's own **Settings** menu.

## Linux x86-64

> The Linux build has not been tested with the game yet.

Install g++ 12 or newer (`sudo apt install g++-12`, or your distribution's `gcc`) and a Vulkan driver. Replace `vX.Y` with the version you downloaded.

```bash
chmod +x RadiataStories-vX.Y-linux-x64.AppImage
./RadiataStories-vX.Y-linux-x64.AppImage --prepare --game="/path/to/Radiata Stories.iso"
./RadiataStories-vX.Y-linux-x64.AppImage
```

The game goes to `${XDG_DATA_HOME:-$HOME/.local/share}/radiata-stories-recomp`. Set `RECOMPLAUNCHER_DATA` to use another folder. The `.tar.gz` package works the same way through `./AppRun`.

## The install folder

```text
Install folder/
├── radiata.exe                     The game
├── SLUS_212.62                     The game's program, from your disc
├── settings.toml                   Settings
├── radiata.toml                    Settings of the mods
├── memcards/                       Mcd001.ps2 and Mcd002.ps2
├── states/                         Save states
├── cheats/                         Optional .pnach files
├── textures/SLUS-21262/            replacements/ and dumps/
├── logs/                           log.txt, the logs of older sessions and the setup's logs
└── licenses/                       Third-party notices
```

Some folders appear only after you use the feature.

## Graphics and performance

| Option | Where | Notes |
| --- | --- | --- |
| Internal resolution | Graphics | 1x, 2x or 4x. The default is 1x. Higher is sharper and costs the graphics card more. |
| FSR 1 | Graphics | Sharpens the picture, and enlarges it better when the window is bigger than the picture |
| Antialiasing | Graphics | FXAA or SMAA |
| VSync | Display | **Classic** shows every picture in order. **No queue** shows the newest one. **Off** can tear. |
| Multithreaded VU1 (MTVU) | System | Off by default. Can raise the frame rate in heavy scenes on processors with enough cores. |

If the game is slow, lower the internal resolution first, then try MTVU, and keep the frame rate at 60.

## Shortcuts

Press **Esc** or **F1** to open the menu. It is available in seven languages (**Settings → Display → Menu language**).

| Key | Controller | Action |
| --- | --- | --- |
| Esc / F1 | Guide | Open or close the menu |
| F2 | — | Save to the selected slot |
| F3 | — | Select the next slot |
| F4 | — | Load the selected slot |
| F5 | — | Toggle the texture pack |
| F6 | — | Next internal resolution |
| F7 | — | Show the frame rate |
| F10 | — | Toggle texture dumping |
| F11 | — | Toggle fullscreen |
| Tab | Select + R3 | Toggle fast forward |
| M | — | Toggle mute |

Change them in **Settings → Shortcuts**, and the pad's keys and buttons in **Settings → Controls**.

## Fast forward

Press **Tab** or **Select + R3**. The default target is 200%, changed in **Settings → System → Fast forward speed**. The actual speed depends on your PC.

## Textures

Texture packs use PCSX2's file names. Put the PNG files in `textures/SLUS-21262/replacements/` and turn on **Settings → Graphics → Texture pack**, or press F5. To make your own, press F10 and look in `textures/SLUS-21262/dumps/`.

## Cheats

Put PCSX2 `.pnach` files for the USA version in `cheats/` and switch each one on or off in **Esc → Cheats**. Cheats for 60 fps, widescreen or fast travel are not needed and can conflict with the built-in mods.

## Saves and save states

Memory cards use PCSX2's `.ps2` format, in `memcards/`: copy yours there as `Mcd001.ps2` to continue a game. There are ten save state slots. A save state may stop loading after an update, so keep a save on the memory card too, and back up `memcards/` now and then.

## Reporting a problem

Open an [issue](https://github.com/joao-rab/radiata-stories-recomp/issues), say what you were doing and attach `logs/log.txt`. If you have opened the game again since, the session before is `logs/log-1.txt`. The log lists your PC, the options in use, crashes, freezes and slow frames. Look through it for personal information before posting.

For a problem while installing, attach `logs/report.md` and `logs/setup.log`.

## Command line

To build and play without the installer's window, on Windows:

```powershell
.\RadiataStories.exe --prepare --game="C:\Games\Radiata Stories.iso"
.\RadiataStories.exe
```

| Argument | Effect |
| --- | --- |
| `--prepare` | Builds the game into the data folder, or reuses a build of the same version |
| `--game=PATH` | The disc image to build from |

## Building from source

`kit/build-runtime.sh` builds SDL3, PS2Recomp-plus at the commit it names, and the kit folder. It needs CMake, Ninja and, for Windows, MinGW-w64 on Linux.

```sh
sh kit/build-runtime.sh windows work out
sh kit/build-runtime.sh linux work out
```

The [workflow](.github/workflows/build.yml) lists every dependency. Each push builds test artifacts, and a version tag such as `v1.0` stages a draft release.

| Path | What it is |
| --- | --- |
| `kit/profile/` | The game's profile: hooks and mods |
| `kit/setup/` | The Windows setup, the disc preparation tool and the kit build scripts |
| `kit/linux/` | The Linux program that prepares and plays the game |
| `kit/data/` | Function lists (addresses and sizes) used by the recompiler |

## Credits

| Project | Contribution |
| --- | --- |
| [PS2Recomp-plus](https://github.com/joao-rab/PS2Recomp-plus) | Runtime, menu, save states and fixes |
| [ran-j · PS2Recomp](https://github.com/ran-j/PS2Recomp) | The static recompiler and the runtime it is based on |
| [paraLLEl-GS](https://github.com/Arntzen-Software/parallel-gs) | Vulkan renderer |
| [AMD FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) | Upscaling and sharpening |
| [SDL](https://libsdl.org/), [raylib](https://www.raylib.com/) and [Dear ImGui](https://github.com/ocornut/imgui) | Window, controllers, sound and menu |
| [WinLibs](https://winlibs.com/) | The MinGW-w64 build the setup downloads |
| [PCSX2](https://pcsx2.net/) | Memory card, cheat and texture pack formats |
| [RecompLauncher](https://recomplauncher.com) | Launcher and Easy Setup |

## License

[GNU General Public License v3.0](LICENSE). Third-party notices are in `kit/licenses/`.

*Radiata Stories* belongs to its owners. Use your own legally obtained copy and keep game files, saves and builds private.
