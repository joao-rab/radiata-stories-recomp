// Prepares the Radiata Stories recomp from the player's own ISO.
//   radiata_prepare extract  <iso> <work folder> <data folder>
//   radiata_prepare overlays <work folder> <runner folder>
//   radiata_prepare hooks    <runner folder> <waits.txt>
// Nothing from the game is in here: only addresses and checksums. The modules' key comes from the disc itself.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

namespace
{
void require(bool ok, const std::string &what)
{
    if (!ok)
        throw std::runtime_error(what);
}

uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }

uint32_t crc32(const uint8_t *p, size_t n)
{
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i)
        {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i)
        c = table[(c ^ p[i]) & 255] ^ (c >> 8);
    return ~c;
}

Bytes readAt(std::ifstream &f, uint64_t offset, size_t size)
{
    Bytes out(size);
    f.clear();
    f.seekg(static_cast<std::streamoff>(offset));
    f.read(reinterpret_cast<char *>(out.data()), static_cast<std::streamsize>(size));
    require(static_cast<size_t>(f.gcount()) == size, "the ISO ended too early (incomplete file?)");
    return out;
}

void writeBytes(const fs::path &p, const Bytes &b)
{
    std::ofstream f(p, std::ios::binary);
    f.write(reinterpret_cast<const char *>(b.data()), static_cast<std::streamsize>(b.size()));
    require(f.good(), "could not write " + p.string());
}

// Text mode: the recompiler may write CRLF on Windows, and everything here is compared with \n.
std::string readText(const fs::path &p)
{
    std::ifstream f(p);
    require(f.good(), "could not read " + p.string());
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}

void writeText(const fs::path &p, const std::string &s)
{
    std::ofstream f(p);
    f << s;
    require(f.good(), "could not write " + p.string());
}

// ---------------------------------------------------------------- disc modules

struct Module
{
    const char *name;
    uint64_t offset;
    uint32_t index, load, size, crc;
};

// USA disc (SLUS-21262).
const Module kModules[] = {
    {"main", 0x3c6f7800ull, 1, 0x1a2380u, 0x1d7b00u, 0xdf1e0a27u},
    {"ov2", 0x688b0800ull, 2, 0x381180u, 0x1b380u, 0x4a5c04a2u},
    {"ov3", 0x688c0000ull, 3, 0x381180u, 0x3f800u, 0x61e1e41au},
    {"ov4", 0x688df000ull, 4, 0x381180u, 0x74100u, 0xf1086878u},
    {"ov5", 0x68915800ull, 5, 0x3f5800u, 0x25800u, 0xf0cc4216u},
    {"ov6", 0x68925800ull, 6, 0x3f5800u, 0xbe80u, 0x16660d46u},
};
constexpr uint32_t kSlusSize = 518576u, kSlusCrc = 0x20c22887u;

using Key = std::array<uint8_t, 16>;

uint8_t unshift(uint8_t b, size_t i) { return static_cast<uint8_t>(b - 3u * static_cast<uint32_t>(i + 1)); }

// "SLZ type 3" decompression. Returns false if the data makes no sense (wrong key).
bool unpack(const Bytes &in, size_t expected, Bytes &out)
{
    out.clear();
    out.reserve(expected + 64);
    size_t i = 0;
    int left = 1;
    uint32_t flags = 0;
    for (;;)
    {
        if (--left == 0)
        {
            if (i + 2 > in.size())
                return false;
            flags = in[i] | in[i + 1] << 8;
            i += 2;
            left = 16;
        }
        else
            flags >>= 1;
        if (i + 2 > in.size())
            return false;
        if (flags & 1)
        {
            out.push_back(in[i]);
            out.push_back(in[i + 1]);
        }
        else
        {
            const uint32_t v = in[i] | in[i + 1] << 8;
            const size_t back = (v & 0xfff) * 2u;
            if (back == 0)
                return out.size() == expected;
            if (back > out.size())
                return false;
            const size_t from = out.size() - back;
            for (size_t j = 0; j < ((v >> 12) + 2u) * 2u; ++j)
            {
                const uint8_t byte = out[from + j];
                out.push_back(byte);
            }
        }
        i += 2;
        if (out.size() > expected)
            return false;
    }
}

