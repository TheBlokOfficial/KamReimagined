#pragma once

#include <kr/ai/command_sink.hpp>
#include <kr/sim/player_view.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace kr::ai {

    // A computer player of one hand (ADR-0030). It reads only through the hand's PlayerView and acts only
    // through its CommandSink; it never sees a World.
    class Controller {
    public:
        virtual ~Controller() = default;

        // After every tick, and once before the first tick of a new match (content::startCommandLoop).
        virtual void update(const sim::PlayerView& view, CommandSink& sink) = 0;

        // Its save (ADR-0030 "State"), outside the world and its hash. The assignment part, kind() and the
        // setup it was made from, stays stable across versions; the state part is the rest, under
        // stateVersion().
        [[nodiscard]] virtual std::uint32_t kind() const noexcept = 0;
        [[nodiscard]] virtual std::uint32_t setupVersion() const noexcept = 0;
        [[nodiscard]] virtual std::vector<std::byte> saveSetup() const = 0;
        [[nodiscard]] virtual std::uint32_t stateVersion() const noexcept = 0;
        [[nodiscard]] virtual std::vector<std::byte> saveState() const = 0;

        // Takes the saveState() bytes of `version` on a controller fresh from its setup. False when it
        // cannot read them; the caller then discards it, so a refusal may leave it half restored.
        [[nodiscard]] virtual bool restoreState(std::uint32_t version, std::span<const std::byte> bytes) = 0;
    };

    // Makes a fresh controller of `kind` from its saved setup; null for a kind or setup it does not know.
    using ControllerFactory = std::function<std::unique_ptr<Controller>(
        std::uint32_t kind, std::uint32_t setupVersion, std::span<const std::byte> setup)>;

    // A saved controller made again: from its setup by `factory`, then given its state when the state is
    // of the same kind and the controller takes it, otherwise left fresh (ADR-0030 "State"). Null when
    // `factory` is empty or makes none.
    [[nodiscard]] std::unique_ptr<Controller>
    restoreController(const ControllerFactory& factory, std::uint32_t kind, std::uint32_t setupVersion,
                      std::span<const std::byte> setup, std::uint32_t stateKind, std::uint32_t stateVersion,
                      std::span<const std::byte> state);

    // The controller that plays `hand`.
    struct Assignment {
        std::uint8_t hand = 0;
        std::unique_ptr<Controller> controller;
    };

}
