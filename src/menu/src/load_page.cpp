#include <kr/menu/load_page.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/platform/recycle.hpp>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <limits>
#include <system_error>
#include <utility>

namespace kr::menu {

    namespace {

        constexpr int kListX = 22;
        constexpr int kListTop = 86;
        constexpr int kListWidth = 956;
        constexpr int kListHeight = 450;
        constexpr int kButtonX = 200;
        constexpr int kButtonWidth = 350;
        constexpr int kButtonHeight = 30;
        constexpr int kLoadY = 555;
        constexpr int kDeleteY = 595;
        constexpr int kBackY = 700;
        // Remake's header offsets 0, 22, 440, 580, 805, 885 without the mode icon column, which has no
        // content here.
        constexpr int kDateColumn = 1;
        constexpr int kTicksPerSecond = 10;
        // Remake's $FF7070FF as a text colour tag (BBGGRR).
        constexpr const char* kInvalidTag = "[$7070FF]";
        constexpr const char* kEndTag = "[]";

        std::string dateText(std::int64_t seconds) {
            const std::time_t time = static_cast<std::time_t>(seconds);
            const std::tm* local = std::localtime(&time);
            if (local == nullptr) {
                return {};
            }
            char buffer[32];
            return std::strftime(buffer, sizeof buffer, "%Y-%m-%d %H:%M", local) > 0 ? buffer : "";
        }

        std::string gameTimeText(std::uint32_t ticks) {
            const std::uint32_t seconds = ticks / kTicksPerSecond;
            char buffer[24];
            std::snprintf(buffer, sizeof buffer, "%u:%02u:%02u", seconds / 3600, seconds / 60 % 60,
                          seconds % 60);
            return buffer;
        }

        // A header is shown even for a save of another rules version when the container read it.
        std::int64_t sortTime(const std::optional<content::SaveHeader>& header) {
            return header ? header->saveTime : std::numeric_limits<std::int64_t>::min();
        }

    }

