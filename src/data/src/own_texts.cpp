#include <kr/data/own_texts.hpp>

#include <charconv>
#include <set>
#include <utility>

namespace kr::data {

    namespace {

        OwnTextsResult failure(JsonError error) {
            OwnTextsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    OwnTextsResult parseOwnTexts(std::string_view json, const std::vector<std::string>& chain,
                                 std::uint32_t minId) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        if (!root.isObject()) {
            return failure(root.error("the file must be an object of texts"));
        }

        OwnTextsResult result;
        result.libraries.resize(chain.size());
        std::set<std::uint32_t> seen;
        for (const JsonMember& entry : root.members()) {
            std::uint32_t id = 0;
            const char* end = entry.key.data() + entry.key.size();
            const auto parsedId = std::from_chars(entry.key.data(), end, id);
            if (parsedId.ec != std::errc{} || parsedId.ptr != end || id < minId || id > TextLibrary::kMaxId) {
                return failure(entry.value.error("a text id must be a number from " + std::to_string(minId) +
                                                 " to " + std::to_string(TextLibrary::kMaxId)));
            }
            if (!seen.insert(id).second) {
                return failure(entry.value.error("a text id is repeated"));
            }
            if (!entry.value.isObject()) {
                return failure(entry.value.error("a text must be an object of language codes"));
            }
            for (const JsonMember& language : entry.value.members()) {
                const auto text = language.value.asString();
                if (!text) {
                    return failure(language.value.error("a text must be a string"));
                }
                for (std::size_t i = 0; i < chain.size(); ++i) {
                    if (chain[i] == language.key) {
                        if (result.libraries[i].find(id) != nullptr) {
                            return failure(language.value.error("a text is given twice for one language"));
                        }
                        result.libraries[i].set(id, std::string(*text));
                    }
                }
            }
        }
        return result;
    }

    OwnTextsResult readOwnTexts(const std::filesystem::path& path, const std::vector<std::string>& chain,
                                std::uint32_t minId) {
        OwnTextsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseOwnTexts(*text, chain, minId);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

    std::string writeOwnTexts(std::string_view code, const TextLibrary& library) {
        JsonWriter writer;
        writer.beginObject();
        for (std::uint32_t id = 0; id < library.idCount(); ++id) {
            if (const std::string* text = library.find(id)) {
                writer.beginObject(std::to_string(id));
                writer.addString(code, *text);
                writer.endObject();
            }
        }
        writer.endObject();
        return writer.finish();
    }

}
