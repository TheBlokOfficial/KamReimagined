#include "selection.hpp"

#include "unit_tool.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/game/group_panel.hpp>
#include <kr/game/house_panel.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/units.hpp>
#include <kr/render/sprite_renderer.hpp>

#include <algorithm>
#include <array>
#include <string>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kPlayerText = 273; // "Player %d"
        // The house panel's name line starts this far down its page; the army panel's is 2 px lower.
        constexpr int kNameLineTop = 14;
        // What one slot of a house that works takes, and all its outputs together where the house stops
        // working at that many.
        constexpr int kSlotWares = 5;
        constexpr int kMaxStock = 0xFFFF;
        constexpr int kMaxRecruits = 255;

        // `value` stepped by `delta` within 0..limit. A value the map already holds above the limit is
        // kept by a step up and lowered by a step down.
        int stepped(int value, int delta, int limit) {
            return delta > 0 ? std::max(value, std::min(value + delta, limit)) : std::max(value + delta, 0);
        }
        std::string playerName(const data::LocalizedTexts& texts, std::uint8_t player) {
            std::string name = texts.text(kPlayerText);
            if (const std::size_t at = name.find("%d"); at != std::string::npos) {
                name.replace(at, 2, std::to_string(player + 1));
            }
            return name;
        }

        // Leaves of the match's page what a map keeps: nothing of production orders, training, the market,
        // the woodcutter's mode or why a house stands idle. A house that can be closed to its worker shows it
        // as working while open, though no worker stands in the edited map. An order house's output rows take
        // the place of its order rows.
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
            model.hasWorker = true;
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
        : TablessPage(tree), m_tree(&tree), m_texts(&texts), m_wares(&wares), m_house(tree, root()),
          m_army(tree, texts, root()) {
        const auto field = [](ui::StepButtons buttons) {
            return ui::NumberField(buttons.minus, buttons.plus);
        };
        m_health.emplace(field(m_house.healthSteps()));
        for (std::size_t i = 0; i < ui::kHouseLineSlots; ++i) {
            m_lineFields.push_back(field(m_house.lineSteps(i)));
        }
        m_pickField.emplace(field(m_house.pickSteps()));
        m_condition.emplace(m_army.conditionMinus(), m_army.conditionPlus());
        m_amount.emplace(m_army.amountMinus(), m_army.amountPlus());
    }

    int SelectionPage::contentStep() const noexcept {
        return kPlainTitleStep - kNameLineTop;
    }

    void SelectionPage::select(EditorSession& session, sim::TilePos tile) {
        endEdit(session);
        m_flagOn = false;
        m_cell = kNoCell;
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

    void SelectionPage::endEdit(EditorSession& session) {
        if (std::exchange(m_editing, false)) {
            session.document.endStroke();
        }
    }

    template <typename Write> void SelectionPage::write(EditorSession& session, const Write& write) {
        if (!m_editing) {
            if (session.document.strokeOpen()) {
                return;
            }
            static_cast<void>(session.document.beginStroke());
            m_editing = true;
        }
        mapdoc::Stroke& stroke = session.document.openStroke();
        write(stroke);
        session.apply(stroke.takeChange());
    }

    template <typename Change> void SelectionPage::changeHouse(EditorSession& session, const Change& change) {
        const content::MapDocument& document = session.document.data();
        if (const auto index = resolveSelection(document, *m_target)) {
            content::MissionHouse house = document.map.houses[*index];
            change(house);
            write(session,
                  [&](mapdoc::Stroke& stroke) { stroke.replace(mapdoc::EntityKind::House, *index, house); });
        }
    }

    template <typename Change> void SelectionPage::changeUnit(EditorSession& session, const Change& change) {
        const content::MapDocument& document = session.document.data();
        const auto index = resolveSelection(document, *m_target);
        if (!index) {
            return;
        }
        if (m_target->kind == SelectionTarget::Kind::Unit) {
            content::MissionUnit unit = document.map.units[*index];
            change(unit.condition, unit.fishCount);
            write(session,
                  [&](mapdoc::Stroke& stroke) { stroke.replace(mapdoc::EntityKind::Unit, *index, unit); });
        } else if (m_target->kind == SelectionTarget::Kind::Group) {
            content::MissionGroup group = document.map.groups[*index];
            std::int32_t condition = group.members.front().condition;
            std::uint8_t fish = 0;
            change(condition, fish);
            for (sim::World::MemberPlacement& member : group.members) {
                member.condition = condition;
            }
            write(session,
                  [&](mapdoc::Stroke& stroke) { stroke.replace(mapdoc::EntityKind::Group, *index, group); });
        }
    }

    void SelectionPage::reshape(EditorSession& session, int turns, int columns, int count) {
        const content::MapDocument& document = session.document.data();
        const auto index = resolveSelection(document, *m_target);
        if (!index || m_target->kind != SelectionTarget::Kind::Group) {
            return;
        }
        const content::MissionGroup& group = document.map.groups[*index];
        const int direction =
            (static_cast<int>(group.direction) + turns + sim::kDirectionCount) % sim::kDirectionCount;
        const int members = static_cast<int>(group.members.size());
        const int wanted = std::clamp(members + count, 1, std::max(members, mapdoc::kMaxPlacedGroupSize));
        const int perRow = std::clamp<int>(group.unitsPerRow + columns, 1,
                                           std::min<int>(mapdoc::kMaxPlacedGroupColumns, wanted));
        write(session, [&](mapdoc::Stroke& stroke) {
            static_cast<void>(mapdoc::reshapeGroup(stroke, session.display.world(), *index,
                                                   static_cast<sim::Direction>(direction), perRow, wanted));
        });
    }

    void SelectionPage::click(const ui::UiClick& click, EditorSession& session) {
        const bool left = click.button == platform::MouseButton::Left;
        if (const std::optional<ui::HousePanelAction> action = m_house.actionOf(click)) {
            if (action->action == ui::HouseAction::CycleDelivery) {
                // The right button goes round the other way.
                changeHouse(session, [&](content::MissionHouse& house) {
                    house.deliveryMode = static_cast<sim::DeliveryMode>(
                        (static_cast<int>(house.deliveryMode) + (left ? 1 : 2)) % 3);
                });
                return;
            }
            if (!left) {
                return;
            }
            switch (action->action) {
            case ui::HouseAction::CentreHouse:
                m_centre = m_target->tile;
                break;
            case ui::HouseAction::ToggleRepair:
                changeHouse(session, [](content::MissionHouse& house) { house.repair = !house.repair; });
                break;
            case ui::HouseAction::ToggleClosed:
                changeHouse(session, [](content::MissionHouse& house) {
                    house.closedForWorker = !house.closedForWorker;
                });
                break;
            case ui::HouseAction::WareCell:
                m_cell = action->slot;
                break;
            case ui::HouseAction::BarracksRecruit:
                m_cell = kRecruitCell;
                break;
            case ui::HouseAction::FlagPoint:
                m_flagOn = !m_flagOn;
                break;
            default:
                break;
            }
            return;
        }
        if (const std::optional<ui::ArmyAction> action = m_army.actionOf(click)) {
            const int turns = ui::armyRotationSteps(action->button, action->modifiers);
            const int columns = ui::armyMultiplier(action->button, action->modifiers);
            switch (action->kind) {
            case ui::ArmyButton::RotateLeft:
                reshape(session, -turns, 0, 0);
                break;
            case ui::ArmyButton::RotateRight:
                reshape(session, turns, 0, 0);
                break;
            case ui::ArmyButton::FewerRows:
                reshape(session, 0, -columns, 0);
                break;
            case ui::ArmyButton::MoreRows:
                reshape(session, 0, columns, 0);
                break;
            default:
                break;
            }
            return;
        }
        if (!left) {
            return;
        }
        if (click.control == m_army.scroll()) {
            m_centre = m_target->tile;
        } else if (click.control == m_army.conditionDefault()) {
            const data::UnitRules& rules = session.display.world().unitDefinitions().types.rules;
            const std::int32_t value = m_target->kind == SelectionTarget::Kind::Group
                                           ? mapdoc::groupStartCondition(rules)
                                           : mapdoc::citizenStartCondition(rules);
            changeUnit(session, [value](std::int32_t& condition, std::uint8_t&) { condition = value; });
        }
    }

    void SelectionPage::stepValues(const ui::UiUpdate& update, const platform::Input& input,
                                   EditorSession& session) {
        const sim::World& world = session.display.world();
        if (const int delta = m_health->steps(*m_tree, update, input); delta != 0) {
            changeHouse(session, [&](content::MissionHouse& house) {
                const auto& most = world.unitDefinitions().houseMaxHealth;
                if (house.type < most.size() && most[house.type] > 0) {
                    house.damage =
                        static_cast<std::uint16_t>(std::clamp(house.damage - delta, 0, most[house.type] - 1));
                }
            });
        }
        for (std::size_t i = 0; i < m_lineFields.size(); ++i) {
            const int delta = m_lineFields[i].steps(*m_tree, update, input);
            if (delta == 0 || i >= m_rows.size()) {
                continue;
            }
            const StockRow row = m_rows[i];
            changeHouse(session, [&](content::MissionHouse& house) {
                const data::HouseTypeDefinition& type = world.houseTypes().types[house.type];
                std::uint16_t& count = row.output ? house.output[row.ware] : house.input[row.ware];
                int limit = !row.output && (type.market || type.maxGold) ? kMaxStock : kSlotWares;
                if (row.output && type.outputSumLimit) {
                    int others = -static_cast<int>(count);
                    for (const std::uint16_t output : house.output) {
                        others += output;
                    }
                    limit = std::max(kSlotWares - others, 0);
                }
                count = static_cast<std::uint16_t>(stepped(count, delta, limit));
            });
        }
        if (const int delta = m_pickField->steps(*m_tree, update, input); delta != 0 && m_cell != kNoCell) {
            changeHouse(session, [&](content::MissionHouse& house) {
                if (m_cell == kRecruitCell) {
                    house.recruits = static_cast<std::uint8_t>(stepped(house.recruits, delta, kMaxRecruits));
                } else {
                    std::uint16_t& stock = house.stock[static_cast<std::size_t>(m_cell)];
                    stock = static_cast<std::uint16_t>(stepped(stock, delta, kMaxStock));
                }
            });
        }
        if (const int delta = m_condition->steps(*m_tree, update, input); delta != 0) {
            const std::int32_t most = world.unitDefinitions().types.rules.maxCondition;
            changeUnit(session, [&](std::int32_t& condition, std::uint8_t&) {
                // A unit placed with no condition starves as soon as the match starts.
                condition = std::max(stepped(condition, delta, most), 1);
            });
        }
        if (const int delta = m_amount->steps(*m_tree, update, input); delta != 0) {
            if (m_target->kind == SelectionTarget::Kind::Group) {
                reshape(session, 0, 0, delta);
            } else {
                changeUnit(session, [&](std::int32_t&, std::uint8_t& fish) {
                    fish = static_cast<std::uint8_t>(
                        std::clamp(fish + delta, 1, static_cast<int>(mapdoc::kMaxFishAmount)));
                });
            }
        }
    }

    void SelectionPage::handle(const ui::UiUpdate& update, const platform::Input& input,
                               EditorSession& session) {
        if (m_target) {
            for (const ui::UiClick& each : update.clicks) {
                if (each.button == platform::MouseButton::Left ||
                    each.button == platform::MouseButton::Right) {
                    click(each, session);
                }
            }
            stepValues(update, input, session);
        }
        if (!input.isDown(platform::MouseButton::Left) && !input.isDown(platform::MouseButton::Right)) {
            endEdit(session);
        }
    }

    void SelectionPage::FlagTool::press(EditorSession& session, sim::TilePos tile,
                                        platform::MouseButton button) {
        const std::optional<SelectionTarget>& target = m_page->m_target;
        if (button != platform::MouseButton::Left || !target) {
            return;
        }
        const content::MapDocument& document = session.document.data();
        const auto index = resolveSelection(document, *target);
        if (!index || !document.map.terrain.containsTile(tile.x, tile.y)) {
            return;
        }
        content::MissionHouse house = document.map.houses[*index];
        const data::FootprintTile entrance =
            data::entranceTile(session.display.world().houseTypes().types[house.type], house.x, house.y);
        // The tile below the entrance is where soldiers come out, which is what no point means.
        house.rallyPoint =
            tile.x == entrance.x && tile.y == entrance.y + 1 ? std::nullopt : std::optional{tile};
        session.document.openStroke().replace(mapdoc::EntityKind::House, *index, house);
    }

    void SelectionPage::MoveTool::press(EditorSession& session, sim::TilePos tile,
                                        platform::MouseButton button) {
        const std::optional<SelectionTarget>& target = m_page->m_target;
        m_to = tile;
        m_aim.reset();
        m_turns = false;
        m_moving = false;
        if (button != platform::MouseButton::Right || !target) {
            return;
        }
        const content::MapDocument& document = session.document.data();
        const auto index = resolveSelection(document, *target);
        if (!index) {
            return;
        }
        m_moving = true;
        if (target->kind == SelectionTarget::Kind::Group) {
            const content::MissionGroup& group = document.map.groups[*index];
            m_facing = group.direction;
            m_turns = true;
            // A press on any of its own men only turns the group.
            if (std::ranges::any_of(group.members,
                                    [tile](const auto& member) { return member.tile == tile; })) {
                m_to = target->tile;
            }
        } else {
            const content::MissionUnit& unit = document.map.units[*index];
            const auto& types = session.display.world().unitDefinitions().types.types;
            const auto type = static_cast<std::size_t>(unit.type);
            m_facing = unit.direction;
            m_turns = type < types.size() && types[type].kind != data::UnitKind::Animal;
        }
    }

    void SelectionPage::MoveTool::release(EditorSession& session) {
        std::optional<SelectionTarget>& target = m_page->m_target;
        if (!m_moving || !target) {
            return;
        }
        const auto index = resolveSelection(session.document.data(), *target);
        if (!index) {
            return;
        }
        const sim::World& world = session.display.world();
        const sim::Direction facing = m_aim.value_or(m_facing);
        mapdoc::Stroke& stroke = session.document.openStroke();
        const bool moved = target->kind == SelectionTarget::Kind::Group
                               ? mapdoc::moveGroup(stroke, world, *index, m_to, facing)
                               : mapdoc::moveUnit(stroke, world, *index, m_to, facing);
        if (moved) {
            target->tile = m_to; // or the selection is lost with the tile it is known by
        }
    }

    void SelectionPage::MoveTool::cursorMarks(const EditorSession& session, sim::TilePos, bool stroking,
                                              std::vector<CursorMark>& out) const {
        const std::optional<SelectionTarget>& target = m_page->m_target;
        if (!stroking || !target) {
            return;
        }
        const content::MapDocument& document = session.document.data();
        const auto index = resolveSelection(document, *target);
        if (!index) {
            return;
        }
        const sim::World& world = session.display.world();
        if (target->kind != SelectionTarget::Kind::Group) {
            if (!mapdoc::canMoveUnit(document, world, *index, m_to)) {
                out.push_back({m_to, CursorMarkKind::Block});
            }
            return;
        }
        const std::vector<mapdoc::GroupSlot> slots =
            mapdoc::planGroupMove(document, world, *index, m_to, m_aim.value_or(m_facing));
        for (const mapdoc::GroupSlot& slot : slots) {
            if (!slot.free()) {
                out.push_back({slot.tile, CursorMarkKind::Block});
            }
        }
        // The leader cannot stand there, or a man's place is off the map.
        if (slots.size() != document.map.groups[*index].members.size()) {
            out.push_back({m_to, CursorMarkKind::Block});
        }
    }

    void SelectionPage::MoveTool::cursorSprites(const EditorSession& session, sim::TilePos, bool stroking,
                                                render::WorldSpriteLayer& sprites) const {
        const std::optional<SelectionTarget>& target = m_page->m_target;
        if (!stroking || !target || session.unitDat == nullptr) {
            return;
        }
        const content::MapDocument& document = session.document.data();
        const auto index = resolveSelection(document, *target);
        if (!index) {
            return;
        }
        const sim::World& world = session.display.world();
        const sim::Direction facing = m_aim.value_or(m_facing);
        const auto team = [&document](std::uint8_t owner) {
            return static_cast<std::uint8_t>(owner < document.map.playerColors.size() ? owner + 1 : 0);
        };
        // Nothing while nothing would change, and nothing for a move that would be refused.
        if (m_to == target->tile && facing == m_facing) {
            return;
        }
        std::vector<StandingUnit> ghosts;
        if (target->kind == SelectionTarget::Kind::Group) {
            const content::MissionGroup& group = document.map.groups[*index];
            const std::vector<mapdoc::GroupSlot> slots =
                mapdoc::planGroupMove(document, world, *index, m_to, facing);
            if (slots.size() != group.members.size() ||
                !std::ranges::all_of(slots, [](const auto& slot) { return slot.stands.has_value(); })) {
                return;
            }
            for (const mapdoc::GroupSlot& slot : slots) {
                ghosts.push_back({.type = group.members[slot.member].type,
                                  .tile = *slot.stands,
                                  .direction = facing,
                                  .team = team(group.owner),
                                  .flag = slot.member == 0});
            }
        } else if (mapdoc::canMoveUnit(document, world, *index, m_to)) {
            const content::MissionUnit& unit = document.map.units[*index];
            ghosts.push_back({.type = unit.type,
                              .tile = m_to,
                              .direction = facing,
                              .team = team(unit.owner),
                              .fishCount = unit.fishCount});
        }
        addUnitGhosts(ghosts, world, *session.unitDat, sprites);
    }

    const sim::House* SelectionPage::flaggedHouse(const sim::World& world) const {
        if (!m_target || m_target->kind != SelectionTarget::Kind::House) {
            return nullptr;
        }
        const sim::House* found = nullptr;
        world.houses().forEachAlive([&](sim::EntityId<sim::House>, const sim::House& house) {
            if (house.type == m_target->type && house.x == m_target->tile.x && house.y == m_target->tile.y) {
                found = &house;
            }
        });
        return found;
    }

    void SelectionPage::addHouseControls(ui::HousePanelModel& model, const sim::World& world,
                                         const content::MissionHouse& house) {
        model.healthSteps = true;
        m_rows.clear();
        const data::HouseTypeDefinition& type = world.houseTypes().types[house.type];
        if (type.accepts == data::HouseAccepts::Arms) {
            model.flagButton = m_flagOn;
            model.flagText = m_texts->text(data::kTextEditorFlagPoint);
        }
        const auto pickWare = [&](std::uint8_t ware) {
            model.pick = ui::HousePick{.ware = ware,
                                       .title = m_texts->text(m_wares->types[ware].nameText),
                                       .amount = house.stock[ware]};
        };
        if (!model.store.empty()) {
            if (m_cell < 0 || static_cast<std::size_t>(m_cell) >= model.store.size()) {
                m_cell = 0;
            }
            pickWare(static_cast<std::uint8_t>(m_cell));
        } else if (model.barracks && !model.barracks->wares.empty()) {
            if (m_cell == kNoCell) {
                m_cell = model.barracks->wares.front().ware;
            }
            if (m_cell == kRecruitCell) {
                std::string name;
                if (const auto resident = world.houseEconomy()[house.type].resident) {
                    const auto& units = world.unitDefinitions().types.types;
                    name = m_texts->text(kUnitNameFirstText + units[*resident].datRecord);
                }
                model.pick =
                    ui::HousePick{.ware = std::nullopt, .title = std::move(name), .amount = house.recruits};
            } else {
                pickWare(static_cast<std::uint8_t>(m_cell));
            }
        } else if (house.type < world.houseEconomy().size() && !model.lines.empty()) {
            // The lines are a caption and the input rows, then a caption and the output rows.
            const data::HouseEconomy& plan = world.houseEconomy()[house.type];
            std::size_t line = 0;
            m_rows.resize(model.lines.size());
            const auto addRows = [&](const std::vector<std::uint8_t>& wares, bool output) {
                if (wares.empty()) {
                    return;
                }
                ++line;
                for (const std::uint8_t ware : wares) {
                    if (ware < m_wares->types.size() && line < model.lines.size()) {
                        m_rows[line] = {.ware = ware, .output = output};
                        const std::uint16_t held = output ? house.output[ware] : house.input[ware];
                        model.lines[line].stock = held;
                        model.lines[line].count = std::min<std::int32_t>(held, ui::kHouseLineMaxCount);
                        ++line;
                    }
                }
            };
            addRows(plan.inputs, false);
            addRows(plan.outputs, true);
        }
    }

    void SelectionPage::addUnitControls(ui::GroupPanelModel& model, const EditorSession& session,
                                        const sim::Unit& unit) {
        const data::UnitRules& rules = session.display.world().unitDefinitions().types.rules;
        const content::MapDocument& document = session.document.data();
        const std::size_t index = *resolveSelection(document, *m_target);
        const bool group = m_target->kind == SelectionTarget::Kind::Group;
        model.editorLayout = true;
        const data::UnitTypeTable& types = session.display.world().unitDefinitions().types;
        const auto type = static_cast<std::size_t>(unit.type);
        // An animal has a name of its own list and no picture to show.
        if (type < types.types.size() && types.types[type].kind == data::UnitKind::Animal) {
            model.unitNameText = animalNameText(types, unit.type);
            model.scrollSprite = 0;
        }
        if (!group && unit.owner >= document.map.playerColors.size()) {
            if (rules.fishType == static_cast<std::uint8_t>(unit.type)) {
                model.amount = document.map.units[index].fishCount;
                model.amountText = data::kTextEditorFish;
            }
            return;
        }
        const std::int32_t condition = group ? document.map.groups[index].members.front().condition
                                             : document.map.units[index].condition;
        model.editCondition = true;
        model.conditionCaption = std::to_string(condition) + "/" + std::to_string(rules.maxCondition);
        model.defaultText = data::kTextEditorDefault;
        model.atDefault =
            condition == (group ? mapdoc::groupStartCondition(rules) : mapdoc::citizenStartCondition(rules));
        if (group) {
            model.editFormation = true;
            model.amount = static_cast<std::int32_t>(document.map.groups[index].members.size());
            model.amountText = data::kTextEditorCount;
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
                    addHouseControls(*houseModel, world, placed);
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
                    addUnitControls(*unitModel, session, *unit);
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
