#pragma once

#include <kr/sim/command.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace kr::net {

    // Version byte at the start of every encoded message; a peer speaking another version is refused.
    inline constexpr std::uint8_t kProtocolVersion = 21;

    // The ack value of a bundle command that no peer is waiting for (another hand's, or not a player intent).
    inline constexpr std::uint32_t kNoSeq = 0xFFFFFFFFu;

    // A client's request to run one command. It carries no hand: the host stamps the hand from the peer's
    // slot, never from the message. `clientSeq` is the client's own running number, echoed back in the bundle
    // that applies the command so the client can drop it from its in-flight list.
    struct Intent {
        std::uint32_t clientSeq = 0;
        sim::Command command;
    };

    // What the host sealed for one tick: the commands to enqueue before the tick whose world tick count is
    // `key`, in issue order, each with the hand that issued it. `ackSeqs` runs parallel to `commands`: the
    // receiving peer's clientSeq where the command answers one of its intents, kNoSeq elsewhere. Sizes must
    // be equal.
    struct TurnBundle {
        std::uint64_t key = 0;
        std::vector<sim::IssuedCommand> commands;
        std::vector<std::uint32_t> ackSeqs;
    };

    // Lobby limits enforced on decode; a longer string or a larger count is malformed input.
    inline constexpr std::size_t kMaxLobbySlots = 12;
    inline constexpr std::size_t kMaxLobbyText = 255;
    inline constexpr std::size_t kMaxOfferedSaves = 64;

    // The start location of a slot the host has not resolved yet.
    inline constexpr std::uint8_t kRandomLocation = 0xFF;

    // Highest team number (0 = no team) and the highest colour index (0 = random, 1..26 the multiplayer
    // colour list of the original) the wire accepts.
    inline constexpr std::uint8_t kMaxLobbyTeam = 6;
    inline constexpr std::uint8_t kMaxLobbyColor = 26;

    // Highest game speed step of a lobby (the multiplier is 1 + step / 10).
    inline constexpr std::uint8_t kMaxLobbySpeedStep = 15;

    // Bounds of a fresh network match's input delay (ticks) and the lobby speed (tenths of normal speed).
    // A resumed save can have an input delay of 1.
    inline constexpr std::uint8_t kMinInputDelay = 2;
    inline constexpr std::uint8_t kMaxInputDelay = 32;
    inline constexpr std::uint8_t kMinSpeedTenths = 10;
    inline constexpr std::uint8_t kMaxSpeedTenths = 25;

    // Largest deflated world a MatchSnapshot carries, in bytes. The transport's packet cap leaves room for
    // the rest of the message.
    inline constexpr std::size_t kMaxSnapshotBytes = 16 * 1024 * 1024;

    // A map download, in bytes: the largest piece one MapChunk carries, the largest deflated map an offer
    // may name and the largest size it may inflate to.
    inline constexpr std::size_t kMaxMapChunkBytes = 16 * 1024;
    inline constexpr std::size_t kMaxMapPackedBytes = 32 * 1024 * 1024;
    inline constexpr std::size_t kMaxMapRawBytes = 96 * 1024 * 1024;
    // Either end of a map transfer gives it up after this long without progress, in milliseconds.
    inline constexpr std::uint64_t kMapStallMs = 30'000;

    enum class LobbySlotKind : std::uint8_t { Open, Closed, Human };

    // One row of the lobby as the host broadcasts it. `peer` is meaningful for Human rows only. `location` is
    // a 0-based map location in map mode (kRandomLocation to leave it to Start), or a saved hand id in save
    // mode (kRandomLocation for no hand). `mapBytesDone` / `mapBytesTotal` describe a map download in
    // progress; a total of 0 means the peer has the map.
    struct LobbySlotState {
        LobbySlotKind kind = LobbySlotKind::Open;
        std::uint32_t peer = 0;
        std::string name{};
        std::uint32_t flag = 0;
        std::uint8_t location = kRandomLocation;
        std::uint8_t team = 0;
        std::uint8_t color = 0;
        bool ready = false;
        std::uint32_t mapBytesDone = 0;
        std::uint32_t mapBytesTotal = 0;
    };

    // One saved human hand, with its zero-based map location, saved owner name and fixed team and colour.
    // `inMatch` marks a hand that still had a participating human at the saved tick.
    struct LobbySavedHand {
        std::uint8_t hand = 0;
        std::uint8_t location = 0;
        std::string name{};
        std::uint8_t team = 0;
        std::uint8_t color = 0;
        bool inMatch = false;

        friend bool operator==(const LobbySavedHand&, const LobbySavedHand&) = default;
    };

    // The host-owned lobby snapshot, rebroadcast on every change; `version` grows with each change so a peer
    // can drop a stale one. `owner` is the peer that owns the room (the lobby's host). At most kMaxLobbySlots
    // slots.
    struct LobbyState {
        std::uint32_t version = 0;
        std::uint32_t owner = 0;
        std::string mapKey{};
        std::uint32_t mapHash = 0;
        bool fightMode = false;
        bool fog = false;
        std::uint8_t speedStep = 0;
        bool hostDoesSetup = false;
        bool randomizeTeamLocations = false;
        bool locked = false; // the room asks for a password
        std::vector<LobbySlotState> slots{};
        std::string saveName{}; // empty in map mode
        std::uint64_t saveTick = 0;
        std::vector<LobbySavedHand> savedHands{}; // at most sim::kMaxPlayers
        std::vector<std::string> offeredSaves{};  // at most kMaxOfferedSaves, in host display order
        bool mapsOffered = false;                 // the room's machine sends its map to a peer that asks
    };

    // A new peer introduces itself to the lobby. `label` is the peer's build label, `rulesFingerprint` the
    // fingerprint of its rules data, `password` the room password it tries (empty when it has none).
    struct LobbyJoin {
        std::string name{};
        std::uint32_t flag = 0;
        std::string label{};
        std::uint64_t rulesFingerprint = 0;
        std::string password{};
    };

    enum class LobbyRequestKind : std::uint8_t {
        TakeSlot,    // the sender takes row `row`
        SetLocation, // value = map location or saved hand id, or kRandomLocation
        SetTeam,     // value = team
        SetColor,    // value = colour
        SetReady,    // value = 0 or 1
        SetSlotKind, // owner only; value = LobbySlotKind
        SetMap,      // owner only; text = map key, value = map hash
        SetOptions,  // owner only; value bit 0 = fight mode, bit 1 = fog, bits 8..15 = speed step
        Kick,        // owner only; row = the slot to empty
        Ban,         // owner only; row = the slot to empty and bar from rejoining
        Promote,     // owner only; row = the human who becomes the owner
        Start,       // owner only
        MapMissing,  // guest only; the sender lacks the chosen map; value = its size in bytes, > 0
        MapProgress, // guest only; value = bytes of the missing map received so far, the map is complete at
                     // its size
        SetFlags,    // owner only; value bit 0 = the host configures the players, bit 1 = random locations
                     // within teams
        SetPassword, // owner only; text = the password, "" unlocks the room
        SetSave,     // owner only; text = an offered save name
    };

    // A peer's request to the host, validated against the state there. `row` and `value` are read per kind;
    // `text` is read by SetMap, SetPassword and SetSave.
    struct LobbyRequest {
        LobbyRequestKind kind = LobbyRequestKind::TakeSlot;
        std::uint8_t row = 0;
        std::uint32_t value = 0;
        std::string text{};
    };

    enum class LobbyChatMode : std::uint8_t { All, Team, Spectators, Whisper };

    // A chat post from a peer; `target` is the whispered row, ignored for other modes.
    struct LobbyChatPost {
        LobbyChatMode mode = LobbyChatMode::All;
        std::uint8_t target = 0;
        std::string text{};
    };

    // The host's lobby snapshot, sent to every peer.
    struct LobbyStateMsg {
        LobbyState state;
    };

    // A chat line relayed by the host; `senderRow` is the sender's slot, `target` the whispered row (read
    // for Whisper only).
    struct LobbyChatLine {
        std::uint8_t senderRow = 0;
        LobbyChatMode mode = LobbyChatMode::All;
        std::string text{};
        std::uint8_t target = 0;
    };

    // One slot of the started match, Random locations resolved. `hand` is the hand `peer` controls (Human
    // only).
    struct MatchStartSlot {
        LobbySlotKind kind = LobbySlotKind::Open;
        std::uint8_t location = 0;
        std::uint8_t team = 0;
        std::uint8_t color = 0;
        std::uint32_t peer = 0;
        std::uint8_t hand = 0;
        std::string name{}; // the player's nickname (Human only)
    };

    // The host's order to every peer to start the match. `mapHash` is the content hash of the host's map: a
    // peer whose map of that key hashes differently must refuse the start. `owner` is the room's owner peer.
    // `startId` names this start attempt; replies and the snapshot repeat it. `inputDelay` is in
    // [1, kMaxInputDelay] ticks, `speedTenths` in [kMinSpeedTenths, kMaxSpeedTenths]. At most
    // kMaxLobbySlots slots.
    struct MatchStart {
        std::string mapKey{};
        std::uint32_t mapHash = 0;
        std::uint64_t seed = 0;
        bool fightMode = false;
        bool fog = false;
        std::uint32_t owner = 0;
        std::uint32_t startId = 0;
        std::uint8_t inputDelay = kMinInputDelay;
        std::uint8_t speedTenths = kMinSpeedTenths;
        std::vector<MatchStartSlot> slots{};
    };

    // Why the host refuses a join; the values are wire-visible and only appended.
    enum class JoinRefusedReason : std::uint8_t { WrongVersion, DataFiles, RoomFull, NameTaken };

    // The host asks the joining peer for the room password (the room is locked and the join carried none or a
    // wrong one).
    struct PasswordRequired {};

    // The host refuses a join. `hostLabel` is the host's build label (shown with WrongVersion).
    struct JoinRefused {
        JoinRefusedReason reason = JoinRefusedReason::WrongVersion;
        std::string hostLabel{};
    };

    // One hand of the start snapshot: its colour (0xRRGGBB) and start tile.
    struct SnapshotHand {
        std::uint32_t color = 0;
        std::int32_t tileX = 0;
        std::int32_t tileY = 0;
    };

    // A turn sealed after the snapshot's tick. Empty commands still mark a sealed turn.
    struct SnapshotTurn {
        std::uint64_t key = 0;
        std::vector<sim::IssuedCommand> commands{};
    };

    // A guest saving up to D ticks behind can hold this many sealed turns after its tick.
    inline constexpr std::size_t kMaxSnapshotTurns = 2 * kMaxInputDelay - 1;

    // The world a start begins from, sent on the bulk lane to every remote human peer. The fields repeat the
    // content start snapshot; `mode` is its mode value, `hands` has at most sim::kMaxPlayers entries,
    // `stateHash` is the hash at `tick`, `world` the deflated world of at most kMaxSnapshotBytes.
    // `turns` holds at most kMaxSnapshotTurns consecutive keys from tick + 1, including empty turns.
    // `firstKey` is the first turn a guest waits for: `tick` on a new start, tick + 1 on a resumed one,
    // whose world already holds any commands due at `tick`; a resumed start has no turn `tick` to send.
    struct MatchSnapshot {
        std::uint32_t startId = 0;
        std::uint64_t rulesFingerprint = 0;
        std::uint32_t worldVersion = 0; // the sim's world-save version the `world` bytes were written with
        std::uint8_t inputDelay = 0; // the MatchStart's input delay, repeated so a guest can cross-check it
        std::string mapKey{};
        std::uint32_t mapHash = 0;
        std::uint8_t mode = 0;
        std::vector<SnapshotHand> hands{};
        std::uint64_t stateHash = 0;
        std::vector<std::byte> world{};
        std::uint64_t tick = 0;
        std::uint64_t firstKey = 0;
        std::vector<SnapshotTurn> turns{};
    };

    // A peer finished loading the start `startId`.
    struct MatchLoaded {
        std::uint32_t startId = 0;
    };

    // Why a peer refused or failed a start.
    enum class StartFailedReason : std::uint8_t { Fingerprint, MapHash, StateHash, Decode, Other };

    // A peer could not start the match `startId`.
    struct StartFailed {
        std::uint32_t startId = 0;
        StartFailedReason reason = StartFailedReason::Other;
    };

    // Why a start was abandoned: a peer in `row` was lost, or it answered StartFailed (then `failure` says
    // why).
    enum class StartAbortedReason : std::uint8_t { PeerLost, PeerFailed };

    // The host abandons the start; every peer returns to the lobby. `row` is the slot of the peer at fault.
    struct StartAborted {
        std::uint8_t row = 0;
        StartAbortedReason reason = StartAbortedReason::PeerLost;
        StartFailedReason failure = StartFailedReason::Other; // meaningful for PeerFailed
    };

    // Every peer loaded: the match begins at tick 0.
    struct MatchBegin {};

    // A peer reports its tick count after finishing a tick.
    struct TickDone {
        std::uint64_t ticks = 0;
    };

    // The host tells a joiner it was seated, and which peer id the host knows it by (the id its own lobby row
    // carries). Sent once, before the first lobby state the joiner receives.
    struct JoinAccepted {
        std::uint32_t peer = 0;
        std::uint64_t rejoinKey = 0; // the joiner's nonzero room secret
    };

    // A peer reports the state hash of its world after a tick: `ticks` is the world's tickCount() after that
    // tick, `hash` the FNV-1a 64 of the whole saved state at that moment.
    struct StateHash {
        std::uint64_t ticks = 0;
        std::uint64_t hash = 0;
    };

    // The host tells the peers that the hash `peerHash` of peer `peer` for the world at `ticks` differs from
    // its own `hostHash`.
    struct DesyncNotice {
        std::uint64_t ticks = 0;
        std::uint64_t hostHash = 0;
        std::uint32_t peer = 0;
        std::uint64_t peerHash = 0;
    };

    // The host tells the guests which players it waits for before it may run the next tick, as hands (each
    // below sim::kMaxPlayers, at most that many); empty: nobody is late. Sent when the set changes.
    struct Waiting {
        std::vector<std::uint8_t> hands;
    };

    // The host tells the guests the game speed it now runs the match at, in tenths of normal (1..255; the
    // fastest key is 100, so this is not the lobby's kMaxSpeedTenths). It paces only the guest's loop and
    // never enters a turn, so it needs no tick to take effect at.
    struct GameSpeed {
        std::uint8_t tenths = 10;
    };

    // The first message from a returning guest. nextKey is the first turn it has yet to run.
    struct Rejoin {
        std::uint64_t rejoinKey = 0;
        std::uint64_t nextKey = 0;
    };

    // The host binds the slot to peer and reports the last intent received (kNoSeq before any).
    struct RejoinAccepted {
        std::uint32_t peer = 0;
        std::uint32_t lastIntentSeq = kNoSeq;
    };

    enum class RejoinRefusedReason : std::uint8_t { Dropped, Unknown, NotInMatch };

    // The host refuses the attempt and closes the link.
    struct RejoinRefused {
        RejoinRefusedReason reason = RejoinRefusedReason::Unknown;
    };

    enum class PeerPresence : std::uint8_t { Lost, Returned, Left };

    // A human slot's link status and the room owner's hand after the change (sim::kNoHand if none). `dropped`
    // marks a Left caused by the host dropping the peer, as opposed to a quit.
    struct PeerStatus {
        std::uint8_t hand = 0;
        PeerPresence status = PeerPresence::Lost;
        std::uint8_t owner = sim::kNoHand;
        bool dropped = false;
    };

    // The room owner asks the dedicated server to drop a waited-on hand.
    struct DropRequest {
        std::uint8_t hand = 0;
    };

    // A player's yes vote to end the match and return to the lobby; there is no "no". Guest to host.
    struct VoteReturn {};

    enum class VoteOutcome : std::uint8_t { Open, Passed, Failed };

    // The return vote's state after a change, host to every Connected peer. `hand` is the hand that cast the
    // vote, sim::kNoHand when the change came from no cast (a recount that passed the vote, an expiry);
    // `needMore` is how many more yes votes the vote needs, 0 once Passed.
    struct VoteState {
        std::uint8_t hand = sim::kNoHand;
        std::uint8_t needMore = 0;
        VoteOutcome outcome = VoteOutcome::Open;
    };

    // The match ended into the lobby and this peer stays in the room; the room state follows. Host to every
    // Connected handed-over peer. `saveName` names the save the host wrote for the return, empty when there
    // is none (at most kMaxLobbyText bytes); `tick` is its tick, 0 without a save.
    struct ReturnToLobby {
        std::string saveName{};
        std::uint64_t tick = 0;
    };

    // A guest asks for the files of the room's map, named by the content hash of the room's state. The
    // answer is a MapOffer, or a MapAbort with transferId 0. Every MapFetch gets exactly one of the two, in
    // the order sent, so an asker with several unanswered takes only the last answer. Asking again restarts
    // the transfer.
    struct MapFetch {
        std::uint32_t mapHash = 0;
    };

    // The sender announces a transfer on the bulk lane: the deflated map takes `packedBytes`, in
    // [1, kMaxMapPackedBytes], and inflates to `rawBytes`, in [1, kMaxMapRawBytes]. `transferId` is nonzero
    // and new for every transfer. The receiver answers LobbyRequest MapMissing with `packedBytes`.
    struct MapOffer {
        std::uint32_t transferId = 0;
        std::uint32_t mapHash = 0;
        std::uint32_t packedBytes = 0;
        std::uint32_t rawBytes = 0;
    };

    // The bytes [offset, offset + bytes.size()) of transfer `transferId`, sent on the bulk lane in order:
    // 1 to kMaxMapChunkBytes of them, ending at kMaxMapPackedBytes at the latest. The receiver acknowledges
    // with LobbyRequest MapProgress, value = bytes received so far.
    struct MapChunk {
        std::uint32_t transferId = 0;
        std::uint32_t offset = 0;
        std::vector<std::byte> bytes{};
    };

    // Unavailable: the fetch was refused. MapChanged: the room took another map. Failed: the transfer or the
    // installation could not go on.
    enum class MapAbortReason : std::uint8_t { Unavailable, MapChanged, Failed };

    // Either side ends the transfer `transferId`; 0 answers a MapFetch that no transfer was started for.
    struct MapAbort {
        std::uint32_t transferId = 0;
        MapAbortReason reason = MapAbortReason::Failed;
    };

    // The alternative index is the wire kind, so alternatives are only ever appended.
    using Message =
        std::variant<Intent, TurnBundle, LobbyJoin, LobbyRequest, LobbyChatPost, LobbyStateMsg, LobbyChatLine,
                     MatchStart, PasswordRequired, JoinRefused, MatchSnapshot, MatchLoaded, StartFailed,
                     StartAborted, MatchBegin, TickDone, JoinAccepted, StateHash, DesyncNotice, Waiting,
                     GameSpeed, Rejoin, RejoinAccepted, RejoinRefused, PeerStatus, DropRequest, VoteReturn,
                     VoteState, ReturnToLobby, MapFetch, MapOffer, MapChunk, MapAbort>;

    // Wire form: u8 protocol version, u8 alternative index, then the fields in BinaryWriter's format.
    // Commands travel as the command codec's block (an Intent's as a block of one command with hand kNoHand).
    // Preconditions: a TurnBundle's ackSeqs and commands have equal sizes; sizes fit in u32; lobby strings
    // are at most kMaxLobbyText bytes and lobby slot lists at most kMaxLobbySlots long (an over-bound message
    // encodes but is refused by decodeMessage).
    [[nodiscard]] std::vector<std::byte> encodeMessage(const Message& message);

    // Empty for malformed input: wrong version, unknown kind, truncated, trailing bytes, a command block that
    // does not decode, an Intent whose block is not exactly one command, a bundle whose ack count differs
    // from its command count, a bundle command whose hand is neither below sim::kMaxPlayers nor sim::kNoHand,
    // a lobby string or list over its bound, an enum or a team/colour/speed-step
    // value out of range, a slot location or hand not below sim::kMaxPlayers (a lobby slot's location may
    // also be kRandomLocation), a chat line's sender row not below kMaxLobbySlots, an inputDelay or
    // speedTenths outside its range, a snapshot exceeding its bounds or missing a sealed turn key, or a map
    // offer, chunk or abort outside the bounds given at its type.
    // `failedSnapshot` receives the start id of a malformed MatchSnapshot with a readable id, or is cleared
    // for other results. Allocates at most in proportion to `bytes`.
    [[nodiscard]] std::optional<Message>
    decodeMessage(std::span<const std::byte> bytes, std::optional<std::uint32_t>* failedSnapshot = nullptr);

}
