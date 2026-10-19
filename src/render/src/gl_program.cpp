#include "gl_program.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace kr::render {

    namespace {

        std::string shaderLog(GLuint shader) {
            GLint length = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
            glGetShaderInfoLog(shader, length, nullptr, log.data());
            return log;
        }

        std::string programLog(GLuint program) {
            GLint length = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
            glGetProgramInfoLog(program, length, nullptr, log.data());
            return log;
        }

        GlShader compileShader(GLenum type, std::initializer_list<const char*> parts, std::string& error) {
            GlShader shader(glCreateShader(type));
            const std::vector<const char*> sources(parts.begin(), parts.end());
            glShaderSource(shader.get(), static_cast<GLsizei>(sources.size()), sources.data(), nullptr);
            glCompileShader(shader.get());
            GLint status = GL_FALSE;
            glGetShaderiv(shader.get(), GL_COMPILE_STATUS, &status);
            if (status != GL_TRUE) {
                error = std::string(type == GL_VERTEX_SHADER ? "vertex" : "fragment") +
                        " shader failed to compile: " + shaderLog(shader.get());
                return {};
            }
            return shader;
        }

    }

    GlProgram linkProgram(const char* name, std::initializer_list<const char*> vertexParts,
                          std::initializer_list<const char*> fragmentParts, std::string& error) {
        const GlShader vertex = compileShader(GL_VERTEX_SHADER, vertexParts, error);
        if (vertex.get() == 0) {
            return {};
        }
        const GlShader fragment = compileShader(GL_FRAGMENT_SHADER, fragmentParts, error);
        if (fragment.get() == 0) {
            return {};
        }
        GlProgram program(glCreateProgram());
        glAttachShader(program.get(), vertex.get());
        glAttachShader(program.get(), fragment.get());
        glLinkProgram(program.get());
        GLint status = GL_FALSE;
        glGetProgramiv(program.get(), GL_LINK_STATUS, &status);
        if (status != GL_TRUE) {
            error = std::string(name) + " program failed to link: " + programLog(program.get());
            return {};
        }
        return program;
    }

}
