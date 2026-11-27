#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace masl {

struct GlyphMetric {
    float u0       = 0.0f;
    float v0       = 0.0f;
    float u1       = 0.0f;
    float v1       = 0.0f;
    float xoff     = 0.0f; // Bearing X relative to cursor, normalized to 1px font size
    float yoff     = 0.0f; // Bearing Y relative to baseline, normalized to 1px font size
    float w        = 0.0f; // Quad width, normalized to 1px font size
    float h        = 0.0f; // Quad height, normalized to 1px font size
    float xadvance = 0.0f; // Horizontal advance, normalized to 1px font size
    bool  visible  = false;
};

struct FontAtlas {
    static constexpr uint32_t FIRST_CHAR = 32;
    static constexpr uint32_t CHAR_COUNT = 95;

    uint32_t width    = 0;
    uint32_t height   = 0;
    uint64_t version  = 1;
    bool     is_sdf   = false;
    float    ascent   = 0.85f;  // Normalized so (ascent - descent) == 1.0
    float    descent  = -0.15f;
    float    line_gap = 0.0f;

    GlyphMetric          glyphs[CHAR_COUNT]{};
    float                kerning[CHAR_COUNT * CHAR_COUNT]{};
    std::vector<uint8_t> pixels;

    float get_kerning(unsigned char prev_ch, unsigned char cur_ch, float size) const noexcept;
    float measure_text(std::string_view text, float size) const noexcept;
};

// Discovers a standard system .ttf/.ttc (or MASL_FONT_PATH) and bakes an SDF atlas,
// falling back to the embedded 8x8 bitmap atlas if no usable TrueType font is found.
void build_default_font_atlas(FontAtlas& out_atlas);

} // namespace masl
