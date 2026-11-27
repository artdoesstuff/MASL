#pragma once

#include "../ir/masl_ir.hpp"
#include "opcodes.hpp"
#include <string>

namespace masl {

class VirtualMachine {
public:
    static constexpr size_t   MAX_STACK        = 512;
    static constexpr size_t   MAX_LOCALS       = 128;
    static constexpr size_t   MAX_CALL_DEPTH   = 32;
    static constexpr size_t   MAX_XFORM_DEPTH  = 64;
    static constexpr uint32_t MAX_INSTRUCTIONS = 250000;

    bool eval(const CompiledProgram& prog,
              float time_sec,
              FrameArena& arena,
              FramePacket& out_packet,
              std::string& out_error);
};

} // namespace masl