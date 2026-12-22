#include "players_page.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <algorithm>
#include <limits>
#include <string_view>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kPlayersText = 520; // "Players"

        // Body coordinates, from the page's top left corner.
        constexpr int kCheckHeight = 20;
        constexpr int kComputerY = 22;
        constexpr int kTeamLabelY = 46;
        constexpr int kTeamY = 66;
        constexpr int kTeamStep = 37;
        constexpr int kTeamSize = 32;
        constexpr int kColorLabelY = 106;
        constexpr int kColorY = 126;
        constexpr int kColorX = -1;
        constexpr int kColorStep = 23;
        constexpr int kColorSize = 21;
        constexpr int kColorColumns = 8;
        constexpr int kStartY = 200;
        constexpr int kRemoveY = 236;
        constexpr int kOwnedY = 271;
        constexpr int kButtonHeight = 30;

        ui::Box colorBox(int index) {
            return {kColorX + index % kColorColumns * kColorStep,
                    kColorY + index / kColorColumns * kColorStep, kColorSize, kColorSize};
        }

        std::string filled(std::string text, std::string_view mark, const std::string& value) {
            if (const std::size_t at = text.find(mark); at != std::string::npos) {
                text.replace(at, mark.size(), value);
            }
            return text;
        }

        // "3 domy": the count with the form of `forms` ("one;few;many") it takes. Polish uses all three;
        // English repeats its plural.
        std::string counted(std::size_t count, std::string_view forms) {
            const std::size_t tens = count % 100;
            const std::size_t units = count % 10;
            std::size_t form = 2;
            if (count == 1) {
                form = 0;
            } else if (units >= 2 && units <= 4 && (tens < 12 || tens > 14)) {
                form = 1;
            }
            for (; form != 0; --form) {
                forms.remove_prefix(std::min(forms.find(';') + 1, forms.size()));
            }
            return std::to_string(count) + " " + std::string(forms.substr(0, forms.find(';')));
        }

        // Makes `write` one undo step and shows it.
        template <typename Write> void edit(EditorSession& session, const Write& write) {
            if (session.document.strokeOpen()) {
                return;
            }
            mapdoc::Stroke& stroke = session.document.beginStroke();
            write(stroke);
            session.apply(stroke.takeChange());
            session.document.endStroke();
        }

        template <typename Set> void editPlayer(EditorSession& session, const Set& set) {
            mapdoc::PlayerSettings settings = session.document.player(session.player);
            set(settings);
            edit(session, [&](mapdoc::Stroke& stroke) { stroke.setPlayer(session.player, settings); });
        }

        std::uint32_t abgr(data::Rgb8 color) {
            return 0xFF000000U | std::uint32_t{color.b} << 16U | std::uint32_t{color.g} << 8U |
                   std::uint32_t{color.r};
        }

    }

    void StartTool::press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) {
        if (button != platform::MouseButton::Left || session.player >= session.document.playerCount()) {
            return;
        }
        mapdoc::PlayerSettings settings = session.document.player(session.player);
        settings.start = tile;
        session.document.openStroke().setPlayer(session.player, settings);
    }

    void StartTool::drawCursor(const EditorSession&, render::TerrainRenderer& terrain,
                               const render::TerrainCamera& camera, render::Viewport view, sim::TilePos tile,
                               render::MapDrawList&) const {
        constexpr std::array<float, 4> kOutline{1.0F, 1.0F, 1.0F, 1.0F};
        terrain.drawTileOutlines(camera, view, {&tile, 1}, kOutline);
    }

    PlayersPage::PlayersPage(ui::UiTree& tree, const EditorContext& context)
        : EditorPage(tree), m_palette(context.assets.importData.mpPlayerColors) {
        const data::LocalizedTexts& texts = context.ui.texts();
        m_playerTitle = texts.text(data::kTextEditorTitlePlayer);
        m_noPlayers = texts.text(kPlayersText);
        m_setStart = texts.text(data::kTextEditorSetStart);
        m_setStartAt = texts.text(data::kTextEditorSetStartAt);
        m_removeText = texts.text(data::kTextEditorRemovePlayer);
        m_also = texts.text(data::kTextEditorAlsoRemoved);
        m_houseForms = texts.text(data::kTextEditorHouseForms);
        m_peopleForms = texts.text(data::kTextEditorPeopleForms);
        m_title = addTitle(tree, m_noPlayers);
        m_body = tree.addPanel({0, 0, ui::kSidePageWidth, kOwnedY + ui::kSidePageLabelHeight}, root());

        m_human = tree.addCheckbox({0, 0, ui::kSidePageWidth, kCheckHeight},
                                   texts.text(data::kTextEditorHuman), m_body);
        m_computer = tree.addCheckbox({0, kComputerY, ui::kSidePageWidth, kCheckHeight},
                                      texts.text(data::kTextEditorComputer), m_body);

        tree.addLabel({0, kTeamLabelY, ui::kSidePageWidth, ui::kSidePageLabelHeight},
                      texts.text(data::kTextEditorTeam), ui::FontId::Metal, m_body);
        for (int team = 0; team <= kTeams; ++team) {
            const ui::Box box{team * kTeamStep, kTeamY, kTeamSize, kTeamSize};
            ui::Control& field = tree.control(m_teams[static_cast<std::size_t>(team)] =
                                                  tree.addFlatButton(box, render::kNoUiSprite, m_body));
            field.text = team == 0 ? std::string("-") : std::to_string(team);
            field.font = ui::FontId::Grey;
        }

        const std::string colorName = texts.text(data::kTextEditorColor);
        tree.addLabel({0, kColorLabelY, ui::kSidePageWidth, ui::kSidePageLabelHeight}, colorName,
                      ui::FontId::Metal, m_body);
        const int colors = std::min(kColors, static_cast<int>(m_palette.size()));
        for (int i = 0; i < colors; ++i) {
            const ui::Box box = colorBox(i);
            const ui::ControlId button = tree.addFlatButton(box, render::kNoUiSprite, m_body);
            tree.control(button).edgeAlpha = 0.75F;
            tree.control(button).hint = colorName;
            // A frame as wide as half its box is a filled square.
            const ui::ControlId fill =
                tree.addFrame({box.x + 1, box.y + 1, box.width - 2, box.height - 2}, m_body);
            tree.control(fill).frameWidth = (kColorSize - 1) / 2;
            tree.control(fill).frameColor = abgr(m_palette[static_cast<std::size_t>(i)]);
            m_colors[static_cast<std::size_t>(i)] = button;
        }
        m_chosenColor = addSelectionFrame(tree, {}, m_body);

        m_start = tree.addGameButton({0, kStartY, ui::kSidePageWidth, kButtonHeight}, m_setStart, m_body);
        tree.control(m_start).darkenDown = true;
        m_remove = tree.addGameButton({0, kRemoveY, ui::kSidePageWidth, kButtonHeight}, {}, m_body);
        m_owned = tree.addLabel({0, kOwnedY, ui::kSidePageWidth, ui::kSidePageLabelHeight}, {},
                                ui::FontId::Grey, m_body, ui::TextAlign::Center);
    }

    void PlayersPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession& session) {
        // An undo of this frame may have taken the active player away.
        if (session.player >= session.document.playerCount()) {
            return;
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_human) {
                editPlayer(session, [&](mapdoc::PlayerSettings& s) { s.human = change.checked; });
            } else if (change.control == m_computer) {
                editPlayer(session, [&](mapdoc::PlayerSettings& s) { s.ai = change.checked; });
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (const auto team = std::ranges::find(m_teams, click.control); team != m_teams.end()) {
                editPlayer(session, [&](mapdoc::PlayerSettings& s) {
                    s.team = static_cast<std::uint8_t>(team - m_teams.begin());
                });
            } else if (const auto color = std::ranges::find(m_colors, click.control);
                       color != m_colors.end()) {
                // Two players may share a colour, as the map format allows it.
                editPlayer(session, [&](mapdoc::PlayerSettings& s) {
                    s.color = m_palette[static_cast<std::size_t>(color - m_colors.begin())];
                });
            } else if (click.control == m_start) {
                m_picking = !m_picking;
            } else if (click.control == m_remove && session.document.playerCount() > 1) {
                const std::uint8_t removed = session.player;
                edit(session, [&](mapdoc::Stroke& stroke) { stroke.removePlayer(removed); });
                session.player = removed == 0 ? std::uint8_t{0} : static_cast<std::uint8_t>(removed - 1);
                m_picking = false;
            }
        }
    }

    void PlayersPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        const std::size_t count = session.document.playerCount();
        const bool some = session.player < count;
        tree.control(m_body).visible = some;
        if (!some) {
            m_picking = false;
            tree.control(m_title).text = m_noPlayers;
            return;
        }
        const std::string number = std::to_string(session.player + 1);
        tree.control(m_title).text = filled(m_playerTitle, "%d", number);

        const mapdoc::PlayerSettings settings = session.document.player(session.player);
        tree.control(m_human).value = settings.human ? 1 : 0;
        tree.control(m_computer).value = settings.ai ? 1 : 0;
        // An opened map may hold a team or a colour that is not offered; then none is marked.
        for (std::size_t team = 0; team < m_teams.size(); ++team) {
            tree.control(m_teams[team]).down = team == settings.team;
        }
        ui::Control& chosen = tree.control(m_chosenColor);
        chosen.visible = false;
        for (std::size_t i = 0; i < m_colors.size() && i < m_palette.size(); ++i) {
            if (m_palette[i] == settings.color) {
                const ui::Box box = colorBox(static_cast<int>(i));
                chosen.box = {box.x - 2, box.y - 2, box.width + 4, box.height + 4};
                chosen.visible = true;
                break;
            }
        }

        ui::Control& start = tree.control(m_start);
        start.down = m_picking;
        start.text = settings.start ? filled(filled(m_setStartAt, "%d", std::to_string(settings.start->x)),
                                             "%d", std::to_string(settings.start->y))
                                    : m_setStart;
        ui::Control& remove = tree.control(m_remove);
        remove.text = filled(m_removeText, "%d", number);
        remove.enabled = count > 1;

        const content::OriginalMap& map = session.document.data().map;
        const auto theirs = [&](const auto& entity) { return entity.owner == session.player; };
        const auto houses = static_cast<std::size_t>(std::ranges::count_if(map.houses, theirs));
        auto people = static_cast<std::size_t>(std::ranges::count_if(map.units, theirs));
        for (const content::MissionGroup& group : map.groups) {
            people += theirs(group) ? group.members.size() : 0;
        }
        std::string gone = houses != 0 ? counted(houses, m_houseForms) : std::string{};
        if (people != 0) {
            gone += (gone.empty() ? "" : ", ") + counted(people, m_peopleForms);
        }
        // The last player cannot be removed, so nothing goes with them.
        tree.control(m_owned).text = gone.empty() || count < 2 ? std::string{} : filled(m_also, "%s", gone);
    }

    bool PlayersPage::escape() {
        const bool was = m_picking;
        m_picking = false;
        return was;
    }

    void PlayersPage::addStartFlags(const EditorSession& session, const sim::TerrainView& terrain,
                                    render::WorldSpriteLayer& sprites) const {
        // The flag of a house's rally point, which takes its owner's colour.
        constexpr std::size_t kFlagNumber = 249;
        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kScale = render::kSortKeyScale;
        const std::span<const render::SpriteGeometry> geometry = sprites.geometry(render::WorldArchive::Gui);
        if (kFlagNumber > geometry.size()) {
            return;
        }
        const render::SpriteGeometry& flag = geometry[kFlagNumber - 1];
        const std::uint32_t slot =
            sprites.archiveBase(render::WorldArchive::Gui) + static_cast<std::uint32_t>(kFlagNumber - 1);
        const auto& starts = session.document.data().map.centerScreens;
        std::vector<render::SpriteInstance> flags;
        for (std::size_t player = 0; player < session.document.playerCount() && player < starts.size();
             ++player) {
            if (!starts[player]) {
                continue;
            }
            const sim::TilePos tile = *starts[player];
            const std::int32_t anchorY = liftedPixelY(terrain, (tile.x * kTile + kTile / 2) * kScale,
                                                      (tile.y * kTile + kTile / 2) * kScale);
            flags.push_back({.x = tile.x * kTile + kTile / 2 + flag.pivotX,
                             .y = anchorY + flag.pivotY,
                             .sprite = render::spriteWithTeam(slot, static_cast<std::uint8_t>(player + 1)),
                             .sortKey = std::numeric_limits<std::int32_t>::max()});
        }
        sprites.addSprites(flags);
    }

}