    LoadPage::LoadPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                       std::filesystem::path savesDir, std::optional<std::uint64_t> fingerprint,
                       std::string lastSave)
        : m_savesDir(std::move(savesDir)), m_fingerprint(fingerprint), m_lastSave(std::move(lastSave)) {
        tree.addLabel({kPageWidth / 2 - 200, 50, 400, 20}, texts.text(317), ui::FontId::Outline, page,
                      ui::TextAlign::Center);
        m_list = tree.addColumnList({kListX, kListTop, kListWidth, kListHeight}, page);
        ui::ColumnListState& list = tree.columnList(m_list);
        list.columns = {{22, texts.text(318), render::kNoUiSprite, ui::TextAlign::Left},
                        {440, texts.text(770), render::kNoUiSprite, ui::TextAlign::Left},
                        {580, texts.text(1382), render::kNoUiSprite, ui::TextAlign::Left},
                        {805, texts.text(1383), render::kNoUiSprite, ui::TextAlign::Left},
                        {885, texts.text(1384), render::kNoUiSprite, ui::TextAlign::Left}};
        list.sortColumn = kDateColumn; // newest first, the only order
        list.sortDescending = true;
        m_load = tree.addMenuButton({kButtonX, kLoadY, kButtonWidth, kButtonHeight}, texts.text(320), page);
        m_delete =
            tree.addMenuButton({kButtonX, kDeleteY, kButtonWidth, kButtonHeight}, texts.text(321), page);
        m_back = tree.addMenuButton({kButtonX, kBackY, kButtonWidth, kButtonHeight}, texts.text(232), page);
        m_popup = ui::addPopup(tree, page, kPageWidth, kPageHeight,
                               {texts.text(321), texts.text(322), texts.text(323), texts.text(324)});
        open(tree);
    }

    void LoadPage::open(ui::UiTree& tree) {
        m_entries.clear();
        std::error_code error;
        for (std::filesystem::directory_iterator it(m_savesDir, error), end; !error && it != end;
             it.increment(error)) {
            const std::filesystem::path& path = it->path();
            if (path.extension() != ".krsave" || !it->is_regular_file(error)) {
                continue;
            }
            const content::SaveHeaderResult read = content::readSaveHeader(path, m_fingerprint.value_or(0));
            m_entries.push_back({path, path.stem().string(),
                                 m_fingerprint ? read.status : content::SaveStatus::Incompatible,
                                 read.header});
        }
        std::stable_sort(m_entries.begin(), m_entries.end(), [](const Entry& a, const Entry& b) {
            const std::int64_t timeA = sortTime(a.header);
            const std::int64_t timeB = sortTime(b.header);
            return timeA != timeB ? timeA > timeB : a.name < b.name;
        });
        ui::hidePopup(tree, m_popup);
        m_popupOpen = false;
        m_selected = ui::kNoListKey;
        for (std::size_t i = 0; i < m_entries.size() && !m_lastSave.empty(); ++i) {
            if (m_entries[i].name == m_lastSave) {
                m_selected = static_cast<int>(i);
                break;
            }
        }
        tree.columnList(m_list).topRow = 0;
        refill(tree);
        select(tree, m_selected);
    }

    void LoadPage::refill(ui::UiTree& tree) {
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        for (std::size_t i = 0; i < m_entries.size(); ++i) {
            const Entry& entry = m_entries[i];
            const bool valid = entry.status == content::SaveStatus::Ok;
            std::string date;
            std::string map;
            std::string time;
            std::string version;
            if (entry.header) {
                date = dateText(entry.header->saveTime);
                map = entry.header->mapName;
                time = gameTimeText(entry.header->gameTicks);
                version = entry.header->buildId;
            }
            if (!valid) {
                // Remake names the problem in the Map name cell.
                map = entry.status == content::SaveStatus::Incompatible ? "Incompatible save"
                                                                        : "Unreadable or damaged file";
            }
            std::vector<std::string> cells{entry.name, std::move(date), std::move(map), std::move(time),
                                           std::move(version)};
            if (!valid) {
                for (std::string& cell : cells) {
                    cell = kInvalidTag + cell + kEndTag;
                }
            }
            list.addRow(static_cast<int>(i), std::move(cells));
        }
    }

    void LoadPage::select(ui::UiTree& tree, int key) {
        m_selected = key;
        ui::ColumnListState& list = tree.columnList(m_list);
        list.setSelectedKey(key);
        if (list.selectedRow() >= 0) {
            list.scrollIntoView(list.selectedRow(), tree.control(m_list).box.height);
        }
        tree.control(m_load).enabled =
            key != ui::kNoListKey &&
            m_entries[static_cast<std::size_t>(key)].status == content::SaveStatus::Ok;
        tree.control(m_delete).enabled = key != ui::kNoListKey;
    }

    LoadAction LoadPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        if (m_popupOpen) {
            bool yes = update.modalKey == ui::ModalKey::Confirm;
            bool no = update.modalKey == ui::ModalKey::Cancel;
            for (const ui::UiClick& click : update.clicks) {
                if (click.button == platform::MouseButton::Left) {
                    yes = yes || click.control == m_popup.yes;
                    no = no || click.control == m_popup.no;
                }
            }
            if (yes) {
                deleteSelected(tree);
            } else if (no) {
                ui::hidePopup(tree, m_popup);
                m_popupOpen = false;
            }
            return LoadAction::None;
        }
        for (const ui::UiListSelect& selection : update.selections) {
            if (selection.control == m_list) {
                select(tree, selection.key);
            }
        }
        const auto load = [this, &tree] {
            m_lastSave = m_entries[static_cast<std::size_t>(m_selected)].name;
            return LoadAction::Load;
        };
        for (const ui::UiListActivate& activate : update.activations) {
            if (activate.control == m_list && tree.control(m_load).enabled) {
                return load();
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_load && tree.control(m_load).enabled) {
                return load();
            }
            if (click.control == m_delete && tree.control(m_delete).enabled) {
                ui::showPopup(tree, m_popup);
                m_popupOpen = true;
            }
            if (click.control == m_back) {
                return LoadAction::Back;
            }
        }
        return LoadAction::None;
    }

    void LoadPage::deleteSelected(ui::UiTree& tree) {
        const std::filesystem::path path = selectedPath();
        const std::size_t index = static_cast<std::size_t>(m_selected);
        if (!path.empty() && !platform::moveToRecycleBin(path)) {
            std::fprintf(stderr, "warning: could not move %s to the recycle bin; the save is kept\n",
                         path.string().c_str());
        }
        m_lastSave.clear(); // open() would otherwise reselect by name
        open(tree);         // also closes the popup
        if (!m_entries.empty()) {
            select(tree, static_cast<int>(std::min(index, m_entries.size() - 1)));
        }
    }

    std::filesystem::path LoadPage::selectedPath() const {
        return m_selected == ui::kNoListKey ? std::filesystem::path{}
                                            : m_entries[static_cast<std::size_t>(m_selected)].path;
    }

}
