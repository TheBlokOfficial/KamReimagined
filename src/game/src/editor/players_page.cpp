#include "players_page.hpp"

#include "edit_step.hpp"

#include <kr/content/mp_colors.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <string_view>

namespace kr::game {

    namespace {

        // Body coordinates, from the page's top left corner.
        constexpr int kCheckHeight = 20;
        constexpr int kComputerY = 22;
        constexpr int kTeamLabelY = 44;
        constexpr int kTeamY = 63;
        constexpr int kColorLabelY = 89;
        constexpr int kColorY = 108;
        constexpr int kColorRowStep = 23;
        constexpr int kColorSize = 21; // a team field's too
        constexpr int kColorColumns = 8;
        // Two marker rows, each an icon button with what belongs to it beside it.
        constexpr int kRevealY = 201;
        constexpr int kRevealAllY = 236;
        constexpr int kRevealAllHeight = 36; // two lines, which some languages need
        constexpr int kStartY = 272;
        constexpr int kRemoveY = 306;
        constexpr int kButtonHeight = 30;
        constexpr int kMarkerSize = 33;
        constexpr int kBesideX = 37;
        constexpr int kRadiusHeight = 20;       // a bar without a caption
        constexpr int kRadiusThumb = 30;        // two digits
        constexpr std::size_t kHouseMark = 391; // GUI.rxx
        constexpr std::size_t kSunMark = 394;   // GUI.rxx
        // KaM Remake's texts, so every language it has reads them.
        constexpr std::uint32_t kJumpText = 420;      // "Jump to location"
        constexpr std::uint32_t kStartHintText = 421; // "Center screen on mission start"
        constexpr std::uint32_t kRevealAllText = 423; // "Reveal all"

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

        constexpr std::int32_t kPoint = render::kMapPointsPerTile;
        // The original editor's circle: its segments, and how strongly the colour tints the ground inside a
        // placed area and inside the one under the pointer.
        constexpr int kSegments = 48;
        constexpr std::uint8_t kAreaAlpha = 32;
        constexpr std::uint8_t kPointedAlpha = 16;

        render::Rgba8 colourOf(const EditorSession& session, std::uint8_t player) {
            const data::Rgb8 colour = session.document.player(player).color;
            return {colour.r, colour.g, colour.b, 255};
        }

        // Keeps the part of `polygon` left of the line from `a` to `b`.
        void clip(std::vector<render::MapPoint>& polygon, render::MapPoint a, render::MapPoint b,
                  std::vector<render::MapPoint>& kept) {
            const auto side = [a, b](render::MapPoint p) {
                return std::int64_t{b.x - a.x} * (p.y - a.y) - std::int64_t{b.y - a.y} * (p.x - a.x);
            };
            kept.clear();
            for (std::size_t i = 0; i < polygon.size(); ++i) {
                const render::MapPoint from = polygon[i];
                const render::MapPoint to = polygon[(i + 1) % polygon.size()];
                const std::int64_t here = side(from);
                const std::int64_t there = side(to);
                if (here >= 0) {
                    kept.push_back(from);
                }
                if ((here >= 0) != (there >= 0)) {
                    const double share = static_cast<double>(here) / static_cast<double>(here - there);
                    kept.push_back(
                        {from.x + static_cast<std::int32_t>(std::lround(share * (to.x - from.x))),
                         from.y + static_cast<std::int32_t>(std::lround(share * (to.y - from.y)))});
                }
            }
            polygon.swap(kept);
        }

