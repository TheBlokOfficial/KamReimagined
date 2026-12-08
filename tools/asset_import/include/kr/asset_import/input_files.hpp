#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kr::asset_import {

    // Size and hash of the importer's input files in the Remake install (ADR-0003 point 3, ADR-0035): a
    // different Remake version changes them, and the importer refuses it instead of building wrong packs.
    // The record lives in assets_src/import/input_files.json; the hash is FNV-1a 64 (core::StateHasher).

    // The files of the install the importer reads, relative to it with forward slashes, in a fixed order.
    // Folders it copies (speech, music, maps, campaigns) are not listed.
    [[nodiscard]] std::vector<std::string> listInputFiles(const std::filesystem::path& kamDir);

    // input_files.json text for the current state of the install. On failure `text` is empty and the
    // returned error names the file.
    [[nodiscard]] std::string recordInputFiles(const std::filesystem::path& kamDir, std::string& text);

    // Compares the install with a record: empty when every recorded file is present and equal, otherwise an
    // error naming the first file that is missing or differs.
    [[nodiscard]] std::string checkInputFiles(const std::filesystem::path& kamDir, std::string_view record);

}
