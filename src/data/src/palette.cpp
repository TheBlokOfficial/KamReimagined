#include <kr/data/palette.hpp>

#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        PaletteResult fail(PaletteError error, std::string message) {
            PaletteResult result;
            result.error = error;
            result.message = std::move(message);
            return result;
        }

    }

    std::string_view toString(PaletteError error) noexcept {
        switch (error) {
        case PaletteError::None:
            return "no error";
        case PaletteError::CannotReadFile:
            return "cannot read file";
        case PaletteError::TooShort:
            return "palette file too short";
        }
        return "unknown error";
    }

    PaletteResult parsePalette(std::span<const std::byte> fileBytes) {
        if (fileBytes.size() < kPaletteOffset + kPaletteBytes) {
            return fail(PaletteError::TooShort,
                        std::to_string(fileBytes.size()) + " bytes, at least 816 needed");
        }
        PaletteResult result;
        const auto triplets = fileBytes.subspan(kPaletteOffset, kPaletteBytes);
        for (std::size_t i = 0; i < kPaletteColorCount; ++i) {
            result.colors[i] = Rgb8{std::to_integer<std::uint8_t>(triplets[i * 3]),
                                    std::to_integer<std::uint8_t>(triplets[i * 3 + 1]),
                                    std::to_integer<std::uint8_t>(triplets[i * 3 + 2])};
        }
        return result;
    }

    PaletteResult readPalette(const std::filesystem::path& path) {
        const auto failure = [&] {
            return fail(PaletteError::CannotReadFile, "cannot read " + path.string());
        };

        std::error_code ec;
        const std::uintmax_t size = std::filesystem::file_size(path, ec);
        if (ec || size > kPaletteMaxFileBytes) {
            return failure();
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return failure();
        }
        std::vector<std::byte> bytes(static_cast<std::size_t>(size));
        stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
            return failure();
        }
        return parsePalette(bytes);
    }

}
