// Radiata Stories (USA, SLUS-21262): what this game needs from the runtime, and the mods and the menu that switches them.
// radiataResolveOverlay is written by the kit's radiata_prepare from the player's own disc.
#include "game_overrides.h"
#include "host/host_overlay.h"
#include "ps2_log.h"
#include "ps2_runtime.h"
#include "radiata_mods.h"
#include "runtime/ps2_host_settings.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <iterator>
#include <fstream>
#include <optional>
#include <span>
#include <string>

std::optional<PS2Runtime::RecompiledFunction> radiataResolveOverlay(std::span<const uint8_t> rdram, uint32_t address);

#include "radiata_font.h"

namespace
{
    // Renderer shortcuts this game has always been played with. Set before the renderer starts; a variable
    // already in the environment wins (0 turns one off).
    struct RendererDefaults
    {
        RendererDefaults()
        {
            for (const char *name : {"PS2X_VK_OPACITY_PROOF", "PS2X_VK_CHEAP_DISPLAY"})
                if (!std::getenv(name))
#ifdef _WIN32
                    _putenv_s(name, "1");
#else
                    setenv(name, "1", 1);
#endif
        }
    } g_rendererDefaults;

    // The game's own screen effects, each of which can be left out. Kept in radiata.toml beside settings.toml.
    enum Effect : uint32_t { DepthOfField = 1, Glare = 2, Afterimage = 4, Fog = 8 };
    struct EffectName
    {
        Effect bit;
        const char *key, *label;
    };
    constexpr EffectName kEffects[] = {{DepthOfField, "no_depth_of_field", "No depth of field"},
                                       {Glare, "no_glare", "No glare"},
                                       {Afterimage, "no_afterimage", "No afterimage"},
                                       {Fog, "no_fog", "No fog"}};
    std::atomic<uint32_t> g_effectsOff{0};

    // The game moves these buffers between scenes and between interlaced and 480p output, so the effects are told
    // apart by the shape of the draw, never by address. All of this runs on the renderer's thread.
    struct EffectDraws
    {
        uint32_t glarePages[8] = {}; // page << 8 | width of the buffers this scene blurs its glare in
        uint32_t glareCount = 0;
        bool glareOpen = false, trailDone = false;

        bool inGlare(uint32_t page, uint32_t width) const
        {
            for (uint32_t i = 0; i < glareCount; i++)
                if (glarePages[i] == (page << 8 | width))
                    return true;
            return false;
        }

        void addGlare(uint32_t page, uint32_t width)
        {
            if (glareCount < 8 && !inGlare(page, width))
                glarePages[glareCount++] = page << 8 | width;
        }

        // True when the draw belongs to an effect that is switched off.
        bool leaveOut(const GSDrawInfo &d, uint32_t off)
        {
            const bool date = (d.test >> 14) & 1u;
            if (!d.textured)
            {
                if (d.fbw == 9)
                {
                    glareOpen = false;
                    // Nothing reads the alpha this leaves once both of its readers are off.
                    if (trailDone && d.fbmask == 0x00ffffffu && !d.blend && (off & (Glare | Afterimage)) == (Glare | Afterimage))
                        return true;
                    if (d.fbmask == 0)
                        trailDone = false;
                    return false;
                }
                return (off & Glare) && glareOpen && d.fbw == 4 && d.fbp == (glarePages[0] >> 8);
            }

            if (d.tpsm != 0) // PSMCT32
                return false;
            if (d.fbw == 9)
            {
                glareOpen = false;
                if (!d.blend || d.fbmask != 0)
                    return false;
                if (d.tbw == 4 && d.tw == 8 && d.th == 8 && d.alpha == 0x48u && (d.tbp & 31u) == 0 && inGlare(d.tbp >> 5, d.tbw))
                    return (off & Glare) != 0;
                if (d.tbw == 4 && d.tw == 7 && d.th == 7 && d.alpha == 0x44u)
                    return (off & DepthOfField) != 0;
                if (d.tbw == 2 && d.tw == 7 && d.th == 8 && d.alpha == 0x44u && date)
                {
                    trailDone = true;
                    return (off & Afterimage) != 0;
                }
                return false;
            }

            const bool fromPicture = d.tbw == 9 && d.tw == 10 && d.th == 10;
            if (d.fbw == 4 && fromPicture && !d.blend && d.test == 0x3000du)
            {
                if (!glareOpen)
                {
                    glareOpen = true;
                    glareCount = 0;
                }
                addGlare(d.fbp, d.fbw);
                d.singleSample = true;
                return (off & Glare) != 0;
            }
            if (glareOpen && d.fbw <= 4 && (d.tbp & 31u) == 0 && inGlare(d.tbp >> 5, d.tbw))
            {
                addGlare(d.fbp, d.fbw);
                d.singleSample = true;
                return (off & Glare) != 0;
            }
            // The afterimage buffer itself is still filled: fire and lamps read it too.
            return false;
        }
    } g_effectDraws;

