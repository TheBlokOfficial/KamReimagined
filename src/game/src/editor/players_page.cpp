#include "players_page.hpp"

#include "edit_step.hpp"

#include <kr/content/mp_colors.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>

namespace kr::game {

    namespace {

        // Body coordinates, from the page's top left corner.
        constexpr int kCheckHeight = 20;
        constexpr int kComputerY = 22;
        constexpr int kTeamLabelY = 46;
        constexpr int kTeamY = 66;
        constexpr int kColorLabelY = 95;
        constexpr int kColorY = 115;
        constexpr int kColorRowStep = 23;
        constexpr int kColorSize = 21; // a team field's too
        constexpr int kColorColumns = 8;
        constexpr int kStartY = 212;
        constexpr int kRevealY = 244;
        constexpr int kRevealAllY = 284;
        constexpr int kRemoveY = 306;
        constexpr int kButtonHeight = 30;
        constexpr int kRevealSize = 33;
        constexpr int kRadiusX = 37;
        constexpr int kRadiusHeight = 40;       // the caption strip over the bar
        constexpr int kRadiusThumb = 30;        // two digits
        constexpr std::size_t kHouseMark = 391; // GUI.rxx
        constexpr std::size_t kSunMark = 394;   // GUI.rxx
        constexpr std::array<float, 4> kWhite{1.0F, 1.0F, 1.0F, 1.0F};

        // Adds GUI picture `number` standing on the middle of `tile`, in `player`'s colour where the picture
        // has a part for it.
        void addMark(std::vector<render::SpriteInstance>& marks, const sim::TerrainView& terrain,
                     const render::WorldSpriteLayer& sprites, std::size_t number, sim::TilePos tile,
                     std::size_t player) {
            constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
            constexpr std::int32_t kScale = render::kSortKeyScale;
            const std::span<const render::SpriteGeometry> geometry =
                sprites.geometry(render::WorldArchive::Gui);
            if (number > geometry.size()) {
                return;
            }
            const render::SpriteGeometry& picture = geometry[number - 1];
            const std::uint32_t slot =
                sprites.archiveBase(render::WorldArchive::Gui) + static_cast<std::uint32_t>(number - 1);
            const std::int32_t anchorY = liftedPixelY(terrain, (tile.x * kTile + kTile / 2) * kScale,
                                                      (tile.y * kTile + kTile / 2) * kScale);
            marks.push_back({.x = tile.x * kTile + kTile / 2 + picture.pivotX,
                             .y = anchorY + picture.pivotY,
                             .sprite = render::spriteWithTeam(slot, static_cast<std::uint8_t>(player + 1)),
                             .sortKey = std::numeric_limits<std::int32_t>::max()});
        }

        // Outlines the tiles a disc around `at` uncovers: those of the map with any corner within `radius`
        // of the vertex at the lower right of `at`, as the start of a match counts them.
        void drawDisc(render::TerrainRenderer& terrain, const render::TerrainCamera& camera,
                      render::Viewport view, const sim::Terrain& map, sim::TilePos at, std::int32_t radius,
                      const std::array<float, 4>& colour) {
            const sim::TilePos centre{at.x + 1, at.y + 1};
            const auto gap = [](std::int32_t tile, std::int32_t vertex) {
                return std::int64_t{tile > vertex       ? tile - vertex
                                    : tile + 1 < vertex ? vertex - tile - 1
                                                        : 0};
            };
            std::vector<sim::TilePos> tiles;
            for (std::int32_t y = std::max(centre.y - radius - 1, 0);
                 y <= std::min(centre.y + radius, map.height() - 1); ++y) {
                for (std::int32_t x = std::max(centre.x - radius - 1, 0);
                     x <= std::min(centre.x + radius, map.width() - 1); ++x) {
                    const std::int64_t gx = gap(x, centre.x);
                    const std::int64_t gy = gap(y, centre.y);
                    if (gx * gx + gy * gy <= std::int64_t{radius} * radius) {
                        tiles.push_back({x, y});
                    }
                }
            }
            terrain.drawTileOutlines(camera, view, tiles, colour, false);
        }

        std::array<float, 4> playerColour(const EditorSession& session) {
            const data::Rgb8 colour = session.document.player(session.player).color;
            return {static_cast<float>(colour.r) / 255.0F, static_cast<float>(colour.g) / 255.0F,
                    static_cast<float>(colour.b) / 255.0F, 1.0F};
        }

        ui::Box fieldBox(int column, int y) {
            // The columns spread from one margin of the page to the other.
            return {column * (ui::kSidePageWidth - kColorSize) / (kColorColumns - 1), y, kColorSize,
                    kColorSize};
        }

