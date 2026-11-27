#pragma once

#include "../vm/opcodes.hpp"
#include <string>
#include <string_view>
#include <unordered_map>

namespace masl {

bool compile_masl(std::string_view source,
                  CompiledProgram& out_program,
                  std::string& out_error,
                  std::string_view source_path = {},
                  const std::unordered_map<std::string, std::string>* cli_vars = nullptr);

} // namespace masl
