#include <kr/data/ai_tactics.hpp>
#include <kr/data/json_fields.hpp>

#include <string_view>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        AiTacticsResult failure(JsonError error) {
            AiTacticsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    AiTacticsResult parseAiTactics(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        AiTacticsResult result;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root, {"comment", "leashBeyondRadius"}, error) ||
            !readIntegerMember(root, "leashBeyondRadius", result.tactics.leashBeyondRadius, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    AiTacticsResult readAiTactics(const std::filesystem::path& path) {
        AiTacticsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseAiTactics(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
