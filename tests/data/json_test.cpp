#include <kr/data/json.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstdint>
#include <limits>
#include <string>
#include <utility>

using Catch::Matchers::ContainsSubstring;
using kr::data::JsonType;
using kr::data::parseJson;

TEST_CASE("parseJson reports syntax errors with line and column", "[data][json]") {
    const auto result = parseJson("{\n  \"a\": 1,\n  \"b\": ]\n}");
    REQUIRE_FALSE(result.ok());
    CHECK(result.error.line == 3);
    CHECK(result.error.column == 8);
    CHECK_FALSE(result.error.message.empty());
    CHECK_FALSE(result.document.root().valid());
    CHECK_THAT(result.error.toString(), ContainsSubstring("3:8: "));

    const auto empty = parseJson("");
    CHECK_FALSE(empty.ok());
    CHECK(empty.error.line == 1);
}

TEST_CASE("parseJson counts columns in code points", "[data][json]") {
    // "zażółć" has 6 code points but 10 bytes; the error is the 1 that follows the string without a comma.
    const auto result = parseJson("[\"za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87\" 1]");
    REQUIRE_FALSE(result.ok());
    CHECK(result.error.line == 1);
    CHECK(result.error.column == 11);
}

TEST_CASE("parseJson is strict unless extensions are asked for", "[data][json]") {
    const char* withComment = "[1, // one\n 2]";
    const char* trailingComma = "[1, 2,]";
    CHECK_FALSE(parseJson(withComment).ok());
    CHECK_FALSE(parseJson(trailingComma).ok());
    CHECK(parseJson(withComment, {.allowComments = true}).ok());
    CHECK(parseJson(trailingComma, {.allowTrailingCommas = true}).ok());
    CHECK(parseJson("\xEF\xBB\xBF{}").ok()); // UTF-8 byte order mark
    // The byte order mark does not count as a column.
    const auto afterMark = parseJson("\xEF\xBB\xBF[1, x]");
    CHECK(afterMark.error.line == 1);
    CHECK(afterMark.error.column == 5);
}

TEST_CASE("Json numbers are exact integers or raw text, never double", "[data][json]") {
    const auto result =
        parseJson("[9223372036854775807, -9223372036854775808, 18446744073709551615, 1.25, -3e2, 7, -0]");
    REQUIRE(result.ok());
    const auto numbers = result.document.root().elements();
    REQUIRE(numbers.size() == 7);

    CHECK(numbers[0].asInt64() == std::numeric_limits<std::int64_t>::max());
    CHECK(numbers[1].asInt64() == std::numeric_limits<std::int64_t>::min());
    CHECK_FALSE(numbers[1].asUint64());
    CHECK_FALSE(numbers[2].asInt64());
    CHECK(numbers[2].asUint64() == std::numeric_limits<std::uint64_t>::max());

    CHECK(numbers[3].type() == JsonType::Number);
    CHECK_FALSE(numbers[3].asInt64());
    CHECK(numbers[3].numberText() == "1.25");
    CHECK_FALSE(numbers[4].asInt64());
    CHECK(numbers[4].numberText() == "-3e2");

    CHECK(numbers[5].asInt64() == 7);
    CHECK(numbers[5].asUint64() == 7U);
    CHECK(numbers[6].asInt64() == 0);
}

TEST_CASE("JsonValue gives typed access and reports missing values", "[data][json]") {
    const auto result = parseJson(R"({"name": "tk\"Grass\"", "flag": true, "nothing": null, "list": [1, 2],
                                     "nested": {"x": 1}, "name": "second"})");
    REQUIRE(result.ok());
    const auto root = result.document.root();
    CHECK(root.isObject());
    CHECK(root.size() == 6);
    CHECK(root.find("name").asString() == "tk\"Grass\""); // first of duplicate keys
    CHECK(root.find("flag").asBool() == true);
    CHECK(root.find("nothing").valid());
    CHECK(root.find("nothing").type() == JsonType::Null);
    CHECK(root.find("list").isArray());
    CHECK(root.find("list").size() == 2);
    CHECK(root.find("nested").find("x").asInt64() == 1);

    const auto missing = root.find("absent");
    CHECK_FALSE(missing.valid());
    CHECK_FALSE(missing.asBool());
    CHECK_FALSE(missing.asInt64());
    CHECK(missing.elements().empty());
    CHECK_FALSE(missing.find("x").valid());
    CHECK_FALSE(root.find("flag").asString());
    CHECK_FALSE(root.find("name").asInt64());

    const auto members = root.members();
    REQUIRE(members.size() == 6);
    CHECK(members[1].key == "flag");
    CHECK(members[5].key == "name");
}

