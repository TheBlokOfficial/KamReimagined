#include <kr/ai/classic_controller.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

namespace kr::host {

    void runControllers(const ControllerSet& controllers, const sim::World& world,
                        const std::function<void(const sim::IssuedCommand&)>& deliver) {
        if (!controllers) {
            return;
        }
        for (ai::Assignment& assignment : *controllers) {
            const sim::PlayerView view(world, assignment.hand);
            ai::CommandSink sink(assignment.hand, deliver);
            assignment.controller->update(view, sink);
        }
    }

    content::CommandSource controllerSource(ControllerSet controllers) {
        if (!controllers || controllers->empty()) {
            return {};
        }
        // CommandSource is copyable and the controllers are not: the copies share them.
        return [controllers = std::move(controllers)](sim::World& world) {
            runControllers(controllers, world, [&world](const sim::IssuedCommand& issued) {
                world.enqueue(issued.hand, issued.command);
            });
        };
    }

    std::vector<ai::Assignment> makeControllers(const content::MissionAiSetups& setups,
                                                const data::AiTactics& tactics) {
        std::vector<ai::Assignment> controllers;
        for (std::size_t hand = 0; hand < setups.size(); ++hand) {
            if (setups[hand]) {
                controllers.push_back(
                    {.hand = static_cast<std::uint8_t>(hand),
                     .controller = std::make_unique<ai::ClassicController>(*setups[hand], tactics)});
            }
        }
        return controllers;
    }

    std::vector<content::SavedController> saveControllers(const std::vector<ai::Assignment>& controllers) {
        std::vector<content::SavedController> saved;
        saved.reserve(controllers.size());
        for (const ai::Assignment& assignment : controllers) {
            const ai::Controller& controller = *assignment.controller;
            saved.push_back({.assignment = {.hand = assignment.hand,
                                            .kind = controller.kind(),
                                            .setupVersion = controller.setupVersion(),
                                            .setup = controller.saveSetup()},
                             .state = {.kind = controller.kind(),
                                       .version = controller.stateVersion(),
                                       .bytes = controller.saveState()}});
        }
        return saved;
    }

    std::optional<std::vector<ai::Assignment>>
    restoreControllers(std::span<const content::SavedController> saved, const ai::ControllerFactory& factory,
                       const sim::World& world) {
        std::vector<ai::Assignment> controllers;
        std::uint32_t seen = 0;
        for (const content::SavedController& part : saved) {
            const std::uint8_t hand = part.assignment.hand;
            if (hand >= sim::kMaxPlayers || ((seen >> hand) & 1U) != 0 ||
                world.handController(hand) != sim::HandController::Ai) {
                return std::nullopt;
            }
            seen |= 1U << hand;
            std::unique_ptr<ai::Controller> controller = ai::restoreController(
                factory, part.assignment.kind, part.assignment.setupVersion, part.assignment.setup,
                part.state.kind, part.state.version, part.state.bytes);
            if (!controller) {
                return std::nullopt;
            }
            controllers.push_back({.hand = hand, .controller = std::move(controller)});
        }
        return controllers;
    }

}
