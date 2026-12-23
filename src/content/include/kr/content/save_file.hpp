#pragma once

#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/color.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// The save container (ADR-0024 "Save container and compatibility"): one `<name>.krsave` file holding a
// header, the session, the starting snapshot, the command log, the current world, the AI controllers and the
// host's turns sealed ahead. Each part is a length-prefixed block, so the Load list reads the header alone.
namespace kr::content {

    // 2: AI controller parts (ADR-0030), 3: map path in the header, 4: deleted messages, 5: campaign mission,
    // 6: message log, 7: house rows and the text of each message log row, 8: the host's turns sealed ahead,
    // 9: network match metadata in the session, 10: no terrain-edit commands, 11: tile styles in the session
    inline constexpr std::uint32_t kSaveContainerVersion = 11;

    // Where the player looked; presentation state, stored as the shell's raw floats.
    struct SaveCamera {
        float centreX = 0.0F;
        float centreY = 0.0F;
        float zoom = 1.0F;
    };

    struct SaveHeader {
        std::uint32_t containerVersion = kSaveContainerVersion;
        std::uint32_t worldVersion = sim::kWorldSaveVersion;
        std::uint64_t rulesFingerprint = 0;
        std::string buildId;       // display only
        std::int64_t saveTime = 0; // seconds since the Unix epoch, UTC
        std::string mapName;
        std::string mapPath; // the map file; the mission's libx files sit beside it. Empty: no mission texts
        MissionMode mode = MissionMode::Build;
        std::uint32_t gameTicks = 0;
        std::uint8_t localHand = 0; // the writer's hand below sim::kMaxPlayers, or sim::kNoHand in MP
    };

    // One message log entry (Remake's TKMLogMessage): the house it names, else the group (a file with both
    // set is Corrupt), the tile it was at when the notice was posted, so a gone
    // entity's entry still has a place to show, its game text id and whether the player read it.
    struct SavedNotice {
        sim::EntityId<sim::Group> group;
        sim::EntityId<sim::House> house;
        sim::TilePos tile;
        std::uint32_t text = 0;
        bool read = false;

        friend bool operator==(const SavedNotice&, const SavedNotice&) = default;
    };

    enum class SaveNetHandKind : std::uint8_t { Human };

    // The setup and owner of a human hand in the saved match. The hand is unique and below sim::kMaxPlayers.
    struct SaveNetHand {
        std::uint8_t hand = 0;
        std::uint8_t location = 0; // zero-based map location
        std::uint8_t team = 0;
        std::uint8_t color = 0; // lobby colour index
        std::string name;
        SaveNetHandKind kind = SaveNetHandKind::Human;
        bool inMatch = false; // still playing at the saved tick and the human has not departed

        friend bool operator==(const SaveNetHand&, const SaveNetHand&) = default;
    };

    // Network match metadata outside the world and its hash. Empty hands mark a solo save, which stores no
    // map, speed or hash here.
    struct SaveNetMatch {
        std::string mapKey;
        std::uint32_t mapHash = 0;     // multiplayer map content hash
        std::uint8_t speedTenths = 10; // tenths of normal speed
        std::uint64_t stateHash = 0;   // hash of the saved world, including its pending command queue
        std::vector<SaveNetHand> hands;

        friend bool operator==(const SaveNetMatch&, const SaveNetMatch&) = default;
    };

    struct SaveSession {
        std::array<data::Rgb8, kMaxPlayers> playerColors{};
        data::SavedTerrainLook look;
        std::uint64_t seed = 0;
        std::uint8_t localHand = 0; // the writer's hand below sim::kMaxPlayers, or sim::kNoHand in MP
        MissionMode mode = MissionMode::Build;
        std::string lastSaveName;
        SaveCamera camera;
        std::vector<std::uint32_t> deletedMessages; // ids of the mission messages the player deleted
        // The campaign mission the match plays, so a win after a load still unlocks the next one. Empty id:
        // not a campaign match.
        std::string campaignId;
        std::uint8_t campaignMission = 0; // 0-based
        std::vector<SavedNotice> notices; // the local hand's message log, oldest first
        bool noticesUnseen = false;       // entries posted since the log was last seen: the icon flashes
        SaveNetMatch netMatch;
    };

    // The commands queued before the tick `tick`, in insertion order, as sim::encodeCommands() bytes. Only
    // ticks with commands have an entry.
    struct CommandLogEntry {
        std::uint64_t tick = 0;
        std::vector<std::byte> commands;

        friend bool operator==(const CommandLogEntry&, const CommandLogEntry&) = default;
    };

    // Appends world.pendingCommands() as the entry of tick tickCount(); call once just before World::tick().
    // A tick with nothing queued adds no entry. Replaying enqueues each entry's commands, hand included, into
    // the world at that tickCount() before its tick.
    void appendCommandLog(const sim::World& world, std::vector<CommandLogEntry>& log);

    // What plays an AI hand (ADR-0030 "State"): the controller kind and the setup it was made from, as that
    // setup's own versioned bytes. Stable across controller versions, so a save always restores who plays.
    struct ControllerAssignment {
        std::uint8_t hand = 0;
        std::uint32_t kind = 0;
        std::uint32_t setupVersion = 0;
        std::vector<std::byte> setup;

