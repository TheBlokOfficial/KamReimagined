#include "selection.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/game/group_panel.hpp>
#include <kr/game/house_panel.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/units.hpp>
#include <kr/render/sprite_renderer.hpp>

#include <algorithm>
#include <string>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kPlayerText = 273; // "Player %d"
        // The house panel's name line starts this far down its page; the army panel's is 2 px lower.
        constexpr int kNameLineTop = 14;

        std::string playerName(const data::LocalizedTexts& texts, std::uint8_t player) {
            std::string name = texts.text(kPlayerText);
            if (const std::size_t at = name.find("%d"); at != std::string::npos) {
                name.replace(at, 2, std::to_string(player + 1));
            }
            return name;
        }

        // Leaves of the match's page what a map keeps: nothing of production orders, training, the market,
        // the woodcutter's mode or why a house stands idle. An order house's output rows take the place of
        // its order rows.
        void keepMapValues(ui::HousePanelModel& model) {
            for (const ui::HouseOrderRow& order : model.orders) {
                if (order.visible) {
                    model.lines.push_back({.text = order.title,
                                           .icon = order.icon,
                                           .count = std::min(order.count, ui::kHouseLineMaxCount)});
                }
            }
            model.orders = {};
            model.costsCaption.clear();
            model.costs = {};
            for (ui::HouseLine& line : model.lines) {
                line.ware = -1; // an input row the player could close in a match
            }
            model.exhaustedText.clear();
            model.school.reset();
            model.market.reset();
            model.woodcutter.reset();
            if (model.barracks) {
                model.barracks->training = false;
                for (ui::WareCell& cell : model.barracks->wares) {
                    cell.pressed = false; // what the warrior type chosen for training needs
                }
            }
        }

    }

    std::optional<SelectionTarget> selectionAt(const content::MapDocument& document,
                                               const data::HouseTypeTable& houses, sim::TilePos tile) {
        for (const content::MissionHouse& house : document.map.houses) {
            if (house.type >= houses.types.size()) {
                continue;
            }
            bool covers = false;
            data::forEachFootprintTile(houses.types[house.type], house.x, house.y,
                                       [&](data::FootprintTile plan, data::HousePlanTile) {
                                           covers = covers || (plan.x == tile.x && plan.y == tile.y);
                                       });
            if (covers) {
                return SelectionTarget{SelectionTarget::Kind::House, house.type, {house.x, house.y}};
            }
        }
        const mapdoc::UnitTarget found = mapdoc::unitTargetAt(document, tile);
        if (found.kind == mapdoc::UnitTargetKind::Unit) {
            const content::MissionUnit& unit = document.map.units[found.index];
            return SelectionTarget{SelectionTarget::Kind::Unit, static_cast<std::uint8_t>(unit.type),
                                   unit.tile};
        }
        if (found.kind == mapdoc::UnitTargetKind::Group) {
            const sim::World::MemberPlacement& leader = document.map.groups[found.index].members.front();
            return SelectionTarget{SelectionTarget::Kind::Group, static_cast<std::uint8_t>(leader.type),
                                   leader.tile};
        }
        return std::nullopt;
    }

    std::optional<std::size_t> resolveSelection(const content::MapDocument& document,
                                                const SelectionTarget& target) {
        const auto index = [](const auto& list, const auto& matches) -> std::optional<std::size_t> {
            const auto found = std::ranges::find_if(list, matches);
            if (found == list.end()) {
                return std::nullopt;
            }
            return static_cast<std::size_t>(found - list.begin());
        };
        switch (target.kind) {
        case SelectionTarget::Kind::House:
            return index(document.map.houses, [&](const content::MissionHouse& house) {
                return house.type == target.type && house.x == target.tile.x && house.y == target.tile.y;
            });
        case SelectionTarget::Kind::Unit:
            return index(document.map.units, [&](const content::MissionUnit& unit) {
                return static_cast<std::uint8_t>(unit.type) == target.type && unit.tile == target.tile;
            });
        case SelectionTarget::Kind::Group:
            return index(document.map.groups, [&](const content::MissionGroup& group) {
                return !group.members.empty() &&
                       static_cast<std::uint8_t>(group.members.front().type) == target.type &&
                       group.members.front().tile == target.tile;
            });
        }
        return std::nullopt;
    }

    SelectionPage::SelectionPage(ui::UiTree& tree, const data::LocalizedTexts& texts,
                                 const data::WareTable& wares)
        : TablessPage(tree), m_texts(&texts), m_wares(&wares), m_house(tree, root()),
          m_army(tree, texts, root()) {
    }

    int SelectionPage::contentStep() const noexcept {
        return kPlainTitleStep - kNameLineTop;
    }

    void SelectionPage::select(EditorSession& session, sim::TilePos tile) {
        const content::MapDocument& document = session.document.data();
        m_target = selectionAt(document, session.display.world().houseTypes(), tile);
        if (!m_target) {
            return;
        }
        const std::size_t index = *resolveSelection(document, *m_target);
        std::uint8_t owner = 0;
        switch (m_target->kind) {
        case SelectionTarget::Kind::House:
            owner = document.map.houses[index].owner;
            break;
        case SelectionTarget::Kind::Unit:
            owner = document.map.units[index].owner;
            break;
        case SelectionTarget::Kind::Group:
            owner = document.map.groups[index].owner;
            break;
        }
        // Not an animal's owner, nor a player a map names without giving them a square.
        if (owner < session.document.playerCount()) {
            session.player = owner;
        }
    }

    void SelectionPage::follow(const content::MapDocument& document) {
        if (m_target && !resolveSelection(document, *m_target)) {
            m_target.reset();
        }
    }

    void SelectionPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession&) {
        if (!m_target) {
            return;
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            const std::optional<ui::HousePanelAction> action = m_house.actionOf(click);
            if ((action && action->action == ui::HouseAction::CentreHouse) ||
                click.control == m_army.scroll()) {
                m_centre = m_target->tile;
            }
        }
    }

    void SelectionPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        std::optional<ui::HousePanelModel> houseModel;
        std::optional<ui::GroupPanelModel> unitModel;
        bool ownerless = false;
        const content::MapDocument& document = session.document.data();
        follow(document);
        if (m_target) {
            // Ids are read from the display world by tile on every call: a rebuild replaces all of them.
            const sim::World& world = session.display.world();
            const auto color = [&document](std::uint8_t owner) -> std::optional<data::Rgb8> {
                if (owner >= document.map.playerColors.size()) {
                    return std::nullopt;
                }
                return document.map.playerColors[owner];
            };
            if (m_target->kind == SelectionTarget::Kind::House) {
                const content::MissionHouse& placed =
                    document.map.houses[*resolveSelection(document, *m_target)];
                sim::EntityId<sim::House> id;
                world.houses().forEachAlive([&](sim::EntityId<sim::House> other, const sim::House& house) {
                    if (house.type == placed.type && house.x == placed.x && house.y == placed.y) {
                        id = other;
                    }
                });
                // As the owner: the page of another player's house leaves out the arms and recruits.
                houseModel =
                    housePanelModel(world, {}, id, placed.owner, *m_texts, color(placed.owner), *m_wares);
                if (houseModel) {
                    houseModel->ownerName = playerName(*m_texts, placed.owner);
                    keepMapValues(*houseModel);
                }
            } else if (const sim::EntityId<sim::Unit> id = world.unitAt(m_target->tile);
                       const sim::Unit* unit = world.units().get(id)) {
                const std::uint8_t owner = unit->owner;
                ownerless = owner >= document.map.playerColors.size();
                if (m_target->kind == SelectionTarget::Kind::Unit) {
                    unitModel = unitPanelModel(world, id, color(owner));
                } else {
                    unitModel =
                        groupPanelModel(world, {.group = unit->group, .member = id}, owner, color(owner));
                }
                if (unitModel) {
                    unitModel->showOrders = false;
                    // An animal belongs to nobody and is never hungry.
                    unitModel->showCondition = !ownerless;
                    if (!ownerless) {
                        unitModel->ownerName = playerName(*m_texts, owner);
                    }
                }
            }
        }
        constexpr auto kFlagFrameNs = static_cast<std::int64_t>(kFlagFrameSeconds * 1e9F);
        const int flagFrame = static_cast<int>(m_nowNs / kFlagFrameNs % render::kUiFlagCount);
        m_house.apply(tree, *m_texts, houseModel ? &*houseModel : nullptr, flagFrame);
        m_army.apply(tree, *m_texts, unitModel ? &*unitModel : nullptr, flagFrame);
        tree.control(m_army.flag()).visible = !ownerless;
    }

    SelectedFlag SelectionPage::selectedFlag(const sim::World& world,
                                             std::span<const data::Rgb8> playerColors) const {
        if (!m_target || m_target->kind != SelectionTarget::Kind::Group) {
            return {};
        }
        const sim::Unit* leader = world.units().get(world.unitAt(m_target->tile));
        const sim::Group* group = leader != nullptr ? world.groups().get(leader->group) : nullptr;
        if (group == nullptr || group->owner >= playerColors.size()) {
            return {};
        }
        return {leader->group, render::selectedFlagTeam(playerColors.size(), playerColors[group->owner])};
    }

}
