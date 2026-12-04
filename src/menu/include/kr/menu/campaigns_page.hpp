#pragma once

#include <kr/content/campaign_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace kr::menu {

    enum class CampaignsAction : std::uint8_t { None, Start, Back };

    // The Campaigns list page (campaign-ui.md section 1): the campaigns with their mission counts and
    // unlocked missions, the selected one's map image and description, Start enabled only with a selection
    // and Back to the single player page.
    class CampaignsPage {
    public:
        // `imageFolders` are the campaign folder names in the order of the UI atlas's campaign images;
        // progress files are read from `savesDir`. `unlockAll` counts every mission as unlocked.
        CampaignsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                      content::CampaignCatalog catalog, std::vector<std::string> imageFolders,
                      std::filesystem::path savesDir, bool unlockAll, const data::MenuMemory& memory);

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        // Folder name of the campaign selected last, for the shell to store.
        [[nodiscard]] const std::string& lastCampaign() const noexcept { return m_lastCampaign; }

        // Rebuilds the list from the progress files, so a win shows when the page is opened again, and
        // reselects the remembered campaign.
        void open(ui::UiTree& tree);

        [[nodiscard]] CampaignsAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // The selected campaign; null without a selection.
        [[nodiscard]] const content::CampaignEntry* selected() const noexcept;
        // The campaign with this id; null when unknown.
        [[nodiscard]] const content::CampaignEntry* find(const std::string& id) const noexcept;

    private:
        void select(ui::UiTree& tree, int key);

        content::CampaignCatalog m_catalog;
        std::vector<std::string> m_imageFolders;
        std::filesystem::path m_savesDir;
        bool m_unlockAll;
        std::string m_lastCampaign;
        int m_selected = ui::kNoListKey; // index into the catalogue
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_image = ui::kNoControl;
        ui::ControlId m_description = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_start = ui::kNoControl;
    };

}