        friend bool operator==(const ControllerAssignment&, const ControllerAssignment&) = default;
    };

    // The rest of a controller's state, opaque here; one of an unknown kind or version starts it fresh.
    struct ControllerState {
        std::uint32_t kind = 0;
        std::uint32_t version = 0;
        std::vector<std::byte> bytes;

        friend bool operator==(const ControllerState&, const ControllerState&) = default;
    };

    struct SavedController {
        ControllerAssignment assignment;
        ControllerState state;

        friend bool operator==(const SavedController&, const SavedController&) = default;
    };

    // The largest input delay D a save holds, in ticks.
    inline constexpr std::uint32_t kMaxSavedTurnDelay = 32;

    // Exclusive upper bound on sealedAhead. A guest up to D ticks behind can hold 2D - 1 future turns.
    inline constexpr std::uint32_t kMaxSavedTurnsAhead = 2 * kMaxSavedTurnDelay;

    // The match host's turns the world's queue does not hold yet at the saved tick T (docs/design/
    // multiplayer.md "Scheduler invariants"): at a delay D above 1 the host has already sealed turns for
    // ticks after T, and intents can wait for a turn. Outside the world blob and its hash; a load hands them
    // back to the host, so each turn still runs at the tick it was sealed for. The default is a save at
    // D = 1 with nothing ahead.
    struct SavedTurns {
        std::uint32_t delay = 1; // the host's D, 1 to kMaxSavedTurnDelay
        // How many turns are sealed for the ticks after T: those of ticks T + 1 to T + sealedAhead, below
        // kMaxSavedTurnsAhead. The world's queue holds any saved commands of T itself.
        std::uint32_t sealedAhead = 0;
        // The commands of those turns, as the command log keeps them: one entry per turn with commands, by
        // rising tick; a turn without an entry is empty.
        std::vector<CommandLogEntry> sealed;
        // sim::encodeCommands() of the intents waiting for the next turn, in arrival order; no bytes for
        // none.
        std::vector<std::byte> waiting;

        friend bool operator==(const SavedTurns&, const SavedTurns&) = default;
    };

    struct SaveFile {
        SaveHeader header;
        SaveSession session;
        std::vector<std::byte> startSnapshot; // sim::saveWorld() before the first tick
        std::vector<CommandLogEntry> commandLog;
        std::vector<std::byte> world; // sim::saveWorld() at the saved tick
        // The AI hands' controllers at the saved tick, one per hand; outside the world blob and its hash.
        std::vector<SavedController> controllers;
        SavedTurns turns;
    };

    enum class SaveStatus : std::uint8_t {
        Ok,
        Unreadable,   // the file cannot be opened or read
        Corrupt,      // not a save, or truncated or malformed bytes
        Incompatible, // another container version, world version or rules fingerprint
    };

    // A hash of every data file and defines.krpk payload the rules a loaded world keeps are built from, plus
    // kWorldSaveVersion; the sim's code constants are covered only by that version. Empty if an input cannot
    // be read.
    [[nodiscard]] std::optional<std::uint64_t> rulesFingerprint(const std::filesystem::path& dataDir,
                                                                const std::filesystem::path& packDir);

    // Writes `<path>.tmp`, then renames it over `path`.
    [[nodiscard]] bool writeSave(const std::filesystem::path& path, const SaveFile& save);

    struct SaveHeaderResult {
        SaveStatus status = SaveStatus::Unreadable;
        std::optional<SaveHeader> header; // with Ok, and with Incompatible when the container version matches
    };

    // Reads the header, and checks the session if the header's local hand is sim::kNoHand.
    // `fingerprint` is rulesFingerprint() of the running game.
    [[nodiscard]] SaveHeaderResult readSaveHeader(const std::filesystem::path& path,
                                                  std::uint64_t fingerprint);

    struct SaveSessionResult {
        SaveStatus status = SaveStatus::Unreadable;
        std::optional<SaveHeader> header;   // with Ok only
        std::optional<SaveSession> session; // with Ok only
    };

    // Reads and validates the header and session, leaving all later blocks unread.
    // `fingerprint` is rulesFingerprint() of the running game.
    [[nodiscard]] SaveSessionResult readSaveSession(const std::filesystem::path& path,
                                                    std::uint64_t fingerprint);

    struct ReadSaveResult {
        SaveStatus status = SaveStatus::Unreadable;
        std::optional<SaveFile> save; // with Ok only
    };

    [[nodiscard]] ReadSaveResult readSave(const std::filesystem::path& path, std::uint64_t fingerprint);

    struct LoadSaveResult {
        SaveStatus status = SaveStatus::Unreadable;
        std::optional<SaveFile> save;    // with Ok only
        std::optional<sim::World> world; // makeRulesWorld(data) filled from save->world, with Ok only
    };

    // readSave(), then sim::loadWorld() into makeRulesWorld(data); a world that does not load, a command log
    // with an entry at or past the world's tick, or a turn sealed ahead for a tick outside the ones after the
    // world's tick that SavedTurns::sealedAhead covers, is Corrupt.
    [[nodiscard]] LoadSaveResult loadSave(const std::filesystem::path& path, const SimData& data,
                                          std::uint64_t fingerprint);

}
