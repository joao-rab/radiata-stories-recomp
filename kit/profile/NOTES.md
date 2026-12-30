# SLUS-21262, Radiata Stories (USA)

Built by the Radiata kit (`radiata/Radiata-Kit2`), not by the generic setup: the game's overlays are ciphered on the
disc and need `radiata_prepare`.

- `radiata_profile.cpp`: guest memory layout, overlay resolver, scanout policy, renderer defaults.
- Overlays: 2, 3 and 4 share 0x381180; 5 and 6 share 0x3f5800. Each starts with (0, index, load address).
- `radiata_prepare` (in the kit) also patches the generated code: wait loops, progressive scan, sceOpen/Read/Close.
- Screen effects (depth of field, glare, afterimage, fog) can be switched off in the menu's Radiata Stories tab; kept in radiata.toml.
- `radiata_mods.cpp` (with its data headers): cutscene speed-up, fast travel, 60 fps battles, progressive scan and
  button actions, switched in the same tab. The frame rate choice (Monitor, 60, 90, 120) is in the Display tab; 60 fps battles is always on.
- Cheats: `.pnach` files in `cheats/` beside the game, switched on in the pause menu's Cheats window
  (`ps2xRuntime/src/lib/ps2_cheats.cpp`). Functions whose code a cheat changes are interpreted while it is on.

## Status

- Built; mods and cheats not yet tested in game.
