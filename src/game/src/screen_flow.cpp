#include "screen_flow.hpp"

#include <utility>

namespace kr::game {

    std::optional<int> ScreenFlow::apply(Transition transition, const std::optional<MatchExit>& match,
                                         const std::string& loadingTitle) {
        const MatchOrigin origin = match ? match->origin : MatchOrigin::Menu;
        switch (transition.kind) {
        case Transition::Kind::Quit:
            return 0;
        case Transition::Kind::StartMission:
            m_stack.top().showLoading(loadingTitle);
            break;
        case Transition::Kind::LoadSave:
            // From a running match (the sidebar Load page) the match closes silently first.
            if (match) {
                m_actions.closeMatch();
            }
            m_actions.leaveLobby();
            m_actions.setLastSave(transition.path.stem().string());
            queue(
                FromSave{.path = std::move(transition.path),
                         .origin = origin == MatchOrigin::Editor ? MatchOrigin::Editor : MatchOrigin::Menu});
            m_stack.top().showLoading(loadingTitle);
            break;
        case Transition::Kind::Restart:
            // The room stays through a solo lobby's restart, but its router must let go of this match.
            if (origin == MatchOrigin::Lobby) {
                m_actions.releaseRoom();
            }
            m_actions.closeMatch();
            if (transition.request) {
                queue(FromMap{.request = std::move(*transition.request),
                              .origin = origin,
                              .campaign = match ? match->campaign : std::nullopt});
            } else {
                queue(FromSave{.path = std::move(transition.path), .origin = origin});
            }
            m_stack.top().showLoading(loadingTitle);
            break;
        case Transition::Kind::EndMatch:
            // Without the UI files there is no menu to go back to.
            if (!m_actions.canShowMenu()) {
                return 0;
            }
            endMatch(transition, match);
            break;
        case Transition::Kind::ReturnToLobby:
            m_actions.closeMatch();
            if (origin == MatchOrigin::Lobby) {
                m_actions.reopenLobby(transition.notice);
            } else {
                m_actions.show(Destination::Lobby, {}); // a guest: the room is the host's
            }
            break;
        case Transition::Kind::ShowError:
            if (!m_actions.canShowMenu()) {
                return 1;
            }
            m_actions.closeMatch();
            m_actions.leaveLobby();
            m_stack.top().showLaunchError(transition.text);
            break;
        case Transition::Kind::OpenEditor:
            m_pending.emplace(std::move(transition.editor));
            m_stack.top().showLoading(loadingTitle);
            break;
        case Transition::Kind::OpenEditorMap:
            m_pending.emplace(EditorMap{std::move(transition.editor)});
            m_stack.top().showLoading(loadingTitle);
            break;
        case Transition::Kind::CloseEditor:
            m_stack.pop();
            if (transition.mapsSaved) {
                m_actions.reloadMaps();
            }
            break;
        case Transition::Kind::PlayMap:
            if (transition.request) {
                queue(FromMap{.request = std::move(*transition.request), .origin = MatchOrigin::Editor});
                m_stack.top().showLoading(loadingTitle);
            }
            break;
        case Transition::Kind::None:
            launchPending();
            break;
        }
        return std::nullopt;
    }

    void ScreenFlow::queue(MatchSource source) {
        m_pending.emplace(std::move(source));
    }

    void ScreenFlow::endMatch(const Transition& transition, const std::optional<MatchExit>& match) {
        const MatchOrigin origin = match ? match->origin : MatchOrigin::Menu;
        const std::optional<menu::CampaignRef> campaign = match ? match->campaign : std::nullopt;
        // Only a win changes the progress.
        if (campaign && transition.result == MatchResult::Won) {
            m_actions.recordCampaignWin(*campaign);
        }
        const Destination destination = destinationOf(origin, campaign.has_value(), transition.toCampaign);
        if (destination == Destination::Lobby) {
            m_actions.releaseRoom();
        }
        m_actions.closeMatch();
        if (destination == Destination::Lobby) {
            m_actions.reopenLobby({});
        } else if (destination != Destination::Editor) {
            // Reopening the campaign map shows the newly opened flag.
            m_actions.show(destination, campaign ? campaign->id : std::string{});
            // A guest's match, or a lobby still open, does not outlive this way out.
            if (destination == Destination::SinglePlayer) {
                m_actions.leaveLobby();
            }
        }
    }

    void ScreenFlow::launchPending() {
        if (!m_pending) {
            return;
        }
        // Out of the flow before the call: a hosted start that fails inside it cancels the queued launch.
        Pending pending = std::move(*m_pending);
        m_pending.reset();
        if (const auto* opened = std::get_if<menu::EditorSource>(&pending)) {
            m_stack.push(m_actions.makeEditor(*opened)); // the editor shows its own load error
        } else if (const auto* other = std::get_if<EditorMap>(&pending)) {
            m_stack.top().openEditorMap(other->source);
        } else {
            launchMatch(std::move(std::get<MatchSource>(pending)));
        }
    }

    void ScreenFlow::launchMatch(MatchSource source) {
        // A save or a map played from the editor has no lobby of its own to take down when it fails.
        const auto* map = std::get_if<FromMap>(&source);
        const bool keepsLobby = std::holds_alternative<FromSave>(source) ||
                                (map != nullptr && map->origin == MatchOrigin::Editor);
        std::string pageText;
        if (!m_actions.launch(std::move(source), pageText)) {
            if (!keepsLobby) {
                m_actions.leaveLobby();
            }
            m_stack.top().showLaunchError(pageText);
        }
    }

}
