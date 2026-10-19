#pragma once

#include "gl_handles.hpp"

#include <initializer_list>
#include <string>

namespace kr::render {

    // Compiles and links a vertex + fragment program; each stage's source is its `parts` concatenated (the
    // first part carries the #version line). On failure returns an empty program and sets `error`.
    [[nodiscard]] GlProgram linkProgram(const char* name, std::initializer_list<const char*> vertexParts,
                                        std::initializer_list<const char*> fragmentParts, std::string& error);

}
