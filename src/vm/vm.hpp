#pragma once

#include "../font/masl_font.hpp"
#include "../ir/masl_ir.hpp"
#include "opcodes.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace masl {

struct CpuCachedLayer {
    uint64_t             key         = 0;
    uint64_t             last_use    = 0;
    bool                 has_clear   = false;
    uint32_t             clear_color = 0;
    std::vector<DrawCmd> cmds;
    std::vector<PathSeg> segs;
};

struct CpuLayerCache {
    static constexpr uint32_t MAX_SLOTS = 16;
    CpuCachedLayer slots[MAX_SLOTS]{};
    uint64_t       seq = 0;

    void clear() noexcept {
        for (auto& s : slots) s = CpuCachedLayer{};
        seq = 0;
    }
    const CpuCachedLayer* find(uint64_t key) noexcept {
        if (key == 0) return nullptr;
        for (auto& s : slots) {
            if (s.key == key && !s.cmds.empty()) {
                s.last_use = ++seq;
                return &s;
            }
        }
        return nullptr;
    }
    void store(uint64_t key, bool has_clear, uint32_t clear_color,
               const DrawCmd* cmds_ptr, uint32_t c_count,
               const PathSeg* segs_ptr, uint32_t s_base, uint32_t s_count) {
        if (key == 0 || c_count == 0) return;
        CpuCachedLayer* target = nullptr;
        for (auto& s : slots) {
            if (s.key == key) { target = &s; break; }
            if (s.key == 0 && !target) target = &s;
        }
        if (!target) {
            target = &slots[0];
            for (auto& s : slots) {
                if (s.last_use < target->last_use) target = &s;
            }
        }
        target->key         = key;
        target->last_use    = ++seq;
        target->has_clear   = has_clear;
        target->clear_color = clear_color;
        target->cmds.assign(cmds_ptr, cmds_ptr + c_count);
        for (DrawCmd& c : target->cmds) {
            if (c.type == static_cast<uint32_t>(PrimType::Path)) {
                c.params[0] -= float(s_base);
            }
        }
        target->segs.assign(segs_ptr + s_base, segs_ptr + s_base + s_count);
    }
};

class VirtualMachine {
public:
    static constexpr uint32_t MAX_STACK        = 256;
    static constexpr uint32_t MAX_LOCALS       = 1024;
    static constexpr uint32_t MAX_CALL_DEPTH   = 32;
    static constexpr uint32_t MAX_XFORM_DEPTH  = 32;
    static constexpr uint32_t MAX_INSTRUCTIONS = 16000000;
    static constexpr uint32_t MAX_CMDS         = 131072;
    static constexpr uint32_t MAX_SEGS         = 131072;

    static bool eval(const CompiledProgram& prog,
                     const FontAtlas& font,
                     float time_sec,
                     FrameArena& arena,
                     FramePacket& out_packet,
                     std::string& out_error,
                     CpuLayerCache* cpu_cache = nullptr);
};

void emit_text_glyph_cmds(const FontAtlas& font,
                          std::string_view text,
                          float x, float y, float size,
                          float align, uint32_t color, uint32_t flags,
                          const float xform[6],
                          DrawCmd* cmds, uint32_t& cmd_count, uint32_t max_cmds,
                          float tracking = 0.0f,
                          float line_height = 1.25f,
                          float max_width = 0.0f) noexcept;

} // namespace masl
