#include "scenario_support.hpp"

#include <kr/ai/command_sink.hpp>
#include <kr/ai/controller.hpp>
#include <kr/content/command_loop.hpp>
#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace {

    using kr::content::CommandLogEntry;
    using kr::content::SavedController;

    constexpr std::uint32_t kKind = 1;

    // State a restore can lose without the world showing it: a counter and its own RNG choose which harmless
    // order (a mode switch of no house, refused by validation but logged) it issues and when.
    class CountingController final : public kr::ai::Controller {
    public:
        void update(const kr::sim::PlayerView& /*view*/, kr::ai::CommandSink& sink) override {
            ++m_count;
            m_rng = m_rng * 1'664'525U + 1'013'904'223U;
            if ((m_rng >> 28U) % 3U == 0) {
                if ((m_count & 1U) == 0) {
                    sink.issue(kr::sim::SetDeliveryMode{});
                } else {
                    sink.issue(kr::sim::SetWoodcutterMode{});
                }
            }
        }
        [[nodiscard]] std::uint32_t kind() const noexcept override { return kKind; }
        [[nodiscard]] std::uint32_t setupVersion() const noexcept override { return 0; }
        [[nodiscard]] std::vector<std::byte> saveSetup() const override { return {}; }
        [[nodiscard]] std::uint32_t stateVersion() const noexcept override { return 1; }
        [[nodiscard]] std::vector<std::byte> saveState() const override {
            kr::core::BinaryWriter writer;
            writer.writeU32(m_count);
            writer.writeU32(m_rng);
            return writer.takeBuffer();
        }
        [[nodiscard]] bool restoreState(std::uint32_t version, std::span<const std::byte> bytes) override {
            kr::core::BinaryReader reader(bytes);
            m_count = reader.readU32();
            m_rng = reader.readU32();
            return version == 1 && reader.ok() && reader.remaining() == 0;
        }

    private:
        std::uint32_t m_count = 0;
        std::uint32_t m_rng = 12'345;
    };

    using Controllers = std::shared_ptr<std::vector<kr::ai::Assignment>>;

    Controllers freshControllers() {
        auto controllers = std::make_shared<std::vector<kr::ai::Assignment>>();
        controllers->push_back({.hand = 0, .controller = std::make_unique<CountingController>()});
        return controllers;
    }

    // As the game's adapter: each controller with its hand's view and a sink enqueueing as that hand.
    kr::content::CommandSource source(const Controllers& controllers) {
        return [controllers](kr::sim::World& world) {
            for (kr::ai::Assignment& assignment : *controllers) {
                const kr::sim::PlayerView view(world, assignment.hand);
                kr::ai::CommandSink sink(assignment.hand, [&world](const kr::sim::IssuedCommand& issued) {
                    world.enqueue(issued.hand, issued.command);
                });
                assignment.controller->update(view, sink);
            }
        };
    }

    std::vector<SavedController> saveParts(const Controllers& controllers) {
        std::vector<SavedController> parts;
        for (const kr::ai::Assignment& assignment : *controllers) {
            const kr::ai::Controller& controller = *assignment.controller;
            parts.push_back({.assignment = {.hand = assignment.hand,
                                            .kind = controller.kind(),
                                            .setupVersion = controller.setupVersion(),
                                            .setup = controller.saveSetup()},
                             .state = {.kind = controller.kind(),
                                       .version = controller.stateVersion(),
                                       .bytes = controller.saveState()}});
        }
        return parts;
    }

    Controllers restoreParts(const std::vector<SavedController>& parts) {
        const kr::ai::ControllerFactory factory =
            [](std::uint32_t kind, std::uint32_t,
               std::span<const std::byte>) -> std::unique_ptr<kr::ai::Controller> {
            return kind == kKind ? std::make_unique<CountingController>() : nullptr;
        };
        auto controllers = std::make_shared<std::vector<kr::ai::Assignment>>();
        for (const SavedController& part : parts) {
            auto controller = kr::ai::restoreController(
                factory, part.assignment.kind, part.assignment.setupVersion, part.assignment.setup,
                part.state.kind, part.state.version, part.state.bytes);
            REQUIRE(controller != nullptr);
            controllers->push_back({.hand = part.assignment.hand, .controller = std::move(controller)});
        }
        return controllers;
    }

}

// ADR-0030 "State": the controller parts are outside the world hash, so only the commands of the resumed run
// show whether a restore kept the controller's state.
TEST_CASE("A resumed run's controllers issue what an uninterrupted run's do", "[content][save][ai]") {
    using namespace kr::content::testing;
    if (scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    constexpr std::uint32_t kSaveTick = 40;
    constexpr std::uint32_t kEnd = 100;

    kr::content::Scenario whole = loadTestScenario("build_road_work");
    std::vector<CommandLogEntry> wholeLog;
    {
        kr::content::ScenarioRun run(whole, source(freshControllers()), &wholeLog);
        run.start();
        run.advance(kEnd);
    }

    kr::content::Scenario first = loadTestScenario("build_road_work");
    const Controllers firstControllers = freshControllers();
    std::vector<CommandLogEntry> firstLog;
    kr::content::ScenarioRun firstRun(first, source(firstControllers), &firstLog);
    firstRun.start();
    firstRun.advance(kSaveTick);
    const std::vector<std::byte> saved = saveToMemory(first.world);
    const std::vector<SavedController> parts = saveParts(firstControllers);

    kr::content::Scenario resumed = loadTestScenario("build_road_work");
    loadFromMemory(saved, resumed);
    std::vector<CommandLogEntry> resumedLog;
    {
        kr::content::ScenarioRun run(resumed, source(restoreParts(parts)), &resumedLog); // no start(): loaded
        run.advance(kEnd - kSaveTick);
    }

    std::vector<CommandLogEntry> wholeTail;
    std::ranges::copy_if(wholeLog, std::back_inserter(wholeTail),
                         [](const CommandLogEntry& entry) { return entry.tick >= kSaveTick; });
    REQUIRE(wholeTail.size() > 3); // the controller really issues after the save
    CHECK(resumedLog == wholeTail);
    CHECK(stateHash(resumed.world) == stateHash(whole.world));
}
