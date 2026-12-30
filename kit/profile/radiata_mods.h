// Radiata Stories mods, ported from the PCSX2 cheat file: Triangle speeds cutscenes up, fast travel on the town map.
#pragma once
#include <atomic>
#include <cstdint>

struct R5900Context;
class PS2Runtime;

namespace radiataMods
{
    // The switches in the menu. The generated code reads some of them too.
    inline std::atomic<bool> cutsceneSkip{true}; // Triangle speeds cutscenes up
    inline std::atomic<bool> fastTravel{true};   // fast travel on the town map
    inline std::atomic<bool> battle60{true};     // skips the game's own wait that holds battles at 30 fps (always on)
    inline std::atomic<bool> progressive{true};  // the game boots in its 480p mode

    inline constexpr uint32_t kBase = 0x000F0000u, kEnd = 0x000F8000u; // unused by the game, as on the console
    bool inRange(uint32_t pc);                                         // a mod address the game may be resumed at
    void run(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);  // the mods' code, resumable at any address

    uint32_t padHook(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // 0, or where the pad routine goes on
    uint32_t drawHook(uint8_t *rdram);                                        // what to call instead of 0x141720
    bool refuseMapLoad(uint8_t *rdram, R5900Context *ctx);                    // 0x276200 while travelling
    // Which button does what. Out in the world: kick, talk and menu; in menus and conversations: cancel. A button that is
    // taken gives its own job to the one left free. Battles have four of their own.
    enum Face : uint8_t { Triangle, Circle, Cross, Square };
    struct Actions { Face kick = Cross, talk = Circle, menu = Triangle, cancel = Circle;
                     Face attack = Circle, guard = Cross, volty = Square, battleMenu = Triangle; };
    inline std::atomic<Actions> actions{Actions{}};
    // Gives chosen a button. Whoever had it gets the old one, or the free one if that would leave two on the same.
    void chooseButton(Face *const (&group)[4], int chosen, Face button);
    void remapPad(const uint8_t *rdram, uint32_t port, uint8_t *data); // libpad2's data, before the game sees it

    bool refuseMapSwitch(uint8_t *rdram, R5900Context *ctx);                  // 0x275030 while travelling
}
