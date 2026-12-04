#include "ai_controllers.hpp"

#include <kr/sim/world.hpp>

#include <memory>
#include <utility>

namespace kr::game {

    content::CommandSource controllerSource(std::vector<ai::Assignment> controllers) {
        if (controllers.empty()) {
            return {};
        }
        // CommandSource is copyable and the controllers are not: the copies share them.
        auto shared = std::make_shared<std::vector<ai::Assignment>>(std::move(controllers));
        return [shared](sim::World& world) {
            for (ai::Assignment& assignment : *shared) {
                const sim::PlayerView view(world, assignment.hand);
                ai::CommandSink sink(assignment.hand, [&world](const sim::IssuedCommand& issued) {
                    world.enqueue(issued.hand, issued.command);
                });
                assignment.controller->update(view, sink);
            }
        };
    }

}