struct Sealed
{
    Bytes data;
    uint32_t size;
};

Sealed readSealed(std::ifstream &iso, const Module &m)
{
    const Bytes head = readAt(iso, m.offset, 16);
    require(std::memcmp(head.data(), "SLE\x03", 4) == 0,
            std::string("module ") + m.name + " is not where expected: this is not the USA ISO (SLUS-21262)");
    const uint32_t packed = le32(&head[4]), size = le32(&head[8]);
    require(size == m.size && packed > 64 && packed < 0x400000u, std::string("unexpected header in ") + m.name);
    return {readAt(iso, m.offset + 16, packed), size};
}

Bytes open(const Sealed &s, const Key &key)
{
    Bytes out(s.data.size());
    for (size_t i = 0; i < s.data.size(); ++i)
        out[i] = static_cast<uint8_t>(unshift(s.data[i], i) ^ key[i & 15]);
    return out;
}

// Each module starts with a known header (0, index, load address), stored uncompressed:
// it gives away 14 of the key's 16 bytes. The other two are found by trial, checked against the module's checksum.
Key findKey(const Sealed &s, const Module &m)
{
    require(s.data.size() > 32, "module too small");
    uint8_t known[18] = {};
    known[6] = static_cast<uint8_t>(m.index);
    for (int b = 0; b < 4; ++b)
        known[10 + b] = static_cast<uint8_t>(m.load >> (8 * b));
    // positions 16 and 17: high half of the code size, zero in this module
    Key key{};
    for (size_t i = 2; i < 14; ++i)
        key[i] = static_cast<uint8_t>(unshift(s.data[i], i) ^ known[i]);
    for (size_t i = 16; i < 18; ++i)
        key[i & 15] = static_cast<uint8_t>(unshift(s.data[i], i) ^ known[i]);
    Bytes out;
    for (uint32_t guess = 0; guess < 0x10000u; ++guess)
    {
        key[14] = static_cast<uint8_t>(guess);
        key[15] = static_cast<uint8_t>(guess >> 8);
        if (unpack(open(s, key), s.size, out) && crc32(out.data(), out.size()) == m.crc)
            return key;
    }
    throw std::runtime_error("could not open this disc's modules");
}

// ---------------------------------------------------------------- ELF

void put16(Bytes &b, size_t at, uint32_t v)
{
    b[at] = static_cast<uint8_t>(v);
    b[at + 1] = static_cast<uint8_t>(v >> 8);
}
void put32(Bytes &b, size_t at, uint32_t v)
{
    put16(b, at, v & 0xffff);
    put16(b, at + 2, v >> 16);
}
void add32(Bytes &b, std::initializer_list<uint32_t> values)
{
    for (const uint32_t v : values)
    {
        b.resize(b.size() + 4);
        put32(b, b.size() - 4, v);
    }
}

struct Section
{
    const char *name;
    uint32_t begin, end, flags;
};

