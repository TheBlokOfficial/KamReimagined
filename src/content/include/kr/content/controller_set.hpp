#pragma once

#include <kr/ai/controller.hpp>
#include <kr/content/command_loop.hpp>
#include <kr/content/original_map.hpp>
#include <kr/content/save_file.hpp>
#include <kr/data/ai_tactics.hpp>

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace kr::content {

    // The AI controllers of a match, shared by the command source that runs them and the saves that store
    // them.
    using ControllerSet = std::shared_ptr<std::vector<ai::Assignment>>;

    // The command source that runs `controllers` in order, each with its hand's PlayerView and a sink that
    // enqueues as that hand (ADR-0030): the adapter between this module's loop, which hands out the World,
    // and `ai`, which must not see it. Empty for none. Shared by the game and the scenario tests.
    [[nodiscard]] CommandSource controllerSource(ControllerSet controllers);

    // A new match's controllers: a ClassicController with `tactics` for each hand with an AI setup, by hand
    // order.
    [[nodiscard]] std::vector<ai::Assignment> makeControllers(const MissionAiSetups& setups,
                                                              const data::AiTactics& tactics);

    // The save container's parts of `controllers` as they are now (ADR-0030 "State").
    [[nodiscard]] std::vector<SavedController>
    saveControllers(const std::vector<ai::Assignment>& controllers);

    // The controllers of a loaded save, made by `factory`, for the loaded `world`. Empty when a part's kind or
    // setup cannot be rebuilt, a hand repeats or a part is on a hand `world` does not give to the AI: a save
    // always restores who plays (ADR-0030), so such a save does not load. A part's state of an unknown kind
    // or version still starts that controller fresh.
    [[nodiscard]] std::optional<std::vector<ai::Assignment>>
    restoreControllers(std::span<const SavedController> saved, const ai::ControllerFactory& factory,
                       const sim::World& world);

}
