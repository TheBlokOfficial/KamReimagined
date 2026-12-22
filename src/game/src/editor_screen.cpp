#include "editor_screen.hpp"

#include "ground_decals.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/game/fixed_step_loop.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/platform/gl.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <cstdlib>
#include <span>

namespace kr::game {

    namespace {

        constexpr int kLoadingText = 314;
        constexpr int kColumnButtonWidth = 196;
        constexpr int kColumnMargin = (kPanelWidth - kColumnButtonWidth) / 2;
        constexpr mapdoc::BrushArea kBrushArea{.shape = mapdoc::Shape::Circle, .radius = 2};
        constexpr std::uint8_t kTreeDensityPercent = 50;
        // Connectivity is relabelled over the whole map, which a larger map only affords once per stroke.
        constexpr std::int64_t kLiveSettleTiles = std::int64_t{256} * 256;

    }

    EditorScreen::EditorScreen(const EditorContext& context, const menu::EditorSource& source)
        : m_context(context), m_tree(context.ui.assets()), m_mapPath(source.mapPath),
          m_previousNs(context.clock.nowNs()) {
        const data::LocalizedTexts& texts = context.ui.texts();
        m_background = m_tree.addImage({}, m_tree.guiMain(17)); // first, so the page draws over it
        m_tree.control(m_background).tileX = true;
        m_tree.control(m_background).tileY = true;
        m_page = menu::addFramedPage(m_tree);
        m_column = m_tree.addImage({}, m_tree.guiMain(17)); // before its controls, which draw over it
        m_tree.control(m_column).tileX = true;
        m_tree.control(m_column).tileY = true;
        m_title = m_tree.addLabel({0, 20, kPanelWidth, 20}, texts.text(285), ui::FontId::Outline,
                                  ui::kNoControl, ui::TextAlign::Center);
        const std::string name = source.mapPath.empty()
                                     ? std::to_string(source.width) + " x " + std::to_string(source.height)
                                     : source.mapPath.stem().string();
        m_sourceName = m_tree.addLabel({kColumnMargin, 50, kColumnButtonWidth, 40}, name, ui::FontId::Metal,
                                       ui::kNoControl, ui::TextAlign::Center);
        m_tree.control(m_sourceName).wrap = true;
        m_play = m_tree.addMenuButton({kColumnMargin, 100, kColumnButtonWidth, 30}, texts.text(1076));
        m_tree.control(m_play).enabled = !m_mapPath.empty();
        m_quit = m_tree.addMenuButton({kColumnMargin, 140, kColumnButtonWidth, 30}, texts.text(117));
        m_loading =
            m_tree.addLabel({212, 354, 600, 20}, {}, ui::FontId::Outline, m_page, ui::TextAlign::Center);
        m_errorHeader = m_tree.addLabel({212, 364, 600, 20}, texts.text(315), ui::FontId::Outline, m_page,
                                        ui::TextAlign::Center);
        m_errorText =
            m_tree.addLabel({8, 394, 1008, 200}, {}, ui::FontId::Grey, m_page, ui::TextAlign::Center);
        m_tree.control(m_errorText).wrap = true;
        m_errorBack = m_tree.addMenuButton({100, 630, 224, 30}, texts.text(232), m_page);
        show(View::Editing);
        open(source);
    }

