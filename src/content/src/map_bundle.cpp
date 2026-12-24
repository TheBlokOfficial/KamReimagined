#include <kr/content/map_bundle.hpp>
#include <kr/content/map_files.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/mission_script.hpp>

#include <algorithm>
#include <array>
#include <exception>
#include <format>
#include <fstream>
#include <system_error>
#include <utility>

namespace kr::content {

    namespace {

        namespace fs = std::filesystem;

        constexpr std::size_t kLanguageLetters = 3;
        constexpr std::size_t kMaxKeyBytes = 200;
        constexpr std::size_t kMiB = 1024U * 1024U;

        struct KindInfo {
            const char* extension;
            std::size_t maxBytes;
        };

        // By MapFileKind.
        constexpr std::array<KindInfo, 6> kKinds{{{".krmap", kKrMapMaxJsonBytes},
                                                  {".krlayers", kKrMapMaxLayerBytes},
                                                  {".map", 8 * kMiB},
                                                  {".dat", 4 * kMiB},
                                                  {".txt", 1 * kMiB},
                                                  {".libx", 4 * kMiB}}};

        const KindInfo& info(MapFileKind kind) {
            return kKinds[static_cast<std::size_t>(kind)];
        }

        fs::path utf8Path(std::string_view name) {
            return fs::path(std::u8string(name.begin(), name.end()));
        }

        bool isLanguage(std::string_view text) {
            return text.size() == kLanguageLetters &&
                   std::ranges::all_of(text, [](char c) { return c >= 'a' && c <= 'z'; });
        }

        std::optional<std::vector<std::byte>> readFile(const fs::path& path, std::size_t maxBytes) {
            std::error_code error;
            const std::uintmax_t size = fs::file_size(path, error);
            if (error || size > maxBytes) {
                return std::nullopt;
            }
            std::vector<std::byte> bytes(static_cast<std::size_t>(size));
            std::ifstream stream(path, std::ios::binary);
            stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            if (!stream || static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
                return std::nullopt;
            }
            return bytes;
        }

        bool writeFile(const fs::path& path, std::span<const std::byte> bytes) {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            stream.write(reinterpret_cast<const char*>(bytes.data()),
                         static_cast<std::streamsize>(bytes.size()));
            stream.close();
            return !stream.fail();
        }

        // The entry mapContentHash() reads for the map of the folder `folder`, named `name`.
        MapEntry entryOf(const fs::path& folder, const std::string& name, bool ownFormat) {
            MapEntry entry;
            entry.name = name;
            entry.mapPath = folder / utf8Path(name + (ownFormat ? ".krmap" : ".map"));
            return entry;
        }

        std::optional<std::uint32_t> hashOf(const fs::path& folder, const std::string& name, bool ownFormat) {
            return mapContentHash(entryOf(folder, name, ownFormat));
        }

        bool holds(const MapBundle& bundle, MapFileKind kind) {
            return std::ranges::any_of(bundle,
                                       [kind](const MapBundleFile& file) { return file.kind == kind; });
        }

        bool readsAsMap(const fs::path& folder, const std::string& name, bool ownFormat,
                        const KrMapRules& rules) {
            if (ownFormat) {
                return readKrMap(folder / utf8Path(name + ".krmap"), rules).ok();
            }
            return data::readMission(folder / utf8Path(name + ".dat")).ok() &&
                   data::readMap(folder / utf8Path(name + ".map")).ok();
        }

        // Moves `target` to the first free <target>.old, .old2, ...
        bool moveAside(const fs::path& target) {
            std::error_code error;
            for (int number = 1; number < 100; ++number) {
                fs::path aside = target;
                aside += number == 1 ? std::string(".old") : ".old" + std::to_string(number);
                if (!fs::exists(aside, error) && !error) {
                    fs::rename(target, aside, error);
                    return !error;
                }
            }
            return false;
        }

        MapInstallResult install(const MapBundle& bundle, const fs::path& downloadsDir, std::string_view key,
                                 std::uint32_t hash, const KrMapRules& rules) {
            // A leading dot would name the staging folder or a hidden one.
            if (key.size() > kMaxKeyBytes || !isValidSaveName(key) || key.front() == '.') {
                return {.error = MapInstallError::BadName};
            }
            const std::string name = downloadedMapName(key, hash);
            const bool ownFormat = holds(bundle, MapFileKind::KrMap);
            const fs::path target = downloadsDir / utf8Path(name);
            std::error_code error;
            if (fs::is_directory(target, error) && hashOf(target, name, ownFormat) == hash &&
                readsAsMap(target, name, ownFormat, rules)) {
                return {.folder = name};
            }

            // Whatever an interrupted installation left is removed here.
            const fs::path incoming = downloadsDir / ".incoming";
            fs::remove_all(incoming, error);
            const fs::path staging = incoming / utf8Path(name);
            fs::create_directories(staging, error);
            if (error) {
                return {.error = MapInstallError::WriteFailed};
            }
            MapInstallError failure = MapInstallError::None;
            for (const MapBundleFile& file : bundle) {
                const std::string language = file.kind == MapFileKind::Libx ? "." + file.language : "";
                if (!writeFile(staging / utf8Path(name + language + info(file.kind).extension), file.bytes)) {
                    failure = MapInstallError::WriteFailed;
                    break;
                }
            }
            if (failure == MapInstallError::None && hashOf(staging, name, ownFormat) != hash) {
                failure = MapInstallError::HashMismatch;
            }
            if (failure == MapInstallError::None && !readsAsMap(staging, name, ownFormat, rules)) {
                failure = MapInstallError::BadMap;
            }
            if (failure == MapInstallError::None) {
                if (fs::exists(target, error) && !moveAside(target)) {
                    failure = MapInstallError::WriteFailed;
                } else {
                    fs::rename(staging, target, error);
                    if (error) {
                        failure = MapInstallError::WriteFailed;
                    }
                }
            }
            fs::remove_all(incoming, error);
            if (failure != MapInstallError::None) {
                return {.error = failure};
            }
            return {.folder = name};
        }

    }

