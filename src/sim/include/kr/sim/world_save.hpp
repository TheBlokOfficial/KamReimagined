#pragma once

#include <kr/core/binary_stream.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::sim {

    class World;

    // The world save file (ADR-0002 point 10): BinaryWriter's header with these two values, then
    // World::visit through a SaveArchive, nothing after it.
    // "KRWS" in file order: the magic is written little-endian.
    inline constexpr std::uint32_t kWorldSaveMagic = 0x5357'524BU;
    // Bumped whenever the layout World::visit writes changes (worldSchemaFingerprint() differs); the version
    // test in tests/sim/world_save_test.cpp keeps the history.
    inline constexpr std::uint32_t kWorldSaveVersion = 72;

    // Precondition: no queued commands (World::hasPendingCommands() false). The queue is not saved, so a
    // caller ticks first or waits; debug builds assert it.
    [[nodiscard]] std::vector<std::byte> saveWorld(const World& world);

    // Loads what saveWorld() wrote into `world`, keeping its definitions (house types, unit definitions,
    // passability rules, tree rules, house economy, field stages, wares). No migration before the first
    // release: a version other than kWorldSaveVersion is UnsupportedVersion. Bytes after the world are
    // InvalidValue. A failed load leaves `world` unchanged.
    [[nodiscard]] core::ReadError loadWorld(std::span<const std::byte> bytes, World& world);

    // World::visit through a SchemaArchive: the save layout of `world`, without its values, plus every unit
    // action and task alternative and a pool with a freed slot, so those do not depend on what `world`
    // holds. Pass a world the simulation never ticked, with a house, a group and a unit in it.
    [[nodiscard]] std::uint64_t worldSchemaFingerprint(const World& world);

}