    void EditorScreen::open(const menu::EditorSource& source) {
        const content::ImportData& importData = m_context.assets.importData;
        const mapdoc::EditRules rules{.sim = m_context.assets.sim, .import = importData};
        if (source.mapPath.empty()) {
            m_document.emplace(mapdoc::EditorDocument::flat(source.width, source.height, rules));
        } else {
            const content::MissionTerrainRules missionRules =
                content::makeMissionRules(m_context.assets.sim, importData);
            std::string missionNote;
            content::OriginalMapResult loaded =
                content::loadMapFile(source.mapPath, importData.transitions, &missionRules, missionNote);
            if (!loaded.ok()) {
                const std::string error =
                    "cannot load map '" + source.mapPath.string() + "': " + loaded.error;
                m_context.log.log(core::LogLevel::Error, "{}", error);
                showLaunchError(m_context.ui.texts().text(630, source.mapPath.string()) + "||" + error);
                return;
            }
            if (!missionNote.empty()) {
                m_context.log.log(core::LogLevel::Info, "warning: {}; the map opens without its mission",
                                  missionNote);
                loaded.map->playerColors = content::defaultPlayerColors(importData);
            }
            for (const std::string& warning : loaded.mission.warnings) {
                m_context.log.log(core::LogLevel::Info, "mission warning: {}", warning);
            }
            content::MapDocument document{.map = std::move(*loaded.map)};
            if (loaded.meta) {
                document.meta = std::move(*loaded.meta);
            }
            m_document.emplace(std::move(document), rules);
        }
        const content::OriginalMap& map = m_document->data().map;
        m_display.emplace(m_document->data(), m_context.assets.sim, m_context.log);
        const sim::TerrainView terrain = m_display->world().terrainView();
        m_cameraMap = cameraMap(terrain);
        std::vector<std::string> notes;
        const std::uint8_t hand = content::chooseLocalHand(m_display->world(), std::nullopt, notes);
        const std::optional<sim::TilePos> start =
            hand < content::kMaxPlayers ? map.centerScreens[hand] : std::nullopt;
        m_camera.centreX =
            start ? static_cast<float>(start->x) + 0.5F : static_cast<float>(terrain.width) / 2;
        m_camera.centreY =
            start ? static_cast<float>(start->y) + 0.5F : static_cast<float>(terrain.height) / 2;
        if (m_context.camera) {
            m_camera = *m_context.camera;
        }
        const platform::FramebufferSize size = m_context.window.framebufferSize();
        m_mapRect = makeMapRect(size, true, m_context.ui.frameScale(size));
        placeCamera(m_camera, m_cameraMap, m_mapRect.size);
    }

    // The renderers are shared with matches, which leave their own map in them.
    void EditorScreen::onEnter() {
        m_previousNs = m_context.clock.nowNs();
        if (!m_document) {
            return; // the error of the map that could not be read stays up
        }
        show(View::Editing);
        const sim::World& world = m_display->world();
        const content::OriginalMap& map = m_document->data().map;
        m_context.terrain.setFieldGrounds(render::fieldGrounds(world.fields(), world.fieldStages()));
        m_context.terrain.setWineSoilTile(render::wineSoilTile(world.fieldStages()));
        m_context.terrain.setTerrain(world.terrainView(), m_context.mapSeed, map.look);
        if (m_context.sprites != nullptr) {
            m_context.sprites->setTeamColors(render::withSelectionColors(map.playerColors));
        }
    }

    void EditorScreen::onLeave() {
        endPaint();
        m_camera.dragging = false;
        m_context.window.setCursorConfined(std::nullopt);
    }

    void EditorScreen::showLoading(const std::string& title) {
        m_tree.control(m_loading).text = title.empty() ? m_context.ui.texts().text(kLoadingText) : title;
        show(View::Loading);
    }

    void EditorScreen::showLaunchError(const std::string& text) {
        m_tree.control(m_errorText).text = text;
        show(View::Error);
    }

    void EditorScreen::show(View view) {
        m_view = view;
        if (view != View::Editing) {
            endPaint();
        }
        for (const ui::ControlId id : {m_column, m_title, m_sourceName, m_play, m_quit}) {
            m_tree.control(id).visible = view == View::Editing;
        }
        // Editing shows the map where the other views have their background and framed page.
        m_tree.control(m_background).visible = view != View::Editing;
        m_tree.control(m_page).visible = view != View::Editing;
        m_tree.control(m_loading).visible = view == View::Loading;
        for (const ui::ControlId id : {m_errorHeader, m_errorText, m_errorBack}) {
            m_tree.control(id).visible = view == View::Error;
        }
    }

    // Never scaled: the page keeps its size and is centred, clipped to the window's height.
    void EditorScreen::place(platform::FramebufferSize logical) {
        ui::placeCentredTiling(m_tree, m_background, logical.width, logical.height);
        m_tree.control(m_column).box = {0, 0, kPanelWidth, logical.height};
        const int height = std::min(logical.height, menu::kPageHeight);
        m_tree.control(m_page).box.height = height;
        ui::placePage(m_tree, m_page, (logical.width - menu::kPageWidth) / 2, (logical.height - height) / 2);
    }

