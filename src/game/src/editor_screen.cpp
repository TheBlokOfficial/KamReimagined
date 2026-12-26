#include "editor_screen.hpp"

#include "editor/selection.hpp"
#include "rally_mark.hpp"
#include "world_view.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/game/fixed_step_loop.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/mapdoc/map_file.hpp>
#include <kr/mapdoc/new_map.hpp>
#include <kr/mapdoc/validate.hpp>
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
        // The lines over the map's top left corner: the map's name, the tile under the pointer and under
        // them the passing notice.
        constexpr int kReadoutX = kPanelWidth + 4;
        constexpr int kNameY = 10;
        constexpr int kCoordinatesY = 30;
        constexpr int kNoticeY = 50;
        constexpr std::int64_t kNoticeNs = 2'500'000'000;
        constexpr int kMaxNameSuffix = 99;
        constexpr std::int32_t kShowStrokeMs = 1000;

        // Connectivity is relabelled over the whole map, which a larger map only affords once per stroke.
        constexpr std::int64_t kLiveSettleTiles = std::int64_t{256} * 256;

    }

    EditorScreen::EditorScreen(const EditorContext& context, const menu::EditorSource& source)
        : m_context(context), m_tree(context.ui.assets()), m_previousNs(context.clock.nowNs()) {
        const data::LocalizedTexts& texts = context.ui.texts();
        m_background = m_tree.addImage({}, m_tree.guiMain(17)); // first, so the page draws over it
        m_tree.control(m_background).tileX = true;
        m_tree.control(m_background).tileY = true;
        m_page = menu::addFramedPage(m_tree);
        m_column.emplace(m_tree, m_context);
        for (std::optional<render::MapDrawRenderer>* renderer : {&m_cursorRenderer, &m_areaRenderer}) {
            render::MapDrawRendererCreateResult created = render::MapDrawRenderer::create();
            if (created.ok()) {
                *renderer = std::move(created.renderer);
            } else {
                context.log.log(core::LogLevel::Warning, "no brush outline or dots: {}", created.error);
            }
        }
        m_mapName = m_tree.addLabel({kReadoutX, kNameY, 500, 20}, {}, ui::FontId::Grey);
        m_readout = m_tree.addLabel({kReadoutX, kCoordinatesY, 320, 20}, {}, ui::FontId::Grey);
        m_notice = m_tree.addLabel({kReadoutX, kNoticeY, 320, 20}, texts.text(data::kTextEditorSaved),
                                   ui::FontId::Outline);
        m_loading =
            m_tree.addLabel({212, 354, 600, 20}, {}, ui::FontId::Outline, m_page, ui::TextAlign::Center);
        m_errorHeader = m_tree.addLabel({212, 364, 600, 20}, texts.text(315), ui::FontId::Outline, m_page,
                                        ui::TextAlign::Center);
        m_errorText =
            m_tree.addLabel({8, 394, 1008, 200}, {}, ui::FontId::Grey, m_page, ui::TextAlign::Center);
        m_tree.control(m_errorText).wrap = true;
        m_errorBack = m_tree.addMenuButton({100, 630, 224, 30}, texts.text(232), m_page);
        m_settings.emplace(m_tree, texts, context.settings);
        show(View::Editing);
        open(source);
        applyShow();
    }

    void EditorScreen::applyShow() {
        if (!m_context.show || !m_session) {
            return;
        }
        m_column->preset(*m_context.show);
        m_scriptPending = true;
        const std::optional<sim::TilePos> tile = m_context.show->tile;
        if (!tile) {
            return;
        }
        const sim::TerrainView terrain = m_display->world().terrainView();
        if (tile->x >= terrain.width || tile->y >= terrain.height) {
            m_context.log.log(core::LogLevel::Error, "--editor-show: tile {}:{} is not on the {}x{} map",
                              tile->x, tile->y, terrain.width, terrain.height);
            m_tileOffMap = true;
            return;
        }
        m_pinnedTile = tile;
        m_paintPinned = m_context.show->paint;
        m_selectPinned = m_context.show->select;
    }

    void EditorScreen::paintPinned() {
        MapTool* tool = m_column->tool();
        if (tool == nullptr) {
            return;
        }
        m_session->vertex = *m_pinnedTile;
        showEdited(*tool, platform::MouseButton::Left, *m_pinnedTile);
        m_strokeTool = tool;
        static_cast<void>(m_document->beginStroke());
        tool->press(*m_session, *m_pinnedTile, platform::MouseButton::Left);
        tool->drag(*m_session, *m_pinnedTile, kShowStrokeMs);
        endStroke();
        showReached();
    }

    EditorScreen::~EditorScreen() {
        removeTryCopy(); // the program may be left from inside a test match
    }

    // Nobody edits what they cannot see.
    void EditorScreen::showEdited(const MapTool& tool, platform::MouseButton button, sim::TilePos tile) {
        if (tool.writesObjects(button)) {
            m_column->showObjects();
        }
        if (button == platform::MouseButton::Left) {
            const std::optional<PaintAim> aim = tool.paintAim(*m_session, tile);
            if (aim && mapdoc::isMountainKind(aim->kind)) {
                m_column->showMountains();
            }
        }
        followViewOptions();
    }

    void EditorScreen::showReached() {
        if (!m_session->reachedMountain) {
            return;
        }
        m_session->reachedMountain = false;
        m_column->showMountains();
        followViewOptions();
    }

    mapdoc::EditRules EditorScreen::editRules() const noexcept {
        return {.sim = m_context.assets.sim, .import = m_context.assets.importData};
    }

    void EditorScreen::open(const menu::EditorSource& source) {
        const content::ImportData& importData = m_context.assets.importData;
        const mapdoc::EditRules rules = editRules();
        bool missionLost = false;
        if (source.mapPath.empty()) {
            const auto seed =
                static_cast<std::uint64_t>(m_context.clock.nowNs()); // different ground each time
            m_document.emplace(
                mapdoc::newMap({.width = source.width, .height = source.height, .seed = seed}, rules));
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
                m_context.log.log(core::LogLevel::Warning, "{}; the map opens without its mission",
                                  missionNote);
                missionLost = true;
                loaded.map->playerColors = content::defaultPlayerColors(importData);
            }
            for (const std::string& warning : loaded.mission.warnings) {
                m_context.log.log(core::LogLevel::Info, "mission warning: {}", warning);
            }
            content::MapDocument document{.map = std::move(*loaded.map)};
            if (loaded.meta) {
                document.meta = std::move(*loaded.meta);
            } else if (missionNote.empty()) {
                mapdoc::completeRemakeMap(document, source.mapPath, importData);
            }
            m_document.emplace(std::move(document), rules);
        }
        const content::OriginalMap& map = m_document->data().map;
        m_display.emplace(m_document->data(), m_context.assets.sim, m_context.log);
        m_veinLabels.emplace(m_context.ui.assets());
        const sim::TerrainView terrain = m_display->world().terrainView();
        m_cameraMap = cameraMap(terrain);
        // Not the first hand without a computer script: on a map whose players all have one, that is a hand
        // past the last player.
        const std::uint8_t player = m_document->data().meta.defaultHuman;
        std::optional<Camera> wanted = m_context.camera;
        if (!wanted && m_context.show && m_context.show->tile) {
            wanted = cameraOnTile(*m_context.show->tile);
        }
        if (!wanted && map.centerScreens[player]) {
            wanted = cameraOnTile(*map.centerScreens[player]);
        }
        const platform::FramebufferSize size = m_context.window.framebufferSize();
        m_mapRect = makeMapRect(size, true, m_context.ui.frameScale(size));
        m_camera = openingCamera(m_cameraMap, m_mapRect.size, wanted);
        m_session.emplace(
            EditorSession{.document = *m_document,
                          .display = *m_display,
                          // An opened map may name a player who has no square.
                          .player = player < mapdoc::kMaxMapPlayers ? player : std::uint8_t{0},
                          .mapPath = source.mapPath,
                          .apply =
                              [this](const mapdoc::Change& change) {
                                  applyChange(change);
                                  m_display->settle(); // large maps do not settle in applyChange
                              },
                          .unitDat = &m_context.assets.sim.unitDat,
                          .view = &m_shown});
        // What the player would save over is missing, so this is up before they touch anything.
        if (missionLost) {
            m_column->openMenu();
            m_column->menu().showFailure(m_context.ui.texts().text(data::kTextEditorMissionLost));
        }
    }

    bool EditorScreen::holdClose() {
        if (!m_document) {
            return false;
        }
        // A running stroke counts as a change only once it has ended.
        endStroke();
        if (!m_document->unsaved()) {
            return false;
        }
        if (m_settings->close()) {
            m_settingsClosed = true;
        }
        if (m_view == View::Error) {
            show(View::Editing);
        }
        m_column->askClose();
        m_closePending = true;
        return true;
    }

    // The renderers are shared with matches, which leave their own map in them.
    void EditorScreen::onEnter() {
        m_previousNs = m_context.clock.nowNs();
        if (!m_document) {
            return; // the error of the map that could not be read stays up
        }
        show(View::Editing);
        const content::OriginalMap& map = m_document->data().map;
        m_teamColors = map.playerColors;
        m_shown.set(m_column->viewOptions());
        uploadShown();
        ++m_mapChanges; // a match leaves its own minimap in the renderer
        if (std::exchange(m_paintPinned, false)) {
            paintPinned();
        }
        // After the paint, so that what it placed can be selected.
        if (std::exchange(m_selectPinned, false)) {
            m_column->select(*m_session, *m_pinnedTile);
        }
        // Last: a generated map takes the place of the one painted and selected on.
        if (std::exchange(m_scriptPending, false)) {
            m_column->script(*m_context.show, m_tree, *m_session);
        }
    }

    void EditorScreen::onLeave() {
        endStroke();
        m_choice.syncCursor(m_context.window, true); // gives the pointer back after a cancelled choice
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
            endStroke();
        }
        m_column->show(m_tree, view == View::Editing);
        m_tree.control(m_mapName).visible = view == View::Editing;
        m_tree.control(m_readout).visible = view == View::Editing;
        m_tree.control(m_notice).visible = false;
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
        m_column->place(m_tree, logical);
        const int height = std::min(logical.height, menu::kPageHeight);
        m_tree.control(m_page).box.height = height;
        ui::placePage(m_tree, m_page, (logical.width - menu::kPageWidth) / 2, (logical.height - height) / 2);
    }

    Transition EditorScreen::frame() {
        platform::Window& window = m_context.window;
        window.pollEvents();
        const std::int64_t nowNs = m_context.clock.nowNs();
        const float seconds = static_cast<float>(nowNs - m_previousNs) * 1e-9F;
        const std::int32_t elapsedMs = frameMs(m_previousNs, nowNs);
        m_previousNs = nowNs;
        const platform::FramebufferSize size = window.framebufferSize();
        // before the cursor: a change rebuilds it
        const int scale = m_context.ui.frameScale(size);
        if (size.width > 0 && size.height > 0) {
            m_mapRect = makeMapRect(size, true, scale); // minimised: keep the map view
        }
        m_tree.setPointerScale(scale);
        const platform::FramebufferSize logical{size.width * 100 / scale, size.height * 100 / scale};
        place(logical);
        // While the settings form is up it takes the whole frame's input.
        const bool inSettings = m_settings->isOpen();
        const ui::UiUpdate update = m_tree.update(window.input());
        if (update.clickSound != ui::ClickSound::None) {
            m_clickSound = update.clickSound;
        }
        // Editing again, so the test match and its restarts are over. Not on onEnter: a restart passes
        // through there on its way to loading the copy again.
        if (m_view == View::Editing) {
            removeTryCopy();
        }
        const bool textFocus = m_view == View::Editing && m_session && m_column->textFocus(m_tree);
        const platform::Input input = textFocus ? window.input().withoutKeys() : window.input();
        const bool escape = input.wasPressed(platform::Key::Escape);
        if (inSettings && ((escape && m_settings->close()) || m_settings->update(update))) {
            m_settingsClosed = true;
        }
        bool back = escape && m_view == View::Error;
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left) {
                back = back || click.control == m_errorBack;
            }
        }
        // Without a map there is nothing to go back to.
        if (back && !m_document) {
            return Transition::closeEditor();
        }
        if (back) {
            show(View::Editing);
        }
        if (inSettings) {
            m_camera.dragging = false;
            m_mapHovered = false;
        } else if (m_view == View::Editing) {
            const bool overBox = m_column->overBox(m_tree, input.pointer(), scale);
            const bool overUi =
                update.captured || input.pointer().x < static_cast<float>(m_mapRect.x) || overBox;
            updateView(input, seconds, overUi, overBox);
            const EditorFrame editorFrame{.tree = m_tree,
                                          .update = update,
                                          .input = input,
                                          .session = *m_session,
                                          .camera = m_camera,
                                          .map = m_mapRect,
                                          .logical = logical,
                                          .uiScale = scale,
                                          .nowNs = nowNs,
                                          .keys = window.input(),
                                          .cameraMap = m_cameraMap,
                                          .mapChanges = m_mapChanges};
            m_column->handle(editorFrame);
            followViewOptions();
            if (const std::optional<EditorRequest> request = m_column->takeRequest()) {
                switch (request->kind) {
                case EditorRequest::Kind::Quit:
                    return m_closePending ? Transition::quit() : Transition::closeEditor(m_savedMaps);
                case EditorRequest::Kind::Try:
                    if (Transition transition = tryMap(); transition.kind != Transition::Kind::None) {
                        return transition;
                    }
                    break;
                case EditorRequest::Kind::Save:
                    if (save(request->name) && m_closePending) {
                        return Transition::quit();
                    }
                    break;
                case EditorRequest::Kind::AskName:
                    endStroke();
                    askName();
                    break;
                case EditorRequest::Kind::Settings:
                    endStroke();
                    m_settings->open();
                    break;
                }
            }
            // An Esc that left the error view must not also put the tool away.
            if (escape && !back && !m_column->generating()) {
                if (m_strokeTool != nullptr) {
                    cancelStroke();
                } else {
                    m_column->escape();
                }
            }
            // Going back from the question, or away from it, keeps the program open.
            m_closePending = m_closePending && m_column->asking();
            if (m_column->generating()) {
                m_mapHovered = false; // no tool and no selection until the new map is in
            } else {
                updatePointer(input, overUi, elapsedMs);
            }
            // A running stroke goes on under the box, but its outline would be drawn across it.
            m_mapHovered = m_mapHovered && !overBox;
            m_column->refresh(m_tree, *m_session);
            refreshReadout();
            refreshPreview(input);
            m_tree.control(m_notice).visible = nowNs < m_noticeUntilNs;
        } else {
            m_camera.dragging = false;
        }
        m_settings->place(m_tree, logical.width, logical.height);
        m_choice.syncCursor(window, true);
        // The pointer stays in the window while a facing is being chosen, as in a match.
        window.setCursorConfined(!m_camera.dragging && m_choice.active() ? std::optional<int>(0)
                                                                         : dragConfinement(m_camera));
        const bool scrolls = m_view == View::Editing && !m_settings->isOpen() && window.input().focused();
        CursorKind cursor = mapViewCursor(m_camera, scrolls, {window.screenPointer(), window.screenBounds()});
        if (cursor == CursorKind::Default) {
            cursor = selectCursor(!inSettings && overSelectable());
        }
        m_context.ui.showCursor(window, cursor);

        glViewport(0, 0, size.width, size.height);
        glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        if (size.width > 0 && size.height > 0) {
            if (m_view == View::Editing) {
                drawWorld(nowNs);
                m_veinLabels->draw(m_context.ui, m_display->world(), m_session->shownTerrain(),
                                   m_document->revision(), m_camera.terrainCamera(), m_mapRect, scale,
                                   {size.width, size.height}, !m_shown.options().hideMountains);
            }
            m_context.ui.drawTree(m_tree, {size.width, size.height});
            if (const std::optional<MarchImage> image = m_choice.image()) {
                m_context.ui.drawDirectionImage({size.width, size.height}, *image);
            }
        }
        window.swapBuffers();
        return Transition::none();
    }

    bool EditorScreen::save(const std::string& name) {
        endStroke();
        const std::array dirs{m_context.paths.mapsDir, m_context.paths.mapsMpDir};
        mapdoc::SaveResult result =
            mapdoc::saveUnder(m_document->data(), m_session->mapPath, name, dirs, editRules());
        switch (result.status) {
        case mapdoc::SaveResult::Status::NeedsName:
            askName();
            return false;
        case mapdoc::SaveResult::Status::NameTaken:
            m_column->menu().refuseName(m_context.ui.texts().text(data::kTextEditorNameTaken));
            return false;
        case mapdoc::SaveResult::Status::Failed:
            m_column->menu().saved(); // the entry gives way to the reason
            showFailure(data::kTextEditorSaveFailed, result.issues);
            return false;
        case mapdoc::SaveResult::Status::Written:
            break;
        }
        m_context.log.log(core::LogLevel::Info, "map saved to {}", result.path.string());
        m_session->mapPath = std::move(result.path);
        m_document->markSaved();
        m_savedMaps = true;
        m_column->menu().saved();
        m_noticeUntilNs = m_context.clock.nowNs() + kNoticeNs;
        return true;
    }

    void EditorScreen::askName() {
        const data::LocalizedTexts& texts = m_context.ui.texts();
        const std::filesystem::path& current = m_session->mapPath;
        const std::u8string stem = current.stem().u8string();
        const std::string base =
            current.empty() ? texts.text(data::kTextEditorNewMapName) : std::string(stem.begin(), stem.end());
        std::string preset = base;
        // A map that may be written over keeps its name, so that confirming saves it in place.
        if (!mapdoc::savesInPlace(current)) {
            const std::array dirs{m_context.paths.mapsDir, m_context.paths.mapsMpDir};
            for (int suffix = 2; suffix <= kMaxNameSuffix && mapdoc::isMapNameTaken(preset, dirs); ++suffix) {
                preset = base + " " + std::to_string(suffix);
            }
        }
        m_column->openMenu();
        m_column->menu().askName(std::move(preset), m_document->data().map.events.events.empty()
                                                        ? std::string{}
                                                        : texts.text(data::kTextEditorEventsLost));
    }

    void EditorScreen::showFailure(std::uint32_t text, const std::vector<content::MapIssue>& issues) {
        const std::string reason = issues.front().where + ": " + issues.front().message;
        const std::string message = m_context.ui.texts().text(text, reason);
        m_context.log.log(core::LogLevel::Error, "{}", message);
        m_column->openMenu();
        m_column->menu().showFailure(message);
    }

    Transition EditorScreen::tryMap() {
        endStroke();
        const content::MapDocument& document = m_document->data();
        const std::vector<mapdoc::Problem> problems = mapdoc::checkMap(document, m_display->world());
        // The errors are listed first.
        if (!problems.empty() && mapdoc::isError(problems.front().kind)) {
            m_column->showProblems();
            return Transition::none();
        }
        const std::filesystem::path& mapPath = m_session->mapPath;
        const std::u8string stem = mapPath.empty() ? u8"Untitled" : mapPath.stem().u8string();
        const std::string name(stem.begin(), stem.end());
        const std::filesystem::path folder = m_context.paths.settingsPath.parent_path() / "EditorTry";
        const std::uint8_t player = mapdoc::tryPlayer(document, m_session->player);
        const std::vector<content::MapIssue> issues =
            mapdoc::writeTryCopy(document, folder, name, player, editRules());
        if (!issues.empty()) {
            showFailure(data::kTextEditorTryFailed, issues);
            return Transition::none();
        }
        m_column->menu().showFailure({});
        m_tryCopy = mapdoc::tryCopyPath(folder, name);
        if (!document.map.events.events.empty()) {
            m_context.log.log(core::LogLevel::Info, "the test match runs without the mission's events");
        }
        content::MatchRequest match;
        match.mapPath = m_tryCopy;
        match.hand = player;
        // As a single map starts from the menu.
        match.dynamicFog = !document.meta.fog || document.meta.fog->dynamic;
        return Transition::playMap(std::move(match));
    }

    void EditorScreen::removeTryCopy() {
        if (!m_tryCopy.empty()) {
            mapdoc::removeTryCopy(m_tryCopy);
            m_tryCopy.clear();
        }
    }

    void EditorScreen::updateView(const platform::Input& input, float seconds, bool overUi, bool overBox) {
        platform::Window& window = m_context.window;
        MapTool* tool = m_column->tool();
        const bool toolWheel = tool != nullptr && tool->takesWheel() &&
                               (input.isDown(platform::Key::Ctrl) || input.isDown(platform::Key::Shift));
        // A stroke keeps the camera free over the interface, but the box never passes the wheel on.
        const CameraPlacement placement{m_mapRect.x,
                                        overBox || (overUi && m_strokeTool == nullptr) || toolWheel,
                                        ScreenPointer{window.screenPointer(), window.screenBounds()},
                                        m_column->overMinimap(m_tree) && !toolWheel};
        updateCamera(m_camera, input, std::min(seconds, kMaxCameraStepSeconds), m_cameraMap, m_mapRect.size,
                     placement, scrollSpeedOfPosition(m_context.settings.input.scrollSpeed));
        const std::optional<render::ScreenPoint> point = mapPoint(input.pointer(), m_mapRect);
        m_hover = point ? render::pickTerrain(m_session->shownTerrain(), m_camera.terrainCamera(),
                                              m_mapRect.size, *point)
                        : std::nullopt;
        if (m_pinnedTile) {
            m_hover = render::TerrainPick{.tileX = m_pinnedTile->x,
                                          .tileY = m_pinnedTile->y,
                                          .vertexX = m_pinnedTile->x,
                                          .vertexY = m_pinnedTile->y};
        }
        if (m_hover) {
            m_session->vertex = {m_hover->vertexX, m_hover->vertexY};
        }
    }

    void EditorScreen::refreshReadout() {
        const std::filesystem::path& path = m_session->mapPath;
        const std::u8string stem = path.stem().u8string();
        m_tree.control(m_mapName).text = path.empty() ? m_context.ui.texts().text(data::kTextEditorNewMapName)
                                                      : std::string(stem.begin(), stem.end());
        // Off the map the last tile stays on show.
        if (!m_hover || !m_mapHovered) {
            return;
        }
        const sim::TerrainView terrain = m_display->world().terrainView();
        const auto vertex =
            static_cast<std::size_t>(m_hover->vertexY) * static_cast<std::size_t>(terrain.width + 1) +
            static_cast<std::size_t>(m_hover->vertexX);
        // Tiles count from 1, as in the original's editor; the height is that of the nearest corner, the one
        // the height brush changes most.
        m_tree.control(m_readout).text = "X: " + std::to_string(m_hover->tileX + 1) +
                                         ", Y: " + std::to_string(m_hover->tileY + 1) +
                                         ", Z: " + std::to_string(terrain.heights[vertex]);
    }

    void EditorScreen::updatePointer(const platform::Input& input, bool overUi, std::int32_t elapsedMs) {
        MapTool* tool = m_column->tool();
        const MapPointer::Step step = m_pointer.step(input, overUi, m_hover.has_value(), tool);
        m_mapHovered = step.hover || m_pinnedTile.has_value();
        const sim::TilePos tile = m_hover ? sim::TilePos{m_hover->tileX, m_hover->tileY} : sim::TilePos{};
        if (step.rightClick) {
            tool->rightClick();
        }
        if (step.press) {
            m_column->endEdit(*m_session);
            showEdited(*tool, *step.press, tile);
            m_strokeTool = tool;
            static_cast<void>(m_document->beginStroke());
            m_strokeTool->press(*m_session, tile, *step.press);
            if (*step.press == platform::MouseButton::Right && m_strokeTool->choosesDirection()) {
                m_choice.start(input.pointer());
            }
        }
        if (m_choice.active()) {
            const DirectionChoice::State state = m_choice.update(input);
            // Still choosing when the stroke is over: its page or selection is gone.
            if (state == DirectionChoice::State::Cancelled ||
                (state == DirectionChoice::State::Choosing && step.release)) {
                cancelStroke();
                return;
            }
            m_strokeTool->aim(m_choice.direction());
        }
        if (step.drag) {
            m_strokeTool->drag(*m_session, tile, elapsedMs);
        }
        if (step.leave) {
            m_strokeTool->leave();
        }
        if (m_strokeTool != nullptr) {
            applyChange(m_document->openStroke().takeChange());
        }
        // After the change is mirrored: showing the mountains uploads the whole map anew.
        showReached();
        if (step.release) {
            endStroke();
        }
        if (step.select && m_hover) {
            m_column->select(*m_session, tile);
        }
    }

    bool EditorScreen::overSelectable() const {
        if (m_view != View::Editing || m_strokeTool != nullptr || !m_hover || !m_mapHovered) {
            return false;
        }
        // The rule of a left press that selects: no tool has a use for it.
        const MapTool* tool = m_column->tool();
        return (tool == nullptr || !tool->usesLeftButton()) &&
               selectionAt(m_document->data(), m_display->world().houseTypes(),
                           {m_hover->tileX, m_hover->tileY})
                   .has_value();
    }

    void EditorScreen::applyChange(const mapdoc::Change& change) {
        m_display->mirror(m_document->data(), change);
        if (change.resized) {
            followResize(change.moved);
            return;
        }
        if (change.replaced) {
            followReplacement();
            return;
        }
        const bool recoloured = m_document->data().map.playerColors != m_teamColors;
        if (recoloured) {
            m_teamColors = m_document->data().map.playerColors;
            uploadTeamColors(m_context.sprites, m_teamColors);
        }
        // A running stroke hands over an empty change on the frames that wrote nothing.
        const bool entities = !change.removed.empty() || !change.added.empty();
        if (recoloured || change.rebuild || !change.terrain.empty() || entities) {
            ++m_mapChanges;
        }
        if (change.terrain.empty() && !entities) {
            return;
        }
        const sim::World& world = m_display->world();
        const sim::TerrainView terrain = world.terrainView();
        m_shown.follow(world.terrain(), world.fields(), change.terrain.rect);
        if (std::int64_t{terrain.width} * terrain.height <= kLiveSettleTiles) {
            m_display->settle();
        }
        // The renderer holds its own copy of the saved look and of the fields' grounds.
        const std::vector<data::TileLook>& looks = m_document->data().map.look.looks;
        const std::vector<std::uint8_t>& styles = m_document->data().map.look.styles;
        if ((!looks.empty() || !styles.empty()) &&
            sim::hasAny(change.terrain.mask, sim::TerrainDirtyMask::Deposit | sim::TerrainDirtyMask::Kind)) {
            // With a tile's corner, since a hidden mountain there takes the tile's picture.
            const sim::VertexRect& rect = change.terrain.rect;
            for (std::int32_t y = std::max(rect.y0 - 1, 0); y < std::min(rect.y1, terrain.height); ++y) {
                for (std::int32_t x = std::max(rect.x0 - 1, 0); x < std::min(rect.x1, terrain.width); ++x) {
                    const auto index = static_cast<std::size_t>(y * terrain.width + x);
                    if (!looks.empty()) {
                        m_context.terrain.setSavedLook(x, y, m_shown.shownLook(index, looks[index]));
                    }
                    if (!styles.empty()) {
                        m_context.terrain.setStyle(x, y, m_shown.shownStyle(index, styles[index]));
                    }
                }
            }
        }
        if (change.rebuild || sim::hasAny(change.terrain.mask, sim::TerrainDirtyMask::Field)) {
            m_context.terrain.setFieldGrounds(render::fieldGrounds(world.fields(), world.fieldStages()));
        }
        m_context.terrain.update(m_session->shownTerrain(), change.terrain);
    }

    void EditorScreen::uploadShown() {
        const sim::World& world = m_display->world();
        m_shown.rebuild(world.terrain(), world.fields());
        uploadWorld(m_context.terrain, m_context.sprites, world, m_session->shownTerrain(),
                    m_shown.shown(m_document->data().map.look), m_context.mapSeed, m_teamColors);
    }

    // The renderer holds its own copy of the heights, the kinds and the saved look.
    void EditorScreen::followViewOptions() {
        if (m_column->viewOptions() == m_shown.options()) {
            return;
        }
        m_shown.set(m_column->viewOptions());
        uploadShown();
        m_previewed.reset(); // the upload dropped the preview
        ++m_mapChanges;
    }
    // Uploads the whole map anew and lets go of whatever points at a tile of the one shown before.
    void EditorScreen::reloadMap() {
        const content::OriginalMap& map = m_document->data().map;
        m_context.terrain.clearPreview();
        m_previewed.reset();
        m_teamColors = map.playerColors;
        uploadShown();
        m_cameraMap = cameraMap(m_display->world().terrainView());
        m_hover.reset();
        m_pinnedTile.reset();
        m_column->mapReloaded();
        ++m_mapChanges;
    }

    // The camera stays over the same ground.
    void EditorScreen::followResize(sim::TilePos moved) {
        reloadMap();
        m_camera.centreX += static_cast<float>(moved.x);
        m_camera.centreY += static_cast<float>(moved.y);
        placeCamera(m_camera, m_cameraMap, m_mapRect.size);
        const sim::TerrainView terrain = m_display->world().terrainView();
        m_session->vertex = {std::clamp(m_session->vertex.x + moved.x, 0, terrain.width),
                             std::clamp(m_session->vertex.y + moved.y, 0, terrain.height)};
    }

    // The camera goes to the start of the first player who has one, and stays put when nobody has.
    void EditorScreen::followReplacement() {
        reloadMap();
        for (std::size_t player = 0; player < m_document->playerCount(); ++player) {
            if (const auto start = m_document->player(static_cast<std::uint8_t>(player)).start) {
                const Camera target = cameraOnTile(*start);
                m_camera.centreX = target.centreX;
                m_camera.centreY = target.centreY;
                break;
            }
        }
        placeCamera(m_camera, m_cameraMap, m_mapRect.size);
        const sim::TerrainView terrain = m_display->world().terrainView();
        m_session->vertex = {std::clamp(m_session->vertex.x, 0, terrain.width),
                             std::clamp(m_session->vertex.y, 0, terrain.height)};
    }

    void EditorScreen::endStroke() {
        if (m_session) {
            m_column->endEdit(*m_session);
        }
        if (m_strokeTool == nullptr) {
            return;
        }
        // Leaving, trying or saving while the facing is still being chosen moves nothing.
        if (m_choice.active()) {
            cancelStroke();
            return;
        }
        m_strokeTool->release(*m_session);
        applyChange(m_document->openStroke().takeChange());
        m_document->endStroke();
        m_display->settle();
        ++m_mapChanges; // on a large map passability and connectivity are only now up to date
        m_strokeTool = nullptr;
        m_pointer.dropStroke();
    }

    void EditorScreen::cancelStroke() {
        m_choice.cancel();
        applyChange(m_document->cancelStroke());
        m_display->settle();
        m_strokeTool = nullptr;
        m_pointer.dropStroke();
    }

    void EditorScreen::refreshPreview(const platform::Input& input) {
        const MapTool* tool = m_column->tool();
        std::optional<std::pair<PaintAim, std::uint64_t>> wanted;
        // A running stroke shows what it painted.
        if (tool != nullptr && m_strokeTool == nullptr && m_hover && m_mapHovered &&
            (input.pointerInside() || m_pinnedTile)) {
            if (const std::optional<PaintAim> aim =
                    tool->paintAim(*m_session, {m_hover->tileX, m_hover->tileY})) {
                wanted = {*aim, m_mapChanges};
            }
        }
        if (wanted == m_previewed) {
            return;
        }
        m_previewed = wanted;
        if (!wanted) {
            m_context.terrain.clearPreview();
            return;
        }
        const PaintAim& aim = wanted->first;
        // A mountain about to be painted is shown as it would be.
        const bool hides = m_shown.options().hideMountains && !mapdoc::isMountainKind(aim.kind);
        const sim::World& world = m_display->world();
        sim::VertexRect followed{};
        mapdoc::previewPaint(*m_document, m_display->world(),
                             mapdoc::KindBrush{.kind = aim.kind,
                                               .amount = aim.amount,
                                               .slope = aim.slope,
                                               .mask = aim.mask,
                                               .style = aim.style},
                             {.shape = aim.shape, .size = aim.size}, aim.centre,
                             [&](const sim::TerrainView& painted, const sim::TerrainDirty& changed,
                                 std::span<const std::uint8_t> styles) {
                                 if (!hides) {
                                     m_context.terrain.setPreview(painted, changed, styles);
                                     return;
                                 }
                                 followed = changed.rect;
                                 m_shown.follow(m_document->data().map.terrain, world.fields(), followed);
                                 std::vector<std::uint8_t> shownStyles(styles.begin(), styles.end());
                                 for (std::size_t tile = 0; tile < shownStyles.size(); ++tile) {
                                     shownStyles[tile] = m_shown.shownStyle(tile, shownStyles[tile]);
                                 }
                                 m_context.terrain.setPreview(m_shown.shown(painted), changed, shownStyles);
                             });
        if (hides) {
            m_shown.follow(world.terrain(), world.fields(), followed); // the sample is taken back
        }
    }

    void EditorScreen::drawWorld(std::int64_t nowNs) {
        const sim::World& world = m_display->world();
        const sim::TerrainView terrain = m_session->shownTerrain();
        const render::TerrainCamera camera = m_camera.terrainCamera();
        const render::Viewport view = m_mapRect.size;
        const PendingPlans noPlans(world, {});
        // No hand: the field fences without any player's plans.
        WorldScene scene{.world = world,
                         .terrain = terrain,
                         .fields = world.fields(),
                         .pending = noPlans,
                         .unitDat = m_context.assets.sim.unitDat,
                         // The world stands still, so this clock runs by real time, at a match's
                         // normal speed.
                         .animTick = static_cast<std::uint32_t>(nowNs / FixedStepLoop::kDefaultTickNs),
                         .flag = m_column->selectedFlag(world, m_teamColors)};
        const MapTool* tool = m_strokeTool != nullptr ? m_strokeTool : m_column->tool();
        std::optional<sim::TilePos> under = m_hover && m_mapHovered
                                                ? std::optional(sim::TilePos{m_hover->tileX, m_hover->tileY})
                                                : std::nullopt;
        // Choosing a facing moves the pointer, which may leave the map near its edge; the preview stays,
        // as such a tool keeps the tile it was pressed on.
        if (!under && m_choice.active()) {
            under = sim::TilePos{};
        }
        m_cursorMarks.clear();
        if (tool != nullptr && under) {
            tool->cursorMarks(*m_session, *under, m_strokeTool != nullptr, m_cursorMarks);
        }
        std::vector<sim::TilePos> redTiles;
        for (const CursorMark& mark : m_cursorMarks) {
            if (mark.kind == CursorMarkKind::Doomed) {
                redTiles.push_back(mark.tile);
            }
        }
        scene.filter.redTiles = redTiles;
        scene.filter.heights = terrain.heights;
        WorldLayers layers;
        layers.onGround = [&] {
            const bool rebuilt = m_column->drawOnGround(*m_session, m_context.terrain, camera, view,
                                                        m_mapChanges, m_areaOverlay);
            if (m_areaRenderer) {
                if (rebuilt) {
                    m_areaRenderer->upload(m_areaOverlay);
                }
                m_areaRenderer->drawTop(camera, view, m_context.terrain.heightsTexture());
            }
            if (const sim::House* house = m_column->flaggedHouse(world);
                house != nullptr && house->owner < m_teamColors.size()) {
                drawRallyLine(m_context.terrain, camera, view, world, terrain, *house,
                              m_teamColors[house->owner]);
            }
        };
        layers.withSprites = [&](render::WorldSpriteLayer& sprites, const render::TileRect&) {
            if (const sim::House* house = m_column->flaggedHouse(world)) {
                addRallyFlag(sprites, terrain, *house, m_teamColors.size());
            }
            m_column->addMapSprites(*m_session, terrain, m_strokeTool == nullptr ? under : std::nullopt,
                                    sprites);
            if (tool != nullptr && under) {
                tool->cursorSprites(*m_session, *under, m_strokeTool != nullptr, sprites);
            }
            addCursorMarks(terrain, m_cursorMarks, sprites, m_markSprites);
        };
        layers.onTop = [&] {
            m_column->drawOnTop(m_context.terrain, camera, view);
            drawCursorQuads(m_context.terrain, camera, view, m_cursorMarks, m_quadTiles);
            if (tool == nullptr || !under) {
                return;
            }
            m_cursorOverlay.clear();
            tool->drawCursor(*m_session, m_context.terrain, camera, view, *under, m_cursorOverlay);
            if (m_cursorRenderer) {
                m_cursorRenderer->upload(m_cursorOverlay);
                m_cursorRenderer->drawTop(camera, view, m_context.terrain.heightsTexture());
            }
        };
        game::drawWorld(m_context.terrain, m_context.sprites, m_mapRect, camera, scene, layers, m_buffers);
    }

}