// Single-segment ELF, loaded at `base`.
Bytes makeElf(const Bytes &slus, const Bytes &image, uint32_t base, uint32_t entry, const std::vector<Section> &sections)
{
    constexpr uint32_t data = 0x1000u;
    std::string names(1, '\0');
    std::vector<uint32_t> nameAt;
    for (const Section &s : sections)
    {
        nameAt.push_back(static_cast<uint32_t>(names.size()));
        names += s.name;
        names += '\0';
    }
    nameAt.push_back(static_cast<uint32_t>(names.size()));
    names += ".shstrtab";
    names += '\0';
    const uint32_t size = static_cast<uint32_t>(image.size());
    const uint32_t shoff = (data + size + static_cast<uint32_t>(names.size()) + 15u) & ~15u;

    Bytes out(slus.begin(), slus.begin() + 52);
    put32(out, 24, entry);
    put32(out, 28, 52);
    put32(out, 32, shoff);
    put16(out, 40, 52);
    put16(out, 42, 32);
    put16(out, 44, 1);
    put16(out, 46, 40);
    put16(out, 48, static_cast<uint32_t>(sections.size() + 2));
    put16(out, 50, static_cast<uint32_t>(sections.size() + 1));
    add32(out, {1, data, base, base, size, size, 7, 16});
    out.resize(data, 0);
    out.insert(out.end(), image.begin(), image.end());
    out.insert(out.end(), names.begin(), names.end());
    out.resize(shoff, 0);
    out.resize(out.size() + 40, 0);
    for (size_t k = 0; k < sections.size(); ++k)
    {
        const Section &s = sections[k];
        add32(out, {nameAt[k], 1, s.flags, s.begin, data + s.begin - base, s.end - s.begin, 0, 0, 16, 0});
    }
    add32(out, {nameAt.back(), 3, 0, 0, data + size, static_cast<uint32_t>(names.size()), 0, 0, 1, 0});
    return out;
}

// Finds the executable in the disc's root (ISO9660).
Bytes readSlus(std::ifstream &iso)
{
    const Bytes pvd = readAt(iso, 16 * 2048, 2048);
    require(std::memcmp(&pvd[1], "CD001", 5) == 0, "the chosen file is not an ISO image");
    const uint32_t lba = le32(&pvd[158]), size = le32(&pvd[166]);
    require(size > 0 && size < 0x100000u, "unexpected root directory");
    const Bytes dir = readAt(iso, uint64_t(lba) * 2048, size);
    for (size_t o = 0; o + 33 < dir.size();)
    {
        const size_t n = dir[o];
        if (n == 0)
        {
            o = (o / 2048 + 1) * 2048;
            continue;
        }
        if (o + n > dir.size())
            break;
        const std::string name(reinterpret_cast<const char *>(&dir[o + 33]), std::min<size_t>(dir[o + 32], n - 33));
        if (name.rfind("SLUS_212.62", 0) == 0)
        {
            require(le32(&dir[o + 10]) == kSlusSize, "the game executable does not have the expected size");
            Bytes slus = readAt(iso, uint64_t(le32(&dir[o + 2])) * 2048, kSlusSize);
            require(crc32(slus.data(), slus.size()) == kSlusCrc, "the game executable differs from the original");
            return slus;
        }
        o += n;
    }
    throw std::runtime_error("SLUS_212.62 not found: use the USA ISO of Radiata Stories");
}

