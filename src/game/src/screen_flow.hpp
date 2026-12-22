#pragma once

#include "match_origin.hpp"
#include "screen_stack.hpp"
#include "transition.hpp"

#include <kr/content/match_request.hpp>
#include <kr/menu/menu.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace kr::game {

    // A match to build once the loading page was drawn.
    struct PendingLaunch {
        std::optional<content::MatchRequest> request{}; // else a save
        std::filesystem::path save{};
        MatchOrigin origin = MatchOrigin::Menu;
        std::optional<menu::CampaignRef> campaign{};
    };

    // What ScreenFlow needs from the run around the screens.
    class FlowActions {
    public:
        virtual ~FlowActions() = default;
        // The UI files are loaded; the menu itself may not exist yet.
        [[nodiscard]] virtual bool canShowMenu() const = 0;
        // Builds the match and installs it, or keeps it waiting for the network start. False with the text
        // for the error page.
        [[nodiscard]] virtual bool launch(const PendingLaunch& launch, std::string& pageText) = 0;
        // Destroys the match, shown or waiting, and installs the menu if there is none yet. Leaves the
        // room's router alone.
        virtual void closeMatch() = 0;
        // Ends the hosted room's match with the peers kept; nothing without a room. Call it while the match
        // still lives, because the router borrows its host.
        virtual void releaseRoom() = 0;
        // Drops the lobby, hosted or joined.
        virtual void leaveLobby() = 0;
        // Reopens the hosted room, whose match releaseRoom() or the caller has ended, and shows it.
        virtual void reopenLobby(const net::ReturnToLobby& notice) = 0;
        // Shows the menu page of `destination`; `campaignId` is read for CampaignMap only. Editor shows
        // nothing: closing the match already uncovered it.
        virtual void show(Destination destination, const std::string& campaignId) = 0;
        virtual void recordCampaignWin(const menu::CampaignRef& campaign) = 0;
        // The save name the Load page offers first.
        virtual void setLastSave(const std::string& name) = 0;
        // The editor screen on `source`, not yet on the stack; never null.
        [[nodiscard]] virtual std::unique_ptr<Screen> makeEditor(const menu::EditorSource& source) = 0;
    };

    // How the running match was started.
    struct MatchExit {
        MatchOrigin origin;
        std::optional<menu::CampaignRef> campaign;
    };

    // Applies what a screen's frame asked for. It runs between frames only, so it is the one place where a
    // screen is destroyed.
    class ScreenFlow {
    public:
        // Borrows both for its lifetime.
        ScreenFlow(ScreenStack& stack, FlowActions& actions) : m_stack(stack), m_actions(actions) {}

        // Applies one transition. `match` describes the running match, empty without one; `loadingTitle`
        // is the loading page's, empty for the default. A value ends the run with that exit code. Needs a
        // non-empty stack for every transition but Quit, and EndMatch or ShowError without a menu.
        [[nodiscard]] std::optional<int> apply(Transition transition, const std::optional<MatchExit>& match,
                                               const std::string& loadingTitle = {});
        // The next None launches it, so the frame between draws the loading page.
        void queue(PendingLaunch launch);
        // A launch is queued.
        [[nodiscard]] bool launching() const noexcept { return m_pending.has_value(); }
        // Drops the queued launch.
        void cancel() noexcept { m_pending.reset(); }

    private:
        void endMatch(const Transition& transition, const std::optional<MatchExit>& match);
        void launchPending();

        ScreenStack& m_stack;
        FlowActions& m_actions;
        std::optional<PendingLaunch> m_pending;
    };

}
