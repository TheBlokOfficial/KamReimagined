#pragma once

#include <kr/ai/controller.hpp>
#include <kr/data/ai_setup.hpp>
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

    // The campaign computer player of one hand (ADR-0030), made from the hand's mission AiSetup. The cycle
    // phase comes from the view's tick count, so a loaded match resumes in phase without saving it.
    class ClassicController final : public Controller {
    public:
        explicit ClassicController(data::AiSetup setup);

        void update(const sim::PlayerView& view, CommandSink& sink) override;

        [[nodiscard]] std::uint32_t kind() const noexcept override;
        [[nodiscard]] std::uint32_t setupVersion() const noexcept override;
        [[nodiscard]] std::vector<std::byte> saveSetup() const override;
        [[nodiscard]] std::uint32_t stateVersion() const noexcept override;
        [[nodiscard]] std::vector<std::byte> saveState() const override;
        [[nodiscard]] bool restoreState(std::uint32_t version, std::span<const std::byte> bytes) override;

        [[nodiscard]] const data::AiSetup& setup() const noexcept { return m_setup; }
        // The group holding each defence position, by setup().defence index; empty for a free one.
        [[nodiscard]] const std::vector<sim::EntityId<sim::Group>>& positionGroups() const noexcept {
            return m_positionGroups;
        }

    private:
        // ADR-0030 S1a: frees the positions of dead groups, then sends every idle group without one to the
        // closest free position of its type it can walk to (ties by list order). S1b brings the fill rule.
        void fillDefencePositions(const sim::PlayerView& view, CommandSink& sink);

        data::AiSetup m_setup;
        std::vector<sim::EntityId<sim::Group>> m_positionGroups;
    };

    // Makes a ClassicController from its saved setup; null for another kind or an unreadable setup.
    [[nodiscard]] std::unique_ptr<Controller> makeController(std::uint32_t kind, std::uint32_t setupVersion,
                                                             std::span<const std::byte> setup);

}