        ui::Box colorBox(int index) {
            return fieldBox(index % kColorColumns, kColorY + index / kColorColumns * kColorRowStep);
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

        template <typename Set> void editPlayer(EditorSession& session, const Set& set) {
            mapdoc::PlayerSettings settings = session.document.player(session.player);
            set(settings);
            editStep(session, [&](mapdoc::Stroke& stroke) { stroke.setPlayer(session.player, settings); });
        }

    }

    void StartTool::press(EditorSession& session, sim::TilePos tile, platform::MouseButton) {
        if (session.player >= session.document.playerCount()) {
            return;
        }
        mapdoc::PlayerSettings settings = session.document.player(session.player);
        settings.start = tile;
        session.document.openStroke().setPlayer(session.player, settings);
    }

    void RevealTool::setRadius(std::int32_t radius) noexcept {
        m_radius = std::clamp(radius, 1, mapdoc::kMaxRevealRadius);
    }

    void RevealTool::press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) {
        m_button = button;
        if (button == platform::MouseButton::Left) {
            session.document.openStroke().setReveal(session.player, tile, m_radius);
        } else {
            session.document.openStroke().removeReveal(session.player, tile);
        }
    }

    void RevealTool::drag(EditorSession& session, sim::TilePos tile, std::int32_t) {
        if (m_button == platform::MouseButton::Right) {
            session.document.openStroke().removeReveal(session.player, tile);
        }
    }