    Transition EditorScreen::frame() {
        platform::Window& window = m_context.window;
        window.pollEvents();
        const std::int64_t nowNs = m_context.clock.nowNs();
        const float seconds = static_cast<float>(nowNs - m_previousNs) * 1e-9F;
        m_previousNs = nowNs;
        const platform::FramebufferSize size = window.framebufferSize();
        // before the cursor: a change rebuilds it
        const int scale = m_context.ui.frameScale(size);
        if (size.width > 0 && size.height > 0) {
            m_mapRect = makeMapRect(size, true, scale); // minimised: keep the map view
        }
        m_tree.setPointerScale(scale);
        place({size.width * 100 / scale, size.height * 100 / scale});
        const ui::UiUpdate update = m_tree.update(window.input());
        if (update.clickSound != ui::ClickSound::None) {
            m_clickSound = update.clickSound;
        }
        const bool escape = window.input().wasPressed(platform::Key::Escape);
        bool quit = escape && m_view == View::Editing && !m_paintButton;
        bool back = escape && m_view == View::Error;
        bool play = false;
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left) {
                play = play || click.control == m_play;
                quit = quit || click.control == m_quit;
                back = back || click.control == m_errorBack;
            }
        }
        // Without a map there is nothing to go back to.
        if (quit || (back && !m_document)) {
            return Transition::closeEditor();
        }
        if (play) {
            content::MatchRequest request;
            request.mapPath = m_mapPath;
            request.dynamicFog = true; // a test game starts as a single map does from the menu
            return Transition::playMap(std::move(request));
        }
        if (back) {
            show(View::Editing);
        }
        if (m_view == View::Editing) {
            updateView(seconds);
            if (escape && m_paintButton) {
                cancelPaint();
            }
            updateHistory(window.input());
            updatePaint(window.input(), static_cast<std::int32_t>(seconds * 1000.0F));
        } else {
            m_camera.dragging = false;
        }
        CursorKind cursor = CursorKind::Default;
        if (m_camera.dragging) {
            cursor = CursorKind::Drag;
        } else if (m_view == View::Editing && window.input().focused()) {
            cursor = edgeScrollCursor(edgeScroll(window.screenPointer(), window.screenBounds()));
        }
        window.setCursorConfined(m_camera.dragging ? std::optional<int>(kDragConfineInset) : std::nullopt);
        m_context.ui.showCursor(window, cursor);

        glViewport(0, 0, size.width, size.height);
        glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        if (size.width > 0 && size.height > 0) {
            if (m_view == View::Editing) {
                drawWorld(nowNs);
            }
            m_context.ui.drawTree(m_tree, {size.width, size.height});
        }
        window.swapBuffers();
        return Transition::none();
    }

    void EditorScreen::updateView(float seconds) {
        platform::Window& window = m_context.window;
        const platform::Input& input = window.input();
        const CameraPlacement placement{m_mapRect.x, false,
                                        ScreenPointer{window.screenPointer(), window.screenBounds()}, false};
        updateCamera(m_camera, input, std::min(seconds, kMaxCameraStepSeconds), m_cameraMap, m_mapRect.size,
                     placement, scrollSpeedOfPosition(m_context.settings.input.scrollSpeed));
        const std::optional<render::ScreenPoint> point = mapPoint(input.pointer(), m_mapRect);
        m_hover = point ? render::pickTerrain(m_display->world().terrainView(), m_camera.terrainCamera(),
                                              m_mapRect.size, *point)
                        : std::nullopt;
    }

    // Ctrl+Z takes a stroke back; Ctrl+Y and Ctrl+Shift+Z repeat it.
    void EditorScreen::updateHistory(const platform::Input& input) {
        const bool z = input.wasPressed(platform::Key::Z) && input.modifiersAtPress(platform::Key::Z).ctrl;
        const bool y = input.wasPressed(platform::Key::Y) && input.modifiersAtPress(platform::Key::Y).ctrl;
        if (!z && !y) {
            return;
        }
        const bool redo = y || input.modifiersAtPress(platform::Key::Z).shift;
        // Empty while a stroke is being painted, so the keys do nothing until the button is released.
        const std::optional<mapdoc::Change> change = redo ? m_document->redo() : m_document->undo();
        if (change) {
            applyChange(*change);
            m_display->settle(); // large maps do not settle in applyChange
        }
    }

    void EditorScreen::updatePaint(const platform::Input& input, std::int32_t elapsedMs) {
        if (!m_paintButton) {
            for (const platform::MouseButton button :
                 {platform::MouseButton::Left, platform::MouseButton::Right}) {
                if (m_hover && input.wasPressed(button)) {
                    m_paintButton = button;
                    m_lastSample.reset();
                    ++m_strokeSeed;
                    static_cast<void>(m_document->beginStroke());
                    break;
                }
            }
            if (!m_paintButton) {
                return;
            }
        }
        mapdoc::Stroke& stroke = m_document->openStroke();
        if (m_hover) {
            const sim::TilePos to{m_hover->tileX, m_hover->tileY};
            const sim::TilePos from = m_lastSample.value_or(to);
            const bool erase = *m_paintButton == platform::MouseButton::Right;
            const mapdoc::Brush brush =
                erase ? mapdoc::Brush{mapdoc::ObjectBrush{}}
                      : mapdoc::Brush{
                            mapdoc::TreeBrush{.densityPercent = kTreeDensityPercent, .seed = m_strokeSeed}};
            // Every tile on the line from the last sample, so a fast drag leaves no gaps.
            const std::int32_t steps = std::max(std::abs(to.x - from.x), std::abs(to.y - from.y));
            for (std::int32_t step = std::min(steps, 1); step <= steps; ++step) {
                const sim::TilePos centre{from.x + (to.x - from.x) * step / std::max(steps, 1),
                                          from.y + (to.y - from.y) * step / std::max(steps, 1)};
                mapdoc::paint(stroke, m_display->world(), brush, kBrushArea, centre, elapsedMs, erase);
            }
            m_lastSample = to;
        } else {
            m_lastSample.reset(); // no line across what the pointer left out
        }
        applyChange(stroke.takeChange());
        // A release after the window lost focus is made up by the window and ends the stroke all the same.
        if (!input.isDown(*m_paintButton) || input.focusLost()) {
            endPaint();
        }
    }

    void EditorScreen::applyChange(const mapdoc::Change& change) {
        if (change.terrain.empty()) {
            return;
        }
        m_display->mirror(m_document->data(), change);
        const sim::TerrainView terrain = m_display->world().terrainView();
        if (std::int64_t{terrain.width} * terrain.height <= kLiveSettleTiles) {
            m_display->settle();
        }
        m_context.terrain.update(m_display->world().terrainView(), change.terrain);
    }

    void EditorScreen::endPaint() {
        if (!m_paintButton) {
            return;
        }
        m_document->endStroke();
        m_display->settle();
        m_paintButton.reset();
    }

    void EditorScreen::cancelPaint() {
        applyChange(m_document->cancelStroke());
        m_display->settle();
        m_paintButton.reset();
    }

    void EditorScreen::drawWorld(std::int64_t nowNs) {
        const sim::World& world = m_display->world();
        const sim::TerrainView terrain = world.terrainView();
        const render::TerrainCamera camera = m_camera.terrainCamera();
        const render::Viewport view = m_mapRect.size;
        // The world stands still, so water and map objects animate by the clock, at a match's tick rate.
        const auto tick = static_cast<std::uint32_t>(nowNs / FixedStepLoop::kDefaultTickNs);
        glViewport(m_mapRect.x, 0, view.width, view.height);
        m_context.terrain.draw(camera, view, tick);
        if (render::WorldSpriteLayer* sprites = m_context.sprites) {
            sprites->setFogTexture(m_context.terrain.fogTexture());
            m_decals.clear();
            // No hand: the field fences without any player's plans.
            appendGroundDecals(world, terrain, world.fields(), sim::kNoHand,
                               render::visibleTiles(camera, view, terrain.width, terrain.height),
                               sprites->archiveBase(render::WorldArchive::Gui),
                               sprites->geometry(render::WorldArchive::Gui).size(), PendingPlans(world, {}),
                               {}, m_decals);
            sprites->drawDecals(m_decals, m_context.terrain.heightsTexture(), camera, view);
            const WorldDrawFilter filter{.unitClip = unitClip(camera, view, terrain.width, terrain.height),
                                         .visibleTiles = {},
                                         .ownHand = std::nullopt};
            buildWorldDrawList(world, m_context.assets.sim.unitDat,
                               {sprites->geometry(render::WorldArchive::Units),
                                sprites->archiveBase(render::WorldArchive::Units)},
                               core::Fixed::fromInt(1), filter, m_drawList);
            sprites->beginFrame(terrain, camera, view, tick);
            addWorldDrawList(m_drawList, *sprites);
            sprites->finishFrame();
        }
        if (m_hover) {
            const std::vector<sim::TilePos> tiles =
                mapdoc::brushTiles(terrain, kBrushArea, {m_hover->tileX, m_hover->tileY});
            m_context.terrain.drawTileOutlines(camera, view, tiles, {1.0F, 1.0F, 1.0F, 1.0F});
        }
    }

}
