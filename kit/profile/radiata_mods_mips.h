// The few MIPS instructions the two PCSX2 mods use, so that their own tested code runs as it is. One step at a time,
// with the delay slot; the caller decides what a jump out of the mod's range means.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

namespace radiataMods
{
    // Cpu: reg(i), set(i, value), load(address, bytes), store(address, value, bytes), freg(i) -> float&
    enum class Flow { Next, Jump, Call, Bad };

    // Runs one instruction that is not a branch.
    template <typename Cpu>
    bool execute(Cpu &c, uint32_t w, uint32_t &lo)
    {
        const uint32_t op = w >> 26, rs = (w >> 21) & 31u, rt = (w >> 16) & 31u, rd = (w >> 11) & 31u;
        const uint32_t sa = (w >> 6) & 31u, fn = w & 63u, uimm = w & 0xffffu;
        const uint32_t simm = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(uimm)));
        const uint32_t s = c.reg(rs), t = c.reg(rt), at = s + simm;
        switch (op)
        {
        case 0:
            switch (fn)
            {
            case 0x00: if (w) c.set(rd, t << sa); return true;
            case 0x03: c.set(rd, static_cast<uint32_t>(static_cast<int32_t>(t) >> sa)); return true;
            case 0x12: c.set(rd, lo); return true;
            case 0x18: lo = static_cast<uint32_t>(static_cast<int64_t>(static_cast<int32_t>(s)) * static_cast<int32_t>(t)); return true;
            case 0x21: c.set(rd, s + t); return true;
            case 0x23: c.set(rd, s - t); return true;
            case 0x24: c.set(rd, s & t); return true;
            case 0x27: c.set(rd, ~(s | t)); return true;
            case 0x2b: c.set(rd, s < t ? 1u : 0u); return true;
            default: return false;
            }
        case 9: c.set(rt, at); return true;
        case 10: c.set(rt, static_cast<int32_t>(s) < static_cast<int32_t>(simm) ? 1u : 0u); return true;
        case 11: c.set(rt, s < simm ? 1u : 0u); return true;
        case 12: c.set(rt, s & uimm); return true;
        case 13: c.set(rt, s | uimm); return true;
        case 14: c.set(rt, s ^ uimm); return true;
        case 15: c.set(rt, uimm << 16); return true;
        case 0x11:
            if (rs == 0x10 && fn == 0x24) // cvt.w.s
            {
                const float f = c.freg(rd);
                const int32_t v = std::isnan(f) ? 0 : f >= 2147483520.0f ? INT32_MAX : f <= -2147483648.0f ? INT32_MIN : static_cast<int32_t>(f);
                std::memcpy(&c.freg(sa), &v, 4);
                return true;
            }
            if (rs == 0) { uint32_t v; std::memcpy(&v, &c.freg(rd), 4); c.set(rt, v); return true; } // mfc1
            if (rs == 4) { std::memcpy(&c.freg(rd), &t, 4); return true; }                            // mtc1
            return false;
        case 32: c.set(rt, static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(c.load(at, 1))))); return true;
        case 33: c.set(rt, static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(c.load(at, 2))))); return true;
        case 35: c.set(rt, c.load(at, 4)); return true;
        case 36: c.set(rt, c.load(at, 1)); return true;
        case 37: c.set(rt, c.load(at, 2)); return true;
        case 40: c.store(at, t, 1); return true;
        case 41: c.store(at, t, 2); return true;
        case 43: c.store(at, t, 4); return true;
        case 49: { const uint32_t v = c.load(at, 4); std::memcpy(&c.freg(rt), &v, 4); return true; }
        default: return false;
        }
    }

    // Runs from pc up to and including the next jump or call (with its delay slot), leaving where to go in pc.
    template <typename Cpu>
    Flow step(Cpu &c, uint32_t &pc, uint32_t &lo)
    {
        const uint32_t w = c.load(pc, 4), op = w >> 26, rs = (w >> 21) & 31u, rt = (w >> 16) & 31u;
        const uint32_t s = c.reg(rs), t = c.reg(rt);
        const uint32_t branch = pc + 4u + (static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(w & 0xffffu))) << 2);
        const uint32_t jump = (w & 0x3ffffffu) << 2;
        uint32_t next = 0u;
        Flow flow = Flow::Jump;
        if (op == 4) next = s == t ? branch : pc + 8u;
        else if (op == 5) next = s != t ? branch : pc + 8u;
        else if (op == 1 && rt == 0) next = static_cast<int32_t>(s) < 0 ? branch : pc + 8u;
        else if (op == 2) next = jump;
        else if (op == 3) { next = jump; c.set(31, pc + 8u); flow = Flow::Call; }
        else if (op == 0 && (w & 63u) == 8u) next = s;
        else
        {
            if (!execute(c, w, lo)) return Flow::Bad;
            pc += 4u;
            return Flow::Next;
        }
        if (!execute(c, c.load(pc + 4u, 4), lo)) return Flow::Bad;
        pc = next;
        return flow;
    }
}
