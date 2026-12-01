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

    OwnTextsResult parseOwnTexts(std::string_view json, const std::vector<std::string>& chain) {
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
            if (parsedId.ec != std::errc{} || parsedId.ptr != end || id < kOwnTextBase ||
                id > TextLibrary::kMaxId) {
                return failure(entry.value.error("a text id must be a number from " +
                                                 std::to_string(kOwnTextBase) + " to " +
                                                 std::to_string(TextLibrary::kMaxId)));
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

    OwnTextsResult readOwnTexts(const std::filesystem::path& path, const std::vector<std::string>& chain) {
        OwnTextsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseOwnTexts(*text, chain);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