    std::optional<std::vector<std::byte>> packMapBundle(const MapEntry& map) {
        const fs::path folder = map.mapPath.parent_path();
        const auto sibling = [&](const std::string& extension) { return folder / (map.name + extension); };
        struct Source {
            MapFileKind kind;
            std::string language;
            fs::path path;
        };
        std::vector<Source> sources;
        std::error_code error;
        if (isKrMapPath(map.mapPath)) {
            sources.push_back({MapFileKind::KrMap, {}, sibling(".krmap")});
            sources.push_back({MapFileKind::KrLayers, {}, krMapLayerPath(sibling(".krmap"))});
        } else {
            sources.push_back({MapFileKind::Map, {}, sibling(".map")});
            sources.push_back({MapFileKind::Dat, {}, sibling(".dat")});
            if (fs::is_regular_file(sibling(".txt"), error)) {
                sources.push_back({MapFileKind::Txt, {}, sibling(".txt")});
            }
            const std::u8string prefix = utf8Path(map.name).u8string() + u8".";
            std::vector<std::string> languages;
            for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
                // <name>.<code>.libx
                const std::u8string file = it->path().filename().u8string();
                if (file.size() != prefix.size() + kLanguageLetters + 5 || !file.starts_with(prefix) ||
                    !file.ends_with(u8".libx")) {
                    continue;
                }
                const std::u8string code = file.substr(prefix.size(), kLanguageLetters);
                if (const std::string language(code.begin(), code.end()); isLanguage(language)) {
                    languages.push_back(language);
                }
            }
            std::ranges::sort(languages);
            for (const std::string& language : languages) {
                sources.push_back({MapFileKind::Libx, language, sibling("." + language + ".libx")});
            }
        }
        if (sources.size() > kMaxMapBundleFiles) {
            return std::nullopt;
        }
        core::BinaryWriter writer;
        writer.writeU8(static_cast<std::uint8_t>(sources.size()));
        std::size_t total = 0;
        for (const Source& source : sources) {
            const auto bytes = readFile(source.path, info(source.kind).maxBytes);
            if (!bytes) {
                return std::nullopt;
            }
            total += bytes->size();
            if (total > kMaxMapBundleBytes) {
                return std::nullopt;
            }
            writer.writeU8(static_cast<std::uint8_t>(source.kind));
            for (std::size_t i = 0; i < kLanguageLetters; ++i) {
                writer.writeU8(i < source.language.size() ? static_cast<std::uint8_t>(source.language[i])
                                                          : 0);
            }
            writer.writeBytes(*bytes);
        }
        std::vector<std::byte> raw = writer.takeBuffer();
        if (raw.size() > kMaxMapBundleBytes) {
            return std::nullopt;
        }
        return raw;
    }

    std::optional<MapBundle> unpackMapBundle(std::span<const std::byte> raw) {
        if (raw.size() > kMaxMapBundleBytes) {
            return std::nullopt;
        }
        core::BinaryReader reader(raw);
        const std::uint8_t count = reader.readU8();
        if (!reader.ok() || count > kMaxMapBundleFiles) {
            return std::nullopt;
        }
        MapBundle bundle;
        for (std::uint8_t i = 0; i < count; ++i) {
            const std::uint8_t kind = reader.readU8();
            std::string language;
            for (std::size_t letter = 0; letter < kLanguageLetters; ++letter) {
                language.push_back(static_cast<char>(reader.readU8()));
            }
            const std::span<const std::byte> bytes = reader.readBytes();
            if (!reader.ok() || kind >= kKinds.size() || bytes.size() > kKinds[kind].maxBytes) {
                return std::nullopt;
            }
            const auto fileKind = static_cast<MapFileKind>(kind);
            if (fileKind == MapFileKind::Libx) {
                if (!isLanguage(language)) {
                    return std::nullopt;
                }
            } else {
                if (language != std::string(kLanguageLetters, '\0')) {
                    return std::nullopt;
                }
                language.clear();
            }
            if (std::ranges::any_of(bundle, [&](const MapBundleFile& file) {
                    return file.kind == fileKind && file.language == language;
                })) {
                return std::nullopt;
            }
            bundle.push_back({fileKind, std::move(language), {bytes.begin(), bytes.end()}});
        }
        if (reader.remaining() != 0) {
            return std::nullopt;
        }
        const bool own =
            holds(bundle, MapFileKind::KrMap) && holds(bundle, MapFileKind::KrLayers) && bundle.size() == 2;
        const bool remake = holds(bundle, MapFileKind::Map) && holds(bundle, MapFileKind::Dat) &&
                            !holds(bundle, MapFileKind::KrMap) && !holds(bundle, MapFileKind::KrLayers);
        if (!own && !remake) {
            return std::nullopt;
        }
        return bundle;
    }

    std::string downloadedMapName(std::string_view key, std::uint32_t hash) {
        return std::format("{}_{:08X}", key, hash);
    }

    MapInstallResult installMapBundle(const MapBundle& bundle, const fs::path& downloadsDir,
                                      std::string_view key, std::uint32_t hash, const KrMapRules& rules) {
        // A name that is not UTF-8 throws from the path conversions.
        try {
            return install(bundle, downloadsDir, key, hash, rules);
        } catch (const std::exception&) {
            return {.error = MapInstallError::WriteFailed};
        }
    }

}