TEST_CASE("JsonValue errors point at the value", "[data][json]") {
    const auto result =
        parseJson("{\n  \"kinds\": [\n    {\"name\": \"tkGrass\", \"flag\": true, \"n\": 12},\n"
                  "    {}\n  ]\n}");
    REQUIRE(result.ok());
    const auto kinds = result.document.root().find("kinds").elements();
    REQUIRE(kinds.size() == 2);

    const auto name = kinds[0].find("name").error("unknown kind");
    CHECK(name.message == "unknown kind");
    CHECK(name.line == 3);
    CHECK(name.column == 14); // the opening quote of "tkGrass"
    CHECK(kinds[0].find("n").position().column == 44);
    // Values without their own text position fall back to their key, objects to their first key.
    CHECK(kinds[0].find("flag").position().column == 25);
    CHECK(kinds[0].position().line == 3);
    CHECK(kinds[0].position().column == 6);
    // An empty object has nothing of its own; it falls back to its array.
    CHECK(kinds[1].position().line == 3);
}

TEST_CASE("JsonDocument handles stay valid after the document moves", "[data][json]") {
    auto result = parseJson(R"({"a": [1, 2, 3]})");
    REQUIRE(result.ok());
    const auto list = result.document.root().find("a");
    kr::data::JsonDocument moved = std::move(result.document);
    CHECK(list.elements().at(2).asInt64() == 3);
    CHECK(moved.root().find("a").size() == 3);
}

TEST_CASE("parseJson survives deep nesting and still locates errors in it", "[data][json]") {
    constexpr std::size_t kDepth = 200000;
    const std::string deep = std::string(kDepth, '[') + "1" + std::string(kDepth, ']');
    const auto result = parseJson(deep);
    if (result.ok()) {
        // Error positions walk to the first scalar; that must not recurse once per level.
        CHECK(result.document.root().error("x").line == 1);
    }
    CHECK_FALSE(parseJson(std::string(kDepth, '[')).ok());
}

TEST_CASE("JsonWriter puts a compact container on one line and the rest one member a line", "[data][json]") {
    using kr::data::JsonLayout;
    kr::data::JsonWriter writer;
    writer.beginObject({}, JsonLayout::Compact); // the root stays pretty
    writer.addString("name", "a\nb");
    writer.beginArray("size");
    writer.addInt({}, 1);
    writer.addInt({}, 2);
    writer.endArray();
    writer.beginArray("list");
    writer.beginObject({}, JsonLayout::Compact);
    writer.addBool("on", true);
    writer.beginArray("tile", JsonLayout::Compact);
    writer.addInt({}, 3);
    writer.addInt({}, 4);
    writer.endArray();
    writer.endObject();
    writer.endArray();
    writer.endObject();
    CHECK(writer.finish() == "{\n"
                             "    \"name\": \"a\\nb\",\n"
                             "    \"size\": [\n"
                             "        1,\n"
                             "        2\n"
                             "    ],\n"
                             "    \"list\": [\n"
                             "        {\"on\":true,\"tile\":[3,4]}\n"
                             "    ]\n"
                             "}\n");
}

TEST_CASE("readJsonFile reports a missing file", "[data][json]") {
    const auto result = kr::data::readJsonFile("this/file/does/not/exist.json");
    CHECK_FALSE(result.ok());
    CHECK(result.error.line == 0);
    CHECK_THAT(result.error.toString(), ContainsSubstring("exist.json: cannot read"));
}
