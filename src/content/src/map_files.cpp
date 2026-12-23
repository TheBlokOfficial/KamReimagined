#include <kr/content/kr_map.hpp>
#include <kr/content/map_files.hpp>
#include <kr/data/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <system_error>
#include <vector>

namespace kr::content {

    namespace {

        namespace fs = std::filesystem;

        constexpr std::string_view kForbiddenChars = "\\/:*?\"<>|";
        // In UTF-8; its second byte alone is part of many other letters.
        constexpr std::string_view kDegreeSign = "\xC2\xB0";
        constexpr std::string_view kAutosaveStem = "autosave";
        constexpr std::array<std::string_view, 4> kDeviceNames = {"con", "prn", "aux", "nul"};

        [[nodiscard]] std::string lower(std::string_view text) {
            std::string result(text);
            std::ranges::transform(result, result.begin(),
                                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return result;
        }

        [[nodiscard]] bool isDeviceName(const std::string& stem) {
            if (std::ranges::find(kDeviceNames, stem) != kDeviceNames.end()) {
                return true;
            }
            return stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) &&
                   stem[3] >= '1' && stem[3] <= '9';
        }

        [[nodiscard]] bool isAutosaveStem(const std::string& stem) {
            if (!stem.starts_with(kAutosaveStem)) {
                return false;
            }
            const std::string_view rest = std::string_view(stem).substr(kAutosaveStem.size());
            return rest.empty() || (rest.size() == 2 && std::isdigit(static_cast<unsigned char>(rest[0])) &&
                                    std::isdigit(static_cast<unsigned char>(rest[1])));
        }

        fs::path utf8Path(std::string_view name) {
            return fs::path(std::u8string(name.begin(), name.end()));
        }

        std::string utf8(const fs::path& path) {
            const std::u8string text = path.u8string();
            return {text.begin(), text.end()};
        }

        // The files of `folder` named `name`.<anything>, `first` before the others.
        std::vector<fs::path> filesNamed(const fs::path& folder, const std::string& name,
                                         const fs::path& first, const MapDisk& disk, std::error_code& error) {
            const std::string prefix = lower(name) + ".";
            std::vector<fs::path> files{first};
            for (fs::directory_iterator it{folder, error}, end; !error && it != end; it.increment(error)) {
                std::error_code ignored;
                const fs::path& path = it->path();
                if (it->is_regular_file(ignored) && !disk.isLink(path) &&
                    path.filename() != first.filename() && lower(utf8(path.filename())).starts_with(prefix)) {
                    files.push_back(path);
                }
            }
            return files;
        }

        MapFileResult failed(std::string reason) {
            return {.status = MapFileResult::Status::Failed, .reason = std::move(reason)};
        }

        // `json` with the text of texts/title replaced by `name`, which needs no escaping as a valid save
        // name. The rest stays byte for byte. Unchanged when the map stores no title.
        std::string withTitle(std::string json, std::string_view name) {
            const data::JsonParseResult parsed = data::parseJson(json);
            if (!parsed.ok()) {
                return json;
            }
            const auto title = parsed.document.root().find("texts").find("title").asString();
            if (!title || title->empty()) {
                return json;
            }
            constexpr std::string_view kKey = "\"title\"";
            const std::size_t texts = json.find("\"texts\"");
            const std::size_t key = texts == std::string::npos ? texts : json.find(kKey, texts);
            if (key == std::string::npos) {
                return json;
            }
            const std::size_t open = json.find('"', json.find(':', key + kKey.size()));
            if (open == std::string::npos) {
                return json;
            }
            std::size_t close = open + 1;
            while (close < json.size() && json[close] != '"') {
                close += json[close] == '\\' ? 2 : 1;
            }
            if (close >= json.size()) {
                return json;
            }
            json.replace(open + 1, close - open - 1, name);
            return json;
        }

    }

    bool isValidSaveName(std::string_view name) noexcept {
        if (name.empty() || name.front() == ' ' || name.back() == ' ' || name.back() == '.') {
            return false;
        }
        const bool badChar = std::ranges::any_of(name, [](char c) {
            const auto byte = static_cast<unsigned char>(c);
            return byte < 0x20 || byte == 0x7F || kForbiddenChars.find(c) != std::string_view::npos;
        });
        if (badChar || name.find(kDegreeSign) != std::string_view::npos) {
            return false;
        }
        // Windows reserves the device name before the first dot too ("con.krsave" is the console).
        const std::string stem = lower(name.substr(0, name.find('.')));
        return !isDeviceName(stem) && !isAutosaveStem(lower(name));
    }