    using radiataMods::Face;
    constexpr const char *kFaceNames[4] = {"triangle", "circle", "cross", "square"}; // radiataMods::Face

    struct ActionName
    {
        Face radiataMods::Actions::*field;
        const char *key, *label, *help;
    };
    using A = radiataMods::Actions;
    constexpr ActionName kField[4] = {
        {&A::menu, "action_menu", "Open menu", "Opens the game's menu, and closes it. The button is one of the PS2 controller's; the list below says where it is on yours."},
        {&A::talk, "action_talk", "Talk / interact", "Talks to people and examines things while you walk around."},
        {&A::cancel, "action_cancel", "Cancel", "Goes back in menus, shops and conversations. If it takes X, confirming moves to O."},
        {&A::kick, "action_kick", "Kick", "Kicks people and things while you walk around."}};
    constexpr ActionName kBattle[4] = {
        {&A::attack, "action_attack", "Attack", "Attacks the target."},
        {&A::guard, "action_guard", "Guard", "Parries. Twice in a row jumps back."},
        {&A::volty, "action_volty_blow", "Volty Blow", "The special attack. Together with the guard button it is Volty Blast."},
        {&A::battleMenu, "action_battle_menu", "Battle menu", "Opens the menu during a battle, and closes it. Inside it, Cancel is the one above."}};

    std::atomic<unsigned> g_frameRate{60u};

    struct Switch
    {
        std::atomic<bool> *value;
        const char *key;
    };
    const Switch kSwitches[] = {{&radiataMods::cutsceneSkip, "cutscene_skip"},
                                {&radiataMods::fastTravel, "fast_travel"},
                                {&radiataMods::progressive, "progressive_scan"}};

    // radiata.toml beside settings.toml holds everything in this game's menu.
    std::filesystem::path modsFile() { return ps2host::settingsPath().parent_path() / "radiata.toml"; }

    void load()
    {
        std::ifstream file(modsFile());
        uint32_t off = 0;
        radiataMods::Actions actions;
        for (std::string line; std::getline(file, line);)
        {
            const size_t equal = line.find('=');
            if (equal == std::string::npos)
                continue;
            std::string key = line.substr(0, equal), value = line.substr(equal + 1);
            std::erase_if(key, [](char c) { return c == ' '; });
            std::erase_if(value, [](char c) { return c == ' ' || c == '"' || c == '\r'; });
            for (const EffectName &e : kEffects)
                if (key == e.key && value == "true")
                    off |= e.bit;
            for (const Switch &s : kSwitches)
                if (key == s.key)
                    s.value->store(value == "true");
            if (key == "frame_rate")
            {
                const int rate = std::atoi(value.c_str()); // 0 follows the monitor, which 75 was for
                g_frameRate = rate == 90 || rate == 120 ? static_cast<unsigned>(rate) : rate == 0 || rate == 75 ? 0u : 60u;
            }
            for (const auto *group : {kField, kBattle})
                for (int i = 0; i < 4; ++i)
                    if (key == group[i].key)
                        for (int f = 0; f < 4; ++f)
                            if (value == kFaceNames[f])
                                actions.*group[i].field = static_cast<Face>(f);
        }
        g_effectsOff = off;
        radiataMods::actions.store(actions);
        ps2host::setGameFrameRate(g_frameRate);
    }

