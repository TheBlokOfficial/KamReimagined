#pragma once

#include "match_launcher.hpp"
#include "match_origin.hpp"
#include "screen_stack.hpp"
#include "transition.hpp"

#include <kr/menu/menu.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <variant>

namespace kr::game {

    // What ScreenFlow needs from the run around the screens.
    class FlowActions {
    public:
        virtual ~FlowActions() = default;
        // The UI files are loaded; the menu itself may not exist yet.
        [[nodiscard]] virtual bool canShowMenu() const = 0;
        // Builds the match and installs it, or keeps it waiting for the network start. False with the text
        // for the error page.
        [[nodiscard]] virtual bool launch(MatchSource source, std::string& pageText) = 0;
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
        // Reads the installed maps again, so the menu lists what was saved since it was built.
        virtual void reloadMaps() = 0;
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
        void queue(MatchSource source);
        // A launch or an editor's map is queued.
        [[nodiscard]] bool launching() const noexcept { return m_pending.has_value(); }
        // Drops what is queued.
        void cancel() noexcept { m_pending.reset(); }

    private:
        // The map the editor on top asked for in place of its own.
        struct EditorMap {
            menu::EditorSource source;
        };
        // A match, a new editor on a map, or another map for the editor.
        using Pending = std::variant<MatchSource, menu::EditorSource, EditorMap>;

        void endMatch(const Transition& transition, const std::optional<MatchExit>& match);
        void launchPending();
        void launchMatch(MatchSource source);

        ScreenStack& m_stack;
        FlowActions& m_actions;
        std::optional<Pending> m_pending; // built once the loading page was drawn
    };

}
