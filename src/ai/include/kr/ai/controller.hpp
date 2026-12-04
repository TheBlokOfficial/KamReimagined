#pragma once

#include <kr/ai/command_sink.hpp>
#include <kr/sim/player_view.hpp>

#include <cstdint>
#include <memory>

namespace kr::ai {

    // A computer player of one hand (ADR-0030). It reads only through the hand's PlayerView and acts only
    // through its CommandSink; it never sees a World.
    class Controller {
    public:
        virtual ~Controller() = default;

        // After every tick, and once before the first tick of a new match (content::startCommandLoop).
        virtual void update(const sim::PlayerView& view, CommandSink& sink) = 0;
    };

    // The controller that plays `hand`.
    struct Assignment {
        std::uint8_t hand = 0;
        std::unique_ptr<Controller> controller;
    };

}