    void RevealTool::drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                                const render::TerrainCamera& camera, render::Viewport view, sim::TilePos tile,
                                render::MapDrawList&) const {
        if (session.player < session.document.playerCount()) {
            drawDisc(terrain, camera, view, session.document.data().map.terrain, tile, m_radius, kWhite);
        }
    }

    void RevealTool::cursorSprites(const EditorSession& session, sim::TilePos tile, bool,
                                   render::WorldSpriteLayer& sprites) const {
        std::vector<render::SpriteInstance> marks;
        addMark(marks, session.display.world().terrainView(), sprites, kSunMark, tile, session.player);
        sprites.addSprites(marks);
    }

    PlayersPage::PlayersPage(ui::UiTree& tree, const data::LocalizedTexts& texts, const LockData& locks)
        : EditorPage(tree) {
        // In Sub's order: the pictures (GUI.rxx) and names. The settings show a player at a computer, as
        // they say who plays; the main tab above keeps the two people. The locks' pictures are those of the
        // original editor's lock pages.
        constexpr std::array<std::int32_t, kSubCount> kSubSprites{656, 38, 141, 327};
        constexpr std::array<std::uint32_t, kSubCount> kSubTexts{
            data::kTextEditorTitlePlayer, data::kTextEditorTitleHouseLocks, data::kTextEditorTitleUnitLocks,
            data::kTextEditorTitleTradeLocks};

        m_startAt = texts.text(data::kTextEditorStartAt);
        m_also = texts.text(data::kTextEditorAlsoRemoved);
        m_houseForms = texts.text(data::kTextEditorHouseForms);
        m_peopleForms = texts.text(data::kTextEditorPeopleForms);
        for (std::size_t i = 0; i < kSubCount; ++i) {
            m_titles[i] = texts.text(kSubTexts[i]);
        }
        m_title = addTitle(tree, m_titles.front());
        for (std::size_t i = 0; i < kSubCount; ++i) {
            m_subButtons[i] =
                tree.addButton(subTabBox(static_cast<int>(i)), tree.gui(kSubSprites[i]), root());
            tree.control(m_subButtons[i]).hint = m_titles[i];
        }
        m_locks.emplace(tree, locks, texts, root());
        m_body = tree.addPanel({0, 0, ui::kSidePageWidth, kRemoveY + kButtonHeight}, root());

        m_human = tree.addCheckbox({0, 0, ui::kSidePageWidth, kCheckHeight},
                                   texts.text(data::kTextEditorHuman), m_body);
        tree.control(m_human).wrap = true;
        m_computer = tree.addCheckbox({0, kComputerY, ui::kSidePageWidth, kCheckHeight},
                                      texts.text(data::kTextEditorComputer), m_body);
        tree.control(m_computer).wrap = true;

        tree.addLabel({0, kTeamLabelY, ui::kSidePageWidth, ui::kSidePageLabelHeight},
                      texts.text(data::kTextEditorTeam), ui::FontId::Metal, m_body);
        for (int team = 0; team <= kTeams; ++team) {
            ui::Control& field = tree.control(m_teams[static_cast<std::size_t>(team)] = tree.addFlatButton(
                                                  fieldBox(team, kTeamY), render::kNoUiSprite, m_body));
            field.text = team == 0 ? std::string("-") : std::to_string(team);
            field.font = ui::FontId::Grey;
        }

        tree.addLabel({0, kColorLabelY, ui::kSidePageWidth, ui::kSidePageLabelHeight},
                      texts.text(data::kTextEditorColor), ui::FontId::Metal, m_body);
        for (int i = 0; i < kColors; ++i) {
            const auto index = static_cast<std::size_t>(i);
            const ui::ControlId button = tree.addFlatButton(colorBox(i), render::kNoUiSprite, m_body);
            tree.control(button).fill = content::kMpColors[index];
            tree.control(button).hint = texts.text(data::kTextColorNameBase + static_cast<std::uint32_t>(i));
            m_colors[index] = button;
        }

        m_start = tree.addGameButton({0, kStartY, ui::kSidePageWidth, kButtonHeight},
                                     texts.text(data::kTextEditorSetStart), m_body);
        m_reveal = tree.addFlatButton({0, kRevealY, kRevealSize, kRevealSize}, tree.gui(kSunMark), m_body);
        tree.control(m_reveal).hint = texts.text(data::kTextEditorRevealedArea);
        m_radiusText = texts.text(data::kTextEditorRadius);
        m_radius = tree.addTrackBar({kRadiusX, kRevealY, ui::kSidePageWidth - kRadiusX, kRadiusHeight},
                                    mapdoc::kMaxRevealRadius - 1, m_body);
        tree.control(m_radius).thumbWidth = kRadiusThumb;
        showRadius(tree);
        m_revealAll = tree.addCheckbox({0, kRevealAllY, ui::kSidePageWidth, kCheckHeight},
                                       texts.text(data::kTextEditorRevealAll), m_body);

        m_remove = tree.addGameButton({0, kRemoveY, ui::kSidePageWidth, kButtonHeight},
                                      texts.text(data::kTextEditorRemovePlayer), m_body);
    }

    void PlayersPage::showRadius(ui::UiTree& tree) const {
        // The bar counts from 0, the radius from 1.
        const std::string radius = std::to_string(m_revealTool.radius());
        ui::Control& bar = tree.control(m_radius);
        bar.value = m_revealTool.radius() - 1;
        bar.thumbText = radius;
        bar.text = filled(m_radiusText, "%d", radius);
    }

    void PlayersPage::preset(const EditorShow& show) noexcept {
        using Page = EditorShow::Page;
        if (show.page == Page::Players) {
            m_chosen = Sub::Settings;
        } else if (show.page == Page::HouseLocks) {
            m_chosen = Sub::HouseLocks;
        } else if (show.page == Page::UnitLocks) {
            m_chosen = Sub::UnitLocks;
        } else if (show.page == Page::TradeLocks) {
            m_chosen = Sub::TradeLocks;
        }
    }

    void PlayersPage::handle(const ui::UiUpdate& update, const platform::Input& input,
                             EditorSession& session) {
        for (const ui::UiClick& click : update.clicks) {
            const auto picked = std::ranges::find(m_subButtons, click.control);
            if (click.button == platform::MouseButton::Left && picked != m_subButtons.end()) {
                m_chosen = static_cast<Sub>(picked - m_subButtons.begin());
                m_picking = false;
                m_revealing = false;
            }
        }
        // An undo of this frame may have taken the active player away.
        if (session.player >= session.document.playerCount()) {
            return;
        }
        if (!showsSettings()) {
            m_locks->handle(update, session);
            return;
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_human) {
                editPlayer(session, [&](mapdoc::PlayerSettings& s) { s.human = change.checked; });
            } else if (change.control == m_computer) {
                editPlayer(session, [&](mapdoc::PlayerSettings& s) { s.ai = change.checked; });
            } else if (change.control == m_revealAll) {
                editStep(session, [&](mapdoc::Stroke& stroke) {
                    stroke.setRevealAll(session.player, change.checked);
                });
            }
        }
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_radius) {
                m_revealTool.setRadius(change.value + 1);
            }
        }
        // Over the map only: the wheel over the panel or a box over the map is theirs.
        if (m_revealing && !update.captured && input.isDown(platform::Key::Ctrl)) {
            m_wheel += input.scroll().y;
            const float steps = std::trunc(m_wheel);
            m_wheel -= steps;
            m_revealTool.setRadius(m_revealTool.radius() + static_cast<std::int32_t>(steps));
        } else {
            m_wheel = 0.0F;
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
                    // The list's numbers start at 1; 0 is the lobby's random colour.
                    s.color = *content::mpColor(static_cast<std::uint8_t>(color - m_colors.begin() + 1));
                });
            } else if (click.control == m_start) {
                m_picking = !m_picking;
                m_revealing = false;
            } else if (click.control == m_reveal) {
                m_revealing = !m_revealing;
                m_picking = false;
            } else if (click.control == m_remove && session.document.playerCount() > 1) {
                const std::uint8_t removed = session.player;
                editStep(session, [&](mapdoc::Stroke& stroke) { stroke.removePlayer(removed); });
                session.player = removed == 0 ? std::uint8_t{0} : static_cast<std::uint8_t>(removed - 1);
                m_picking = false;
                m_revealing = false;
            }
        }
    }

    void PlayersPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        const auto chosen = static_cast<std::size_t>(m_chosen);
        tree.control(m_title).text = m_titles[chosen];
        for (std::size_t i = 0; i < kSubCount; ++i) {
            tree.control(m_subButtons[i]).down = i == chosen;
        }
        tree.control(m_body).visible = showsSettings();
        if (showsSettings()) {
            m_locks->show(tree, std::nullopt);
        } else {
            m_locks->show(tree, static_cast<LockKind>(chosen - 1));
            m_locks->refresh(tree, session);
        }

        const std::size_t count = session.document.playerCount();
        const mapdoc::PlayerSettings settings = session.document.player(session.player);
        tree.control(m_human).value = settings.human ? 1 : 0;
        tree.control(m_computer).value = settings.ai ? 1 : 0;
        // An opened map may hold a team or a colour that is not offered; then none is marked.
        for (std::size_t team = 0; team < m_teams.size(); ++team) {
            tree.control(m_teams[team]).down = team == settings.team;
        }
        for (std::size_t i = 0; i < m_colors.size(); ++i) {
            tree.control(m_colors[i]).down =
                content::mpColor(static_cast<std::uint8_t>(i + 1)) == settings.color;
        }

        ui::Control& start = tree.control(m_start);
        start.down = m_picking;
        start.hint = settings.start ? filled(filled(m_startAt, "%d", std::to_string(settings.start->x + 1)),
                                             "%d", std::to_string(settings.start->y + 1))
                                    : std::string{};
        ui::Control& remove = tree.control(m_remove);
        remove.enabled = count > 1;

        const content::OriginalMap& map = session.document.data().map;
        tree.control(m_reveal).down = m_revealing;
        showRadius(tree);
        tree.control(m_revealAll).value =
            std::ranges::any_of(map.clearUps,
                                [&](const content::MissionClearUp& clearUp) {
                                    return clearUp.all && clearUp.hand == session.player;
                                })
                ? 1
                : 0;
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
        remove.hint = gone.empty() || count < 2 ? std::string{} : filled(m_also, "%s", gone);
    }

    bool PlayersPage::escape() {
        const bool was = m_picking || m_revealing;
        m_picking = false;
        m_revealing = false;
        return was;
    }

    void PlayersPage::addMarks(const EditorSession& session, const sim::TerrainView& terrain,
                               std::optional<sim::TilePos> pointed, render::WorldSpriteLayer& sprites) const {
        if (session.player >= session.document.playerCount()) {
            return;
        }
        const content::OriginalMap& map = session.document.data().map;
        std::vector<render::SpriteInstance> marks;
        for (const content::MissionClearUp& clearUp : map.clearUps) {
            if (!clearUp.all && clearUp.hand == session.player) {
                addMark(marks, terrain, sprites, kSunMark, clearUp.at, session.player);
            }
        }
        if (const auto& start = map.centerScreens[session.player]) {
            addMark(marks, terrain, sprites, kHouseMark, *start, session.player);
        }
        if (m_picking && pointed) {
            addMark(marks, terrain, sprites, kHouseMark, *pointed, session.player);
        }
        sprites.addSprites(marks);
    }

    void PlayersPage::drawRevealAreas(const EditorSession& session, render::TerrainRenderer& terrain,
                                      const render::TerrainCamera& camera, render::Viewport view) const {
        if (session.player >= session.document.playerCount()) {
            return;
        }
        const content::OriginalMap& map = session.document.data().map;
        const std::array<float, 4> colour = playerColour(session);
        for (const content::MissionClearUp& clearUp : map.clearUps) {
            if (!clearUp.all && clearUp.hand == session.player) {
                drawDisc(terrain, camera, view, map.terrain, clearUp.at, clearUp.radius, colour);
            }
        }
    }

}
