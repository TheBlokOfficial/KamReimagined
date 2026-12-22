#include "gl_handles.hpp"
#include "gl_program.hpp"

#include <kr/render/map_draw_renderer.hpp>

#include <cassert>
#include <cstddef>
#include <utility>

namespace kr::render {

    namespace {

        // The corners, the diagonal and the lift must be those of the terrain's vertex shader, or the tint
        // leaves the surface.
        constexpr const char* kFieldVertex = R"glsl(
layout(binding = 0) uniform usampler2D uHeights; // R8UI, one texel per vertex
layout(binding = 1) uniform sampler2D uColours;  // RGBA8, one texel per tile of the field

uniform ivec2 uFirstTile; // top-left tile of the field
uniform int uRangeWidth;  // tiles per field row
uniform vec2 uOrigin;     // screen pixel of map texel (0, 0), y down
uniform float uTexelScale;
uniform vec2 uViewportSize;

flat out vec4 vColour;

const ivec2 kCorners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(1, 1), ivec2(0, 0), ivec2(1, 1), ivec2(0, 1));

void main() {
    int tileIndex = gl_VertexID / 6;
    ivec2 local = ivec2(tileIndex % uRangeWidth, tileIndex / uRangeWidth);
    ivec2 vertex = uFirstTile + local + kCorners[gl_VertexID % 6];

    float height = float(texelFetch(uHeights, vertex, 0).r);
    vec2 texel = vec2(vertex) * kTileTexels - vec2(0.0, height * kTexelsPerHeight);
    vec2 screen = uOrigin + texel * uTexelScale;
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);
    vColour = texelFetch(uColours, local, 0);
}
)glsl";

        constexpr const char* kFieldFragment = R"glsl(
flat in vec4 vColour;
out vec4 oColour;

void main() {
    oColour = vColour;
}
)glsl";

        std::string preamble() {
            return "#version 460 core\nconst float kTileTexels = " + std::to_string(kTileTexels) +
                   ".0;\nconst float kTexelsPerHeight = " + std::to_string(kLiftTexelsPerHeightNum) +
                   ".0 / " + std::to_string(kLiftTexelsPerHeightDen) + ".0;\n";
        }

    }

    struct MapDrawRenderer::Impl {
        GlProgram program;
        GlVertexArray vertexArray; // no attributes: the vertices come from gl_VertexID
        GlTexture colours;         // the field, sized to its rectangle
        TileRect rect;             // empty: nothing to draw
        std::int32_t textureWidth = 0;
        std::int32_t textureHeight = 0;
        GLint firstTile = -1;
        GLint rangeWidth = -1;
        GLint origin = -1;
        GLint texelScale = -1;
        GLint viewportSize = -1;
    };

    MapDrawRendererCreateResult MapDrawRenderer::create() {
        MapDrawRendererCreateResult result;
        auto impl = std::make_unique<Impl>();
        const std::string head = preamble();
        impl->program = linkProgram("map draw field", {head.c_str(), kFieldVertex},
                                    {head.c_str(), kFieldFragment}, result.error);
        if (impl->program.get() == 0) {
            return result;
        }
        const GLuint program = impl->program.get();
        impl->firstTile = glGetUniformLocation(program, "uFirstTile");
        impl->rangeWidth = glGetUniformLocation(program, "uRangeWidth");
        impl->origin = glGetUniformLocation(program, "uOrigin");
        impl->texelScale = glGetUniformLocation(program, "uTexelScale");
        impl->viewportSize = glGetUniformLocation(program, "uViewportSize");
        GLuint vertexArray = 0;
        glCreateVertexArrays(1, &vertexArray);
        impl->vertexArray.reset(vertexArray);
        result.renderer = MapDrawRenderer(std::move(impl));
        return result;
    }

    MapDrawRenderer::MapDrawRenderer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {
    }
    MapDrawRenderer::MapDrawRenderer(MapDrawRenderer&& other) noexcept = default;
    MapDrawRenderer& MapDrawRenderer::operator=(MapDrawRenderer&& other) noexcept = default;
    MapDrawRenderer::~MapDrawRenderer() = default;

    void MapDrawRenderer::upload(const MapDrawList& list) {
        Impl& impl = *m_impl;
        const TileColourField& field = list.field;
        impl.rect = field.rect;
        if (field.rect.empty()) {
            return;
        }
        const std::int32_t width = field.rect.x1 - field.rect.x0;
        const std::int32_t height = field.rect.y1 - field.rect.y0;
        assert(field.colours.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
        if (width != impl.textureWidth || height != impl.textureHeight) {
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &name);
            impl.colours.reset(name);
            glTextureStorage2D(name, 1, GL_RGBA8, width, height);
            // One level only, so the default mipmap filter would leave the texture incomplete.
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            impl.textureWidth = width;
            impl.textureHeight = height;
        }
        glTextureSubImage2D(impl.colours.get(), 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
                            field.colours.data());
    }

    void MapDrawRenderer::drawGround(const TerrainCamera& camera, Viewport viewport,
                                     std::uint32_t heightsTexture) const {
        const Impl& impl = *m_impl;
        if (heightsTexture == 0 || impl.rect.empty()) {
            return;
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const GLuint program = impl.program.get();
        glProgramUniform2i(program, impl.firstTile, impl.rect.x0, impl.rect.y0);
        glProgramUniform1i(program, impl.rangeWidth, impl.textureWidth);
        glProgramUniform2f(program, impl.origin, origin.x, origin.y);
        glProgramUniform1f(program, impl.texelScale, camera.texelScale());
        glProgramUniform2f(program, impl.viewportSize, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindTextureUnit(0, heightsTexture);
        glBindTextureUnit(1, impl.colours.get());
        glUseProgram(program);
        glBindVertexArray(impl.vertexArray.get());
        glDrawArrays(GL_TRIANGLES, 0, impl.textureWidth * impl.textureHeight * 6);
        glBindVertexArray(0);
        glUseProgram(0);
        glDisable(GL_BLEND);
    }

}
