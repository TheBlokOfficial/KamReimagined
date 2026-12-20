#include "join_text.hpp"

#include "remote_lobby.hpp"

#include <kr/net/message.hpp>

#include <cstdint>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kWrongVersionText = 602;
        constexpr std::uint32_t kGameInProgressText = 742;
        constexpr std::uint32_t kRoomFullText = 743;
        constexpr std::uint32_t kNameTakenText = 744;
        constexpr std::uint32_t kDataFilesText = 747;
        constexpr std::uint32_t kTimedOutText = 751;
        constexpr std::uint32_t kRejoinFailedText = 756;
        constexpr std::uint32_t kRejoinDroppedText = 757;
        constexpr std::uint32_t kKickedText = 759;
        constexpr std::uint32_t kServerStoppedText = 760;
        constexpr std::uint32_t kBannedText = 767;

        // Text 602 names two versions: this side's, then the host's.
        std::string wrongVersion(const data::LocalizedTexts& texts, const std::string& own,
                                 const std::string& host) {
            std::string text = texts.text(kWrongVersionText);
            for (const std::string* version : {&own, &host}) {
                if (const std::size_t at = text.find("%s"); at != std::string::npos) {
                    text.replace(at, 2, *version);
                }
            }
            return text;
        }

    }

    std::string joinFailureText(const JoinError& error, const data::LocalizedTexts& texts,
                                const std::string& ownLabel) {
        switch (error.kind) {
        case JoinFailure::WrongProtocol:
            return wrongVersion(texts, std::to_string(net::kProtocolVersion),
                                std::to_string(error.remoteVersion));
        case JoinFailure::WrongBuild:
            return wrongVersion(texts, ownLabel, error.hostLabel);
        case JoinFailure::DataFiles:
            return texts.text(kDataFilesText);
        case JoinFailure::RoomFull:
            return texts.text(kRoomFullText);
        case JoinFailure::NameTaken:
            return texts.text(kNameTakenText);
        case JoinFailure::GameInProgress:
            return texts.text(kGameInProgressText);
        case JoinFailure::TimedOut:
            return texts.text(kTimedOutText);
        case JoinFailure::Kicked:
            return texts.text(kKickedText);
        case JoinFailure::Banned:
            return texts.text(kBannedText);
        case JoinFailure::ServerStopped:
            break;
        }
        return texts.text(kServerStoppedText);
    }

    std::string rejoinFailureText(const data::LocalizedTexts& texts, net::RejoinRefusedReason reason) {
        const std::string detail = texts.text(
            reason == net::RejoinRefusedReason::Dropped ? kRejoinDroppedText : kGameInProgressText);
        std::string message = texts.text(kRejoinFailedText);
        if (const std::size_t placeholder = message.find("%s"); placeholder != std::string::npos) {
            message.replace(placeholder, 2, detail);
        } else {
            if (!message.empty() && message.back() != ' ') {
                message += ' ';
            }
            message += detail;
        }
        return message;
    }

    std::string guestMatchErrorText(const data::LocalizedTexts& texts, GuestMatchError error,
                                    std::string_view hostName) {
        return error == GuestMatchError::HostQuit
                   ? texts.text(kHostQuitText, hostName)
                   : rejoinFailureText(texts, net::RejoinRefusedReason::NotInMatch);
    }

}
