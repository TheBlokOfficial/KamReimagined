#pragma once

#include <kr/ai/controller.hpp>
#include <kr/content/command_loop.hpp>
#include <kr/content/original_map.hpp>
#include <kr/content/save_file.hpp>
#include <kr/data/ai_tactics.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/world.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace kr::host {

    // The AI controllers of a match, shared by whatever runs them and the saves that store them.
    using ControllerSet = std::shared_ptr<std::vector<ai::Assignment>>;

    // Runs `controllers` in order, each with its hand's PlayerView and a sink that passes every command,
    // stamped with that hand, to `deliver` (ADR-0030): the adapter between the world and `ai`, which must not
    // see it. Does nothing for an empty or null set.
    void runControllers(const ControllerSet& controllers, const sim::World& world,
                        const std::function<void(const sim::IssuedCommand&)>& deliver);

    // The command source that runs `controllers` and enqueues their commands straight into the world, the
    // path without a host (scenario runs and tests). Empty for none.
    [[nodiscard]] content::CommandSource controllerSource(ControllerSet controllers);

    // A new match's controllers: a ClassicController with `tactics` for each hand with an AI setup, by hand
    // order.
    [[nodiscard]] std::vector<ai::Assignment> makeControllers(const content::MissionAiSetups& setups,
                                                              const data::AiTactics& tactics);

    // The save container's parts of `controllers` as they are now (ADR-0030 "State").
    [[nodiscard]] std::vector<content::SavedController>
    saveControllers(const std::vector<ai::Assignment>& controllers);

    // The controllers of a loaded save, made by `factory`, for the loaded `world`. Empty when a part's kind
    // or setup cannot be rebuilt, a hand repeats or a part is on a hand `world` does not give to the AI: a
    // save always restores who plays (ADR-0030), so such a save does not load. A part's state of an unknown
    // kind or version still starts that controller fresh.
    [[nodiscard]] std::optional<std::vector<ai::Assignment>>
    restoreControllers(std::span<const content::SavedController> saved, const ai::ControllerFactory& factory,
                       const sim::World& world);

}
