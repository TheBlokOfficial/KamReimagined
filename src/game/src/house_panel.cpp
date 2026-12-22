#include <kr/game/group_panel.hpp>
#include <kr/game/hand_name.hpp>
#include <kr/game/house_panel.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/sim/house_animation.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kNeedsText = 137;
        constexpr std::uint32_t kMarketFromText = 366; // "From x%d"
        constexpr std::uint32_t kMarketToText = 367;   // "To x%d"
        constexpr std::uint32_t kDeliversText = 140;
        constexpr std::uint32_t kCostsText = 154;
        constexpr std::uint32_t kSiteText = 141; // "House under construction"
        // TX ids of the exhaustion labels, the same as Remake's.
        constexpr std::uint32_t exhaustedTextId(sim::HouseExhaustion reason) noexcept {
            switch (reason) {
            case sim::HouseExhaustion::NoTrees:
                return 178;
            case sim::HouseExhaustion::Stone:
                return 174;
            case sim::HouseExhaustion::Coal:
                return 175;
            case sim::HouseExhaustion::Iron:
                return 176;
            case sim::HouseExhaustion::Gold:
                return 177;
            case sim::HouseExhaustion::FishTooFar:
                return 355;
            case sim::HouseExhaustion::CannotCatch:
                return 356;
            case sim::HouseExhaustion::None:
                break;
            }
            return 0;
        }

        constexpr std::int32_t kCitizenIconBase = 141; // GUI.rxx: a citizen's button icon is 141 + type id
        constexpr std::uint32_t kClosedForWorkerHintText = 1029; // %s: the worker's unit name (D9)
        constexpr std::uint32_t kStoreCounterKiloFrom = 10000;

        // The unit types whose keys are `keys`, in that order; keys naming no unit are skipped.
        std::vector<sim::UnitType> unitsOfKeys(const sim::World& world,
                                               const std::vector<std::string>& keys) {
            std::vector<sim::UnitType> units;
            const auto& unitTypes = world.unitDefinitions().types.types;
            for (const std::string& key : keys) {
                const auto found = std::ranges::find(unitTypes, key, &data::UnitTypeDefinition::key);
                if (found != unitTypes.end()) {
                    units.push_back(static_cast<sim::UnitType>(found->id));
                }
            }
            return units;
        }

        // The unit type the page shows for the house's people: its worker, or for a house without a worker
        // post (the barracks) the residents that live there.
        std::optional<std::uint8_t> panelWorker(const data::HouseEconomy& plan) {
            return plan.worker ? plan.worker : plan.resident;
        }

        // The localized name of unit type id `type`; empty for an id outside the table.
        std::string unitName(const sim::World& world, const data::LocalizedTexts& texts, std::uint8_t type) {
            const auto& unitTypes = world.unitDefinitions().types.types;
            return type < unitTypes.size() ? texts.text(kUnitNameFirstText + unitTypes[type].datRecord)
                                           : std::string();
        }

        void addWareLines(ui::HousePanelModel& model, const std::vector<std::uint8_t>& wares,
                          std::span<const std::uint16_t> counts, const data::WareTable& table,
                          const data::LocalizedTexts& texts, const sim::House* toggle = nullptr) {
            for (std::size_t slot = 0; slot < wares.size() && slot < counts.size(); ++slot) {
                if (wares[slot] >= table.types.size()) {
                    continue;
                }
                const data::WareDefinition& ware = table.types[wares[slot]];
                model.lines.push_back({.text = texts.text(ware.nameText),
                                       .icon = ware.icon,
                                       .count = counts[slot],
                                       .ware = toggle != nullptr ? wares[slot] : -1,
                                       .refused = toggle != nullptr && toggle->notAccept[wares[slot]]});
            }
        }

        // Elapsed training ticks (counting the enqueue tick as the first) over the whole training, idle start
        // and end included, so the bar moves at once as the owner observed in r16397 (deviations.md #40);
        // Remake's code reads only the work phases and holds 0 for the 10-tick idle start.
        float trainingProgress(std::span<const std::uint16_t> phases, sim::TrainingPhase training) {
            std::uint32_t total = 0;
            std::uint32_t elapsed = training.ticks + 1U;
            for (std::size_t i = 0; i < phases.size(); ++i) {
                total += phases[i];
                if (i < training.phase) {
                    elapsed += phases[i];
                }
            }
            if (total == 0) {
                return 0.0F;
            }
            return static_cast<float>(std::min(elapsed, total)) / static_cast<float>(total);
        }

        struct ChosenUnit {
            std::size_t index = 0; // of the chosen unit in the house's list
            ui::UnitChooser chooser;
        };

        // The chooser over a house's unit list (X1): the position in the list is the chosen type's; a type
        // outside it shows the first.
        ChosenUnit chooserOf(const sim::World& world, const data::LocalizedTexts& texts,
                             const std::vector<sim::UnitType>& units, sim::UnitType shown) {
            const auto found = std::ranges::find(units, shown);
            ChosenUnit result;
            result.index = found == units.end() ? 0 : static_cast<std::size_t>(found - units.begin());
            const auto& unitTypes = world.unitDefinitions().types.types;
            const auto record = [&unitTypes, &units](std::size_t at) {
                return static_cast<std::int32_t>(unitTypes[static_cast<std::size_t>(units[at])].datRecord);
            };
            const std::size_t index = result.index;
            ui::UnitChooser& chooser = result.chooser;
            chooser.unitName = texts.text(kUnitNameFirstText + static_cast<std::uint32_t>(record(index)));
            chooser.scrolls[1] = kUnitScrollFirstSprite + record(index);
            if (index > 0) {
                chooser.scrolls[0] = kUnitScrollFirstSprite + record(index - 1);
            }
            if (index + 1 < units.size()) {
                chooser.scrolls[2] = kUnitScrollFirstSprite + record(index + 1);
            }
            chooser.canPrevious = index > 0;
            chooser.canNext = index + 1 < units.size();
            return result;
        }

    }

    SiteDelivered siteDelivered(const sim::House& house, data::HouseBuildCost cost) noexcept {
        // Each 50 points of progress is one ware built in; a band's ware leaves wareIn at its first hit, so
        // ceil counts it as delivered. Wood goes in slot 0, stone in slot 1 (build_hit.cpp S14).
        constexpr std::int32_t kPerWare = 50;
        const std::int32_t built = (house.progress + kPerWare - 1) / kPerWare;
        if (house.buildState == sim::BuildState::Stone || house.buildState == sim::BuildState::Done) {
            return {.wood = cost.wood, .stone = house.wareIn[1] + built - cost.wood};
        }
        return {.wood = house.wareIn[0] + built, .stone = house.wareIn[1]};
    }

    // IntToKStr: the number below 10000, else thousands (cut, not rounded) and 'k'; '-' for none.
    std::string storeCounter(std::uint32_t count) {
        if (count == 0) {
            return "-";
        }
        return count < kStoreCounterKiloFrom ? std::to_string(count) : std::to_string(count / 1000) + "k";
    }

    constexpr std::int32_t kBlockedWareIcon = 41;   // GUI.rxx: a question mark
    constexpr std::uint32_t kBlockedWareText = 615; // trading the ware is not available in this mission

    // The market's counter: '-' for none, the number below 1000, else thousands (cut) and 'k'.
    std::string marketCounter(std::uint32_t count) {
        if (count == 0) {
            return "-";
        }
        return count < 1000 ? std::to_string(count) : std::to_string(count / 1000) + "k";
    }

    // A text with a "%d" ("From x%d") with `value` in its place.
    std::string withNumber(std::string text, std::uint32_t value) {
        if (const std::size_t at = text.find("%d"); at != std::string::npos) {
            text.replace(at, 2, std::to_string(value));
        }
        return text;
    }

    ui::MarketPage marketPage(const sim::World& world, const sim::House& house,
                              const data::LocalizedTexts& texts, const data::WareTable& wares) {
        ui::MarketPage page;
        const auto total = [&house](std::size_t ware) {
            return static_cast<std::uint32_t>(house.stock[ware]) + house.marketOut[ware];
        };
        for (std::size_t ware = 0; ware < wares.types.size() && ware < house.stock.size(); ++ware) {
            if (world.tradeLocked(house.owner, static_cast<std::uint8_t>(ware))) {
                // The question mark and a hint saying why, so the player does not read it as an empty stock.
                page.cells.push_back({.icon = kBlockedWareIcon,
                                      .counter = "-",
                                      .hint = texts.text(kBlockedWareText),
                                      .blocked = true});
                continue;
            }
            const std::uint32_t count = total(ware);
            page.cells.push_back(
                {.icon = wares.types[ware].icon,
                 .counter = marketCounter(count),
                 .hint = count == 0 ? std::string()
                                    : std::to_string(count) + " " + texts.text(wares.types[ware].nameText)});
        }
        const bool hasFrom = house.marketFrom < page.cells.size();
        const bool hasTo = house.marketTo < page.cells.size();
        if (hasFrom) {
            page.from = house.marketFrom;
            page.fromIcon = wares.types[house.marketFrom].icon;
            page.fromCounter = std::to_string(total(house.marketFrom));
        }
        if (hasTo) {
            page.to = house.marketTo;
            page.toIcon = wares.types[house.marketTo].icon;
            page.toCounter = std::to_string(total(house.marketTo));
        }
        // The slots show the full number (no K form), and '-' while no ware is chosen.
        if (!hasFrom) {
            page.fromCounter = "-";
        }
        if (!hasTo) {
            page.toCounter = "-";
        }
        page.canAmount = hasFrom && hasTo;
        page.locked = house.marketAmount > 0;
        const data::MarketRatio ratio = page.canAmount
                                            ? world.marketRatios().ratio(house.marketFrom, house.marketTo)
                                            : data::MarketRatio{0, 0};
        page.fromRatio = withNumber(texts.text(kMarketFromText), ratio.from);
        page.toRatio = withNumber(texts.text(kMarketToText), ratio.to);
        page.fromAmount = std::to_string(ratio.from * house.marketAmount);
        page.toAmount = std::to_string(ratio.to * house.marketAmount);
        return page;
    }

    std::vector<sim::UnitType> schoolUnits(const sim::World& world, std::uint8_t houseType) {
        const auto& houses = world.houseTypes().types;
        return houseType < houses.size() ? unitsOfKeys(world, houses[houseType].trains)
                                         : std::vector<sim::UnitType>{};
    }

    std::vector<sim::UnitType> barracksUnits(const sim::World& world, std::uint8_t houseType) {
        const auto& houses = world.houseTypes().types;
        return houseType < houses.size() ? unitsOfKeys(world, houses[houseType].equips)
                                         : std::vector<sim::UnitType>{};
    }

    std::optional<ui::HousePanelModel>
    housePanelModel(const sim::World& world, std::span<const sim::IssuedCommand> queue,
                    sim::EntityId<sim::House> house, std::uint8_t localHand,
                    const data::LocalizedTexts& texts, std::optional<data::Rgb8> teamColor,
                    const data::WareTable& wares, std::optional<sim::UnitType> chosen,
                    std::optional<sim::UnitType> barracksChosen) {
        // The house with its owner's queued commands folded in, so a click shows at once (pending_view.hpp).
        const std::optional<sim::House> pending = pendingHouse(world, queue, house);
        const sim::House* placed = pending ? &*pending : nullptr;
        const auto& types = world.houseTypes().types;
        const auto& maxHealth = world.unitDefinitions().houseMaxHealth;
        if (placed == nullptr || placed->type >= types.size()) {
            return std::nullopt;
        }
        ui::HousePanelModel model;
        model.name = texts.text(types[placed->type].scriptId);
        model.logoIcon = types[placed->type].guiIcon;
        model.teamColor = teamColor;
        model.ownerName = handOwnerName(placed->owner, localHand, texts);
        const std::int32_t max = placed->type < maxHealth.size() ? maxHealth[placed->type] : 0;
        const std::int32_t current = std::max(max - placed->damage, 0);
        model.health = max > 0 ? static_cast<float>(current) / static_cast<float>(max) : 0.0F;
        model.healthCaption = std::to_string(current) + "/" + std::to_string(max);

        if (placed->buildState != sim::BuildState::Done) {
            // H1: the site page replaces the economy lines and the store grid; the bar grows with progress.
            model.healthCaption = std::to_string(world.houseHealth(house)) + "/" + std::to_string(max);
            model.health = max > 0 ? static_cast<float>(std::min(world.houseHealth(house), max)) /
                                         static_cast<float>(max)
                                   : 0.0F;
            const auto& siteEconomy = world.houseEconomy();
            data::HouseBuildCost cost;
            if (placed->type < siteEconomy.size()) {
                cost = siteEconomy[placed->type].cost;
                if (const auto siteWorker = panelWorker(siteEconomy[placed->type])) {
                    model.workerIcon = kCitizenIconBase + *siteWorker;
                    model.workerName = unitName(world, texts, *siteWorker);
                    model.hasWorker = !placed->worker.empty();
                }
            }
            const SiteDelivered delivered = siteDelivered(*placed, cost);
            model.site =
                ui::SitePage{.label = texts.text(kSiteText),
                             .wood = std::to_string(delivered.wood) + "/" + std::to_string(cost.wood),
                             .stone = std::to_string(delivered.stone) + "/" + std::to_string(cost.stone)};
            return model;
        }
        // Every complete house shows the repair and delivery buttons; they click only for the owner, and the
        // delivery button only on a house that accepts wares.
        const bool mine = placed->owner == localHand;
        model.repair = placed->repair;
        model.repairEnabled = mine;
        model.delivery = static_cast<std::uint8_t>(placed->pendingMode);
        model.deliveryEnabled = mine && types[placed->type].acceptsWares();
        if (const std::uint32_t reason = exhaustedTextId(placed->exhausted); reason != 0) {
            model.exhaustedText = texts.text(reason);
        }
        if (types[placed->type].market) {
            model.market = marketPage(world, *placed, texts, wares);
            return model;
        }
        if (types[placed->type].accepts == data::HouseAccepts::Any) {
            // The grid follows the ware ids here, which is the order of Remake's STORE_RES_ORDER.
            for (std::size_t ware = 0; ware < wares.types.size() && ware < placed->stock.size(); ++ware) {
                const std::uint32_t count = placed->stock[ware];
                const data::WareDefinition& definition = wares.types[ware];
                model.store.push_back(
                    {.icon = definition.icon,
                     .counter = storeCounter(count),
                     .hint = count == 0 ? std::string()
                                        : std::to_string(count) + " " + texts.text(definition.nameText),
                     .notAccept = placed->notAccept[ware],
                     .notTakeOut = placed->notTakeOut[ware]});
            }
            return model;
        }
        const auto& economy = world.houseEconomy();
        if (placed->type >= economy.size()) {
            return model;
        }
        const data::HouseEconomy& plan = economy[placed->type];
        if (placed->owner == localHand) {
            const auto works = [&plan](data::FieldWorkKind kind) {
                return std::ranges::find(plan.fieldWork, kind, &data::FieldWork::kind) !=
                       plan.fieldWork.end();
            };
            if (works(data::FieldWorkKind::Chop) && works(data::FieldWorkKind::Plant)) {
                model.woodcutter = ui::WoodcutterPage{static_cast<std::uint8_t>(placed->woodcutterMode)};
            }
        }
        const std::optional<std::uint8_t> worker = panelWorker(plan);
        if (worker) {
            model.workerIcon = kCitizenIconBase + *worker;
            model.workerName = unitName(world, texts, *worker);
            model.hasWorker = !placed->worker.empty();
            // D1 (P9): a hungry worker, inside or away, shows the inn's icon in a disabled button.
            if (const sim::Unit* inside =
                    placed->worker.empty() ? nullptr : world.units().get(placed->worker);
                inside != nullptr && inside->condition < world.unitDefinitions().types.rules.hungryBelow) {
                const auto inn = std::ranges::find_if(
                    types, [](const data::HouseTypeDefinition& type) { return type.inn.has_value(); });
                if (inn != types.end()) {
                    model.hungryIcon = inn->guiIcon;
                }
            }
            // D9: every house with a worker shows the button that closes it for its worker, disabled for a
            // foreign viewer and while the worker is hungry; the barracks has none.
            const auto& unitTypes = world.unitDefinitions().types.types;
            if (types[placed->type].accepts != data::HouseAccepts::Arms && *worker < unitTypes.size()) {
                model.closedForWorker = placed->closedForWorker;
                model.workerButtonEnabled = mine && model.hungryIcon == 0;
                model.workerHint = texts.text(kClosedForWorkerHintText);
                if (const std::size_t at = model.workerHint.find("%s"); at != std::string::npos) {
                    model.workerHint.replace(at, 2,
                                             texts.text(kUnitNameFirstText + unitTypes[*worker].datRecord));
                }
            }
        }
        if (placed->owner == localHand && !types[placed->type].equips.empty()) {
            const std::vector<sim::UnitType> units = barracksUnits(world, placed->type);
            if (!units.empty()) {
                // The arms grid, in ware id order (the order of the 'arms' group, as Remake's); the buttons
                // the chosen type needs show pressed.
                const sim::UnitType shown =
                    barracksChosen ? *barracksChosen
                                   : pendingUnitChoice(world, queue, localHand, sim::UnitChooser::Barracks);
                const ChosenUnit picked = chooserOf(world, texts, units, shown);
                const auto& unitTypes = world.unitDefinitions().types.types;
                const data::UnitTypeDefinition& unit =
                    unitTypes[static_cast<std::size_t>(units[picked.index])];
                ui::BarracksPage page;
                page.chooser = picked.chooser;
                bool affordable = !placed->recruits.empty();
                for (const std::string& key : unit.equip) {
                    const auto ware = std::ranges::find(wares.types, key, &data::WareDefinition::key);
                    affordable =
                        affordable && ware != wares.types.end() &&
                        static_cast<std::size_t>(ware - wares.types.begin()) < placed->stock.size() &&
                        placed->stock[static_cast<std::size_t>(ware - wares.types.begin())] > 0;
                }
                for (std::size_t ware = 0; ware < wares.types.size() && ware < placed->stock.size() &&
                                           page.wares.size() < ui::kBarracksWareSlots;
                     ++ware) {
                    const data::WareDefinition& definition = wares.types[ware];
                    if (definition.group != data::WareGroup::Arms) {
                        continue;
                    }
                    const std::uint32_t count = placed->stock[ware];
                    page.wares.push_back(
                        {.icon = definition.icon,
                         .counter = storeCounter(count),
                         .hint = count == 0 ? std::string()
                                            : std::to_string(count) + " " + texts.text(definition.nameText),
                         .pressed = std::ranges::find(unit.equip, definition.key) != unit.equip.end(),
                         .ware = static_cast<std::uint8_t>(ware),
                         .notAccept = placed->notAccept[ware],
                         .notTakeOut = placed->notTakeOut[ware]});
                }
                page.chooser.locked =
                    world.unitLocked(placed->owner, static_cast<std::uint8_t>(units[picked.index]));
                page.chooser.canAct = affordable && !page.chooser.locked;
                page.recruitRefused = placed->notAcceptRecruit;
                if (worker) {
                    const auto recruits = static_cast<std::uint32_t>(placed->recruits.size());
                    page.recruitIcon = kCitizenIconBase + *worker;
                    page.recruitCounter = storeCounter(recruits);
                    page.recruitHint = std::to_string(recruits) + " " +
                                       texts.text(kUnitNameFirstText +
                                                  static_cast<std::uint32_t>(unitTypes[*worker].datRecord));
                }
                model.barracks = std::move(page);
                return model;
            }
        }
        if (placed->owner == localHand && !types[placed->type].trains.empty()) {
            const std::vector<sim::UnitType> units = schoolUnits(world, placed->type);
            if (!units.empty()) {
                // X1: the position in the list is the chosen type's; a type outside it shows the first.
                const sim::UnitType shown =
                    chosen ? *chosen : pendingUnitChoice(world, queue, localHand, sim::UnitChooser::School);
                const auto& unitTypes = world.unitDefinitions().types.types;
                const auto record = [&unitTypes](sim::UnitType type) {
                    return static_cast<std::int32_t>(unitTypes[static_cast<std::size_t>(type)].datRecord);
                };
                ui::SchoolPage page;
                page.chooser = chooserOf(world, texts, units, shown).chooser;
                page.chooser.locked = world.unitLocked(placed->owner, static_cast<std::uint8_t>(shown));
                page.chooser.canAct = !page.chooser.locked && placed->schoolQueue.back() == sim::kNoTrainee;
                const auto icon = [&unitTypes](std::uint8_t type) {
                    return type < unitTypes.size() ? kCitizenIconBase + type : 0;
                };
                if (const std::optional<sim::TrainingPhase> training = sim::trainingPhase(world, *placed)) {
                    page.traineeIcon = icon(placed->schoolQueue[0]);
                    page.progress = trainingProgress(types[placed->type].trainPhases, *training);
                }
                for (std::size_t i = 0; i < page.waitingIcons.size(); ++i) {
                    const std::uint8_t waiting = placed->schoolQueue[i + 1];
                    page.waitingIcons[i] = icon(waiting);
                    if (page.waitingIcons[i] > 0) {
                        page.waitingHints[i] =
                            texts.text(kUnitNameFirstText + static_cast<std::uint32_t>(
                                                                record(static_cast<sim::UnitType>(waiting))));
                    }
                }
                model.school = page;
            }
        }
        if (!plan.inputs.empty()) {
            model.lines.push_back({.caption = true, .text = texts.text(kNeedsText)});
            // S4: the trainee's gold stays in slot 0 but is not shown.
            std::array<std::uint16_t, data::kHouseWareSlots> inputs = placed->wareIn;
            if (sim::trainingPhase(world, *placed) && inputs[0] > 0) {
                --inputs[0];
            }
            // D8: the owner's armor workshop toggles each input on its row.
            const bool toggle = placed->owner == localHand && types[placed->type].inputToggle;
            addWareLines(model, plan.inputs, inputs, wares, texts, toggle ? placed : nullptr);
        }
        if (!plan.outputs.empty()) {
            model.lines.push_back(
                {.caption = true,
                 .text = texts.text(kDeliversText) + "(x" + std::to_string(plan.resProduction) + "):"});
            if (types[placed->type].orders && placed->owner == localHand) {
                // O8: the order rows replace the output lines; the slot is the row's index.
                model.orderLine = model.lines.size();
                for (std::size_t slot = 0; slot < plan.outputs.size() && slot < model.orders.size(); ++slot) {
                    if (plan.outputs[slot] >= wares.types.size()) {
                        continue;
                    }
                    const data::WareDefinition& ware = wares.types[plan.outputs[slot]];
                    model.orders[slot] = {.visible = true,
                                          .icon = ware.icon,
                                          .title = texts.text(ware.nameText),
                                          .count = placed->wareOut[slot],
                                          .order = placed->order[slot]};
                }
                model.costsCaption = texts.text(kCostsText);
                for (std::size_t slot = 0; slot < plan.recipes.size() && slot < model.costs.size(); ++slot) {
                    if (!model.orders[slot].visible) {
                        continue;
                    }
                    ui::HouseCostRow& row = model.costs[slot];
                    row = {.visible = true, .title = model.orders[slot].title};
                    // Remake's fixed (left, right) pair: the ingredients in ware order (coal before iron),
                    // a single one in the right place.
                    std::array<std::size_t, 2> needed{};
                    std::size_t count = 0;
                    for (const data::WareAmount& need : plan.recipes[slot]) {
                        for (std::uint8_t i = 0; i < need.count && count < needed.size(); ++i) {
                            if (need.ware < wares.types.size()) {
                                needed[count++] = need.ware;
                            }
                        }
                    }
                    if (count == 2 && needed[1] < needed[0]) {
                        std::swap(needed[0], needed[1]);
                    }
                    for (std::size_t i = 0; i < count; ++i) {
                        row.icons[row.icons.size() - count + i] = wares.types[needed[i]].icon;
                    }
                }
            } else {
                addWareLines(model, plan.outputs, placed->wareOut, wares, texts);
            }
        }
        return model;
    }

}
