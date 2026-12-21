#include <kr/menu/lobby_chat.hpp>

#include <algorithm>
#include <cstdio>

namespace kr::menu {

    namespace {

        bool blank(std::string_view text) {
            return std::ranges::all_of(text, [](char c) { return c == ' ' || (c >= '\t' && c <= '\r'); });
        }

    }

    std::string colorTag(std::uint32_t colorAbgr) {
        char buffer[16];
        std::snprintf(buffer, sizeof buffer, "[$%06X]", static_cast<unsigned>(colorAbgr & 0xFFFFFFU));
        return buffer;
    }

    std::string coloredName(const ChatName& name) {
        return name.colorAbgr != 0 ? colorTag(name.colorAbgr) + name.text + "[]" : name.text;
    }

    std::string formatPost(ChatMode mode, const ChatName& sender, const ChatName& recipient,
                           std::string_view text, const ChatLabels& labels) {
        std::string line = coloredName(sender);
        switch (mode) {
        case ChatMode::All:
            line += " (" + labels.all + "): ";
            break;
        case ChatMode::Team:
            line += " " + std::string(kChatTeamTag) + "(" + labels.team + ")[]: ";
            break;
        case ChatMode::Spectators:
            line += " " + std::string(kChatTeamTag) + "(" + labels.spectators + ")[]: ";
            break;
        case ChatMode::Whisper: {
            std::string whisper = labels.whisperTo;
            const std::string target = coloredName(recipient);
            if (const std::size_t at = whisper.find("%s"); at != std::string::npos) {
                whisper.replace(at, 2, target);
            }
            line += " " + std::string(kChatWhisperTag) + "(" + whisper + ")[]: ";
            break;
        }
        }
        line += text;
        return line;
    }

    void ChatLog::toggleMute(std::uint32_t playerId) {
        if (playerId != 0 && !m_mutes.erase(playerId)) {
            m_mutes.insert(playerId);
        }
    }

    void ChatLog::clear() {
        *this = ChatLog{};
    }

    bool ChatLog::addLine(std::string line) {
        m_lines.push_back(std::move(line));
        ++m_added;
        if (m_lines.size() <= kMaxLines) {
            return false;
        }
        m_lines.pop_front();
        return true;
    }

    std::string ChatLog::text() const {
        std::string joined;
        for (const std::string& line : m_lines) {
            if (!joined.empty()) {
                if (!joined.ends_with("[]")) {
                    joined += "[]";
                }
                joined += '|';
            }
            joined += line;
        }
        return joined;
    }

    bool ChatLog::canPost(std::string_view text, std::int64_t nowMs) const {
        return !blank(text) && nowMs - m_lastPostMs >= kCooldownMs;
    }

    bool ChatLog::post(std::string_view text, std::int64_t nowMs) {
        if (!canPost(text, nowMs)) {
            return false;
        }
        m_history.emplace_front(text);
        if (m_history.size() > kMaxHistory) {
            m_history.pop_back();
        }
        m_historyIndex = -1;
        m_lastPostMs = nowMs;
        return true;
    }

    std::optional<std::string> ChatLog::historyOlder() {
        if (m_history.empty()) {
            return std::nullopt;
        }
        m_historyIndex = std::min(m_historyIndex + 1, static_cast<int>(m_history.size()) - 1);
        return m_history[static_cast<std::size_t>(m_historyIndex)];
    }

    std::optional<std::string> ChatLog::historyNewer() {
        if (m_history.empty()) {
            return std::nullopt;
        }
        m_historyIndex = std::max(m_historyIndex - 1, 0);
        return m_history[static_cast<std::size_t>(m_historyIndex)];
    }

}