void extract(const fs::path &isoPath, const fs::path &work, const fs::path &data)
{
    std::ifstream iso(isoPath, std::ios::binary);
    require(iso.good(), "could not open the ISO");
    const Bytes slus = readSlus(iso);
    fs::create_directories(work / "main");
    // The installed copy boots the game. One of its program headers (number 16, at 0x2000000) lies outside RDRAM and the
    // runtime refuses the file because of it: it is set to PT_NULL.
    const size_t outside = le32(&slus[28]) + 16u * 32u;
    require(le32(&slus[outside]) == 1u && le32(&slus[outside + 8]) == 0x2000000u, "unexpected program header in SLUS_212.62");
    Bytes boot = slus;
    put32(boot, outside, 0);
    writeBytes(work / "SLUS_212.62", boot);

    const Module &smallest = kModules[5];
    const Key key = findKey(readSealed(iso, smallest), smallest);
    std::puts("disc key recovered");

    std::vector<Bytes> modules;
    for (const Module &m : kModules)
    {
        const Sealed s = readSealed(iso, m);
        Bytes out;
        require(unpack(open(s, key), s.size, out) && crc32(out.data(), out.size()) == m.crc,
                std::string("module ") + m.name + " is corrupted");
        std::printf("module %s: %u bytes\n", m.name, s.size);
        modules.push_back(std::move(out));
    }

    // Main executable: the part of the SLUS that sits at 0x100000 plus the main module.
    constexpr uint32_t base = 0x100000u, mainAt = 0x1a2380u, top = 0x381180u;
    Bytes image(top - base, 0);
    std::copy(slus.begin() + 0x280, slus.begin() + 0x280 + 0x7e300, image.begin());
    std::copy(modules[0].begin(), modules[0].end(), image.begin() + (mainAt - base));
    constexpr uint32_t end1 = 0x14e3a0u, end2 = 0x379da0u;
    writeBytes(work / "main" / "radiata_full.elf",
               makeElf(slus, image, base, le32(&slus[24]),
                       {{".text", base, end1, 6}, {".data", end1, mainAt, 3}, {".text2", mainAt, end2, 6}, {".data2", end2, top, 3}}));
    fs::copy_file(data / "main.csv", work / "main" / "functions.csv", fs::copy_options::overwrite_existing);
    fs::copy_file(data / "main.toml", work / "main" / "config.toml", fs::copy_options::overwrite_existing);

    for (size_t i = 1; i < modules.size(); ++i)
    {
        const Module &m = kModules[i];
        const std::string k = std::to_string(m.index);
        const fs::path dir = work / ("w" + k);
        fs::create_directories(dir);
        writeBytes(dir / "ov.elf", makeElf(slus, modules[i], m.load, m.load + 0x20, {{".text", m.load, m.load + m.size, 6}}));
        fs::copy_file(data / ("ov" + k + ".csv"), dir / "functions.csv", fs::copy_options::overwrite_existing);
        fs::copy_file(data / "ov.toml", dir / "config.toml", fs::copy_options::overwrite_existing);
    }
}

// ---------------------------------------------------------------- generated overlays

void replaceFirst(std::string &s, const std::string &a, const std::string &b)
{
    const size_t at = s.find(a);
    if (at != std::string::npos)
        s.replace(at, a.size(), b);
}

bool isWord(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

// FUN_xxxxxxxx_0x... becomes ovK_FUN_xxxxxxxx_0x...: the overlays share the addresses.
std::string renameFunctions(const std::string &s, const std::string &prefix)
{
    std::string out;
    size_t done = 0;
    for (size_t at = s.find("FUN_"); at != std::string::npos; at = s.find("FUN_", at + 4))
    {
        if (at > 0 && isWord(s[at - 1]))
            continue;
        if (at + 15 > s.size() || s.compare(at + 12, 3, "_0x") != 0)
            continue;
        bool hex = true;
        for (size_t i = at + 4; i < at + 12; ++i)
            hex = hex && std::isxdigit(static_cast<unsigned char>(s[i])) && !std::isupper(static_cast<unsigned char>(s[i]));
        if (!hex)
            continue;
        out.append(s, done, at - done);
        out += prefix;
        done = at;
    }
    out.append(s, done, std::string::npos);
    return out;
}

std::string hexAddress(uint32_t a)
{
    char b[16];
    std::snprintf(b, sizeof b, "%#x", a);
    return b;
}

const char *kResolver = R"CPP(
struct Overlay { uint32_t index, slot; const Entry *entries; size_t count; };
#define OV(i, s) {i, s, kOv##i, sizeof(kOv##i) / sizeof(Entry)}
const Overlay kOverlays[] = {OV(2, 0x381180u), OV(3, 0x381180u), OV(4, 0x381180u), OV(5, 0x3f5800u), OV(6, 0x3f5800u)};
std::atomic<const Overlay *> g_loaded[2];
}

