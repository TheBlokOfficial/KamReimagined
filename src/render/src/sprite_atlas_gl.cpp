#include "sprite_atlas_gl.hpp"

#include <kr/platform/gl.hpp>

#include <algorithm>

namespace kr::render {

    namespace {

        GLuint createPages(GLenum format, std::int32_t pageSize, std::uint32_t pageCount) {
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &name);
            glTextureStorage3D(name, 1, format, pageSize, pageSize,
                               static_cast<GLsizei>(std::max(pageCount, 1U)));
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(name, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glClearTexImage(name, 0, format == GL_R8 ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            return name;
        }

    }

    SpriteAtlasTextures uploadSpritePages(const std::vector<const data::RxxSprite*>& sprites,
                                          const SpriteAtlasLayout& layout) {
        SpriteAtlasTextures textures;
        textures.atlas.reset(createPages(GL_RGBA8, layout.pageSize, layout.pageCount));
        textures.masks.reset(createPages(GL_R8, layout.pageSize, layout.pageCount));
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        for (std::size_t i = 0; i < layout.entries.size(); ++i) {
            const SpriteAtlasEntry& entry = layout.entries[i];
            if (entry.width == 0) {
                continue;
            }
            const data::RxxSprite& sprite = *sprites[i];
            glTextureSubImage3D(textures.atlas.get(), 0, entry.x, entry.y, entry.page, entry.width,
                                entry.height, 1, GL_RGBA, GL_UNSIGNED_BYTE, sprite.rgba.data());
            if (sprite.hasTeamMask && sprite.teamMask.size() == std::size_t{entry.width} * entry.height) {
                glTextureSubImage3D(textures.masks.get(), 0, entry.x, entry.y, entry.page, entry.width,
                                    entry.height, 1, GL_RED, GL_UNSIGNED_BYTE, sprite.teamMask.data());
            }
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        return textures;
    }

}
