#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#include "masl_font.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace masl {

namespace {

constexpr uint8_t kFallbackFont8x8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    {0x6C,0x6C,0x24,0x00,0x00,0x00,0x00,0x00}, {0x6C,0xFE,0x6C,0x6C,0xFE,0x6C,0x00,0x00},
    {0x18,0x7E,0xC0,0x7C,0x06,0xFC,0x18,0x00}, {0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00,0x00},
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00},
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}, {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, {0x06,0x0C,0x18,0x30,0x60,0xC0,0x00,0x00},
    {0x7C,0xC6,0xCE,0xD6,0xE6,0xC6,0x7C,0x00}, {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
    {0x7C,0xC6,0x06,0x1C,0x70,0xC6,0xFE,0x00}, {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00},
    {0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x1E,0x00}, {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00},
    {0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00},
    {0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00},
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30},
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00},
    {0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00}, {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00},
    {0x7C,0xC6,0xDE,0xDE,0xDE,0xC0,0x78,0x00}, {0x38,0x6C,0xC6,0xC6,0xFE,0xC6,0xC6,0x00},
    {0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00},
    {0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00},
    {0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00},
    {0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
    {0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00},
    {0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, {0xC6,0xEE,0xFE,0xFE,0xD6,0xC6,0xC6,0x00},
    {0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
    {0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, {0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x06},
    {0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, {0x7C,0xC6,0xE0,0x78,0x0E,0xC6,0x7C,0x00},
    {0x7E,0x5A,0x18,0x18,0x18,0x18,0x3C,0x00}, {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
    {0xC6,0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00},
    {0xC6,0x6C,0x38,0x38,0x38,0x6C,0xC6,0x00}, {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00},
    {0xFE,0xC6,0x8C,0x18,0x32,0x66,0xFE,0x00}, {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x00,0x00}, {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
    {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00},
    {0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00},
    {0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00},
    {0x38,0x6C,0x60,0xF0,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0xF8},
    {0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00}, {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00},
    {0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C}, {0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00},
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, {0x00,0x00,0xEC,0xFE,0xD6,0xC6,0xC6,0x00},
    {0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00},
    {0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E},
    {0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00},
    {0x30,0x30,0x7C,0x30,0x30,0x34,0x18,0x00}, {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00},
    {0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0x00,0x00,0xC6,0xC6,0xD6,0xFE,0x6C,0x00},
    {0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, {0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0xFC},
    {0x00,0x00,0xFE,0x8C,0x18,0x32,0xFE,0x00}, {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
    {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
    {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}
};

constexpr uint32_t kExtraPunctuation[] = {
    0x2013u, 0x2014u, 0x2018u, 0x2019u, 0x201Cu, 0x201Du,
    0x2022u, 0x2026u, 0x20ACu, 0x2190u, 0x2192u
};

std::string get_env_str(const char* name) {
#if defined(_MSC_VER)
    char* buf = nullptr;
    size_t len = 0;
    if (_dupenv_s(&buf, &len, name) == 0 && buf != nullptr) {
        std::string res(buf);
        std::free(buf);
        return res;
    }
    return {};
#else
    const char* v = std::getenv(name);
    return v ? std::string(v) : std::string{};
#endif
}

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool read_binary_file(const fs::path& path, std::vector<uint8_t>& out_bytes) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const auto sz = f.tellg();
    if (sz <= 0) return false;
    out_bytes.resize(static_cast<size_t>(sz));
    f.seekg(0, std::ios::beg);
    return f.read(reinterpret_cast<char*>(out_bytes.data()), sz).good();
}

std::vector<fs::path> collect_font_candidates(bool prefer_cjk) {
    std::vector<fs::path> candidates;

    std::string override_font = get_env_str("MASL_FONT_PATH");
    if (!override_font.empty()) {
        candidates.emplace_back(override_font);
    }

#if defined(_WIN32)
    std::string windir = get_env_str("WINDIR");
    if (windir.empty()) windir = "C:/Windows";
    fs::path win_fonts = fs::path(windir) / "Fonts";
    if (prefer_cjk) {
        candidates.push_back(win_fonts / "YuGothB.ttc");
        candidates.push_back(win_fonts / "YuGothM.ttc");
        candidates.push_back(win_fonts / "meiryo.ttc");
        candidates.push_back(win_fonts / "msgothic.ttc");
    }
    candidates.push_back(win_fonts / "segoeui.ttf");
    candidates.push_back(win_fonts / "arial.ttf");
    candidates.push_back(win_fonts / "calibri.ttf");
#elif defined(__APPLE__)
    if (prefer_cjk) {
        candidates.emplace_back("/System/Library/Fonts/Hiragino Sans GB.ttc");
        candidates.emplace_back("/System/Library/Fonts/ヒラギノ角ゴシック W6.ttc");
        candidates.emplace_back("/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc");
        candidates.emplace_back("/System/Library/Fonts/Supplemental/Osaka.ttf");
    }
    candidates.emplace_back("/System/Library/Fonts/Supplemental/Arial.ttf");
    candidates.emplace_back("/Library/Fonts/Arial.ttf");
    candidates.emplace_back("/System/Library/Fonts/SFNS.ttf");
    candidates.emplace_back("/System/Library/Fonts/Helvetica.ttc");
#else
    if (prefer_cjk) {
        candidates.emplace_back("/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc");
        candidates.emplace_back("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc");
        candidates.emplace_back("/usr/share/fonts/noto-cjk/NotoSansCJK-Bold.ttc");
        candidates.emplace_back("/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc");
        candidates.emplace_back("/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc");
        candidates.emplace_back("/usr/share/fonts/opentype/noto/NotoSerifCJK-Regular.ttc");
        candidates.emplace_back("/usr/share/fonts/truetype/noto/NotoSansJP-Bold.ttf");
        candidates.emplace_back("/usr/share/fonts/truetype/noto/NotoSansJP-Regular.ttf");
        candidates.emplace_back("/usr/share/fonts/truetype/takao-gothic/TakaoPGothic.ttf");
        candidates.emplace_back("/usr/share/fonts/truetype/vlgothic/VL-Gothic-Regular.ttf");
        candidates.emplace_back("/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf");
        candidates.emplace_back("/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf");
    }
    candidates.emplace_back("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
    candidates.emplace_back("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf");
    candidates.emplace_back("/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf");
    candidates.emplace_back("/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf");
    candidates.emplace_back("/usr/share/fonts/TTF/DejaVuSans.ttf");
    candidates.emplace_back("/usr/share/fonts/noto/NotoSans-Regular.ttf");
#endif

    return candidates;
}

bool try_bake_ttf(const fs::path& font_path,
                  const std::vector<uint32_t>& extra_cps,
                  uint32_t probe_cp,
                  FontAtlas& out_atlas) {
    std::error_code ec;
    if (!fs::is_regular_file(font_path, ec)) return false;

    std::vector<uint8_t> ttf_data;
    if (!read_binary_file(font_path, ttf_data)) return false;

    int font_offset = stbtt_GetFontOffsetForIndex(ttf_data.data(), 0);
    if (font_offset < 0) return false;

    stbtt_fontinfo font{};
    if (!stbtt_InitFont(&font, ttf_data.data(), font_offset)) {
        return false;
    }

    if (stbtt_FindGlyphIndex(&font, 'A') == 0 || stbtt_FindGlyphIndex(&font, '0') == 0) {
        return false;
    }
    if (probe_cp != 0 && stbtt_FindGlyphIndex(&font, int(probe_cp)) == 0) {
        return false;
    }

    int asc = 0, desc = 0, lgap = 0;
    stbtt_GetFontVMetrics(&font, &asc, &desc, &lgap);
    const float unit_scale = stbtt_ScaleForPixelHeight(&font, 1.0f);
    if (unit_scale <= 0.0f) return false;

    const bool large_atlas = (extra_cps.size() > 75);
    const float    BAKE_PX = large_atlas ? 56.0f : 64.0f;
    constexpr int  SDF_PAD = 6;
    const uint32_t ATLAS_W = large_atlas ? 2048u : 1024u;
    const uint32_t ATLAS_H = large_atlas ? 2048u : 1024u;
    constexpr uint32_t GUTTER = 2;

    const float bake_scale = stbtt_ScaleForPixelHeight(&font, BAKE_PX);

    out_atlas.width    = ATLAS_W;
    out_atlas.height   = ATLAS_H;
    out_atlas.is_sdf   = true;
    out_atlas.ascent   = float(asc) * unit_scale;
    out_atlas.descent  = float(desc) * unit_scale;
    out_atlas.line_gap = float(lgap) * unit_scale;
    out_atlas.extra_glyphs.clear();
    out_atlas.pixels.assign(size_t(ATLAS_W) * size_t(ATLAS_H), 0);

    uint32_t pen_x = GUTTER;
    uint32_t pen_y = GUTTER;
    uint32_t row_h = 0;

    auto bake_glyph = [&](int cp, GlyphMetric& m) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&font, cp, &adv, &lsb);
        m = GlyphMetric{};
        m.xadvance = float(adv) * unit_scale;

        int gw = 0, gh = 0, xoff = 0, yoff = 0;
        unsigned char* bmp = stbtt_GetCodepointSDF(
            &font, bake_scale, cp, SDF_PAD, 128, 128.0f / float(SDF_PAD),
            &gw, &gh, &xoff, &yoff);

        if (bmp && gw > 0 && gh > 0) {
            if (pen_x + uint32_t(gw) + GUTTER > ATLAS_W) {
                pen_x = GUTTER;
                pen_y += row_h + GUTTER;
                row_h = 0;
            }
            if (pen_y + uint32_t(gh) + GUTTER <= ATLAS_H) {
                for (int y = 0; y < gh; ++y) {
                    std::memcpy(&out_atlas.pixels[(pen_y + uint32_t(y)) * ATLAS_W + pen_x],
                                bmp + size_t(y) * size_t(gw),
                                size_t(gw));
                }
                m.u0      = float(pen_x) / float(ATLAS_W);
                m.v0      = float(pen_y) / float(ATLAS_H);
                m.u1      = float(pen_x + uint32_t(gw)) / float(ATLAS_W);
                m.v1      = float(pen_y + uint32_t(gh)) / float(ATLAS_H);
                m.xoff    = float(xoff) / BAKE_PX;
                m.yoff    = float(yoff) / BAKE_PX;
                m.w       = float(gw) / BAKE_PX;
                m.h       = float(gh) / BAKE_PX;
                m.visible = true;

                pen_x += uint32_t(gw) + GUTTER;
                row_h = std::max(row_h, uint32_t(gh));
            }
        }
        if (bmp) {
            stbtt_FreeSDF(bmp, nullptr);
        }
    };

    for (uint32_t i = 0; i < FontAtlas::CHAR_COUNT; ++i) {
        bake_glyph(int(FontAtlas::FIRST_CHAR + i), out_atlas.glyphs[i]);
    }

    std::vector<uint32_t> merged = extra_cps;
    for (uint32_t cp : kExtraPunctuation) merged.push_back(cp);
    if (extra_cps.empty()) {
        for (uint32_t cp = 160; cp <= 255; ++cp) merged.push_back(cp);
    }
    std::sort(merged.begin(), merged.end());
    merged.erase(std::unique(merged.begin(), merged.end()), merged.end());

    for (uint32_t cp : merged) {
        if (cp >= FontAtlas::FIRST_CHAR && cp < FontAtlas::FIRST_CHAR + FontAtlas::CHAR_COUNT) continue;
        if (stbtt_FindGlyphIndex(&font, int(cp)) == 0) continue;
        ExtraGlyph eg{};
        eg.cp = cp;
        bake_glyph(int(cp), eg.metric);
        out_atlas.extra_glyphs.push_back(eg);
    }

    for (uint32_t a = 0; a < FontAtlas::CHAR_COUNT; ++a) {
        for (uint32_t b = 0; b < FontAtlas::CHAR_COUNT; ++b) {
            int k = stbtt_GetCodepointKernAdvance(
                &font,
                int(FontAtlas::FIRST_CHAR + a),
                int(FontAtlas::FIRST_CHAR + b));
            out_atlas.kerning[a * FontAtlas::CHAR_COUNT + b] = float(k) * unit_scale;
        }
    }

    return true;
}

bool try_scan_system_font_dirs(const std::vector<uint32_t>& extra_cps,
                               uint32_t probe_cp,
                               FontAtlas& out_atlas) {
    std::vector<fs::path> dirs;
#if defined(_WIN32)
    std::string windir = get_env_str("WINDIR");
    if (windir.empty()) windir = "C:/Windows";
    dirs.push_back(fs::path(windir) / "Fonts");
#elif defined(__APPLE__)
    dirs.emplace_back("/System/Library/Fonts");
    dirs.emplace_back("/Library/Fonts");
#else
    dirs.emplace_back("/usr/share/fonts");
    dirs.emplace_back("/usr/local/share/fonts");
    std::string home = get_env_str("HOME");
    if (!home.empty()) {
        dirs.push_back(fs::path(home) / ".local/share/fonts");
    }
#endif

    std::error_code ec;
    size_t scanned = 0;
    constexpr size_t MAX_SCAN = 3000;

    for (const fs::path& root : dirs) {
        if (!fs::exists(root, ec)) continue;
        fs::recursive_directory_iterator it(
            root, fs::directory_options::skip_permission_denied, ec);
        fs::recursive_directory_iterator end;
        for (; it != end && scanned < MAX_SCAN; it.increment(ec)) {
            if (ec) break;
            ++scanned;
            if (!it->is_regular_file(ec)) continue;
            std::string ext = to_lower_ascii(it->path().extension().string());
            if (ext == ".ttf" || ext == ".ttc" || ext == ".otf") {
                std::string fname = to_lower_ascii(it->path().filename().string());
                if (fname.find("emoji") != std::string::npos ||
                    fname.find("symbol") != std::string::npos) {
                    continue;
                }
                if (try_bake_ttf(it->path(), extra_cps, probe_cp, out_atlas)) {
                    return true;
                }
            }
        }
    }
    return false;
}

void build_fallback_font_atlas(FontAtlas& out_atlas) {
    constexpr uint32_t ATLAS_W = 128;
    constexpr uint32_t ATLAS_H = 48;

    out_atlas.width    = ATLAS_W;
    out_atlas.height   = ATLAS_H;
    out_atlas.is_sdf   = false;
    out_atlas.ascent   = 0.85f;
    out_atlas.descent  = -0.15f;
    out_atlas.line_gap = 0.0f;
    out_atlas.extra_glyphs.clear();
    out_atlas.pixels.assign(ATLAS_W * ATLAS_H, 0);
    std::fill(std::begin(out_atlas.kerning), std::end(out_atlas.kerning), 0.0f);

    for (uint32_t g = 0; g < FontAtlas::CHAR_COUNT; ++g) {
        uint32_t col = g % 16;
        uint32_t row = g / 16;
        uint32_t gx  = col * 8;
        uint32_t gy  = row * 8;
        for (uint32_t r = 0; r < 8; ++r) {
            uint8_t bits = kFallbackFont8x8[g][r];
            for (uint32_t c = 0; c < 8; ++c) {
                if (bits & (0x80u >> c)) {
                    out_atlas.pixels[(gy + r) * ATLAS_W + (gx + c)] = 255;
                }
            }
        }

        GlyphMetric& m = out_atlas.glyphs[g];
        m.u0       = float(col * 8) / float(ATLAS_W);
        m.v0       = float(row * 8) / float(ATLAS_H);
        m.u1       = float((col + 1) * 8) / float(ATLAS_W);
        m.v1       = float((row + 1) * 8) / float(ATLAS_H);
        m.xoff     = 0.0f;
        m.yoff     = -0.85f;
        m.w        = 0.72f;
        m.h        = 1.0f;
        m.xadvance = 0.78f;
        m.visible  = (g > 0);
    }
}

} // namespace

bool FontAtlas::has_glyph(uint32_t cp) const noexcept {
    if (cp < FIRST_CHAR) return true;
    if (cp < FIRST_CHAR + CHAR_COUNT) return true;
    auto it = std::lower_bound(
        extra_glyphs.begin(), extra_glyphs.end(), cp,
        [](const ExtraGlyph& g, uint32_t key) { return g.cp < key; });
    return (it != extra_glyphs.end() && it->cp == cp);
}

const GlyphMetric& FontAtlas::lookup_glyph(uint32_t cp) const noexcept {
    if (cp >= FIRST_CHAR && cp < FIRST_CHAR + CHAR_COUNT) {
        return glyphs[cp - FIRST_CHAR];
    }
    auto it = std::lower_bound(
        extra_glyphs.begin(), extra_glyphs.end(), cp,
        [](const ExtraGlyph& g, uint32_t key) { return g.cp < key; });
    if (it != extra_glyphs.end() && it->cp == cp) {
        return it->metric;
    }
    if (cp == 0x2013u || cp == 0x2014u) return glyphs['-' - FIRST_CHAR];
    if (cp == 0x2018u || cp == 0x2019u) return glyphs['\'' - FIRST_CHAR];
    if (cp == 0x201Cu || cp == 0x201Du) return glyphs['"' - FIRST_CHAR];
    return glyphs['?' - FIRST_CHAR];
}

float FontAtlas::get_kerning(uint32_t prev_cp, uint32_t cur_cp, float size) const noexcept {
    if (prev_cp < FIRST_CHAR || prev_cp >= FIRST_CHAR + CHAR_COUNT) return 0.0f;
    if (cur_cp < FIRST_CHAR || cur_cp >= FIRST_CHAR + CHAR_COUNT)   return 0.0f;
    const uint32_t a = prev_cp - FIRST_CHAR;
    const uint32_t b = cur_cp - FIRST_CHAR;
    return kerning[a * CHAR_COUNT + b] * size;
}

float FontAtlas::measure_text(std::string_view text, float size) const noexcept {
    if (text.empty() || size <= 0.0f) return 0.0f;
    float total = 0.0f;
    uint32_t prev_cp = 0;
    size_t i = 0;
    while (i < text.size()) {
        const uint32_t cp = next_utf8_cp(text, i);
        if (prev_cp != 0) {
            total += get_kerning(prev_cp, cp, size);
        }
        total += lookup_glyph(cp).xadvance * size;
        prev_cp = cp;
    }
    return total;
}

void build_default_font_atlas(FontAtlas& out_atlas) {
    const uint64_t next_ver = out_atlas.version + 1;
    for (const fs::path& candidate : collect_font_candidates(false)) {
        if (try_bake_ttf(candidate, {}, 0, out_atlas)) {
            out_atlas.version = next_ver;
            return;
        }
    }
    if (try_scan_system_font_dirs({}, 0, out_atlas)) {
        out_atlas.version = next_ver;
        return;
    }
    build_fallback_font_atlas(out_atlas);
    out_atlas.version = next_ver;
}

bool build_font_atlas_from_file(const std::string& path, FontAtlas& out_atlas) {
    return build_font_atlas_for_strings(path, {}, out_atlas);
}

bool build_font_atlas_for_strings(const std::string& explicit_font_path,
                                  const std::vector<std::string>& strings,
                                  FontAtlas& out_atlas) {
    std::vector<uint32_t> extra_cps;
    uint32_t cjk_probe = 0;
    for (const std::string& s : strings) {
        size_t i = 0;
        while (i < s.size()) {
            uint32_t cp = next_utf8_cp(s, i);
            if (cp >= 127u) {
                extra_cps.push_back(cp);
                if (cjk_probe == 0 && cp >= 0x2E80u) {
                    cjk_probe = cp;
                }
            }
        }
    }
    std::sort(extra_cps.begin(), extra_cps.end());
    extra_cps.erase(std::unique(extra_cps.begin(), extra_cps.end()), extra_cps.end());

    const uint64_t next_ver = out_atlas.version + 1;

    if (!explicit_font_path.empty()) {
        if (try_bake_ttf(fs::path(explicit_font_path), extra_cps, 0, out_atlas)) {
            out_atlas.version = next_ver;
            return true;
        }
        return false;
    }

    if (cjk_probe != 0) {
        for (const fs::path& candidate : collect_font_candidates(true)) {
            if (try_bake_ttf(candidate, extra_cps, cjk_probe, out_atlas)) {
                out_atlas.version = next_ver;
                return true;
            }
        }
        if (try_scan_system_font_dirs(extra_cps, cjk_probe, out_atlas)) {
            out_atlas.version = next_ver;
            return true;
        }
        std::fprintf(stderr,
                     "[MASL Font] Warning: no CJK/Japanese system font found for U+%04X; "
                     "set MASL_FONT_PATH or add `font \"path/to/font.ttf\"`.\n",
                     cjk_probe);
    }

    for (const fs::path& candidate : collect_font_candidates(false)) {
        if (try_bake_ttf(candidate, extra_cps, 0, out_atlas)) {
            out_atlas.version = next_ver;
            return true;
        }
    }
    if (try_scan_system_font_dirs(extra_cps, 0, out_atlas)) {
        out_atlas.version = next_ver;
        return true;
    }
    build_fallback_font_atlas(out_atlas);
    out_atlas.version = next_ver;
    return true;
}

} // namespace masl
