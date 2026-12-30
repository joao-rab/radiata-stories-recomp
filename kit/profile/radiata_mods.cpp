#include "radiata_mods.h"
#include "radiata_mods_data.h"
#include "radiata_mods_mips.h"

#include "host/host_overlay.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ps2_host_settings.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace radiataMods
{
    namespace
    {
        constexpr uint32_t kRam = 0x01FFFFFFu;
        constexpr uint32_t kLogic = 0xF0000u, kPaint = 0xF0400u, kSkipData = 0xF1000u, kTravel = 0xF2000u, kTravelData = 0xF3000u;
        constexpr uint32_t kSend = 0x141720u, kSpeed = 0x37F9BCu;

        uint32_t rd(const uint8_t *ram, uint32_t address, uint32_t bytes = 4u)
        {
            uint32_t v = 0u;
            std::memcpy(&v, ram + (address & kRam), bytes);
            return v;
        }
        void wr(uint8_t *ram, uint32_t address, uint32_t v, uint32_t bytes = 4u) { std::memcpy(ram + (address & kRam), &v, bytes); }

        struct Cpu
        {
            uint8_t *ram;
            R5900Context *ctx;
            uint32_t reg(uint32_t i) const { return GPR_U32(ctx, i); }
            void set(uint32_t i, uint32_t v)
            {
                if (i != 0u) SET_GPR_S32(ctx, i, static_cast<int32_t>(v));
            }
            uint32_t load(uint32_t address, uint32_t bytes) const { return rd(ram, address, bytes); }
            void store(uint32_t address, uint32_t v, uint32_t bytes) { wr(ram, address, v, bytes); }
            float &freg(uint32_t i) { return ctx->f[i]; }
        };

        // The code and its tables go where the cheat file put them. Again if something wrote over them.
        void install(uint8_t *ram)
        {
            bool there = true;
            for (const RadiataModWord &w : kRadiataModWords)
                if (w.address == kLogic || w.address == kPaint || w.address == kTravel)
                    there &= rd(ram, w.address) == w.value;
            if (there)
                return;
            std::memset(ram + kSkipData, 0, 0x40);
            std::memset(ram + kTravelData, 0, 0x40);
            for (const RadiataModWord &w : kRadiataModWords)
                wr(ram, w.address, w.value);
            std::fprintf(stderr, "[mods] cutscene speed-up and fast travel loaded\n");
        }

        // Turned off while it had the game sped up: the speed goes back.
        void stopSkip(uint8_t *ram)
        {
            if (rd(ram, kSkipData + 4u) == 0u)
                return;
            wr(ram, kSpeed, rd(ram, kSkipData + 8u));
            wr(ram, kSkipData + 4u, 0u);
            wr(ram, kSkipData + 0xCu, 0u);
        }

        uint32_t travelState(const uint8_t *ram) { return rd(ram, kTravelData); }
    }

    bool inRange(uint32_t pc) { return pc - kBase < kEnd - kBase; }

    void run(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        Cpu c{rdram, ctx};
        uint32_t pc = ctx->pc, lo = 0u;
        for (uint32_t steps = 0u; inRange(pc); ++steps)
        {
            const uint32_t from = pc;
            const Flow flow = steps < 2000000u ? step(c, pc, lo) : Flow::Bad;
            if (flow == Flow::Bad)
            {
                std::fprintf(stderr, "[mods] stopped at 0x%x\n", from);
                pc = GPR_U32(ctx, 31);
                break;
            }
            if (flow == Flow::Call && !inRange(pc))
            {
                // A game function. It may hand over to another thread: then it goes on from here later.
                const uint32_t back = GPR_U32(ctx, 31);
                ctx->pc = pc;
                if (!runtime->dispatchGuestBranch(rdram, ctx, pc, back - 8u, back, PS2Runtime::GuestBranchKind::DirectCall, "MOD"))
                    return;
                pc = back;
            }
            else if (flow == Flow::Jump && pc == kSend)
            {
                // The last one in the chain hands over to the game's own routine, which returns to the game.
                ctx->pc = kSend;
                runtime->lookupFunction(kSend)(rdram, ctx, runtime);
                return;
            }
        }
        ctx->pc = pc;
    }

    // The game's own 16:9 is a flag, a horizontal scale on the main camera and the field of view and shape of a
    // second pair of views. Each frame they are set for the shape of the picture (4:3 to 32:9).
    static void widescreen(uint8_t *ram)
    {
        const float ratio = ps2host::g_gamePictureRatio.load(std::memory_order_relaxed);
        const float k = ratio > 1.34f ? ratio * 0.75f : 1.0f; // times as wide as 4:3
        const auto pointer = [&](uint32_t at) -> uint32_t
        {
            const uint32_t p = rd(ram, at);
            return p >= 0x100000u && p < 0x1FF0000u && (p & 3u) == 0u ? p : 0u;
        };
        const auto get = [&](uint32_t at) { const uint32_t v = rd(ram, at); float f; std::memcpy(&f, &v, 4); return f; };
        const auto put = [&](uint32_t at, float f) { uint32_t v; std::memcpy(&v, &f, 4); wr(ram, at, v); };

        if (const uint32_t flags = pointer(0x37F9B4u))
            wr(ram, flags, (rd(ram, flags, 1u) & ~2u) | (k > 1.0f ? 2u : 0u), 1u);
        if (const uint32_t camera = pointer(0x37FE48u))
        {
            const float scale = get(camera + 0x118u);
            if (scale > 0.3f && scale < 1.01f) // only over a value the game or this left there
                put(camera + 0x118u, k > 1.0f ? 0.999219f / k : 1.0f); // 0.999219 / (4/3) is the game's 0.7494
        }
        const uint32_t views = pointer(0x37FE98u), screen = pointer(0x37F2B8u);
        if (!views || !screen)
            return;
        const float width = float(rd(ram, screen + 0x3C6Cu, 2u)), height = float(rd(ram, screen + 0x3C6Eu, 2u));
        if (width < 320.0f || width > 1920.0f || height < 200.0f || height > 1200.0f)
            return;
        for (uint32_t i = 0; i < 2u; ++i)
            if (const uint32_t view = pointer(views + 0x20u + 4u * i))
            {
                const float fov = get(view + 0x260u);
                if (fov > 0.5f && fov < 1.5f)
                {
                    put(view + 0x260u, 0.52359878f * k);
                    put(view + 0x27Cu, (4.0f / 3.0f) * (15.0f / 14.0f) * height / width * k);
                }
            }
    }

    uint32_t padHook(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        widescreen(rdram);
        // Battles use Triangle for their menu: the speed-up belongs to the scenes outside them (module 4 is the battle).
        const bool battle = rd(rdram, 0x381184u) == 4u && rd(rdram, 0x381188u) == 0x381180u;
        if (battle)
            wr(rdram, kSkipData + 0xCu, 0u);
        if (battle || !cutsceneSkip.load(std::memory_order_relaxed))
        {
            stopSkip(rdram);
            return 0u;
        }
        install(rdram);
        ctx->pc = kLogic;
        run(rdram, ctx, runtime); // calls nothing: it ends at one of the two places below
        return ctx->pc;
    }

    uint32_t drawHook(uint8_t *rdram)
    {
        const bool travel = fastTravel.load(std::memory_order_relaxed);
        const bool skip = cutsceneSkip.load(std::memory_order_relaxed);
        if (!skip)
            stopSkip(rdram);
        // A journey under way is finished even if the mod is switched off in the middle of it.
        if (!travel && travelState(rdram) <= 2u && travelState(rdram) != 0u)
            wr(rdram, kTravelData, 0u);
        if (!travel && !skip && travelState(rdram) == 0u)
            return kSend;
        install(rdram);
        return travel || travelState(rdram) != 0u ? kTravel : kPaint;
    }

    namespace
    {
        enum class Where : uint8_t { Field, Screen, Talk, Battle, BattleMenu };

        // Same signs as the PCSX2 mod: the open screen, how many windows there are, text boxes and script tasks.
        Where where(const uint8_t *ram)
        {
            constexpr uint32_t kScreen = 0x37F9FCu, kWindows = 0x381158u, kFlags = 0x37F9C7u, kTexts = 0x37FE60u, kTasks = 0x37FE68u;
            const auto heap = [](uint32_t p) { return p >= 0x80000u && p < 0x1FF0000u && (p & 3u) == 0u; };
            // The title, its load screen and the first settings are a program of their own (module 2 in the slot at 0x381180).
            // There is no field or battle there, whatever the rest looks like: with its menu up it has one window too.
            if (rd(ram, 0x381184u) == 2u && rd(ram, 0x381188u) == 0x381180u)
                return Where::Screen;
            if (const uint32_t screen = rd(ram, kScreen))
                return screen == 3u ? Where::BattleMenu : Where::Screen;
            const uint32_t windows = rd(ram, kWindows);
            if (windows >= 3u && (rd(ram, kFlags, 1u) & 0x20u))
                return Where::Battle;
            if (const uint32_t texts = rd(ram, kTexts); heap(texts))
                for (uint32_t i = 0; i < 16u; ++i)
                    if (const uint32_t text = rd(ram, texts + 4u + 4u * i); heap(text) && (rd(ram, text) & 0xFFFFFFu) == 0x5F696Au)
                        return Where::Talk;
            bool shop = false;
            if (const uint32_t tasks = rd(ram, kTasks); heap(tasks))
                for (uint32_t i = 0; i < 48u; ++i)
                {
                    const uint32_t task = tasks + i * 0xE0u, kind = rd(ram, task, 1u);
                    if ((kind & 0xFu) == 1u && (rd(ram, task + 0xCu) != 0u || (kind & 0x40u)))
                        return Where::Talk;
                    shop |= (kind & 0xFu) == 0xCu || (kind & 0xFu) == 0xDu;
                }
            if (windows != 1u) // 0 at the title, 2 in a shop
                return Where::Screen;
            return shop ? Where::Talk : Where::Field;
        }

        // [what the game takes it for] = the button that is pressed for it
        std::array<Face, 4> layout(Where where, const Actions &a)
        {
            std::array<Face, 4> from{};
            std::array<bool, 4> given{}, taken{};
            const auto give = [&](Face job, Face button)
            {
                if (given[job] || taken[button]) return;
                from[job] = button;
                given[job] = taken[button] = true;
            };
            if (where == Where::Field)
            {
                give(Cross, a.kick);
                give(Circle, a.talk);
                give(Triangle, a.menu);
            }
            else if (where == Where::Battle)
            {
                give(Circle, a.attack);
                give(Cross, a.guard);
                give(Square, a.volty);
                give(Triangle, a.battleMenu);
            }
            else
            {
                give(Circle, a.cancel);
                give(Cross, Cross); // confirm stays where it is unless cancel took its place
                if (where != Where::Talk) give(Triangle, where == Where::BattleMenu ? a.battleMenu : a.menu); // closes it too
            }
            for (const Face f : {Cross, Square, Triangle, Circle}) give(f, f);
            for (const Face f : {Cross, Circle, Triangle, Square})
                for (const Face b : {Circle, Cross, Square, Triangle}) give(f, b);
            return from;
        }
    }

    void chooseButton(Face *const (&group)[4], int chosen, Face button)
    {
        const Face before = *group[chosen];
        if (before == button) return;
        *group[chosen] = button;
        for (int i = 0; i < 4; ++i)
        {
            if (i == chosen || *group[i] != button) continue;
            uint32_t others = 0u;
            for (int k = 0; k < 4; ++k)
                if (k != i) others |= 1u << *group[k];
            Face to = before;
            for (int f = 0; f < 4 && (others >> to & 1u); ++f) to = static_cast<Face>(f);
            *group[i] = to;
        }
    }

    void remapPad(const uint8_t *rdram, uint32_t port, uint8_t *data)
    {
        const Actions a = actions.load(std::memory_order_relaxed);
        static Where at[2] = {Where::Screen, Where::Screen};
        const uint32_t held = ~static_cast<uint32_t>(data[1]) >> 4 & 0xFu; // bits in the order of Face
        Where &now = at[port & 1u];
        // Never while one is held: it would turn into another press.
        if (held == 0u)
            now = where(rdram);
        const std::array<Face, 4> from = layout(now, a);
        uint32_t seen = 0u;
        for (uint32_t job = 0; job < 4u; ++job)
            seen |= (held >> from[job] & 1u) << job;
        data[1] = static_cast<uint8_t>((data[1] & 0x0Fu) | (~seen & 0xFu) << 4);
        std::array<uint8_t, 4> force; // how hard each is pressed, in the same order
        std::memcpy(force.data(), data + 10, 4u);
        for (uint32_t job = 0; job < 4u; ++job)
            data[10u + job] = force[from[job]];
    }

    // The map being left goes on running during a journey: its scripts load the neighbour into the same slot,
    // and doors switch maps. While travelling, those are refused.
    bool refuseMapLoad(uint8_t *rdram, R5900Context *ctx)
    {
        if (travelState(rdram) - 3u >= 2u || GPR_U32(ctx, 5) != 1u)
            return false;
        const uint32_t wanted = rd(rdram, rd(rdram, kTravelData + 0x14u));
        if ((GPR_U32(ctx, 6) & 0xffffu) == wanted || rd(rdram, GPR_U32(ctx, 4) + 4u, 2u) == wanted)
            return false;
        SET_GPR_S32(ctx, 2, -1);
        ctx->pc = GPR_U32(ctx, 31);
        return true;
    }

    bool refuseMapSwitch(uint8_t *rdram, R5900Context *ctx)
    {
        if (travelState(rdram) - 3u >= 4u || rd(rdram, kTravelData + 0x1Cu) != 0u)
            return false;
        SET_GPR_S32(ctx, 2, -1);
        ctx->pc = GPR_U32(ctx, 31);
        return true;
    }
}