    bool isMapNameTaken(std::string_view name, std::span<const fs::path> mapDirs) {
        return std::ranges::any_of(mapDirs, [name](const fs::path& dir) {
            std::error_code ignored;
            return fs::exists(dir / utf8Path(name), ignored);
        });
    }

    bool isOwnMap(const fs::path& mapPath, std::span<const fs::path> mapDirs, const MapDisk& disk) {
        const fs::path folder = mapPath.parent_path();
        const std::string name = utf8(mapPath.stem());
        if (!isKrMapPath(mapPath) || name.empty() || name == "." || name == ".." ||
            utf8(folder.filename()) != name) {
            return false;
        }
        // Compared after ".." is resolved, so that no path leads out of a maps folder.
        const fs::path root = folder.lexically_normal().parent_path();
        const bool inside = std::ranges::any_of(mapDirs, [&root](const fs::path& dir) {
            return !dir.empty() && (dir / "").lexically_normal().parent_path() == root;
        });
        std::error_code error;
        if (!inside || !fs::is_directory(folder, error) || disk.isLink(folder) ||
            !fs::is_regular_file(mapPath, error) || disk.isLink(mapPath)) {
            return false;
        }
        return !fs::exists(folder / utf8Path(name + ".map"), error) &&
               !fs::exists(folder / utf8Path(name + ".dat"), error);
    }

    MapFileResult renameMap(const fs::path& mapPath, std::string_view newName,
                            std::span<const fs::path> mapDirs, const MapDisk& disk) {
        using Status = MapFileResult::Status;
        if (!isOwnMap(mapPath, mapDirs, disk)) {
            return {.status = Status::NotOwnMap};
        }
        if (!isValidSaveName(newName)) {
            return {.status = Status::BadName};
        }
        if (isMapNameTaken(newName, mapDirs)) {
            return {.status = Status::NameTaken};
        }
        const fs::path folder = mapPath.parent_path();
        const std::string name = utf8(mapPath.stem());
        const fs::path target = folder.parent_path() / utf8Path(newName);

        std::error_code error;
        const std::vector<fs::path> files = filesNamed(folder, name, mapPath, disk, error);
        if (error) {
            return failed("cannot read the folder");
        }
        if (!fs::create_directory(target, error)) {
            return failed("cannot create the folder");
        }
        // Everything removed here was made by this call.
        const auto undo = [&target](std::string reason) {
            std::error_code ignored;
            fs::remove_all(target, ignored);
            return failed(std::move(reason));
        };
        const auto renamed = [&](const fs::path& file) {
            return target / utf8Path(std::string(newName) + utf8(file.filename()).substr(name.size()));
        };
        for (std::size_t i = 1; i < files.size(); ++i) {
            if (!fs::copy_file(files[i], renamed(files[i]), error)) {
                return undo("cannot copy " + utf8(files[i].filename()));
            }
        }
        // Written last: a folder is listed once it has its .krmap.
        const auto json = data::readTextFile(mapPath);
        if (!json || !data::writeTextFileAtomic(renamed(mapPath), withTitle(*json, newName))) {
            return undo("cannot write the map file");
        }
        if (!fs::remove(mapPath, error)) {
            return undo("cannot remove the old map file");
        }
        // The map lives under its new name from here on; what cannot be moved stays in the old folder.
        for (std::size_t i = 1; i < files.size(); ++i) {
            fs::remove(files[i], error);
        }
        std::vector<fs::path> others;
        for (fs::directory_iterator it{folder, error}, end; !error && it != end; it.increment(error)) {
            others.push_back(it->path());
        }
        for (const fs::path& other : others) {
            fs::rename(other, target / other.filename(), error);
        }
        fs::remove(folder, error); // only while empty
        return {};
    }

    MapFileResult deleteMap(const fs::path& mapPath, std::span<const fs::path> mapDirs, const MapDisk& disk) {
        if (!isOwnMap(mapPath, mapDirs, disk)) {
            return {.status = MapFileResult::Status::NotOwnMap};
        }
        const fs::path folder = mapPath.parent_path();
        std::error_code error;
        const std::vector<fs::path> files = filesNamed(folder, utf8(mapPath.stem()), mapPath, disk, error);
        if (error) {
            return failed("cannot read the folder");
        }
        for (const fs::path& file : files) {
            if (!disk.discard(file)) {
                return failed("cannot delete " + utf8(file.filename()));
            }
        }
        fs::remove(folder, error); // only while empty
        return {};
    }

}