    void save()
    {
        std::ofstream file(modsFile(), std::ios::trunc);
        for (const Switch &s : kSwitches)
            file << s.key << " = " << (s.value->load() ? "true" : "false") << '\n';
        file << "frame_rate = " << g_frameRate.load() << '\n';
        const radiataMods::Actions actions = radiataMods::actions.load();
        for (const auto *group : {kField, kBattle})
            for (int i = 0; i < 4; ++i)
                file << group[i].key << " = \"" << kFaceNames[actions.*group[i].field] << "\"\n";
        for (const EffectName &e : kEffects)
            file << e.key << " = " << ((g_effectsOff.load() & e.bit) ? "true" : "false") << '\n';
    }

    // One group of four actions, each on its own button.
    bool actionRows(radiataMods::Actions &actions, const ActionName (&group)[4])
    {
        Face *const buttons[4] = {&(actions.*group[0].field), &(actions.*group[1].field),
                                  &(actions.*group[2].field), &(actions.*group[3].field)};
        bool changed = false;
        for (int i = 0; i < 4; ++i)
        {
            int face = *buttons[i];
            if (ps2host::menuFaceButtons(group[i].label, group[i].help, face))
            {
                radiataMods::chooseButton(buttons, i, static_cast<Face>(face));
                changed = true;
            }
        }
        return changed;
    }

    void drawMenu(PS2Runtime &runtime)
    {
        bool changed = false;
        const auto toggle = [&](const char *label, const char *help, std::atomic<bool> &value)
        {
            bool on = value.load();
            if (ps2host::menuToggle(label, help, on))
            {
                value = on;
                changed = true;
            }
        };
        ps2host::menuSection("Gameplay");
        toggle("Speed up cutscenes (experimental)", "Press Triangle during a scene to play it 8 times faster, again to go back. If a scene gets stuck in a loop, turn off this option and fast forward.", radiataMods::cutsceneSkip);
        toggle("Fast travel in town", "On the town map, put the quill on a glowing mark and press Cross to go there.", radiataMods::fastTravel);
        toggle("Progressive scan", "Starts the game in its 480p mode, the one hidden behind Cross and Triangle at startup. Applies the next time the game starts.", radiataMods::progressive);

        ps2host::menuSection("Screen effects");
        static constexpr const char *kEffectHelp[] = {
            "Takes away the blur on the far background, seen mostly in cutscenes: everything stays sharp.",
            "Takes away the soft glow around bright areas.",
            "The game mixes part of each frame into the next one. This stops it: a cleaner picture in motion.",
            "Takes away the color the distance fades into: you see farther, and places meant to be hazy look different."};
        uint32_t off = g_effectsOff.load();
        for (size_t i = 0; i < std::size(kEffects); ++i)
        {
            bool on = (off & kEffects[i].bit) != 0;
            if (ps2host::menuToggle(kEffects[i].label, kEffectHelp[i], on))
            {
                off = on ? off | kEffects[i].bit : off & ~kEffects[i].bit;
                g_effectsOff = off;
                runtime.setGameFogDisabled((off & Fog) != 0);
                changed = true;
            }
        }

        if (changed)
            save();
    }

    // In the Display tab, with the other choices about the picture.
    void drawDisplay()
    {
        int rate = static_cast<int>(g_frameRate.load());
        if (ps2host::menuChoice("Frame rate", "Frames a second. The game keeps its speed: each frame moves it less. Monitor matches your screen's own rate: the smoothest motion. 90 and 120 cost the processor much more. Some things that count frames may run fast. Fast forward runs at 60.",
                                rate, {{0, "Monitor"}, {60, "60"}, {90, "90"}, {120, "120"}}))
        {
            g_frameRate = static_cast<unsigned>(rate);
            ps2host::setGameFrameRate(g_frameRate);
            save();
        }
    }

