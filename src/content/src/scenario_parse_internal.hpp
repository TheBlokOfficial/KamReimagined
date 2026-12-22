#pragma once

#include <kr/content/scenario_file.hpp>
#include <kr/data/json_fields.hpp>

#include <array>
#include <concepts>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Private to the scenario file parser: the parser class shared by scenario_parse*.cpp.
namespace kr::content::scenario_parse {

    using data::DepositResource;
    using data::JsonError;
    using data::JsonMember;
    using data::JsonParseResult;
    using data::JsonValue;
    using data::parseJson;
    using data::readTextFile;
    using data::UnitDirection;
    using namespace data::json_fields;

    inline constexpr std::array<std::string_view, 8> kFacingNames{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

    enum class IdKind : std::uint8_t { House, Unit, Group };

    inline std::string memberPath(const std::string& base, std::string_view key) {
        return base.empty() ? std::string(key) : base + "." + std::string(key);
    }

    inline std::string indexPath(const std::string& base, std::size_t index) {
        return base + "[" + std::to_string(index) + "]";
    }

    // One parse of one document; every method returns false with m_error set.
    class Parser {
    public:
        explicit Parser(ScenarioFile& file) : m_file(file) {}

        bool run(const JsonValue& root);

        JsonError takeError() { return std::move(m_error); }
        JsonError& error() { return m_error; }

        // Public for the order table's parse functions, which are free functions next to their commands.
        bool fail(const JsonValue& at, const std::string& path, const std::string& message) {
            m_error = at.error(path + ": " + message);
            return false;
        }

        // Failures of the json_fields helpers do not name the place; the path goes in front.
        bool located(const std::string& path) {
            if (!path.empty()) {
                m_error.message = path + ": " + m_error.message;
            }
            return false;
        }

        bool keys(const JsonValue& object, const std::string& path,
                  std::initializer_list<std::string_view> allowed) {
            return checkKeys(object, allowed, m_error) || located(path);
        }

        bool keys(const JsonValue& object, const std::string& path,
                  std::span<const std::string_view> allowed) {
            return checkKeySpan(object, allowed, m_error) || located(path);
        }

        // Keys the format reserves but the simulation cannot hold yet are errors, never ignored.
        bool unsupported(const JsonValue& object, const std::string& path,
                         std::initializer_list<std::string_view> names) {
            for (const std::string_view name : names) {
                if (const JsonValue value = object.find(name); value.valid()) {
                    return fail(value, memberPath(path, name),
                                "unsupported, the simulation has no such state yet");
                }
            }
            return true;
        }

        bool required(const JsonValue& object, std::string_view key, const std::string& path,
                      JsonValue& out) {
            return requireMember(object, key, out, m_error) || located(path);
        }

        template <std::integral T>
        bool integer(const JsonValue& value, const std::string& path, T& out, T lo, T hi) {
            return readInteger(value, path, out, m_error, lo, hi);
        }

        template <std::integral T>
        bool integerMember(const JsonValue& object, std::string_view key, const std::string& path, T& out,
                           T lo = std::numeric_limits<T>::min(), T hi = std::numeric_limits<T>::max()) {
            JsonValue value;
            return required(object, key, path, value) && integer(value, memberPath(path, key), out, lo, hi);
        }

        bool stringMember(const JsonValue& object, std::string_view key, const std::string& path,
                          std::string& out) {
            JsonValue value;
            std::string_view text;
            if (!required(object, key, path, value) ||
                !readString(value, memberPath(path, key), text, m_error)) {
                return false;
            }
            out = std::string(text);
            return true;
        }

        bool list(const JsonValue& root, std::string_view key, std::vector<JsonValue>& out) {
            const JsonValue value = root.find(key);
            return !value.valid() || readArray(value, std::string(key), out, m_error);
        }

        // Calls `parseOne(entry, "key[i]")` for every element of the optional array `key`.
        template <typename Fn> bool each(const JsonValue& root, std::string_view key, Fn&& parseOne) {
            std::vector<JsonValue> entries;
            if (!list(root, key, entries)) {
                return false;
            }
            for (std::size_t i = 0; i < entries.size(); ++i) {
                if (!parseOne(entries[i], indexPath(std::string(key), i))) {
                    return false;
                }
            }
            return true;
        }

        bool isObject(const JsonValue& value, const std::string& path) {
            return expectObject(value, path, m_error);
        }

        bool ref(const JsonValue& value, const std::string& path, ScenarioRef& out);
        bool point(const JsonValue& value, const std::string& path, ScenarioPoint& out);
        bool claimId(const JsonValue& object, const std::string& path, IdKind kind, std::string& out);
        bool checkId(const JsonValue& value, const std::string& path, const std::string& id,
                     std::initializer_list<IdKind> allowed);
        bool readTerrain(const JsonValue& value);
        bool legendEntry(const JsonValue& value, const std::string& path, ScenarioLegendEntry& out);
        bool readPlayer(const JsonValue& value, const std::string& path);
        bool readHouseLocks(const JsonValue& value, const std::string& path, ScenarioPlayer& player);
        bool readKeys(const JsonValue& value, const std::string& path, std::string_view name,
                      std::vector<std::string>& out);
        bool readUnlockRules(const JsonValue& value, const std::string& path, ScenarioPlayer& player);
        bool readGoals(const JsonValue& value, const std::string& path, ScenarioPlayer& player);
        bool readAi(const JsonValue& value, const std::string& path, ScenarioPlayer& player);
        bool placement(const JsonValue& value, const std::string& path, IdKind kind, ScenarioPlacement& out);
        bool readPlacementEntry(const JsonValue& value, const std::string& path, IdKind kind);
        bool readGroup(const JsonValue& value, const std::string& path);
        bool readOrder(const JsonValue& value, const std::string& path);
        bool readFieldSetup(const JsonValue& value, const std::string& path);
        bool oneOf(const JsonValue& object, const std::string& path, std::span<const std::string_view> names,
                   std::size_t& index);
        template <std::integral T>
        bool optionalInteger(const JsonValue& object, std::string_view key, const std::string& path,
                             std::optional<T>& out, T lo, T hi) {
            const JsonValue value = object.find(key);
            if (!value.valid()) {
                return true;
            }
            T number{};
            if (!integer(value, memberPath(path, key), number, lo, hi)) {
                return false;
            }
            out = number;
            return true;
        }
        bool optionalBool(const JsonValue& object, std::string_view key, const std::string& path,
                          std::optional<bool>& out);
        // A string naming one of `names`; its index is the enum value, so the names follow the enum.
        template <typename Enum, std::size_t N>
        bool optionalName(const JsonValue& object, std::string_view key, const std::string& path,
                          const std::array<std::string_view, N>& names, std::optional<Enum>& out) {
            const JsonValue value = object.find(key);
            if (!value.valid()) {
                return true;
            }
            Enum chosen{};
            if (!readName(value, memberPath(path, key), names, chosen, m_error)) {
                return false;
            }
            out = chosen;
            return true;
        }
        bool optionalDeposit(const JsonValue& object, const std::string& path,
                             std::optional<ScenarioDepositExpect>& out);
        bool optionalString(const JsonValue& object, std::string_view key, const std::string& path,
                            std::optional<std::string>& out);
        bool rect(const JsonValue& value, const std::string& path, ScenarioRect& out);
        bool wareCounts(const JsonValue& value, const std::string& path, std::uint16_t lowest,
                        std::vector<ScenarioWareCount>& out);
        bool optionalWareCounts(const JsonValue& object, std::string_view key, const std::string& path,
                                std::uint16_t lowest, std::vector<ScenarioWareCount>& out) {
            const JsonValue value = object.find(key);
            return !value.valid() || wareCounts(value, memberPath(path, key), lowest, out);
        }
        // Exactly kBeastSlots integers 0..3 (a slot at 4 would have released its beast).
        bool optionalBeastAges(const JsonValue& object, const std::string& path,
                               std::optional<ScenarioBeastAges>& out);
        // An object type key -> counters; houses read quantity, wip and open, units quantity and
        // training.
        bool statCounts(const JsonValue& value, const std::string& path, bool houses,
                        std::vector<ScenarioStatCount>& out);
        bool distance(const JsonValue& value, const std::string& path, ScenarioDistance& out);
        bool readTime(const JsonValue& value, const std::string& path, ScenarioExpect& out);
        bool readExpect(const JsonValue& value, const std::string& path);
        bool readChecks(const JsonValue& value);

    private:
        ScenarioFile& m_file;
        JsonError m_error;
        std::map<std::string, IdKind, std::less<>> m_ids; // houses, units and groups share one namespace
    };

}