// The overlays share addresses: the index in the loaded module's header says which one is there. While a header
// is not valid (module being read) the last one stays. nullopt leaves the address to the main program's table.
std::optional<PS2Runtime::RecompiledFunction> radiataResolveOverlay(std::span<const uint8_t> rdram, uint32_t address)
{
    if (address < 0x381180u || address >= 0x41b000u || rdram.size() < 0x41b000u)
        return std::nullopt;
    const int s = address < 0x3f5800u ? 0 : 1;
    const uint32_t slot = s == 0 ? 0x381180u : 0x3f5800u;
    uint32_t index = 0u, load = 0u;
    std::memcpy(&index, rdram.data() + slot + 4u, 4);
    std::memcpy(&load, rdram.data() + slot + 8u, 4);
    const Overlay *o = g_loaded[s].load(std::memory_order_relaxed);
    if (load == slot && (!o || o->index != index))
    {
        for (const Overlay &each : kOverlays)
        {
            if (each.index == index && each.slot == slot)
            {
                o = &each;
                g_loaded[s].store(o, std::memory_order_relaxed);
                std::cout << "[radiata] overlay " << std::dec << index << " in slot 0x" << std::hex << slot << std::dec << std::endl;
                break;
            }
        }
    }
    if (!o)
        return std::nullopt;
    const Entry *end = o->entries + o->count;
    const Entry *found = std::lower_bound(o->entries, end, address,
                                          [](const Entry &e, uint32_t a) { return e.address < a; });
    return found != end && found->address == address ? found->fn : nullptr;
}
)CPP";

void overlays(const fs::path &work, const fs::path &runner)
{
    std::string cpp = "// Generated by radiata_prepare. Do not edit.\n#include \"ps2_runtime.h\"\n#include <algorithm>\n#include <atomic>\n"
                      "#include <cstring>\n#include <iostream>\n#include <optional>\n#include <span>\n\n";
    std::string body;
    for (int k = 2; k <= 6; ++k)
    {
        const std::string n = std::to_string(k), prefix = "ov" + n + "_";
        const fs::path out = work / ("w" + n) / "output";
        const std::string reg = readText(out / "register_functions.cpp");
        std::smatch m;
        require(std::regex_search(reg, m, std::regex("TableBase = (0x[0-9a-f]+)")), "unexpected register_functions.cpp");
        const uint32_t base = static_cast<uint32_t>(std::stoul(m[1].str(), nullptr, 16));
        std::vector<std::pair<uint32_t, std::string>> entries;
        std::set<std::string> names;
        const std::regex entry("g_ps2RecompiledFunctionTable\\[([0-9]+)u?\\] = ([A-Za-z0-9_]+);");
        for (std::sregex_iterator it(reg.begin(), reg.end(), entry), end; it != end; ++it)
        {
            const std::string fn = prefix + (*it)[2].str();
            entries.emplace_back(base + 4u * static_cast<uint32_t>(std::stoul((*it)[1].str())), fn);
            names.insert(fn);
        }
        require(!entries.empty(), "no functions in overlay " + n);
        std::sort(entries.begin(), entries.end());

        std::string header = "#pragma once\n#include \"ps2_runtime.h\"\n";
        for (const std::string &fn : names)
            header += "void " + fn + "(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime);\n";
        writeText(runner / ("radiata_ov" + n + ".h"), header);

        cpp += "#include \"radiata_ov" + n + ".h\"\n";
        body += "static const Entry kOv" + n + "[] = {\n";
        for (const auto &[address, fn] : entries)
            body += "    {" + hexAddress(address) + "u, " + fn + "},\n";
        body += "};\n";

        const std::string include = "#include \"radiata_ov" + n + ".h\"\n";
        for (const auto &file : fs::directory_iterator(out))
        {
            const std::string name = file.path().filename().string();
            if (name.rfind("FUN_", 0) != 0 || file.path().extension() != ".cpp")
                continue;
            std::string s = renameFunctions(readText(file.path()), prefix);
            replaceFirst(s, "#include \"ps2_runtime.h\"\n", "#include \"ps2_runtime.h\"\n" + include);
            require(s.find(include) != std::string::npos, "unexpected generated file: " + name);
            writeText(runner / (prefix + name), s);
        }
        std::printf("overlay %d: %zu entries, %zu functions\n", k, entries.size(), names.size());
    }
    cpp += "\nnamespace {\nstruct Entry { uint32_t address; PS2Runtime::RecompiledFunction fn; };\n" + body + kResolver;
    writeText(runner / "radiata_overlays.cpp", cpp);
}

