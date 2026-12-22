#include "gl_handles.hpp"
#include "gl_program.hpp"

#include <kr/render/map_draw_renderer.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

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

        // Lines, frames and marks. The height inside a tile is that of the terrain triangle under the point:
        // the tile is split along its NW-SE diagonal.
        constexpr const char* kTopVertex = R"glsl(
layout(binding = 0) uniform usampler2D uHeights; // R8UI, one texel per vertex

layout(location = 0) in ivec2 aAt;     // map point, kPointsPerTile to a tile
layout(location = 1) in ivec2 aOffset; // added on screen, in the same units; not part of the height
layout(location = 2) in vec4 aColour;

uniform vec2 uOrigin;     // screen pixel of map texel (0, 0), y down
uniform float uTexelScale;
uniform vec2 uViewportSize;

flat out vec4 vColour;

float heightAt(ivec2 vertex) {
    return float(texelFetch(uHeights, vertex, 0).r);
}

void main() {
    // A point on the map's far edge belongs to the last tile.
    ivec2 tile = clamp(aAt / kPointsPerTile, ivec2(0), textureSize(uHeights, 0) - 2);
    vec2 f = vec2(aAt - tile * kPointsPerTile) / float(kPointsPerTile);
    float nw = heightAt(tile);
    float se = heightAt(tile + ivec2(1, 1));
    float height;
    if (f.x >= f.y) {
        float ne = heightAt(tile + ivec2(1, 0));
        height = nw + f.x * (ne - nw) + f.y * (se - ne);
    } else {
        float sw = heightAt(tile + ivec2(0, 1));
        height = nw + f.y * (sw - nw) + f.x * (se - sw);
    }
    vec2 texel = vec2(aAt + aOffset) * (kTileTexels / float(kPointsPerTile)) - vec2(0.0, height * kTexelsPerHeight);
    vec2 screen = uOrigin + texel * uTexelScale;
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);
    vColour = aColour;
}
)glsl";

        struct TopVertex {
            MapPoint at;
            MapPoint offset;
            Rgba8 colour;
        };

        // Appends `line` as GL_LINES pairs cut wherever it crosses a tile edge or a tile's NW-SE diagonal, so
        // that each piece lies on one flat triangle of the ground.
        void appendLine(const MapLine& line, std::vector<double>& cuts, std::vector<TopVertex>& out) {
            cuts.assign({0.0, 1.0});
            const auto cut = [&cuts](std::int32_t from, std::int32_t to) {
                const auto [low, high] = std::minmax(from, to);
                const double first = std::floor(static_cast<double>(low) / kMapPointsPerTile) + 1.0;
                for (double edge = first * kMapPointsPerTile; edge < high; edge += kMapPointsPerTile) {
                    cuts.push_back((edge - from) / (to - from));
                }
            };
            cut(line.from.x, line.to.x);
            cut(line.from.y, line.to.y);
            cut(line.from.x - line.from.y, line.to.x - line.to.y);
            std::ranges::sort(cuts);
            const auto pointAt = [&line](double t) {
                return MapPoint{
                    line.from.x + static_cast<std::int32_t>(std::lround(t * (line.to.x - line.from.x))),
                    line.from.y + static_cast<std::int32_t>(std::lround(t * (line.to.y - line.from.y)))};
            };
            MapPoint previous = line.from;
            for (std::size_t i = 1; i < cuts.size(); ++i) {
                const MapPoint next = pointAt(cuts[i]);
                if (next == previous) {
                    continue;
                }
                out.push_back({previous, {}, line.colour});
                out.push_back({next, {}, line.colour});
                previous = next;
            }
        }

        // Appends the frame as triangles, one trapezoid to a side with mitred corners. The north and east
        // sides lie wholly above the tile's NW-SE diagonal and the other two below it, so each trapezoid is
        // on one flat triangle of the ground.
        void appendFrame(const MapFrame& frame, std::vector<TopVertex>& out) {
            const auto ring = [&frame](std::int32_t inset) {
                const std::int32_t x0 = frame.x * kMapPointsPerTile + inset;
                const std::int32_t y0 = frame.y * kMapPointsPerTile + inset;
                const std::int32_t x1 = (frame.x + 1) * kMapPointsPerTile - inset;
                const std::int32_t y1 = (frame.y + 1) * kMapPointsPerTile - inset;
                return std::array<MapPoint, 4>{{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}};
            };
            const std::array<MapPoint, 4> outer = ring(frame.inset);
            const std::array<MapPoint, 4> inner = ring(frame.inset + frame.width);
            for (std::size_t side = 0; side < 4; ++side) {
                const std::size_t next = (side + 1) % 4;
                for (const MapPoint& point :
                     {outer[side], outer[next], inner[next], outer[side], inner[next], inner[side]}) {
                    out.push_back({point, {}, frame.colour});
                }
            }
        }

        void appendMark(const MapMark& mark, std::vector<TopVertex>& out) {
            const std::int32_t low = -(mark.size / 2);
            const std::int32_t high = low + mark.size;
            const MapPoint corners[6] = {{low, low}, {high, low},  {high, high},
                                         {low, low}, {high, high}, {low, high}};
            for (const MapPoint& corner : corners) {
                out.push_back({mark.at, corner, mark.colour});
            }
        }

        std::string preamble() {
            return "#version 460 core\nconst float kTileTexels = " + std::to_string(kTileTexels) +
                   ".0;\nconst float kTexelsPerHeight = " + std::to_string(kLiftTexelsPerHeightNum) +
                   ".0 / " + std::to_string(kLiftTexelsPerHeightDen) +
                   ".0;\nconst int kPointsPerTile = " + std::to_string(kMapPointsPerTile) + ";\n";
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

        GlProgram topProgram;
        GlVertexArray topArray;
        GlBuffer topVertices; // the lines' vertices, then the triangles of the frames and marks
        GLsizei lineVertices = 0;
        GLsizei triangleVertices = 0;
        GLint topOrigin = -1;
        GLint topTexelScale = -1;
        GLint topViewportSize = -1;
        std::vector<TopVertex> staging; // kept for its allocation
        std::vector<double> cuts;       // likewise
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

        impl->topProgram = linkProgram("map draw lines", {head.c_str(), kTopVertex},
                                       {head.c_str(), kFieldFragment}, result.error);
        if (impl->topProgram.get() == 0) {
            return result;
        }
        impl->topOrigin = glGetUniformLocation(impl->topProgram.get(), "uOrigin");
        impl->topTexelScale = glGetUniformLocation(impl->topProgram.get(), "uTexelScale");
        impl->topViewportSize = glGetUniformLocation(impl->topProgram.get(), "uViewportSize");
        GLuint buffer = 0;
        glCreateBuffers(1, &buffer);
        impl->topVertices.reset(buffer);
        glCreateVertexArrays(1, &vertexArray);
        impl->topArray.reset(vertexArray);
        glVertexArrayVertexBuffer(vertexArray, 0, buffer, 0, sizeof(TopVertex));
        glVertexArrayAttribIFormat(vertexArray, 0, 2, GL_INT, offsetof(TopVertex, at));
        glVertexArrayAttribIFormat(vertexArray, 1, 2, GL_INT, offsetof(TopVertex, offset));
        glVertexArrayAttribFormat(vertexArray, 2, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(TopVertex, colour));
        for (GLuint attribute = 0; attribute < 3; ++attribute) {
            glEnableVertexArrayAttrib(vertexArray, attribute);
            glVertexArrayAttribBinding(vertexArray, attribute, 0);
        }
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
        impl.staging.clear();
        for (const MapLine& line : list.lines) {
            appendLine(line, impl.cuts, impl.staging);
        }
        impl.lineVertices = static_cast<GLsizei>(impl.staging.size());
        for (const MapFrame& frame : list.frames) {
            appendFrame(frame, impl.staging);
        }
        for (const MapMark& mark : list.marks) {
            appendMark(mark, impl.staging);
        }
        impl.triangleVertices = static_cast<GLsizei>(impl.staging.size()) - impl.lineVertices;
        if (!impl.staging.empty()) {
            glNamedBufferData(impl.topVertices.get(),
                              static_cast<GLsizeiptr>(impl.staging.size() * sizeof(TopVertex)),
                              impl.staging.data(), GL_DYNAMIC_DRAW);
        }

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

    void MapDrawRenderer::drawTop(const TerrainCamera& camera, Viewport viewport,
                                  std::uint32_t heightsTexture) const {
        const Impl& impl = *m_impl;
        if (heightsTexture == 0 || impl.lineVertices + impl.triangleVertices == 0) {
            return;
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const GLuint program = impl.topProgram.get();
        glProgramUniform2f(program, impl.topOrigin, origin.x, origin.y);
        glProgramUniform1f(program, impl.topTexelScale, camera.texelScale());
        glProgramUniform2f(program, impl.topViewportSize, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindTextureUnit(0, heightsTexture);
        glUseProgram(program);
        glBindVertexArray(impl.topArray.get());
        glDrawArrays(GL_LINES, 0, impl.lineVertices);
        glDrawArrays(GL_TRIANGLES, impl.lineVertices, impl.triangleVertices);
        glBindVertexArray(0);
        glUseProgram(0);
        glDisable(GL_BLEND);
    }

}
