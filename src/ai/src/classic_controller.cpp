#include <kr/ai/classic_controller.hpp>

#include <utility>

namespace kr::ai {

    namespace {

        // Version 1 has no state yet: positions and their groups arrive with the fill rule (ADR-0030 S1a-3).
        constexpr std::uint32_t kStateVersion = 1;

    }

    ClassicController::ClassicController(data::AiSetup setup) : m_setup(std::move(setup)) {
    }

    void ClassicController::update(const sim::PlayerView& view, CommandSink& sink) {
        if (!isClassicCycleTick(view.tickCount(), sink.hand())) {
            return;
        }
        // The cycle issues no orders yet; S1a-3 fills the defence positions here.
    }

    std::uint32_t ClassicController::kind() const noexcept {
        return kClassicControllerKind;
    }

    std::uint32_t ClassicController::setupVersion() const noexcept {
        return data::kAiSetupVersion;
    }

    std::vector<std::byte> ClassicController::saveSetup() const {
        return data::saveAiSetup(m_setup);
    }

    std::uint32_t ClassicController::stateVersion() const noexcept {
        return kStateVersion;
    }

    std::vector<std::byte> ClassicController::saveState() const {
        return {};
    }

    bool ClassicController::restoreState(std::uint32_t version, std::span<const std::byte> bytes) {
        return version == kStateVersion && bytes.empty();
    }

    std::unique_ptr<Controller> makeController(std::uint32_t kind, std::uint32_t setupVersion,
                                               std::span<const std::byte> setup) {
        if (kind != kClassicControllerKind) {
            return nullptr;
        }
        std::optional<data::AiSetup> aiSetup = data::loadAiSetup(setupVersion, setup);
        if (!aiSetup) {
            return nullptr;
        }
        return std::make_unique<ClassicController>(std::move(*aiSetup));
    }

}