// ---------------------------------------------------------------- hooks

struct Hooks
{
    fs::path runner;

    void change(const std::string &file, const std::string &a, const std::string &b,
                const std::vector<std::string> &includes = {})
    {
        std::string s = readText(runner / file);
        if (s.find(b) == std::string::npos)
        {
            const size_t at = s.find(a);
            require(at != std::string::npos && s.find(a, at + a.size()) == std::string::npos,
                    "hook does not fit in " + file);
            s.replace(at, a.size(), b);
        }
        for (const std::string &inc : includes)
        {
            if (s.find(inc) != std::string::npos)
                continue;
            replaceFirst(s, "#include \"ps2_runtime_macros.h\"", inc + "#include \"ps2_runtime_macros.h\"");
            require(s.find(inc) != std::string::npos, "include does not fit in " + file);
        }
        writeText(runner / file, s);
    }
};

// The same changes the original recomp makes to the generated code.
void hooks(const fs::path &runner, const fs::path &waits)
{
    const std::string macros = "#include \"ps2_runtime_macros.h\"";
    Hooks h{runner};
    const std::string mods = "#include \"radiata_mods.h\"\n", rate = "#include \"host/host_overlay.h\"\n";

    // 60 fps in battle: the Timer 0 wait (0x2B54A4) is skipped when the option is on, or above 60 fps.
    h.change("FUN_002b5320_0x2b5320.cpp", "        const bool branch_taken_0x2b54a4 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));",
             "        const bool branch_taken_0x2b54a4 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0)) || radiataMods::battle60.load(std::memory_order_relaxed) || ps2host::gameFrameRate() > 60u;",
             {mods, rate});

    // Frame rate: each frame's step (read at 0x2C5004) is worth less.
    h.change("FUN_002c4fc0_0x2c4fc0.cpp", "std::memcpy(&f, &bits, sizeof(f)); ctx->f[2] = f; }",
             "std::memcpy(&f, &bits, sizeof(f)); ctx->f[2] = f * (60.0f / static_cast<float>(ps2host::gameFrameRate())); } // [radiata] frame rate",
             {rate});

    // Cutscene speed-up and fast travel (the PCSX2 mods).
    h.change("FUN_0012ccf0_0x12ccf0.cpp", "label_12ce68:\n",
             "label_12ce68:\n    if (const uint32_t next = radiataMods::padHook(rdram, ctx, runtime)) { if (next == 0x12D018u) goto label_12d018; goto label_12ce74; } // [radiata] mods\n",
             {mods});
    h.change("FUN_002b5320_0x2b5320.cpp",
             "    ctx->pc = 0x141720u;\n    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x141720u, 0x2B5490u,",
             "    ctx->pc = 0x141720u;\n    if (!runtime->dispatchGuestBranch(rdram, ctx, radiataMods::drawHook(rdram), 0x2B5490u,", {mods});

    // The game waits by reading a flag or a hardware register in a tight loop. Nothing can change it before the
    // next event, so the machine's clock takes big steps there (PCSX2 calls this wait loop detection).
    writeText(runner / "radiata_wait.h",
              "#pragma once\n#include <cstdint>\n#include <cstdlib>\n"
              "// RADIATA_NO_WAIT_SKIP=1 turns the big steps off, to compare.\n"
              "inline uint32_t radiataWaitStep()\n{\n"
              "    static const uint32_t step = std::getenv(\"RADIATA_NO_WAIT_SKIP\") ? 32u : 4096u;\n"
              "    return step;\n}\n");
    std::istringstream list(readText(waits));
    std::string file, label;
    int done = 0;
    while (list >> file >> label)
    {
        std::string s = readText(runner / file);
        const std::regex loop("if \\(runtime->eeCheckpointDue\\(\\)\\) (\\{\\s*return;\\s*\\}\\s*goto " + label + ";)");
        const auto count = std::distance(std::sregex_iterator(s.begin(), s.end(), loop), std::sregex_iterator());
        require(count > 0 || s.find("radiataWaitStep") != std::string::npos, "wait loop not found in " + file);
        if (count == 0)
            continue;
        s = std::regex_replace(s, loop, "if (runtime->eeCheckpointDue(radiataWaitStep())) $1");
        if (s.find("radiata_wait.h") == std::string::npos)
            replaceFirst(s, macros, "#include \"radiata_wait.h\"\n" + macros);
        writeText(runner / file, s);
        done += static_cast<int>(count);
    }
    std::printf("wait loops %d\n", done);

    // Progressive scan (480p): the game keeps the choice at 0x19E9C4; turned on at boot and kept on.
    const std::string read480 = "SET_GPR_ZE32(ctx, 2, (uint8_t)READ8(ADD32(GPR_U32(ctx, 1), 4294961604)));\nlabel_124a7c:";
    h.change("FUN_00124630_0x124630.cpp", read480,
             "if (radiataMods::progressive.load(std::memory_order_relaxed)) WRITE8(ADD32(GPR_U32(ctx, 1), 4294961604), 1); // [radiata] progressive scan\n    " + read480,
             {mods});
    h.change("FUN_00124150_0x124150.cpp", "    // 0x124160: 0x10a00009",
             "    if (radiataMods::progressive.load(std::memory_order_relaxed)) SET_GPR_U64(ctx, 5, 1); // [radiata] progressive scan\n    // 0x124160: 0x10a00009", {mods});

    // sceOpen / sceRead / sceClose on the EE talk to the BIOS FILEIO, which the recomp does not have: straight to the stubs.
    const std::string entrySwitch = "    switch (ctx->pc) {";
    for (const auto &[address, stub] : {std::pair<const char *, const char *>{"117568", "sceOpen"}, {"117bb0", "sceRead"}, {"1177f8", "sceClose"}})
        h.change(std::string("FUN_00") + address + "_0x" + address + ".cpp", entrySwitch,
                 std::string("    if (ctx->pc == 0x") + address + "u) { ps2_stubs::" + stub +
                     "(rdram, ctx, runtime); ctx->pc = GPR_U32(ctx, 31); return; } // [radiata]\n\n" + entrySwitch);

    // While travelling, the map being left must not load or switch to another one.
    for (const auto &[name, entry, fn] : {std::array<const char *, 3>{"FUN_00276200_0x276200.cpp", "276200", "refuseMapLoad"},
                                          std::array<const char *, 3>{"FUN_00275030_0x275030.cpp", "275030", "refuseMapSwitch"}})
        h.change(name, entrySwitch,
                 std::string("    if (ctx->pc == 0x") + entry + "u && radiataMods::" + fn +
                     "(rdram, ctx)) return; // [radiata] mods\n\n" + entrySwitch,
                 {mods});
    std::puts("hooks ok");
}
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t **argv)
#else
int main(int argc, char **argv)
#endif
{
    try
    {
        const std::string mode = argc > 1 ? fs::path(argv[1]).string() : "";
        if (mode == "extract" && argc == 5)
            extract(argv[2], argv[3], argv[4]);
        else if (mode == "overlays" && argc == 4)
            overlays(argv[2], argv[3]);
        else if (mode == "hooks" && argc == 4)
            hooks(argv[2], argv[3]);
        else
        {
            std::fputs("usage: radiata_prepare extract <iso> <work> <data> | overlays <work> <runner> | hooks <runner> <waits.txt>\n", stderr);
            return 2;
        }
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
