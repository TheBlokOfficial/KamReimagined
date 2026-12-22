#include <kr/menu/navigation.hpp>

namespace kr::menu {

    std::optional<Page> backTarget(Page page) noexcept {
        switch (page) {
        case Page::SinglePlayer:
        case Page::Options:
        case Page::ServerList:
        case Page::Error:
        case Page::MapEditor:
            return Page::Main;
        case Page::Load:
        case Page::SingleMap:
        case Page::Campaigns:
            return Page::SinglePlayer;
        case Page::CampaignMap:
            return Page::Campaigns;
        case Page::Lobby:
            return Page::ServerList;
        case Page::Main:
        case Page::Loading:
        case Page::Count:
            break;
        }
        return std::nullopt;
    }

    bool escapeLeaves(Page page, bool modalActive) noexcept {
        return !modalActive && page != Page::Lobby && backTarget(page).has_value();
    }

}
