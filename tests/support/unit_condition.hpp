#pragma once

#include <cstdint>

// A condition far above what any hand-built test world burns through: units.json decays 1 point per 10 ticks
// (economy-g4-people.md C1) and a unit at 0 starves, so units that are not about hunger start at the maximum.
inline constexpr std::int32_t kFedCondition = 2700;
