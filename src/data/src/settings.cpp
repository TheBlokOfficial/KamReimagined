#include <kr/data/settings.hpp>

#include <algorithm>
#include <string_view>
#include <system_error>

namespace kr::data {

    namespace {

        constexpr std::string_view kWindowedName = "windowed";
        constexpr std::string_view kBorderlessName = "borderless";

        // A key of the wrong type counts as missing.
        void readInt(const JsonValue& object, std::string_view key, int minimum, int maximum, int& target) {
            if (const auto value = object.find(key).asInt64()) {
                target = static_cast<int>(std::clamp<std::int64_t>(*value, minimum, maximum));
            }
        }

        void readBool(const JsonValue& object, std::string_view key, bool& target) {
            if (const auto value = object.find(key).asBool()) {
                target = *value;
            }
        }

        void quarantine(const std::filesystem::path& path) {
            std::filesystem::path bad = path;
            bad += ".bad";
            std::error_code ignored;
            std::filesystem::rename(path, bad, ignored); // replaces an older .bad
        }

    }

    Settings readSettings(const std::filesystem::path& path, JsonError* error) {
        Settings settings;
        const auto text = readTextFile(path);
        if (!text) {
            return settings; // first run
        }
        const JsonParseResult parsed = parseJson(*text);
        JsonError problem = parsed.error;
        if (parsed.ok() && !parsed.document.root().isObject()) {
            problem.message = "the root is not an object";
        }
        if (!problem.empty()) {
            problem.file = path.string();
            quarantine(path);
            if (error != nullptr) {
                *error = problem;
            }
            return settings;
        }

        const JsonValue root = parsed.document.root();
        const JsonValue display = root.find("display");
        readInt(display, "windowWidth", kMinWindowWidth, kMaxWindowSize, settings.display.windowWidth);
        readInt(display, "windowHeight", kMinWindowHeight, kMaxWindowSize, settings.display.windowHeight);
        if (display.find("windowX").asInt64() && display.find("windowY").asInt64()) {
            settings.display.windowPositioned = true;
            readInt(display, "windowX", -kMaxWindowSize, kMaxWindowSize, settings.display.windowX);
            readInt(display, "windowY", -kMaxWindowSize, kMaxWindowSize, settings.display.windowY);
        }
        readBool(display, "windowMaximized", settings.display.windowMaximized);
        if (const auto mode = display.find("windowMode").asString()) {
            settings.display.windowMode =
                *mode == kBorderlessName ? WindowMode::BorderlessFullscreen : WindowMode::Windowed;
        }
        readBool(display, "vsync", settings.display.vsync);
        // An unknown scale is a damaged file, not a wish to clamp: back to the default. The first version
        // saved 1, 2 or 3 (whole factors): 1 is x1, the larger ones asked for "bigger", which is Auto now.
        // Percent values (0, 100, 150 of the second version, and the 25-steps up to 200) are read as they
        // are.
        if (const auto scale = display.find("uiScale").asInt64()) {
            const bool percent = *scale >= kUiScale100 && *scale <= kUiScaleMax && *scale % kUiScaleStep == 0;
            settings.display.uiScale = percent       ? static_cast<int>(*scale)
                                       : *scale == 1 ? kUiScale100
                                                     : kUiScaleAuto;
        }
        readBool(display, "loadFullFonts", settings.display.loadFullFonts);

        readInt(root.find("input"), "scrollSpeed", 0, kMaxScrollSpeed, settings.input.scrollSpeed);
        const JsonValue gameplay = root.find("gameplay");
        readBool(gameplay, "autosave", settings.gameplay.autosave);

        const JsonValue audio = root.find("audio");
        readInt(audio, "sfxVolume", 0, kMaxVolume, settings.audio.sfxVolume);
        readInt(audio, "musicVolume", 0, kMaxVolume, settings.audio.musicVolume);
        readBool(audio, "musicEnabled", settings.audio.musicEnabled);
        readBool(audio, "shuffle", settings.audio.shuffle);

        const JsonValue editor = root.find("editor");
        readBool(editor, "layersOpen", settings.editor.layersOpen);
        for (const JsonValue& value : editor.find("layers").elements()) {
            if (const auto id = value.asString()) {
                settings.editor.layers.emplace_back(*id);
            }
        }

        if (const auto language = root.find("language").asString()) {
            settings.language = std::string(*language);
        }

        settings.developerMode = root.find("developerMode").asBool();

        const JsonValue menu = root.find("menu");
        readInt(menu, "mapRadio", 0, static_cast<int>(kMapRadioCount) - 1, settings.menu.mapRadio);
        const auto maps = menu.find("mapPerRadio").elements();
        for (std::size_t i = 0; i < std::min(maps.size(), kMapRadioCount); ++i) {
            if (const auto name = maps[i].asString()) {
                settings.menu.mapPerRadio[i] = std::string(*name);
            }
        }
        if (const auto name = menu.find("lastSave").asString()) {
            settings.menu.lastSave = std::string(*name);
        }
        if (const auto name = menu.find("lastCampaign").asString()) {
            settings.menu.lastCampaign = std::string(*name);
        }
        const auto readText = [&](const char* key, std::string& target) {
            if (const auto value = menu.find(key).asString()) {
                target = std::string(*value);
            }
        };
        readText("playerName", settings.menu.playerName);
        readText("serverName", settings.menu.serverName);
        readText("serverPort", settings.menu.serverPort);
        readText("findAddress", settings.menu.findAddress);
        readText("findPort", settings.menu.findPort);
        readText("findRoom", settings.menu.findRoom);
        readText("lastPassword", settings.menu.lastPassword);
        readInt(menu, "editorKind", 0, 1, settings.menu.editorKind);
        readInt(menu, "editorWidth", 32, 256, settings.menu.editorWidth);
        readInt(menu, "editorHeight", 32, 256, settings.menu.editorHeight);
        const auto editorMaps = menu.find("editorMaps").elements();
        for (std::size_t i = 0; i < std::min(editorMaps.size(), kEditorMapKindCount); ++i) {
            if (const auto name = editorMaps[i].asString()) {
                settings.menu.editorMaps[i] = std::string(*name);
            }
        }
        for (const JsonValue& value : menu.find("favouriteMaps").elements()) {
            if (const auto name = value.asString()) {
                settings.menu.favouriteMaps.emplace_back(*name);
            }
        }
        return settings;
    }

