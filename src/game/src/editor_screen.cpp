#include "editor_screen.hpp"

#include "ground_decals.hpp"

#include <kr/content/world_assembly.hpp>
#include <kr/game/fixed_step_loop.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/platform/gl.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <array>
#include <span>

namespace kr::game {

    namespace {

        constexpr int kLoadingText = 314;
        constexpr int kColumnButtonWidth = 196;
        constexpr int kColumnMargin = (kPanelWidth - kColumnButtonWidth) / 2;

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
        if (source.mapPath.empty()) {
            content::OriginalMap flat{.terrain = sim::Terrain(source.width, source.height),
                                      .look = {},
                                      .houses = {},
                                      .playerColors = content::defaultPlayerColors(importData),
                                      .units = {},
                                      .groups = {},
                                      .groupOrders = {},
                                      .alliances = {},
                                      .houseLocks = {},
                                      .fields = {}};
            sim::World world = content::buildWorld(flat, m_context.assets.sim, content::kDefaultGeneratedSeed,
                                                   m_context.log);
            m_map.emplace(content::MatchSetup{.world = std::move(world),
                                              .look = {},
                                              .playerColors = flat.playerColors,
                                              .startTile = std::nullopt,
                                              .mapName = {},
                                              .mapPath = {},
                                              .notes = {}});
        } else {
            content::MatchRequest request;
            request.mapPath = source.mapPath;
            content::AssembleResult assembled =
                content::assembleMatch(request, m_context.assets.sim, importData, m_context.log);
            if (!assembled.ok()) {
                m_context.log.log(core::LogLevel::Error, "{}", assembled.error);
                showLaunchError(m_context.ui.texts().text(630, source.mapPath.string()) + "||" +
                                assembled.error);
                return;
            }
            for (const std::string& note : assembled.setup->notes) {
                m_context.log.log(core::LogLevel::Info, "{}", note);
            }
            m_map = std::move(assembled.setup);
        }
        const sim::TerrainView terrain = m_map->world.terrainView();
        m_cameraMap = cameraMap(terrain);
        const std::optional<sim::TilePos> start = m_map->startTile;
        m_camera.centreX =
            start ? static_cast<float>(start->x) + 0.5F : static_cast<float>(terrain.width) / 2;
        m_camera.centreY =
            start ? static_cast<float>(start->y) + 0.5F : static_cast<float>(terrain.height) / 2;
        const platform::FramebufferSize size = m_context.window.framebufferSize();
        m_mapRect = makeMapRect(size, true, m_context.ui.frameScale(size));
        placeCamera(m_camera, m_cameraMap, m_mapRect.size);
    }

    // The renderers are shared with matches, which leave their own map in them.
    void EditorScreen::onEnter() {
        m_previousNs = m_context.clock.nowNs();
        if (!m_map) {
            return; // the error of the map that could not be read stays up
        }
        show(View::Editing);
        const sim::World& world = m_map->world;
        m_context.terrain.setFieldGrounds(render::fieldGrounds(world.fields(), world.fieldStages()));
        m_context.terrain.setWineSoilTile(render::wineSoilTile(world.fieldStages()));
        m_context.terrain.setTerrain(world.terrainView(), m_context.mapSeed, m_map->look);
        if (m_context.sprites != nullptr) {
            m_context.sprites->setTeamColors(render::withSelectionColors(m_map->playerColors));
        }
    }

    void EditorScreen::onLeave() {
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
        bool quit = escape && m_view == View::Editing;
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
        if (quit || (back && !m_map)) {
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
        m_hover = point ? render::pickTerrain(m_map->world.terrainView(), m_camera.terrainCamera(),
                                              m_mapRect.size, *point)
                        : std::nullopt;
    }

    void EditorScreen::drawWorld(std::int64_t nowNs) {
        const sim::World& world = m_map->world;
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
            const std::array<sim::TilePos, 1> tile{{{m_hover->tileX, m_hover->tileY}}};
            m_context.terrain.drawTileOutlines(camera, view, tile, {1.0F, 1.0F, 1.0F, 1.0F});
        }
    }

}
