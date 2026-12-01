#pragma once

#include <kr/platform/gl.hpp>

#include <utility>

namespace kr::render {

    // Move-only owner of one GL object name; Deleter frees it (0 is "no object" for every GL object type).
    template <void (*Deleter)(GLuint)> class GlHandle {
    public:
        GlHandle() noexcept = default;
        explicit GlHandle(GLuint name) noexcept : m_name(name) {}
        GlHandle(GlHandle&& other) noexcept : m_name(std::exchange(other.m_name, 0)) {}
        GlHandle& operator=(GlHandle&& other) noexcept {
            if (this != &other) {
                reset(std::exchange(other.m_name, 0));
            }
            return *this;
        }
        GlHandle(const GlHandle&) = delete;
        GlHandle& operator=(const GlHandle&) = delete;
        ~GlHandle() { reset(0); }

        [[nodiscard]] GLuint get() const noexcept { return m_name; }

        void reset(GLuint name) noexcept {
            if (m_name != 0) {
                Deleter(m_name);
            }
            m_name = name;
        }

    private:
        GLuint m_name = 0;
    };

    // glDelete* are loader function pointers, so they are wrapped in plain functions usable as template
    // arguments.
    inline void deleteTexture(GLuint name) {
        glDeleteTextures(1, &name);
    }
    inline void deleteVertexArray(GLuint name) {
        glDeleteVertexArrays(1, &name);
    }
    inline void deleteFramebuffer(GLuint name) {
        glDeleteFramebuffers(1, &name);
    }
    inline void deleteProgram(GLuint name) {
        glDeleteProgram(name);
    }
    inline void deleteShader(GLuint name) {
        glDeleteShader(name);
    }
    inline void deleteBuffer(GLuint name) {
        glDeleteBuffers(1, &name);
    }

    using GlTexture = GlHandle<&deleteTexture>;
    using GlBuffer = GlHandle<&deleteBuffer>;
    using GlVertexArray = GlHandle<&deleteVertexArray>;
    using GlFramebuffer = GlHandle<&deleteFramebuffer>;
    using GlProgram = GlHandle<&deleteProgram>;
    using GlShader = GlHandle<&deleteShader>;

}
