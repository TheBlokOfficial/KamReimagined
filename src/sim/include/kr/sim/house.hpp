#pragma once

#include <kr/data/house_types.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace kr::sim {

    struct Unit;

    // KaM Remake MAX_HANDS: players 0..26 can own anything.
    inline constexpr std::uint8_t kMaxPlayers = 27;
    // The wares of wares.json (KaM Remake wtTrunk..wtFish); loadSimData rejects a file with another count, so
    // a ware id indexes House::stock.
    inline constexpr std::size_t kWareCount = 28;
    // Ticks between two "house unstaffed" reports, the counter's value on insertion (economy-g1-production.md
    // H5).
    inline constexpr std::uint16_t kHouseUnstaffedTicks = 2400;
    // House type ids a hand's lock state covers (economy-g2-construction.md K1): World keeps the unlocked
    // flags as a u32 per hand. A type at or past it is never buildable.
    inline constexpr std::size_t kMaxLockableHouseTypes = 32;
    // The most pieces one ware order slot holds (economy-g3-production.md O2); SetWareOrder clamps to it.
    inline constexpr std::uint16_t kMaxWareOrder = 999;
    // economy-g4-people.md S1: a school queue's slots, slot 0 in training, and the empty slot's marker.
    inline constexpr std::size_t kSchoolQueueSlots = 6;
    inline constexpr std::uint8_t kNoTrainee = 0xFF;
    // A ware field that holds no ware (KaM Remake wtNone), e.g. an unset market side.
    inline constexpr std::uint8_t kNoWare = 0xFF;
    // The most trades a market has still to do (economy-g5-market-panel.md M5, M7).
    inline constexpr std::uint16_t kMaxMarketAmount = 999;
    // The most From wares on their way to a market (economy-g5-market-panel.md M8).
    inline constexpr std::uint8_t kMaxMarketInFlight = 10;
    // The most recruits a barracks' list holds on load: every unit the world can hold (World::kMaxUnits).
    inline constexpr std::uint32_t kMaxBarracksRecruits = 1U << 18U;

    // A hand's lock mode for a house type (K1, K4): Default follows the unlocked flag, Blocked never lets
    // the hand build the type, Granted always does.
    enum class HouseLock : std::uint8_t { Default, Blocked, Granted };

    // KaM Remake hstEmpty/Idle/Work (economy-g1-production.md H4): Work is the only state that smokes.
    enum class HouseWorkState : std::uint8_t { Empty, Idle, Work };

    // Why a house's search found nothing (economy-g3-production.md E1): the woodcutter's "no trees" (H6),
    // the quarry's and the mines' spent deposit, the fisherman's "too far" (no water in range) and "cannot
    // catch" (water but no fish). Values are only appended.
    enum class HouseExhaustion : std::uint8_t {
        None,
        NoTrees,
        Stone,
        Coal,
        Iron,
        Gold,
        FishTooFar,
        CannotCatch
    };

    // A construction site's stage (ADR-0018 point 4, economy-g2-construction.md S1, S2): Fenced while its
    // footprint is dug, Wood and Stone while it is built, Done for a finished house. The footprint's tile
    // locks follow it: Fenced or Digged, Digged, then House.
    enum class BuildState : std::uint8_t { Fenced, Wood, Stone, Done };

    // A house's delivery mode (economy-g5-market-panel.md D1-D4): Delivery takes wares, Closed takes none,
    // TakeOut also offers its stock. Values are only appended.
    enum class DeliveryMode : std::uint8_t { Delivery, Closed, TakeOut };
    // Ticks from SetDeliveryMode to the flip of the real mode (KaM Remake UPDATE_DELIVERY_MODE_DELAY, D2).
    inline constexpr std::uint32_t kDeliveryModeDelay = 10;
    // A woodcutter's work choice (economy-g5-market-panel.md P10): both, only felling, only planting. Values
    // are only appended.
    enum class WoodcutterMode : std::uint8_t { PlantAndFell, FellOnly, PlantOnly };

    // The ware ids a construction site takes in slots 0 and 1 (economy-g2-construction.md L2), resolved from
    // the ware keys `timber` and `stone`; none, no site takes wares.
    struct BuildWares {
        std::optional<std::uint8_t> wood;
        std::optional<std::uint8_t> stone;
    };

    // One seat of an inn (House::eaters).
    struct InnEater {
        EntityId<Unit> unit{};
        std::uint32_t mealStart = 0;
        std::uint8_t ware = 0;

        friend bool operator==(const InnEater&, const InnEater&) = default;
    };

    // A house or a construction site (ADR-0007 point 2, ADR-0018 point 4). `type` is the id of
    // data::HouseTypeDefinition. (x, y) is KaM Remake's house position in 0-based tiles: plan tile
    // [kHousePlanPositionRow][kHousePlanPositionColumn] (data/house_types.hpp); footprint and entrance follow
    // from the type's plan. The economy fields follow economy-g1-production.md H1-H6; which ware a slot holds
    // is the type's data (data::HouseEconomy inputs and outputs), so only the counts are state.
    struct House {
        std::uint8_t type = 0;
        std::uint8_t owner = 0; // player index, below kMaxPlayers
        std::int32_t x = 0;
        std::int32_t y = 0;
        // Hit points lost (ADR-0011 pkt 8, 13); World::damageHouse caps it and destroys the house.
        std::int32_t damage = 0;
        std::array<std::uint16_t, data::kHouseWareSlots> wareIn{};  // per input slot
        std::array<std::uint16_t, data::kHouseWareSlots> wareOut{}; // per output slot
        // Per output slot, the pieces open deliveries take away (economy-g1-logistics.md L4, L21).
        std::array<std::uint16_t, data::kHouseWareSlots> reservedOut{};
        // Per input slot, the demand logistics has not matched yet and the deliveries on their way (H2).
        std::array<std::uint8_t, data::kHouseWareSlots> openDemand{};
        std::array<std::uint8_t, data::kHouseWareSlots> inTransitDemand{};
        // By ware id; only a house that accepts wares without a recipe (store, barracks) or a market (its In,
        // economy-g5-market-panel.md M5) holds any.
        std::array<std::uint16_t, kWareCount> stock{};
        // By ware id, the pieces of `stock` open deliveries take away (L24, L21). Equipping may use reserved
        // pieces, so in a barracks this may pass `stock`; a serf finding none abandons before the pickup.
        std::array<std::uint16_t, kWareCount> reserved{};
        EntityId<Unit> worker{}; // empty: none; set from the reservation on (H3, H5)
        HouseWorkState workState = HouseWorkState::Empty;
        // The tick count at which KaM Remake's WorkAnimStep was 0, so the step is tickCount() minus it: the
        // insertion, then the tick before each house step's start, since the house adds 1 in that tick
        // after its worker zeroes it; entering Idle keeps it (house-render.md §3.2). Never above the tick.
        std::uint32_t workAnimStart = 0;
        std::uint16_t unstaffedTicks = kHouseUnstaffedTicks; // ticks left to the next report (H5)
        // The reason reported once, until a search finds the resource again (E1-E3).
        HouseExhaustion exhausted = HouseExhaustion::None;
        // Every creation path but a builder's site makes a finished house: Done with no progress (S1).
        BuildState buildState = BuildState::Done;
        std::int32_t progress = 0; // build progress, 50 per ware (S14)
        // A road lay on the entrance tile before the dig put one there, so cancelling keeps it (S7, S11).
        bool entranceHadRoad = false;
        // Builders repair the Done house while it is damaged and this is on (R1), set by SetRepair.
        bool repair = false;
        // Per output slot of a house type with `orders`, the pieces the player ordered (O2), set by
        // SetWareOrder; World checks that only such slots hold any.
        std::array<std::uint16_t, data::kHouseWareSlots> order{};
        // The output slot PickOrder picked last, plus 1; 0 before the first pick. Its scan starts at slot
        // lastOrderProduced % kHouseWareSlots, the one after the last pick, and the cycle's product goes to
        // slot lastOrderProduced - 1 (O3, O4). 0..kHouseWareSlots.
        std::uint8_t lastOrderProduced = 0;
        // WareOrderCompleted was reported since the last order change (O6).
        bool orderCompletedShown = false;
        // Per beast slot of a house type with `beasts`, the beast's age, 0..3 between cycles (B1): a cycle
        // ages one slot and releases a beast that passes 3, so the product needs several cycles of corn.
        std::array<std::uint8_t, 5> beastAge{};
        // School (economy-g4-people.md S1, S4, S8): the unit type per queue slot, slot 0 in training since
        // trainingStart (0 while slot 0 is empty), kNoTrainee for an empty slot. The trainee's gold stays
        // in input slot 0 until it graduates. World checks that only a type with `trains` holds any.
        std::array<std::uint8_t, kSchoolQueueSlots> schoolQueue{kNoTrainee, kNoTrainee, kNoTrainee,
                                                                kNoTrainee, kNoTrainee, kNoTrainee};
        std::uint32_t trainingStart = 0;
        // Barracks (economy-g4-people.md B2): the recruits of its hand inside, in the order they went in. A
        // recruit leaves the list when it steps out or dies; World checks each is a living unit inside whose
        // home this is.
        std::vector<EntityId<Unit>> recruits{};
        // Barracks (economy-g4-people.md B6): where a new group of its warriors walks on forming; unset sends
        // nobody anywhere, as does a point on the door tile, which SetRallyPoint stores as unset.
        std::optional<TilePos> rallyPoint{};
        // Inn (economy-g4-people.md I5, ADR-0020 §9): per eater slot the unit eating (empty: free), the
        // tick its current meal started and that meal's ware. The meal ends at mealStart + mealTicks. World
        // checks that each held slot's unit holds it in its EatTask.
        std::array<InnEater, data::kMaxInnEaterSlots> eaters{};
        // Market (economy-g5-market-panel.md M5): the ware traded away and the ware bought (kNoWare: unset,
        // never the same ware), the trades still to do (0..kMaxMarketAmount, only with both set) and per
        // ware id the bought wares waiting to leave (Out; In is `stock`), set by SetMarketWares and
        // SetMarketAmount. World checks that only a type with `market` holds any.
        std::uint8_t marketFrom = kNoWare;
        std::uint8_t marketTo = kNoWare;
        std::uint16_t marketAmount = 0;
        std::array<std::uint16_t, kWareCount> marketOut{};
        // By ware id, the pieces of `marketOut` open deliveries take away (L21), and the deliveries on their
        // way to the market (M8); World checks both against the delivery list.
        std::array<std::uint16_t, kWareCount> marketOutReserved{};
        std::uint8_t marketInFlight = 0;
        // Delivery mode (D2-D4): the real mode the pairing reads, and the mode SetDeliveryMode chose, which
        // becomes real in the houses update of tick modeAt (0: no change pending). World checks that only a
        // finished type that accepts wares leaves Delivery.
        DeliveryMode deliveryMode = DeliveryMode::Delivery;
        DeliveryMode pendingMode = DeliveryMode::Delivery;
        std::uint32_t modeAt = 0;
        // Store, barracks and armor workshop accept flags by ware id (D8), set by SetHouseAccept: a refused
        // ware gets no new delivery, wares already stored stay. World checks that only a store, a barracks
        // (arms wares only) or a complete armor workshop (its inputs only) refuses any.
        std::array<bool, kWareCount> notAccept{};
        // Store and barracks take-out flags by ware id (D5, D8), set by SetHouseTakeOut: a kept ware does not
        // leave in a TakeOut evacuation to a store or barracks; read nowhere else. Same check as notAccept.
        std::array<bool, kWareCount> notTakeOut{};
        // A barracks turning recruits away (D7, D8), set by SetBarracksRecruitAccept: no recruit picks it as
        // home and one walking there seeks again; recruits inside stay.
        bool notAcceptRecruit = false;
        // The owner closed the house for its worker (D9), toggled by SetClosedForWorker: the worker search
        // skips it, and it does not count as open in HandStats.
        bool closedForWorker = false;
        // Per input slot, the pieces of `wareIn` open deliveries take away in TakeOut (D5), so no two serfs
        // come for one piece. Production, meals and training still use them (as Remake), so this may pass
        // `wareIn`; a serf finding no piece left abandons before the pickup.
        std::array<std::uint16_t, data::kHouseWareSlots> reservedIn{};
        // The woodcutter's mode (P10), set by SetWoodcutterMode; read when its worker plans the next field
        // work. Other houses keep PlantAndFell.
        WoodcutterMode woodcutterMode = WoodcutterMode::PlantAndFell;

        friend bool operator==(const House&, const House&) = default;

        // Archive description (core/archive.hpp). Type, owner, tile locks, slots, stock, reservations,
        // worker, workAnimStart and order slots are checked by World.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.type);
            ar.value(self.owner);
            ar.value(self.x);
            ar.value(self.y);
            ar.value(self.damage);
            ar.check(self.damage >= 0);
            for (std::size_t slot = 0; slot < data::kHouseWareSlots; ++slot) {
                ar.value(self.wareIn[slot]);
                ar.value(self.wareOut[slot]);
                ar.value(self.reservedOut[slot]);
                ar.value(self.openDemand[slot]);
                ar.value(self.inTransitDemand[slot]);
            }
            for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                ar.value(self.stock[ware]);
                ar.value(self.reserved[ware]);
            }
            EntityId<Unit>::visit(ar, self.worker);
            ar.value(self.workState);
            ar.check(self.workState <= HouseWorkState::Work);
            ar.value(self.workAnimStart);
            ar.value(self.unstaffedTicks);
            ar.check(self.unstaffedTicks <= kHouseUnstaffedTicks);
            ar.value(self.exhausted);
            ar.check(self.exhausted <= HouseExhaustion::CannotCatch);
            ar.value(self.buildState);
            ar.check(self.buildState <= BuildState::Done);
            ar.value(self.progress);
            ar.check(self.progress >= 0);
            ar.value(self.entranceHadRoad);
            ar.value(self.repair);
            for (auto& pieces : self.order) {
                ar.value(pieces);
                ar.check(pieces <= kMaxWareOrder);
            }
            ar.value(self.lastOrderProduced);
            ar.check(self.lastOrderProduced <= data::kHouseWareSlots);
            ar.value(self.orderCompletedShown);
            for (auto& age : self.beastAge) {
                ar.value(age);
                ar.check(age <= 3);
            }
            for (auto& trainee : self.schoolQueue) {
                ar.value(trainee);
            }
            ar.value(self.trainingStart);
            auto recruitCount = static_cast<std::uint32_t>(self.recruits.size());
            ar.count(recruitCount, kMaxBarracksRecruits);
            if constexpr (Ar::kLoading) {
                self.recruits.resize(recruitCount);
            }
            for (auto& recruit : self.recruits) {
                EntityId<Unit>::visit(ar, recruit);
            }
            bool hasRallyPoint = self.rallyPoint.has_value();
            TilePos rallyPoint = self.rallyPoint.value_or(TilePos{});
            ar.value(hasRallyPoint);
            ar.value(rallyPoint.x);
            ar.value(rallyPoint.y);
            ar.check(hasRallyPoint || rallyPoint == TilePos{});
            if constexpr (Ar::kLoading) {
                self.rallyPoint = hasRallyPoint ? std::optional{rallyPoint} : std::nullopt;
            }
            for (auto& eater : self.eaters) {
                EntityId<Unit>::visit(ar, eater.unit);
                ar.value(eater.mealStart);
                ar.value(eater.ware);
                ar.check(!eater.unit.empty() || (eater.mealStart == 0 && eater.ware == 0));
            }
            ar.value(self.marketFrom);
            ar.value(self.marketTo);
            ar.check((self.marketFrom < kWareCount || self.marketFrom == kNoWare) &&
                     (self.marketTo < kWareCount || self.marketTo == kNoWare) &&
                     (self.marketFrom != self.marketTo || self.marketFrom == kNoWare));
            ar.value(self.marketAmount);
            ar.check(self.marketAmount <= kMaxMarketAmount &&
                     (self.marketAmount == 0 || (self.marketFrom != kNoWare && self.marketTo != kNoWare)));
            for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                ar.value(self.marketOut[ware]);
                ar.value(self.marketOutReserved[ware]);
                ar.check(self.marketOutReserved[ware] <= self.marketOut[ware]);
            }
            ar.value(self.marketInFlight);
            ar.value(self.deliveryMode);
            ar.value(self.pendingMode);
            ar.value(self.modeAt);
            ar.check(self.deliveryMode <= DeliveryMode::TakeOut &&
                     self.pendingMode <= DeliveryMode::TakeOut &&
                     (self.modeAt != 0 || self.pendingMode == self.deliveryMode));
            for (auto& refused : self.notAccept) {
                ar.value(refused);
            }
            ar.value(self.notAcceptRecruit);
            for (std::size_t slot = 0; slot < data::kHouseWareSlots; ++slot) {
                ar.value(self.reservedIn[slot]);
            }
            ar.value(self.closedForWorker);
            for (auto& kept : self.notTakeOut) {
                ar.value(kept);
            }
            ar.value(self.woodcutterMode);
            ar.check(self.woodcutterMode <= WoodcutterMode::PlantOnly);
        }
    };

}
