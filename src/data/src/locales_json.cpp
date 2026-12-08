#include <kr/data/json_fields.hpp>
#include <kr/data/locales_json.hpp>

#include <utility>

namespace kr::data {

    namespace {

        namespace jf = data::json_fields;

        bool isCode(std::string_view code) {
            return code.size() == 3 && std::ranges::all_of(code, [](char c) { return c >= 'a' && c <= 'z'; });
        }

        bool readStringAllowEmpty(const JsonValue& object, std::string_view key, std::string& out,
                                  JsonError& error) {
            JsonValue value;
            if (!jf::requireMember(object, key, value, error)) {
                return false;
            }
            if (const auto text = value.asString()) {
                out = std::string(*text);
                return true;
            }
            error = value.error(jf::inQuotes(key) + " must be a string");
            return false;
        }

        bool readLocale(const JsonValue& value, LocaleInfo& locale, JsonError& error) {
            std::string_view code;
            JsonValue member;
            if (!jf::expectObject(value, "a locale", error) ||
                !jf::checkKeys(value,
                               {"code", "title", "codepage", "needsFullFonts", "flagSpriteId", "fallbackCode",
                                "translatorCredit"},
                               error) ||
                !jf::readStringMember(value, "code", code, error) ||
                !readStringAllowEmpty(value, "title", locale.title, error) ||
                !jf::readIntegerMember(value, "codepage", locale.codepage, error) ||
                !jf::requireMember(value, "needsFullFonts", member, error) ||
                !jf::readBool(member, "'needsFullFonts'", locale.needsFullFonts, error) ||
                !jf::readIntegerMember(value, "flagSpriteId", locale.flagSpriteId, error) ||
                !readStringAllowEmpty(value, "fallbackCode", locale.fallbackCode, error) ||
                !readStringAllowEmpty(value, "translatorCredit", locale.translatorCredit, error)) {
                return false;
            }
            if (!isCode(code) || (!locale.fallbackCode.empty() && !isCode(locale.fallbackCode))) {
                error = value.error("a locale code must be three lower-case letters");
                return false;
            }
            locale.code = std::string(code);
            return true;
        }

    }

    std::string writeLocalesJson(const LocaleList& list) {
        JsonWriter writer;
        writer.beginObject();
        writer.addInt("format", kLocalesJsonFormat);
        writer.beginArray("locales");
        for (const LocaleInfo& locale : list.locales) {
            writer.beginObject();
            writer.addString("code", locale.code);
            writer.addString("title", locale.title);
            writer.addInt("codepage", locale.codepage);
            writer.addBool("needsFullFonts", locale.needsFullFonts);
            writer.addInt("flagSpriteId", locale.flagSpriteId);
            writer.addString("fallbackCode", locale.fallbackCode);
            writer.addString("translatorCredit", locale.translatorCredit);
            writer.endObject();
        }
        writer.endArray();
        writer.endObject();
        return writer.finish();
    }

    LocalesJsonResult parseLocalesJson(std::string_view json) {
        LocalesJsonResult result;
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            result.error = parsed.error;
            return result;
        }
        const JsonValue root = parsed.document.root();
        std::uint32_t format = 0;
        JsonValue locales;
        std::vector<JsonValue> elements;
        if (!jf::expectObject(root, "the locale list", result.error) ||
            !jf::checkKeys(root, {"format", "locales"}, result.error) ||
            !jf::readIntegerMember(root, "format", format, result.error, kLocalesJsonFormat,
                                   kLocalesJsonFormat) ||
            !jf::requireMember(root, "locales", locales, result.error) ||
            !jf::readArray(locales, "'locales'", elements, result.error)) {
            return result;
        }
        for (const JsonValue& element : elements) {
            LocaleInfo locale;
            if (!readLocale(element, locale, result.error)) {
                return result;
            }
            if (result.list.find(locale.code) != nullptr) {
                result.error = element.error("a locale code is listed twice");
                return result;
            }
            result.list.locales.push_back(std::move(locale));
        }
        return result;
    }

    LocalesJsonResult readLocalesJson(const std::filesystem::path& path) {
        LocalesJsonResult result;
        if (const auto text = readTextFile(path)) {
            result = parseLocalesJson(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
