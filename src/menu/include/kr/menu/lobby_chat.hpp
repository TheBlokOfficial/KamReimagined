#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace kr::menu {

    // The lobby chat as a UI model: the lines shown, the post mode and the sent-text history. No clock and
    // no network: the caller passes the time in milliseconds and delivers the posts. Lines carry the colour
    // markup of ui::layoutText ("[$BBGGRR]", "[]").

    enum class ChatMode : std::uint8_t { All, Team, Spectators, Whisper };

    // The words of a post prefix. `whisperTo` holds one "%s" for the recipient's name.
    struct ChatLabels {
        std::string all;
        std::string team;
        std::string spectators;
        std::string whisperTo;
    };

    // A name in a line: coloured with `colorAbgr` (an ABGR text colour) unless it is 0.
    struct ChatName {
        std::string text;
        std::uint32_t colorAbgr = 0;
    };

    // The longest chat line or room password the edits accept: the most a lobby message carries, so nothing
    // typed is refused by the host's decoder without feedback.
    inline constexpr std::size_t kMaxLobbyEditChars = 255;

    inline constexpr std::string_view kChatTeamTag = "[$66FF66]";
    inline constexpr std::string_view kChatWhisperTag = "[$00B9FF]";

    // "[$BBGGRR]" for an ABGR colour (alpha dropped).
    [[nodiscard]] std::string colorTag(std::uint32_t colorAbgr);

    // The name in its colour followed by "[]", or the bare name when it has none.
    [[nodiscard]] std::string coloredName(const ChatName& name);

    // The line a post shows to its sender and recipients, as in Remake: the sender's name, then " (All): ",
    // " [$66FF66](Team)[]: ", " [$66FF66](Spectators)[]: " or " [$00B9FF](Whisper to <recipient>)[]: ", then
    // `text`. `recipient` is read only for a whisper.
    [[nodiscard]] std::string formatPost(ChatMode mode, const ChatName& sender, const ChatName& recipient,
                                         std::string_view text, const ChatLabels& labels);

    struct ChatLog {
        static constexpr std::size_t kMaxLines = 500;
        static constexpr std::size_t kMaxHistory = 500;
        static constexpr std::int64_t kCooldownMs = 500;

        ChatMode mode = ChatMode::All;
        int whisperTarget = -1; // the recipient's row while mode is Whisper
        ChatName whisperName;   // that recipient's name as last seen, for when the row no longer holds them
        std::string unsent;     // the edit's text as the player left it, restored on entering the lobby again

        // Toggles the mute of the human with player id `playerId` (0 is no player and is ignored).
        void toggleMute(std::uint32_t playerId);
        [[nodiscard]] bool isMuted(std::uint32_t playerId) const { return m_mutes.contains(playerId); }

        // Back to a new room's start: no lines, history, cooldown, unsent text or mutes, mode All.
        void clear();

        // Appends a line, dropping the oldest beyond kMaxLines. Returns true when one was dropped, so a view
        // that appends incrementally must rebuild from text().
        bool addLine(std::string line);
        [[nodiscard]] std::size_t lineCount() const noexcept { return m_lines.size(); }
        // How many lines were added since the last clear(), including the dropped ones: a view that shows the
        // text compares it to know whether the text changed once the log is full and the count stays put.
        [[nodiscard]] std::uint64_t addedCount() const noexcept { return m_added; }

        // All lines joined with "|", "[]" put before each break unless the line ends with it, so no colour
        // runs into the next line.
        [[nodiscard]] std::string text() const;

        // Whether `text` may be posted at `nowMs`: it has a character beyond whitespace and kCooldownMs
        // passed since the last accepted post.
        [[nodiscard]] bool canPost(std::string_view text, std::int64_t nowMs) const;

        // Accepts a post when canPost allows it: puts the text at the history's front, starts the cooldown,
        // restarts the history browsing and returns true.
        bool post(std::string_view text, std::int64_t nowMs);

        // Up and Down in the edit: an older or a newer sent text, none while the history is empty. Down
        // stops at the newest.
        [[nodiscard]] std::optional<std::string> historyOlder();
        [[nodiscard]] std::optional<std::string> historyNewer();

    private:
        std::deque<std::string> m_lines;
        std::deque<std::string> m_history; // newest first
        std::set<std::uint32_t> m_mutes;
        int m_historyIndex = -1;
        std::uint64_t m_added = 0;
        std::int64_t m_lastPostMs = -kCooldownMs;
    };

}
