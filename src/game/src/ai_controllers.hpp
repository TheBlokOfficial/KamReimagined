#pragma once

#include <kr/ai/controller.hpp>
#include <kr/content/command_loop.hpp>
#include <kr/content/save_file.hpp>

#include <memory>
#include <span>
#include <vector>

namespace kr::game {

    // The AI controllers of a match, shared by the command source that runs them and the saves that store
    // them.
    using ControllerSet = std::shared_ptr<std::vector<ai::Assignment>>;

    // The command source that runs `controllers` in order, each with its hand's PlayerView and a sink that
    // enqueues as that hand (ADR-0030): the adapter between `content`'s loop, which hands out the World, and
    // `ai`, which must not see it. Empty for none.
    [[nodiscard]] content::CommandSource controllerSource(ControllerSet controllers);

    // The save container's parts of `controllers` as they are now (ADR-0030 "State").
    [[nodiscard]] std::vector<content::SavedController>
    saveControllers(const std::vector<ai::Assignment>& controllers);

    // The controllers of a loaded save, made by `factory`; a part whose kind it does not make is dropped.
    [[nodiscard]] std::vector<ai::Assignment>
    restoreControllers(std::span<const content::SavedController> saved, const ai::ControllerFactory& factory);

}
