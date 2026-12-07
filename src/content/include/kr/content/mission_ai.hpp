#pragma once

#include <kr/content/original_map.hpp>
#include <kr/data/ai_setup.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/sim/terrain.hpp>

#include <span>

namespace kr::content {

    // The classic AI settings of a mission script (ADR-0030 "Mission data",
    // docs/research/kam-remake/ai-mission-settings.md Q1): SET_AI_PLAYER, SET_AI_START_POSITION,
    // SET_AI_CHARACTER (TROUP_PARAM, EQUIP_RATE*, MAX_SOLDIER), SET_AI_ARMY_TYPE, SET_AI_NO_BUILD,
    // SET_AI_DEFENSE and the attacks, per hand in SET_CURR_PLAYER order. A hand's entry is
    // engaged when SET_AI_PLAYER names it; the settings of other hands are dropped. Tiles are checked
    // against `terrain` like SET_GROUP's; a value Remake would read out of its range skips the command.
    [[nodiscard]] MissionAiSetups readAiSetups(std::span<const data::MissionCommand> commands,
                                               const sim::Terrain& terrain);

}