    bool writeSettings(const std::filesystem::path& path, const Settings& settings) {
        // Keys this build does not know may be another build's or the player's own, so they are carried
        // over. A missing or unreadable file has none.
        const auto text = readTextFile(path);
        const JsonParseResult previous = parseJson(text ? *text : std::string{});
        const JsonValue old = previous.document.root();
        JsonWriter writer;
        writer.beginObject();
        writer.addString("language", settings.language);
        if (settings.developerMode) {
            writer.addBool("developerMode", *settings.developerMode);
        }
        writer.beginObject("display");
        writer.addInt("windowWidth", settings.display.windowWidth);
        writer.addInt("windowHeight", settings.display.windowHeight);
        if (settings.display.windowPositioned) {
            writer.addInt("windowX", settings.display.windowX);
            writer.addInt("windowY", settings.display.windowY);
        }
        writer.addBool("windowMaximized", settings.display.windowMaximized);
        writer.addString("windowMode", settings.display.windowMode == WindowMode::BorderlessFullscreen
                                           ? kBorderlessName
                                           : kWindowedName);
        writer.addBool("vsync", settings.display.vsync);
        writer.addInt("uiScale", settings.display.uiScale);
        writer.addBool("loadFullFonts", settings.display.loadFullFonts);
        writer.keepUnknown(old.find("display"), {"windowX", "windowY"});
        writer.endObject();
        writer.beginObject("input");
        writer.addInt("scrollSpeed", settings.input.scrollSpeed);
        writer.keepUnknown(old.find("input"));
        writer.endObject();
        writer.beginObject("gameplay");
        writer.addBool("autosave", settings.gameplay.autosave);
        writer.keepUnknown(old.find("gameplay"));
        writer.endObject();
        writer.beginObject("audio");
        writer.addInt("sfxVolume", settings.audio.sfxVolume);
        writer.addInt("musicVolume", settings.audio.musicVolume);
        writer.addBool("musicEnabled", settings.audio.musicEnabled);
        writer.addBool("shuffle", settings.audio.shuffle);
        writer.keepUnknown(old.find("audio"));
        writer.endObject();
        writer.beginObject("editor");
        writer.addBool("layersOpen", settings.editor.layersOpen);
        writer.beginArray("layers");
        for (const std::string& id : settings.editor.layers) {
            writer.addString({}, id);
        }
        writer.endArray();
        writer.keepUnknown(old.find("editor"));
        writer.endObject();
        writer.beginObject("menu");
        writer.addInt("mapRadio", settings.menu.mapRadio);
        writer.beginArray("mapPerRadio");
        for (const std::string& name : settings.menu.mapPerRadio) {
            writer.addString({}, name);
        }
        writer.endArray();
        writer.addString("lastSave", settings.menu.lastSave);
        writer.addString("lastCampaign", settings.menu.lastCampaign);
        writer.addString("playerName", settings.menu.playerName);
        writer.addString("serverName", settings.menu.serverName);
        writer.addString("serverPort", settings.menu.serverPort);
        writer.addString("findAddress", settings.menu.findAddress);
        writer.addString("findPort", settings.menu.findPort);
        writer.addString("findRoom", settings.menu.findRoom);
        writer.addString("lastPassword", settings.menu.lastPassword);
        writer.addInt("editorKind", settings.menu.editorKind);
        writer.addInt("editorWidth", settings.menu.editorWidth);
        writer.addInt("editorHeight", settings.menu.editorHeight);
        writer.beginArray("editorMaps");
        for (const std::string& name : settings.menu.editorMaps) {
            writer.addString({}, name);
        }
        writer.endArray();
        writer.beginArray("favouriteMaps");
        for (const std::string& name : settings.menu.favouriteMaps) {
            writer.addString({}, name);
        }
        writer.endArray();
        writer.keepUnknown(old.find("menu"));
        writer.endObject();
        writer.keepUnknown(old, {"developerMode"});
        writer.endObject();
        return writeTextFileAtomic(path, writer.finish());
    }

}
