#pragma once

#include "../font/masl_font.hpp"
#include "../ir/masl_ir.hpp"
#include "opcodes.hpp"
#include <cstdint>
#include <string>

namespace masl {

class VirtualMachine {
public:
    static constexpr uint32_t MAX_STACK        = 256;
    static constexpr uint32_t MAX_LOCALS       = 256;
    static constexpr uint32_t MAX_CALL_DEPTH   = 32;
    static constexpr uint32_t MAX_XFORM_DEPTH  = 32;
    static constexpr uint32_t MAX_INSTRUCTIONS = 200000;

    static bool eval(const CompiledProgram& prog,
                     const FontAtlas& font,
                     float time_sec,
                     FrameArena& arena,
                     FramePacket& out_packet,
                     std::string& out_error);
};

} // namespace masl
