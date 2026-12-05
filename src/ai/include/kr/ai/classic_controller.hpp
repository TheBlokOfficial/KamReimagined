#pragma once

#include <kr/ai/controller.hpp>
#include <kr/data/ai_setup.hpp>
#include <kr/data/ai_tactics.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>

#include <cstdint>
#include <vector>

namespace kr::ai {

    // Controller::kind of ClassicController in saves; never reused for another kind.
    inline constexpr std::uint32_t kClassicControllerKind = 1;

    // The classic AI thinks every 27 ticks, staggered by hand (docs/design/enemy-ai.md "Cycle").
    inline constexpr std::uint32_t kClassicCycleTicks = 27;

    [[nodiscard]] constexpr bool isClassicCycleTick(std::uint32_t tick, std::uint8_t hand) noexcept {
        return (tick + hand) % kClassicCycleTicks == 0;
    }

    // ADR-0030 "Distances": a tile is within a defence position's radius when its diagonal distance x 100 is
    // at most radius x 100 (KaM Remake GetLengthDiag > Radius is outside).
    [[nodiscard]] constexpr bool isWithinDefenceRadius(const data::AiDefencePosition& position,
                                                       sim::TilePos tile) noexcept {
        return sim::diagLength100({position.x, position.y}, tile) <= std::int32_t{position.radius} * 100;
    }

    // The campaign computer player of one hand (ADR-0030), made from the hand's mission AiSetup. The cycle
    // phase comes from the view's tick count, so a loaded match resumes in phase without saving it. The
    // tactics are rules data, not saved with the controller: the save's rules fingerprint covers them.
    class ClassicController final : public Controller {
    public:
        ClassicController(data::AiSetup setup, data::AiTactics tactics);

        void update(const sim::PlayerView& view, CommandSink& sink) override;

        [[nodiscard]] std::uint32_t kind() const noexcept override;
        [[nodiscard]] std::uint32_t setupVersion() const noexcept override;
        [[nodiscard]] std::vector<std::byte> saveSetup() const override;
        [[nodiscard]] std::uint32_t stateVersion() const noexcept override;
        [[nodiscard]] std::vector<std::byte> saveState() const override;
        [[nodiscard]] bool restoreState(std::uint32_t version, std::span<const std::byte> bytes) override;

        [[nodiscard]] const data::AiSetup& setup() const noexcept { return m_setup; }
        [[nodiscard]] const data::AiTactics& tactics() const noexcept { return m_tactics; }
        // The group holding each defence position, by setup().defence index; empty for a free one.
        [[nodiscard]] const std::vector<sim::EntityId<sim::Group>>& positionGroups() const noexcept {
            return m_positionGroups;
        }

    private:
        // ADR-0030 S1b, in KaM Remake's order: frees the positions of dead groups and walks an idle holder
        // back to its position; an empty position takes the group of the next later position of its type
        // (re-sort); then every idle group without a position takes the closest one of its type it can walk
        // to (ties by list order) that is empty, or, for a 1-man group, held below its TROUP_PARAM size.
        // S2c: a responding position is left to the leash and taken by no other group; a holder fighting
        // on its own, or attacking with its leader outside the radius, is released.
        void fillDefencePositions(const sim::PlayerView& view, CommandSink& sink);
        // ADR-0030 S2b, every tick on the last tick's attacks on the hand's units: the victim's group turns
        // on a warrior attacker it can reach, and every position holder idle to AI with the attacker within
        // its position's radius of where the holder stands attacks it too. One order per group per pass,
        // listed in `ordered`; a holder ordered marks its position responding. True when there were attacks.
        bool respondToAttacks(const sim::PlayerView& view, CommandSink& sink,
                              std::vector<sim::EntityId<sim::Group>>& ordered);
        // ADR-0030 S2c T2: a responding holder farther than its position's radius + leashBeyondRadius, or
        // whose target is, walks back to its position; back inside the radius and done fighting, it holds
        // again. Groups in `ordered` are skipped: their attack is queued, not yet applied.
        void leashResponders(const sim::PlayerView& view, CommandSink& sink,
                             const std::vector<sim::EntityId<sim::Group>>& ordered);

        data::AiSetup m_setup;
        data::AiTactics m_tactics;
        std::vector<sim::EntityId<sim::Group>> m_positionGroups;
        // Per defence position: its holder answers an attack, so the position stays reserved for it.
        std::vector<bool> m_responding;
    };

    // Makes a ClassicController from its saved setup and the loaded rules' tactics; null for another kind or
    // an unreadable setup.
    [[nodiscard]] std::unique_ptr<Controller> makeController(std::uint32_t kind, std::uint32_t setupVersion,
                                                             std::span<const std::byte> setup,
                                                             const data::AiTactics& tactics);

    // makeController bound to `tactics`, for restoreController.
    [[nodiscard]] ControllerFactory classicControllerFactory(data::AiTactics tactics);

}
