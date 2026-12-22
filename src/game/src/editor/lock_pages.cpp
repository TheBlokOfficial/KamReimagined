#include "lock_pages.hpp"

#include "edit_step.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/group_panel.hpp>
#include <kr/mapdoc/locks.hpp>

#include <algorithm>
#include <span>

namespace kr::game {

    namespace {

        constexpr int kColumns = 5;
        constexpr int kStep = ui::kSidePageIconStepX; // both ways
        constexpr int kFieldSize = ui::kSidePageIconSize;
        constexpr int kCaptionGap = 5; // between a row of fields and the next group's caption

        // GUIMain.rxx: the red cross and the green tick.
        constexpr std::int32_t kLockedMark = 32;
        constexpr std::int32_t kGrantedMark = 33;

        constexpr ui::Box fieldBox(std::size_t index, int top) {
            const int i = static_cast<int>(index);
            return {i % kColumns * kStep, top + i / kColumns * kStep, kFieldSize, kFieldSize};
        }

        constexpr int gridHeight(std::size_t count) {
            const int rows = (static_cast<int>(count) + kColumns - 1) / kColumns;
            return rows == 0 ? 0 : (rows - 1) * kStep + kFieldSize;
        }

        sim::HouseLock stepped(sim::HouseLock lock, bool forward) {
            constexpr std::array kOrder{sim::HouseLock::Default, sim::HouseLock::Blocked,
                                        sim::HouseLock::Granted};
            const auto at = static_cast<std::size_t>(std::ranges::find(kOrder, lock) - kOrder.begin());
            return kOrder[(at + (forward ? 1 : kOrder.size() - 1)) % kOrder.size()];
        }

    }

    LockPages::LockPages(ui::UiTree& tree, const LockData& data, const data::LocalizedTexts& texts,
                         ui::ControlId parent)
        : m_locked(texts.text(data::kTextEditorLocked)), m_fromStart(texts.text(data::kTextEditorFromStart)),
          m_afterRequired(texts.text(data::kTextEditorAfterRequired)),
          m_allowed(texts.text(data::kTextEditorAllowed)) {
        for (ui::ControlId& body : m_bodies) {
            body = tree.addPanel({0, 0, ui::kSidePageWidth, 0}, parent);
            tree.control(body).visible = false;
        }
        // Appends a grid of `ids` at `top` of the kind's body and returns the y just under it.
        const auto addGrid = [&](LockKind kind, int top, std::span<const std::uint8_t> ids,
                                 const auto& picture, const auto& name) {
            const ui::ControlId body = m_bodies[static_cast<std::size_t>(kind)];
            for (std::size_t i = 0; i < ids.size(); ++i) {
                m_items.push_back(
                    {.kind = kind,
                     .field = addPictureField(tree, fieldBox(i, top), tree.gui(picture(ids[i])), body),
                     .id = ids[i],
                     .name = texts.text(name(ids[i]))});
            }
            const int bottom = top + gridHeight(ids.size());
            tree.control(body).box.height = bottom;
            return bottom;
        };

        addGrid(
            LockKind::Houses, 0, data.buildMenu.houses,
            [&](std::uint8_t id) { return std::int32_t{data.houses.types[id].guiIcon}; },
            [&](std::uint8_t id) { return std::uint32_t{data.houses.types[id].scriptId}; });

        const EditorUnitGroups groups = editorUnitGroups(data.units, data.houses);
        const auto unitName = [&](std::uint8_t id) {
            return kUnitNameFirstText + static_cast<std::uint32_t>(data.units.types[id].datRecord);
        };
        int y = addGrid(LockKind::Units, 0, groups.citizens, editorUnitPicture, unitName);
        const auto addGroup = [&](std::uint32_t caption, std::span<const std::uint8_t> ids) {
            y += kCaptionGap;
            tree.addLabel({0, y, ui::kSidePageWidth, ui::kSidePageLabelHeight}, texts.text(caption),
                          ui::FontId::Grey, m_bodies[static_cast<std::size_t>(LockKind::Units)]);
            y = addGrid(LockKind::Units, y + ui::kSidePageLabelStep, ids, editorUnitPicture, unitName);
        };
        addGroup(data::kTextEditorInBarracks, groups.barracks);
        addGroup(data::kTextEditorInTownHall, groups.townHall);

        std::vector<std::uint8_t> wares(std::min(data.wares.types.size(), sim::kWareCount));
        for (std::size_t i = 0; i < wares.size(); ++i) {
            wares[i] = static_cast<std::uint8_t>(i);
        }
        addGrid(
            LockKind::Trade, 0, wares,
            [&](std::uint8_t id) { return std::int32_t{data.wares.types[id].icon}; },
            [&](std::uint8_t id) { return std::uint32_t{data.wares.types[id].nameText}; });
    }

    void LockPages::show(ui::UiTree& tree, std::optional<LockKind> kind) const {
        for (std::size_t i = 0; i < m_bodies.size(); ++i) {
            tree.control(m_bodies[i]).visible = kind && i == static_cast<std::size_t>(*kind);
        }
    }

    void LockPages::handle(const ui::UiUpdate& update, EditorSession& session) const {
        for (const ui::UiClick& click : update.clicks) {
            const bool left = click.button == platform::MouseButton::Left;
            if (!left && click.button != platform::MouseButton::Right) {
                continue;
            }
            const auto item = std::ranges::find_if(
                m_items, [&](const Item& candidate) { return candidate.field.button == click.control; });
            if (item == m_items.end()) {
                continue;
            }
            const content::MapDocument& document = session.document.data();
            const std::uint8_t player = session.player;
            const std::uint8_t id = item->id;
            editStep(session, [&](mapdoc::Stroke& stroke) {
                switch (item->kind) {
                case LockKind::Houses:
                    stroke.setHouseLock(player, id, stepped(mapdoc::houseLock(document, player, id), left));
                    break;
                case LockKind::Units:
                    stroke.setUnitLock(player, id, !mapdoc::unitLocked(document, player, id));
                    break;
                case LockKind::Trade:
                    stroke.setTradeLock(player, id, !mapdoc::tradeLocked(document, player, id));
                    break;
                }
            });
        }
    }

    void LockPages::refresh(ui::UiTree& tree, const EditorSession& session) const {
        const content::MapDocument& document = session.document.data();
        const std::uint8_t player = session.player;
        const data::Rgb8 color = session.document.player(player).color;
        for (const Item& item : m_items) {
            const std::string* state = &m_allowed;
            std::int32_t mark = 0;
            if (item.kind == LockKind::Houses) {
                const sim::HouseLock lock = mapdoc::houseLock(document, player, item.id);
                state = lock == sim::HouseLock::Blocked   ? &m_locked
                        : lock == sim::HouseLock::Granted ? &m_fromStart
                                                          : &m_afterRequired;
                mark = lock == sim::HouseLock::Blocked   ? kLockedMark
                       : lock == sim::HouseLock::Granted ? kGrantedMark
                                                         : 0;
            } else if (item.kind == LockKind::Units ? mapdoc::unitLocked(document, player, item.id)
                                                    : mapdoc::tradeLocked(document, player, item.id)) {
                state = &m_locked;
                mark = kLockedMark;
            }
            setMark(tree, item.field, mark == 0 ? render::kNoUiSprite : tree.guiMain(mark));
            ui::Control& button = tree.control(item.field.button);
            button.hint = item.name + ": " + *state;
            if (item.kind == LockKind::Units) {
                button.teamColor = color;
            }
        }
    }

}
