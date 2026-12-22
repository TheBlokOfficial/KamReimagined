#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// yyjson stays an implementation detail of kr_data (ADR-0005); the handles below only carry its pointers.
struct yyjson_val;

namespace kr::data {

    // Read-only JSON over yyjson (ADR-0005). Errors are values, never exceptions, and always carry the
    // line and column, because the files are edited by hand. Numbers never pass through double: every number
    // keeps its source text; asInt64/asUint64 parse that text exactly and numberText hands it out for
    // fixed-point parsing.

    // 1-based; the column counts UTF-8 code points from the start of the line.
    struct JsonPosition {
        std::size_t line = 0;
        std::size_t column = 0;
    };

    struct JsonError {
        std::string message;    // empty = no error
        std::size_t line = 0;   // 1-based; 0 = the error has no position (e.g. the file could not be read)
        std::size_t column = 0; // 1-based, in code points
        std::string file;       // set by the functions that read files

        [[nodiscard]] bool empty() const noexcept { return message.empty(); }

        // "file:line:column: message", leaving out the parts that are not set.
        [[nodiscard]] std::string toString() const;
    };

    enum class JsonType : std::uint8_t { Null, Bool, Number, String, Array, Object };

    namespace detail {
        struct JsonSource;
    }

    struct JsonMember;

    // Handle to a value inside a JsonDocument; valid only while that document lives. A default-constructed
    // handle (or the result of a failed lookup) is "missing": valid() is false and every accessor reports
    // nothing.
    class JsonValue {
    public:
        JsonValue() = default;

        [[nodiscard]] bool valid() const noexcept { return m_value != nullptr; }
        [[nodiscard]] JsonType type() const noexcept; // Null for a missing value

        [[nodiscard]] bool isObject() const noexcept { return valid() && type() == JsonType::Object; }
        [[nodiscard]] bool isArray() const noexcept { return valid() && type() == JsonType::Array; }

        [[nodiscard]] std::optional<bool> asBool() const noexcept;
        [[nodiscard]] std::optional<std::string_view> asString() const noexcept;

        // Integer that the number's text spells exactly ("12", "-3"); nullopt for fractions, exponents,
        // values outside the type's range and non-numbers.
        [[nodiscard]] std::optional<std::int64_t> asInt64() const noexcept;
        [[nodiscard]] std::optional<std::uint64_t> asUint64() const noexcept;

        // Source text of a number exactly as written (e.g. "1.25", "-3e2"); nullopt for non-numbers.
        [[nodiscard]] std::optional<std::string_view> numberText() const noexcept;

        // Number of array elements or object members; 0 for anything else.
        [[nodiscard]] std::size_t size() const noexcept;

        // Array elements in order; empty for non-arrays.
        [[nodiscard]] std::vector<JsonValue> elements() const;

        // Object members in source order (duplicate keys are kept); empty for non-objects.
        [[nodiscard]] std::vector<JsonMember> members() const;

        // First member with this key; missing when there is none or this is not an object.
        [[nodiscard]] JsonValue find(std::string_view key) const noexcept;

        // Where the value is in the source text. Strings and numbers point at themselves; yyjson keeps no
        // position for other values, so objects and arrays point at their first key or element, and the
        // rest at their key (object members) or their container.
        [[nodiscard]] JsonPosition position() const noexcept;

        // Error located at this value.
        [[nodiscard]] JsonError error(std::string message) const;

    private:
        friend class JsonDocument;
        friend class JsonWriter;

        JsonValue(const detail::JsonSource* source, yyjson_val* value, std::size_t fallbackOffset) noexcept;

        [[nodiscard]] std::size_t offset() const noexcept;

        const detail::JsonSource* m_source = nullptr;
        yyjson_val* m_value = nullptr;
        std::size_t m_fallbackOffset = 0; // source offset used when the value has no text position itself
    };

    struct JsonMember {
        std::string_view key;
        JsonValue value;
    };

    // Strict JSON by default (ADR-0005); the extensions have to be asked for. A UTF-8 byte order mark is
    // always skipped.
    struct JsonReadOptions {
        bool allowComments = false;
        bool allowTrailingCommas = false;
    };

    class JsonDocument {
    public:
        JsonDocument();
        ~JsonDocument();
        JsonDocument(JsonDocument&&) noexcept;
        JsonDocument& operator=(JsonDocument&&) noexcept;
        JsonDocument(const JsonDocument&) = delete;
        JsonDocument& operator=(const JsonDocument&) = delete;

        // Missing for an empty (default-constructed or failed) document.
        [[nodiscard]] JsonValue root() const noexcept;

    private:
        friend struct JsonParser;

        std::unique_ptr<detail::JsonSource> m_source; // heap-allocated so handles survive moving the document
    };

    struct JsonParseResult {
        JsonDocument document; // empty unless ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] JsonParseResult parseJson(std::string_view text, JsonReadOptions options = {});

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] JsonParseResult readJsonFile(const std::filesystem::path& path,
                                               JsonReadOptions options = {});

    // Whole file as bytes; nullopt when it cannot be opened. Shared by the readers of JSON data files.
    [[nodiscard]] std::optional<std::string> readTextFile(const std::filesystem::path& path);

    // How a container is written: Pretty puts each member on a line of its own, Compact writes the container
    // and everything in it on one line without spaces.
    enum class JsonLayout : std::uint8_t { Pretty, Compact };

    // Minimal JSON writer over yyjson's mutable document, for fixed-schema files (settings, maps). Nesting
    // follows begin/end calls; inside an array the key argument is ignored. Output is pretty-printed unless
    // a container asks to be compact.
    class JsonWriter {
    public:
        JsonWriter();
        ~JsonWriter();
        JsonWriter(const JsonWriter&) = delete;
        JsonWriter& operator=(const JsonWriter&) = delete;

        // The first call opens the root, which is always pretty.
        void beginObject(std::string_view key = {}, JsonLayout layout = JsonLayout::Pretty);
        void endObject();
        void beginArray(std::string_view key, JsonLayout layout = JsonLayout::Pretty);
        void endArray();
        void addInt(std::string_view key, std::int64_t value);
        void addBool(std::string_view key, bool value);
        void addString(std::string_view key, std::string_view value);
        // Copies into the open object every member of `previous` whose key it does not have yet and that is
        // not listed in `omitted` (keys the writer's owner knows and left out on purpose). Does nothing
        // when `previous` is not an object.
        void keepUnknown(const JsonValue& previous, std::initializer_list<std::string_view> omitted = {});

        // Text of the finished document (all containers closed); empty when nothing was written.
        [[nodiscard]] std::string finish() const;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };

    // Writes `text` to `path` through a sibling temp file and a rename, so a crash never leaves a half
    // file. False when it fails.
    [[nodiscard]] bool writeTextFileAtomic(const std::filesystem::path& path, std::string_view text);

}
