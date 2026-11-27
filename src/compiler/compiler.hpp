#pragma once

#include "../vm/opcodes.hpp"
#include <string>
#include <string_view>

namespace masl {

bool compile_masl(std::string_view source,
                  CompiledProgram& out_program,
                  std::string& out_error,
                  std::string_view source_path = {});

} // namespace masl