        // Appends the circle of `radius` tiles around the middle of tile `at`: tinted inside, with a line
        // round it, both on the map only. The tint is cut into the ground's triangles, so it lies on the
        // hills.
        void addCircle(render::MapDrawList& out, const sim::Terrain& map, sim::TilePos at,
                       std::int32_t radius, render::Rgba8 colour, std::uint8_t alpha) {
            const render::MapPoint centre{at.x * kPoint + kPoint / 2, at.y * kPoint + kPoint / 2};
            const std::int32_t reach = radius * kPoint;
            std::array<render::MapPoint, kSegments> corners{};
            for (int i = 0; i < kSegments; ++i) {
                const double angle = 2.0 * std::numbers::pi * i / kSegments;
                corners[static_cast<std::size_t>(i)] = {
                    centre.x + static_cast<std::int32_t>(std::lround(reach * std::cos(angle))),
                    centre.y + static_cast<std::int32_t>(std::lround(reach * std::sin(angle)))};
            }
            const render::Rgba8 tint{colour.r, colour.g, colour.b, alpha};
            // A triangle with all corners this near lies wholly inside the polygon.
            const double inner = reach * std::cos(std::numbers::pi / kSegments);
            const auto near = [&](render::MapPoint p) {
                const double dx = p.x - centre.x;
                const double dy = p.y - centre.y;
                return dx * dx + dy * dy <= inner * inner;
            };
            std::vector<render::MapPoint> polygon;
            std::vector<render::MapPoint> kept;
            for (std::int32_t y = std::max(at.y - radius, 0); y <= std::min(at.y + radius, map.height() - 1);
                 ++y) {
                for (std::int32_t x = std::max(at.x - radius, 0);
                     x <= std::min(at.x + radius, map.width() - 1); ++x) {
                    const render::MapPoint nw{x * kPoint, y * kPoint};
                    const render::MapPoint se{nw.x + kPoint, nw.y + kPoint};
                    for (const render::MapPoint third : {render::MapPoint{se.x, nw.y}, {nw.x, se.y}}) {
                        // Both halves wound like the circle.
                        const bool upper = third.y == nw.y;
                        polygon = {nw, upper ? third : se, upper ? se : third};
                        if (!(near(nw) && near(se) && near(third))) {
                            for (std::size_t i = 0; i < corners.size() && !polygon.empty(); ++i) {
                                clip(polygon, corners[i], corners[(i + 1) % corners.size()], kept);
                            }
                        }
                        for (std::size_t i = 2; i < polygon.size(); ++i) {
                            out.triangles.push_back({{polygon[0], polygon[i - 1], polygon[i]}, tint});
                        }
                    }
                }
            }
            const auto onMap = [&map](render::MapPoint p) {
                return render::MapPoint{std::clamp(p.x, 0, map.width() * kPoint),
                                        std::clamp(p.y, 0, map.height() * kPoint)};
            };
            render::MapPoint from = onMap(corners.back());
            for (const render::MapPoint corner : corners) {
                out.lines.push_back({from, onMap(corner), colour});
                from = onMap(corner);
            }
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

    void RevealTool::drawCursor(const EditorSession& session, render::TerrainRenderer&,
                                const render::TerrainCamera&, render::Viewport, sim::TilePos tile,
                                render::MapDrawList& overlay) const {
        if (session.player >= session.document.playerCount()) {
            return;
        }
        const sim::Terrain& map = session.document.data().map.terrain;
        RevealCircles wanted{.width = map.width(),
                             .height = map.height(),
                             .colour = colourOf(session, session.player),
                             .discs = {{tile, m_radius}}};
        if (wanted != m_cut) {
            m_circle.clear();
            addCircle(m_circle, map, tile, m_radius, wanted.colour, kPointedAlpha);
            m_cut = std::move(wanted);
        }
        overlay.triangles.insert(overlay.triangles.end(), m_circle.triangles.begin(),
                                 m_circle.triangles.end());
        overlay.lines.insert(overlay.lines.end(), m_circle.lines.begin(), m_circle.lines.end());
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

        m_reveal = tree.addFlatButton({0, kRevealY, kMarkerSize, kMarkerSize}, tree.gui(kSunMark), m_body);
        tree.control(m_reveal).hint = texts.text(data::kTextEditorRevealedArea);
        m_radius = tree.addTrackBar({kBesideX, kRevealY + (kMarkerSize - kRadiusHeight) / 2,
                                     ui::kSidePageWidth - kBesideX, kRadiusHeight},
                                    mapdoc::kMaxRevealRadius - 1, m_body);
        tree.control(m_radius).thumbWidth = kRadiusThumb;
        showRadius(tree);
        m_revealAll = tree.addCheckbox({0, kRevealAllY, ui::kSidePageWidth, kRevealAllHeight},
                                       texts.text(kRevealAllText), m_body);
        tree.control(m_revealAll).wrap = true;
        m_start = tree.addFlatButton({0, kStartY, kMarkerSize, kMarkerSize}, tree.gui(kHouseMark), m_body);
        tree.control(m_start).hint = texts.text(kStartHintText);
        m_jump =
            tree.addGameButton({kBesideX, kStartY, ui::kSidePageWidth - kBesideX, kMarkerSize}, {}, m_body);
        tree.control(m_jump).hint = texts.text(kJumpText);

        m_remove = tree.addGameButton({0, kRemoveY, ui::kSidePageWidth, kButtonHeight},
                                      texts.text(data::kTextEditorRemovePlayer), m_body);
    }

    void PlayersPage::showRadius(ui::UiTree& tree) const {
        // The bar counts from 0, the radius from 1.
        ui::Control& bar = tree.control(m_radius);
        bar.value = m_revealTool.radius() - 1;
        bar.thumbText = std::to_string(m_revealTool.radius());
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
            } else if (click.control == m_jump) {
                m_centre = session.document.player(session.player).start;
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

        tree.control(m_start).down = m_picking;
        // Counted from 1, as the mission scripts and the original editor count tiles.
        ui::Control& jump = tree.control(m_jump);
        jump.enabled = settings.start.has_value();
        jump.text = settings.start ? "(" + std::to_string(settings.start->x + 1) + ";" +
                                         std::to_string(settings.start->y + 1) + ")"
                                   : std::string("-");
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
                addMark(marks, terrain, sprites, kSunMark, clearUp.at, clearUp.hand);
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

    bool PlayersPage::updateRevealAreas(const EditorSession& session, bool shown,
                                        render::MapDrawList& overlay) {
        const content::OriginalMap& map = session.document.data().map;
        RevealCircles wanted;
        if (shown && session.player < session.document.playerCount()) {
            for (const content::MissionClearUp& clearUp : map.clearUps) {
                if (!clearUp.all && clearUp.hand == session.player) {
                    wanted.discs.emplace_back(clearUp.at, clearUp.radius);
                }
            }
            if (!wanted.discs.empty()) {
                wanted.width = map.terrain.width();
                wanted.height = map.terrain.height();
                wanted.colour = colourOf(session, session.player);
            }
        }
        if (wanted == m_drawnAreas) {
            return false;
        }
        overlay.clear();
        for (const auto& [at, radius] : wanted.discs) {
            addCircle(overlay, map.terrain, at, radius, wanted.colour, kAreaAlpha);
        }
        m_drawnAreas = std::move(wanted);
        return true;
    }

}