    // Which of the pad's buttons does what in the game: at the top of the Controls tab.
    void drawControls()
    {
        radiataMods::Actions actions = radiataMods::actions.load();
        ps2host::menuSection("Exploration buttons");
        bool buttons = actionRows(actions, kField);
        ps2host::menuSection("Battle buttons");
        buttons |= actionRows(actions, kBattle);
        if (ps2host::menuButton("Default game buttons"))
        {
            actions = {};
            buttons = true;
        }
        if (buttons)
        {
            radiataMods::actions.store(actions);
            save();
        }
    }

    void apply(PS2Runtime &runtime)
    {
        load();
        ps2host::setOverlayLanguage({});
        runtime.setGameFogDisabled((g_effectsOff.load() & Fog) != 0);
        runtime.setGameDrawFilter([](const GSDrawInfo &draw)
        {
            const uint32_t off = g_effectsOff.load(std::memory_order_relaxed) & (DepthOfField | Glare | Afterimage);
            // Also with every effect on: this is what finds the glare buffers.
            return g_effectDraws.leaveOut(draw, off);
        });
        if (!runtime.setGameTextureProvider(radiataDialogueFont()))
            RUNTIME_LOG("[radiata] dialogue font rejected");
        ps2host::g_gameAdaptsShape = true; // widescreen: radiataMods::widescreen sets the camera
#ifdef PS2X_MENU_ABOUT // runtimes built before the Help text could be set
        ps2host::menuAbout("Radiata Stories Recomp turns your own copy of the USA game into a native PC program.\nWidescreen up to 32:9, higher resolution with FSR 1, custom textures, save states, fast forward and cheats. 60 fps battles, up to 120 fps, fast travel in town, faster cutscenes, button remapping and optional screen effects.\nThis project is experimental: expect bugs. You can report them in the repository below.",
                           "https://github.com/joao-rab/radiata-stories-recomp");
#endif
        if (!runtime.setGameMenu({"Radiata Stories", [&runtime] { drawMenu(runtime); }, drawControls, drawDisplay}))
            RUNTIME_LOG("[radiata] menu rejected");

        if (!runtime.setPadInputFilter([](std::span<const uint8_t> rdram, ps2_pad::ReadApi, int port, int, ps2_pad::Payload payload)
                                       { if (port >= 0 && port < 2) radiataMods::remapPad(rdram.data(), static_cast<uint32_t>(port), payload.data()); }))
            RUNTIME_LOG("[radiata] pad filter rejected");

        // The game uses the memory up to its main stack. The runtime's reservations go in the kernel area below
        // the program, which the game does not touch.
        PS2Runtime::GuestMemoryLayout layout;
        layout.heapCeiling = 0x01FE0000u;
        layout.kernelPoolBase = 0x00080000u;
        layout.callbackStackFloor = 0x000C0000u;
        layout.callbackStackTop = 0x00100000u;
        if (!runtime.configureGuestMemoryLayout(layout))
            RUNTIME_LOG("[radiata] guest memory layout rejected");
        // The mods' code lives where the PCSX2 cheat put it; the game is resumed there as in any other function.
        if (!runtime.setOverlayResolver([](std::span<const uint8_t> rdram, uint32_t address) -> std::optional<PS2Runtime::RecompiledFunction>
                                        { return radiataMods::inRange(address) ? std::optional<PS2Runtime::RecompiledFunction>(radiataMods::run)
                                                                               : radiataResolveOverlay(rdram, address); },
                                        {0x381180u, 0x41B000u}, {radiataMods::kBase, radiataMods::kEnd}))
            RUNTIME_LOG("[radiata] overlay resolver rejected");
        // The frame reaches the television through a copy: showing its source keeps the internal resolution.
        if (!runtime.setGameScanoutPolicy(GSScanoutPolicy::PreferDisplayBlitSource))
            RUNTIME_LOG("[radiata] scanout policy rejected");
    }
}

PS2_REGISTER_GAME_OVERRIDE("Radiata Stories (USA)", "SLUS_212.62", 0u, 0u, apply);
