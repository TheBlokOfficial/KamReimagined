#include <kr/platform/gl.hpp>
#include <kr/render/screenshot.hpp>

#include <stb_image_write.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <vector>

namespace kr::render {

    bool writeScreenshot(const std::filesystem::path& file, int width, int height) {
        if (width <= 0 || height <= 0) {
            return false;
        }
        const int stride = width * 3; // RGB: the frame's alpha is blending leftover, not transparency
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(stride) * static_cast<std::size_t>(height));
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

        // Opened here rather than by stb, which takes a narrow path that cannot hold every file name.
        std::ofstream out(file, std::ios::binary);
        const auto append = [](void* context, void* data, int size) {
            static_cast<std::ofstream*>(context)->write(static_cast<const char*>(data), size);
        };
        // GL's rows go bottom up: starting at the last one with a negative stride writes them top down.
        const std::uint8_t* top = pixels.data() + pixels.size() - static_cast<std::size_t>(stride);
        const bool encoded = stbi_write_png_to_func(append, &out, width, height, 3, top, -stride) != 0;
        out.close();
        return encoded && !out.fail();
    }

}
