#include "radiata_font.h"
#include "radiata_font_cells.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
    namespace fs = std::filesystem;

    constexpr uint32_t kCell = 32u, kAtlasW = 512u, kAtlasH = 256u;
    constexpr uint32_t kBalloonW = 320u, kBalloonH = 64u, kBalloonY = 192u;
    constexpr uint64_t kFontPalette = 0x1dd7e571c135dd2cull;
    // The sheet of letters, named after the font's palette: it sits in replacements (and dumps) with the other textures.
    constexpr const char *kSheetFile = "dialogue-1dd7e571c135dd2c.png";

    const std::unordered_map<uint64_t, uint32_t> &letterPlaces()
    {
        static const auto places = []
        {
            std::unordered_map<uint64_t, uint32_t> map;
            for (uint32_t i = 0; i < std::size(kFontCells); ++i)
                map.emplace(kFontCells[i], i);
            return map;
        }();
        return places;
    }

    struct Sheet
    {
        int64_t stamp = 0; // when the file was last changed; 0: there is none
        uint32_t scale = 0; // 0: nothing to use
        std::vector<uint8_t> pixels;
    };

    class DialogueFont final : public GSTextureProvider
    {
    public:
        bool claims(const GSTextureSource &source) override
        {
            if (source.paletteHash != kFontPalette || source.width != kAtlasW || source.height != kAtlasH)
                return false;
            m_root = source.root;
            read();
            return true;
        }

        // Read again whenever a file changes, so a font can be drawn with the game open.
        uint64_t revision() override
        {
            read();
            return m_revision;
        }

        bool make(const GSTextureSource &source, std::span<const uint8_t> indices, GSGameImage &out) override
        {
            if (indices.size() != size_t(kAtlasW) * kAtlasH || source.palette.size() < 16u)
                return false;
            if (source.dump)
                dump(source, indices);
            const uint32_t scale = m_letters.scale;
            if (!scale)
                return false;
            const uint32_t width = kAtlasW * scale;
            out.width = width;
            out.height = kAtlasH * scale;
            out.rgba.assign(size_t(out.width) * out.height * 4u, 0u);

            // The game's own, for what no sheet covers: smoothed like the console does when it enlarges. Colors are
            // weighed by opacity, or the clear black around things would darken their edges.
            const auto original = [&](uint32_t x0, uint32_t y0, uint32_t w, uint32_t h)
            {
                for (uint32_t y = y0 * scale; y < (y0 + h) * scale; ++y)
                    for (uint32_t x = x0 * scale; x < (x0 + w) * scale; ++x)
                    {
                        const float u = (float(x) + 0.5f) / float(scale) - 0.5f, v = (float(y) + 0.5f) / float(scale) - 0.5f;
                        const int ix = int(std::floor(u)), iy = int(std::floor(v));
                        float sum[4] = {};
                        for (int k = 0; k < 4; ++k)
                        {
                            const int sx = std::clamp(ix + (k & 1), int(x0), int(x0 + w) - 1);
                            const int sy = std::clamp(iy + (k >> 1), int(y0), int(y0 + h) - 1);
                            const float weight = (k & 1 ? u - float(ix) : 1.0f - u + float(ix)) *
                                                 (k >> 1 ? v - float(iy) : 1.0f - v + float(iy));
                            const uint32_t color = source.palette[indices[size_t(sy) * kAtlasW + sx] & 15u];
                            const float alpha = weight * float(color >> 24);
                            for (int i = 0; i < 3; ++i)
                                sum[i] += alpha * float((color >> (8 * i)) & 255u);
                            sum[3] += alpha;
                        }
                        uint8_t *to = &out.rgba[(size_t(y) * width + x) * 4u];
                        for (int i = 0; i < 3; ++i)
                            to[i] = sum[3] > 0.0f ? uint8_t(sum[i] / sum[3] + 0.5f) : 0u;
                        to[3] = uint8_t(sum[3] + 0.5f);
                    }
            };
            const auto fromSheet = [&](const Sheet &s, uint32_t sheetW, uint32_t sx, uint32_t sy,
                                       uint32_t x0, uint32_t y0, uint32_t w, uint32_t h)
            {
                for (uint32_t y = 0; y < h * scale; ++y)
                    for (uint32_t x = 0; x < w * scale; ++x)
                    {
                        const uint32_t fx = sx * s.scale + x * s.scale / scale, fy = sy * s.scale + y * s.scale / scale;
                        std::memcpy(&out.rgba[(size_t(y0 * scale + y) * width + x0 * scale + x) * 4u],
                                    &s.pixels[(size_t(fy) * sheetW * s.scale + fx) * 4u], 4u);
                    }
            };

            std::vector<uint8_t> part;
            const auto content = [&](uint32_t x0, uint32_t y0, uint32_t w, uint32_t h)
            {
                part.clear();
                for (uint32_t y = y0; y < y0 + h; ++y)
                    for (uint32_t x = x0; x < x0 + w; ++x)
                        part.push_back(indices[size_t(y) * kAtlasW + x] & 15u);
                return gameTextureHash(part);
            };
            const bool balloon = content(0u, kBalloonY, kBalloonW, kBalloonH) == kBalloonHash;
            if (balloon)
                original(0u, kBalloonY, kBalloonW, kBalloonH);
            unsigned unknown = 0u;
            for (uint32_t y = 0; y < kAtlasH; y += kCell)
                for (uint32_t x = 0; x < kAtlasW; x += kCell)
                {
                    if (balloon && y >= kBalloonY && x < kBalloonW)
                        continue;
                    const uint64_t id = content(x, y, kCell, kCell);
                    if (std::all_of(part.begin(), part.end(), [](uint8_t i) { return i == 0u; }))
                        continue;
                    const auto place = letterPlaces().find(id);
                    if (place != letterPlaces().end() && m_letters.scale)
                        fromSheet(m_letters, 16u * kCell, place->second % 16u * kCell, place->second / 16u * kCell,
                                  x, y, kCell, kCell);
                    else
                    {
                        unknown += place == letterPlaces().end();
                        original(x, y, kCell, kCell);
                    }
                }
            if (unknown)
                std::fprintf(stderr, "[font] %u parts of a dialogue are not on the sheet\n", unknown);
            return true;
        }

    private:
        // The game never has the whole alphabet at once: the dumped sheet gains letters as they are seen.
        void dump(const GSTextureSource &source, std::span<const uint8_t> indices)
        {
            const fs::path path = source.root / "dumps" / kSheetFile;
            constexpr uint32_t kWidth = 16u * kCell, kHeight = kFontRows * kCell;
            std::error_code error;
            if (m_dump.width != kWidth || !fs::exists(path, error))
                if (!loadGamePng(path, m_dump) || m_dump.width != kWidth || m_dump.height != kHeight)
                    m_dump = {kWidth, kHeight, std::vector<uint8_t>(size_t(kWidth) * kHeight * 4u, 0u)};
            bool added = false;
            std::vector<uint8_t> part(size_t(kCell) * kCell);
            for (uint32_t y = 0; y < kAtlasH; y += kCell)
                for (uint32_t x = 0; x < kAtlasW; x += kCell)
                {
                    for (uint32_t row = 0; row < kCell; ++row)
                        for (uint32_t column = 0; column < kCell; ++column)
                            part[size_t(row) * kCell + column] = indices[size_t(y + row) * kAtlasW + x + column] & 15u;
                    const auto place = letterPlaces().find(gameTextureHash(part));
                    if (place == letterPlaces().end())
                        continue;
                    const uint32_t cx = place->second % 16u * kCell, cy = place->second / 16u * kCell;
                    for (uint32_t row = 0; row < kCell; ++row)
                        for (uint32_t column = 0; column < kCell; ++column)
                        {
                            const uint32_t color = source.palette[part[size_t(row) * kCell + column]];
                            uint8_t *to = &m_dump.rgba[(size_t(cy + row) * kWidth + cx + column) * 4u];
                            if (std::memcmp(to, &color, 4u) != 0)
                            {
                                std::memcpy(to, &color, 4u);
                                added = true;
                            }
                        }
                }
            if (added || !fs::exists(path, error))
                saveGamePng(path, m_dump);
        }

        void read()
        {
            const auto now = std::chrono::steady_clock::now();
            if (m_root.empty() || (m_readAt.time_since_epoch().count() && now - m_readAt < std::chrono::seconds(1)))
                return;
            m_readAt = now;
            read(m_letters, kSheetFile, 16u * kCell, kFontRows * kCell);
        }

        void read(Sheet &s, const char *file, uint32_t w, uint32_t h)
        {
            const fs::path path = m_root / "replacements" / file;
            std::error_code error;
            const auto time = fs::last_write_time(path, error);
            const int64_t stamp = error ? 0 : int64_t(time.time_since_epoch().count());
            if (stamp == s.stamp)
                return;
            GSGameImage image;
            if (stamp && !loadGamePng(path, image))
                return; // being written just now: the next second will do
            s = {stamp, 0u, {}};
            ++m_revision;
            if (!stamp)
                return;
            const uint32_t scale = image.width / w;
            if (!scale || scale > 8u || image.width != w * scale || image.height != h * scale)
            {
                std::fprintf(stderr, "[font] %s is %ux%u: it must be a whole multiple of %ux%u (up to 8x)\n",
                             file, image.width, image.height, w, h);
                return;
            }
            // Opaque is 255 in an image editor and 128 on the PS2.
            uint8_t most = 0;
            for (size_t i = 3; i < image.rgba.size(); i += 4)
                most = std::max(most, image.rgba[i]);
            if (most > 128u)
                for (size_t i = 3; i < image.rgba.size(); i += 4)
                    image.rgba[i] = uint8_t((image.rgba[i] * 128u + 127u) / 255u);
            s.pixels = std::move(image.rgba);
            s.scale = scale;
            std::fprintf(stderr, "[font] %s in use, %ux\n", file, scale);
        }

        fs::path m_root;
        Sheet m_letters;
        GSGameImage m_dump;
        uint64_t m_revision = 0;
        std::chrono::steady_clock::time_point m_readAt{};
    };
}

std::shared_ptr<GSTextureProvider> radiataDialogueFont() { return std::make_shared<DialogueFont>(); }
