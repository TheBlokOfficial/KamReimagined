#pragma once

// Field checks shared by the readers of JSON data files. Each returns false and fills `error` (located at
// the offending value) on failure, so a reader is a chain of `if (!read...) return failure;`.

#include <kr/data/json.hpp>
#include <kr/data/stats_slot.hpp>
#include <kr/data/unit_types.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace kr::data::json_fields {

    inline std::string inQuotes(std::string_view name) {
        return "'" + std::string(name) + "'";
    }

    inline bool expectObject(const JsonValue& value, std::string_view what, JsonError& error) {
        if (value.isObject()) {
            return true;
        }
        error = value.error(std::string(what) + " must be an object");
        return false;
    }

    // Our own data files reject unknown and repeated keys, so a misspelt or duplicated key is an error
    // instead of a silently ignored value.
    inline bool checkKeySpan(const JsonValue& object, std::span<const std::string_view> allowed,
                             JsonError& error) {
        const std::vector<JsonMember> members = object.members();
        for (std::size_t i = 0; i < members.size(); ++i) {
            const JsonMember& member = members[i];
            bool known = false;
            for (const std::string_view key : allowed) {
                known = known || member.key == key;
            }
            if (!known) {
                error = member.value.error("unknown key " + inQuotes(member.key));
                return false;
            }
            for (std::size_t j = 0; j < i; ++j) {
                if (members[j].key == member.key) {
                    error = member.value.error("duplicate key " + inQuotes(member.key));
                    return false;
                }
            }
        }
        return true;
    }

    inline bool checkKeys(const JsonValue& object, std::initializer_list<std::string_view> allowed,
                          JsonError& error) {
        return checkKeySpan(object, std::span<const std::string_view>(allowed.begin(), allowed.size()),
                            error);
    }

    inline bool requireMember(const JsonValue& object, std::string_view key, JsonValue& out,
                              JsonError& error) {
        out = object.find(key);
        if (out.valid()) {
            return true;
        }
        error = object.error("missing key " + inQuotes(key));
        return false;
    }

    inline bool readArray(const JsonValue& value, std::string_view what, std::vector<JsonValue>& out,
                          JsonError& error) {
        if (!value.isArray()) {
            error = value.error(std::string(what) + " must be an array");
            return false;
        }
        out = value.elements();
        return true;
    }

    inline bool readBool(const JsonValue& value, std::string_view what, bool& out, JsonError& error) {
        if (const auto flag = value.asBool()) {
            out = *flag;
            return true;
        }
        error = value.error(std::string(what) + " must be true or false");
        return false;
    }

    inline bool readString(const JsonValue& value, std::string_view what, std::string_view& out,
                           JsonError& error) {
        if (const auto text = value.asString(); text && !text->empty()) {
            out = *text;
            return true;
        }
        error = value.error(std::string(what) + " must be a non-empty string");
        return false;
    }

    // Integer that fits T and lies in [minimum, maximum].
    template <std::integral T>
        requires(!std::same_as<T, bool>)
    bool readInteger(const JsonValue& value, std::string_view what, T& out, JsonError& error,
                     T minimum = std::numeric_limits<T>::min(), T maximum = std::numeric_limits<T>::max()) {
        if constexpr (std::is_signed_v<T>) {
            if (const auto number = value.asInt64(); number && *number >= minimum && *number <= maximum) {
                out = static_cast<T>(*number);
                return true;
            }
        } else {
            if (const auto number = value.asUint64(); number && *number >= minimum && *number <= maximum) {
                out = static_cast<T>(*number);
                return true;
            }
        }
        error = value.error(std::string(what) + " must be an integer in " + std::to_string(minimum) + ".." +
                            std::to_string(maximum));
        return false;
    }

    template <std::integral T>
        requires(!std::same_as<T, bool>)
    bool readIntegerMember(const JsonValue& object, std::string_view key, T& out, JsonError& error,
                           T minimum = std::numeric_limits<T>::min(),
                           T maximum = std::numeric_limits<T>::max()) {
        JsonValue value;
        return requireMember(object, key, value, error) &&
               readInteger(value, inQuotes(key), out, error, minimum, maximum);
    }

    inline bool readStringMember(const JsonValue& object, std::string_view key, std::string_view& out,
                                 JsonError& error) {
        JsonValue value;
        return requireMember(object, key, value, error) && readString(value, inQuotes(key), out, error);
    }

    // Names of UnitGroupType, indexed by the enum value.
    inline constexpr std::array<std::string_view, kUnitGroupTypeCount> kGroupNames{"melee", "antiHorse",
                                                                                   "ranged", "mounted"};

    // A string naming one entry of `names`; the entry's index becomes the enum value.
    template <typename Enum, std::size_t N>
    bool readName(const JsonValue& value, std::string_view what, const std::array<std::string_view, N>& names,
                  Enum& out, JsonError& error) {
        std::string_view name;
        if (!readString(value, what, name, error)) {
            return false;
        }
        const auto found = std::ranges::find(names, name);
        if (found == names.end()) {
            error = value.error(std::string(what) + ": unknown name '" + std::string(name) + "'");
            return false;
        }
        out = static_cast<Enum>(found - names.begin());
        return true;
    }

    template <typename Enum, std::size_t N>
    bool readNameMember(const JsonValue& object, std::string_view key,
                        const std::array<std::string_view, N>& names, Enum& out, JsonError& error) {
        JsonValue value;
        return requireMember(object, key, value, error) && readName(value, inQuotes(key), names, out, error);
    }

    // Type keys are referenced from other data files and scripts, so they keep one portable shape:
    // [a-z][a-z0-9_]*.
    inline bool readKeyMember(const JsonValue& object, std::string_view key, std::string_view& out,
                              JsonError& error) {
        if (!readStringMember(object, key, out, error)) {
            return false;
        }
        const auto isLower = [](char c) { return c >= 'a' && c <= 'z'; };
        const auto isTail = [&](char c) { return isLower(c) || (c >= '0' && c <= '9') || c == '_'; };
        if (!isLower(out.front()) || !std::all_of(out.begin(), out.end(), isTail)) {
            error = object.find(key).error(inQuotes(key) + " must match [a-z][a-z0-9_]*");
            return false;
        }
        return true;
    }

    // An optional array of distinct keys of another file's entries (`keys` stays empty when the member is
    // absent); whether they exist is checked once both files are read.
    inline bool readKeyList(const JsonValue& object, std::string_view member, std::vector<std::string>& keys,
                            JsonError& error) {
        const JsonValue value = object.find(member);
        if (!value.valid()) {
            return true;
        }
        std::vector<JsonValue> elements;
        if (!readArray(value, inQuotes(member), elements, error)) {
            return false;
        }
        if (elements.empty()) {
            error = value.error(inQuotes(member) + " must not be empty");
            return false;
        }
        for (const JsonValue& element : elements) {
            std::string_view name;
            if (!readString(element, inQuotes(member), name, error)) {
                return false;
            }
            if (std::ranges::find(keys, name) != keys.end()) {
                error = element.error("'" + std::string(name) + "' is listed twice in " + inQuotes(member));
                return false;
            }
            keys.emplace_back(name);
        }
        return true;
    }

    // "statsSlot": [row, position], optional (the statistics page, see StatsSlot).
    inline bool readStatsSlot(const JsonValue& entry, std::optional<StatsSlot>& out, JsonError& error) {
        const JsonValue value = entry.find("statsSlot");
        if (!value.valid()) {
            return true;
        }
        std::vector<JsonValue> elements;
        StatsSlot slot;
        if (!readArray(value, "'statsSlot'", elements, error)) {
            return false;
        }
        if (elements.size() != 2) {
            error = value.error("'statsSlot' must be [row, position]");
            return false;
        }
        if (!readInteger(elements[0], "'statsSlot' row", slot.row, error) ||
            !readInteger(elements[1], "'statsSlot' position", slot.position, error)) {
            return false;
        }
        out = slot;
        return true;
    }
}
