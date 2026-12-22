#include <kr/data/json.hpp>

#include <yyjson.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace kr::data {

    namespace detail {

        // The document reads in situ from its own padded copy of the text, so every string and number points
        // into `buffer` and its offset there is its offset in the source. `text` stays untouched for
        // line/column lookups, because in-situ parsing rewrites escapes and terminators inside `buffer`.
        struct JsonSource {
            std::string text;
            std::string buffer;
            yyjson_doc* document = nullptr;

            JsonSource() = default;
            JsonSource(const JsonSource&) = delete;
            JsonSource& operator=(const JsonSource&) = delete;
            ~JsonSource() { yyjson_doc_free(document); }

            [[nodiscard]] std::size_t offsetOf(const char* pointer) const noexcept {
                return static_cast<std::size_t>(pointer - buffer.data());
            }

            [[nodiscard]] JsonPosition position(std::size_t offset) const noexcept {
                JsonPosition result{1, 1};
                const std::size_t end = offset < text.size() ? offset : text.size();
                // A byte order mark is not a column.
                const std::size_t begin = text.starts_with("\xEF\xBB\xBF") ? 3 : 0;
                for (std::size_t i = begin; i < end; ++i) {
                    const auto byte = static_cast<unsigned char>(text[i]);
                    if (byte == '\n') {
                        ++result.line;
                        result.column = 1;
                    } else if ((byte & 0xC0U) !=
                               0x80U) { // UTF-8 continuation bytes do not start a code point
                        ++result.column;
                    }
                }
                return result;
            }
        };

    }

    namespace {

        // Offset of the first character the value owns in the source, if yyjson kept one.
        // Descends by a loop, not recursion: the reader is iterative, so a deeply nested file must not
        // overflow the stack here.
        std::optional<std::size_t> ownOffset(const detail::JsonSource& source, yyjson_val* value) noexcept {
            while (value != nullptr) {
                switch (yyjson_get_type(value)) {
                case YYJSON_TYPE_STR:
                    return source.offsetOf(yyjson_get_str(value)) - 1; // the opening quote
                case YYJSON_TYPE_RAW:
                    return source.offsetOf(yyjson_get_raw(value));
                case YYJSON_TYPE_OBJ: {
                    yyjson_obj_iter iterator = yyjson_obj_iter_with(value);
                    value = yyjson_obj_iter_next(&iterator);
                    break;
                }
                case YYJSON_TYPE_ARR:
                    value = yyjson_arr_get_first(value);
                    break;
                default:
                    return std::nullopt;
                }
            }
            return std::nullopt;
        }

        template <typename T> std::optional<T> parseExactInteger(std::string_view text) noexcept {
            T value{};
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (error != std::errc{} || end != text.data() + text.size()) {
                return std::nullopt;
            }
            return value;
        }

    }

    std::string JsonError::toString() const {
        std::string result;
        if (!file.empty()) {
            result += file + ":";
        }
        if (line != 0) {
            result += std::to_string(line) + ":" + std::to_string(column) + ":";
        }
        if (!result.empty()) {
            result += " ";
        }
        return result + message;
    }

    JsonValue::JsonValue(const detail::JsonSource* source, yyjson_val* value,
                         std::size_t fallbackOffset) noexcept
        : m_source(source), m_value(value), m_fallbackOffset(fallbackOffset) {
    }

    JsonType JsonValue::type() const noexcept {
        switch (yyjson_get_type(m_value)) {
        case YYJSON_TYPE_BOOL:
            return JsonType::Bool;
        case YYJSON_TYPE_RAW:
        case YYJSON_TYPE_NUM:
            return JsonType::Number;
        case YYJSON_TYPE_STR:
            return JsonType::String;
        case YYJSON_TYPE_ARR:
            return JsonType::Array;
        case YYJSON_TYPE_OBJ:
            return JsonType::Object;
        default:
            return JsonType::Null;
        }
    }

    std::optional<bool> JsonValue::asBool() const noexcept {
        if (!yyjson_is_bool(m_value)) {
            return std::nullopt;
        }
        return yyjson_get_bool(m_value);
    }

    std::optional<std::string_view> JsonValue::asString() const noexcept {
        if (!yyjson_is_str(m_value)) {
            return std::nullopt;
        }
        return std::string_view(yyjson_get_str(m_value), yyjson_get_len(m_value));
    }

    std::optional<std::string_view> JsonValue::numberText() const noexcept {
        // Every number is read as raw text (YYJSON_READ_NUMBER_AS_RAW), so yyjson never converts to double.
        if (!yyjson_is_raw(m_value)) {
            return std::nullopt;
        }
        return std::string_view(yyjson_get_raw(m_value), yyjson_get_len(m_value));
    }

    std::optional<std::int64_t> JsonValue::asInt64() const noexcept {
        const auto text = numberText();
        return text ? parseExactInteger<std::int64_t>(*text) : std::nullopt;
    }

    std::optional<std::uint64_t> JsonValue::asUint64() const noexcept {
        const auto text = numberText();
        return text ? parseExactInteger<std::uint64_t>(*text) : std::nullopt;
    }

    std::size_t JsonValue::size() const noexcept {
        if (yyjson_is_arr(m_value)) {
            return yyjson_arr_size(m_value);
        }
        if (yyjson_is_obj(m_value)) {
            return yyjson_obj_size(m_value);
        }
        return 0;
    }

    std::vector<JsonValue> JsonValue::elements() const {
        std::vector<JsonValue> result;
        if (!yyjson_is_arr(m_value)) {
            return result;
        }
        result.reserve(yyjson_arr_size(m_value));
        const std::size_t containerOffset = offset();
        yyjson_arr_iter iterator = yyjson_arr_iter_with(m_value);
        while (yyjson_val* element = yyjson_arr_iter_next(&iterator)) {
            result.push_back(JsonValue(m_source, element, containerOffset));
        }
        return result;
    }

    std::vector<JsonMember> JsonValue::members() const {
        std::vector<JsonMember> result;
        if (!yyjson_is_obj(m_value)) {
            return result;
        }
        result.reserve(yyjson_obj_size(m_value));
        yyjson_obj_iter iterator = yyjson_obj_iter_with(m_value);
        while (yyjson_val* key = yyjson_obj_iter_next(&iterator)) {
            const std::string_view name(yyjson_get_str(key), yyjson_get_len(key));
            const std::size_t keyOffset = ownOffset(*m_source, key).value_or(m_fallbackOffset);
            result.push_back({name, JsonValue(m_source, yyjson_obj_iter_get_val(key), keyOffset)});
        }
        return result;
    }

    JsonValue JsonValue::find(std::string_view key) const noexcept {
        if (!yyjson_is_obj(m_value)) {
            return {};
        }
        yyjson_obj_iter iterator = yyjson_obj_iter_with(m_value);
        while (yyjson_val* candidate = yyjson_obj_iter_next(&iterator)) {
            if (std::string_view(yyjson_get_str(candidate), yyjson_get_len(candidate)) == key) {
                const std::size_t keyOffset = ownOffset(*m_source, candidate).value_or(m_fallbackOffset);
                return JsonValue(m_source, yyjson_obj_iter_get_val(candidate), keyOffset);
            }
        }
        return {};
    }

    std::size_t JsonValue::offset() const noexcept {
        if (m_source == nullptr || m_value == nullptr) {
            return m_fallbackOffset;
        }
        return ownOffset(*m_source, m_value).value_or(m_fallbackOffset);
    }

    JsonPosition JsonValue::position() const noexcept {
        if (m_source == nullptr) {
            return {};
        }
        return m_source->position(offset());
    }

    JsonError JsonValue::error(std::string message) const {
        const JsonPosition where = position();
        return JsonError{std::move(message), where.line, where.column, {}};
    }

    JsonDocument::JsonDocument() = default;
    JsonDocument::~JsonDocument() = default;
    JsonDocument::JsonDocument(JsonDocument&&) noexcept = default;
    JsonDocument& JsonDocument::operator=(JsonDocument&&) noexcept = default;

    JsonValue JsonDocument::root() const noexcept {
        if (!m_source || m_source->document == nullptr) {
            return {};
        }
        return JsonValue(m_source.get(), yyjson_doc_get_root(m_source->document), 0);
    }

    struct JsonParser {
        static JsonParseResult parse(std::string_view text, JsonReadOptions options) {
            auto source = std::make_unique<detail::JsonSource>();
            source->text = std::string(text);
            source->buffer.reserve(text.size() + YYJSON_PADDING_SIZE);
            source->buffer.assign(text);
            source->buffer.append(YYJSON_PADDING_SIZE, '\0');

            yyjson_read_flag flags = YYJSON_READ_INSITU | YYJSON_READ_NUMBER_AS_RAW | YYJSON_READ_ALLOW_BOM;
            if (options.allowComments) {
                flags |= YYJSON_READ_ALLOW_COMMENTS;
            }
            if (options.allowTrailingCommas) {
                flags |= YYJSON_READ_ALLOW_TRAILING_COMMAS;
            }

            JsonParseResult result;
            yyjson_read_err readError{};
            source->document =
                yyjson_read_opts(source->buffer.data(), text.size(), flags, nullptr, &readError);
            if (source->document == nullptr) {
                const JsonPosition where = source->position(readError.pos);
                result.error = JsonError{
                    readError.msg != nullptr ? readError.msg : "invalid JSON", where.line, where.column, {}};
                return result;
            }
            result.document.m_source = std::move(source);
            return result;
        }
    };

    JsonParseResult parseJson(std::string_view text, JsonReadOptions options) {
        return JsonParser::parse(text, options);
    }

    std::optional<std::string> readTextFile(const std::filesystem::path& path) {
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return std::nullopt;
        }
        return std::string{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    struct JsonWriter::Impl {
        yyjson_mut_doc* document = yyjson_mut_doc_new(nullptr);
        struct Open {
            yyjson_mut_val* value = nullptr;
            std::string key; // of a compact container, which joins its parent when it closes
            bool compact = false;
        };
        std::vector<Open> stack;

        ~Impl() { yyjson_mut_doc_free(document); }

        void add(std::string_view key, yyjson_mut_val* value) {
            if (stack.empty()) {
                yyjson_mut_doc_set_root(document, value);
            } else if (yyjson_mut_is_arr(stack.back().value)) {
                yyjson_mut_arr_append(stack.back().value, value);
            } else {
                yyjson_mut_obj_add(stack.back().value, yyjson_mut_strncpy(document, key.data(), key.size()),
                                   value);
            }
        }

        void begin(std::string_view key, yyjson_mut_val* container, JsonLayout layout) {
            const bool compact = layout == JsonLayout::Compact && !stack.empty();
            if (!compact) {
                add(key, container);
            }
            stack.push_back({container, compact ? std::string(key) : std::string(), compact});
        }

        void end() {
            if (stack.empty()) {
                return;
            }
            const Open closed = std::move(stack.back());
            stack.pop_back();
            if (!closed.compact) {
                return;
            }
            // yyjson pretty-prints a whole document or none of it; a raw value keeps its own text.
            std::size_t length = 0;
            char* text =
                yyjson_mut_val_write_opts(closed.value, YYJSON_WRITE_NOFLAG, nullptr, &length, nullptr);
            if (text != nullptr) {
                add(closed.key, yyjson_mut_rawncpy(document, text, length));
                std::free(text); // yyjson's default allocator is malloc
            }
        }
    };

    JsonWriter::JsonWriter() : m_impl(std::make_unique<Impl>()) {
    }
    JsonWriter::~JsonWriter() = default;

    void JsonWriter::beginObject(std::string_view key, JsonLayout layout) {
        m_impl->begin(key, yyjson_mut_obj(m_impl->document), layout);
    }

    void JsonWriter::beginArray(std::string_view key, JsonLayout layout) {
        m_impl->begin(key, yyjson_mut_arr(m_impl->document), layout);
    }

    void JsonWriter::endObject() {
        m_impl->end();
    }

    void JsonWriter::endArray() {
        endObject();
    }

    void JsonWriter::addInt(std::string_view key, std::int64_t value) {
        m_impl->add(key, yyjson_mut_sint(m_impl->document, value));
    }

    void JsonWriter::addBool(std::string_view key, bool value) {
        m_impl->add(key, yyjson_mut_bool(m_impl->document, value));
    }

    void JsonWriter::addString(std::string_view key, std::string_view value) {
        m_impl->add(key, yyjson_mut_strncpy(m_impl->document, value.data(), value.size()));
    }

    void JsonWriter::keepUnknown(const JsonValue& previous, std::initializer_list<std::string_view> omitted) {
        if (m_impl->stack.empty()) {
            return;
        }
        for (const JsonMember& member : previous.members()) {
            if (std::find(omitted.begin(), omitted.end(), member.key) != omitted.end() ||
                yyjson_mut_obj_getn(m_impl->stack.back().value, member.key.data(), member.key.size()) !=
                    nullptr) {
                continue;
            }
            m_impl->add(member.key, yyjson_val_mut_copy(m_impl->document, member.value.m_value));
        }
    }

    std::string JsonWriter::finish() const {
        if (yyjson_mut_doc_get_root(m_impl->document) == nullptr) {
            return {};
        }
        std::size_t length = 0;
        char* text = yyjson_mut_write_opts(m_impl->document, YYJSON_WRITE_PRETTY, nullptr, &length, nullptr);
        if (text == nullptr) {
            return {};
        }
        std::string result(text, length);
        std::free(text); // yyjson's default allocator is malloc
        return result + "\n";
    }

    bool writeTextFileAtomic(const std::filesystem::path& path, std::string_view text) {
        std::filesystem::path temp = path;
        temp += ".tmp";
        {
            std::ofstream stream(temp, std::ios::binary | std::ios::trunc);
            stream.write(text.data(), static_cast<std::streamsize>(text.size()));
            stream.flush();
            if (!stream) {
                return false;
            }
        }
        std::error_code error;
        std::filesystem::rename(temp, path, error); // replaces an existing file, also on Windows
        if (error) {
            std::filesystem::remove(temp, error);
            return false;
        }
        return true;
    }

    JsonParseResult readJsonFile(const std::filesystem::path& path, JsonReadOptions options) {
        JsonParseResult result;
        if (const auto text = readTextFile(path)) {
            result = parseJson(*text, options);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
