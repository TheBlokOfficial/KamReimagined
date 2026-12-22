#pragma once

#include <filesystem>

namespace kr::render {

    // Writes the `width` x `height` pixels at the bottom left of the current context's back buffer to `file`
    // as an opaque PNG, so it is called after a frame is drawn and before it is presented. Needs the GL
    // context. False when a size is not positive or the file cannot be written.
    [[nodiscard]] bool writeScreenshot(const std::filesystem::path& file, int width, int height);

}
