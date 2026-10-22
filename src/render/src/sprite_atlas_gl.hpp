#pragma once

#include "gl_handles.hpp"

#include <kr/data/rxx_file.hpp>
#include <kr/render/sprite_renderer.hpp>

#include <vector>

namespace kr::render {

    // The atlas pages of `layout` as GL textures: RGBA8 sprite pixels and R8 team masks (0 where a sprite has
    // none), both texture arrays of the same layout. `sprites` is indexed like `layout.entries`.
    struct SpriteAtlasTextures {
        GlTexture atlas;
        GlTexture masks;
    };

    [[nodiscard]] SpriteAtlasTextures uploadSpritePages(const std::vector<const data::RxxSprite*>& sprites,
                                                        const SpriteAtlasLayout& layout);

}
