#include <kr/ai/controller.hpp>

namespace kr::ai {

    std::unique_ptr<Controller> restoreController(const ControllerFactory& factory, std::uint32_t kind,
                                                  std::uint32_t setupVersion,
                                                  std::span<const std::byte> setup, std::uint32_t stateKind,
                                                  std::uint32_t stateVersion,
                                                  std::span<const std::byte> state) {
        if (!factory) {
            return nullptr;
        }
        std::unique_ptr<Controller> controller = factory(kind, setupVersion, setup);
        if (controller && stateKind == kind && !controller->restoreState(stateVersion, state)) {
            controller = factory(kind, setupVersion, setup); // the refused state may have half filled it
        }
        return controller;
    }

}
