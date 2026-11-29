#pragma once

#include "../font/masl_font.hpp"
#include "../ir/masl_ir.hpp"
#include "opcodes.hpp"
#include <cstdint>
#include <string>
#include <string_view>

namespace masl {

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
                     std::string& out_error);
};

void emit_text_glyph_cmds(const FontAtlas& font,
                          std::string_view text,
                          float x, float y, float size,
                          float align, uint32_t color, uint32_t flags,
                          const float xform[6],
                          DrawCmd* cmds, uint32_t& cmd_count, uint32_t max_cmds) noexcept;

} // namespace masl
