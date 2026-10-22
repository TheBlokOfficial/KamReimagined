#include <kr/core/archive.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <utility>

namespace kr::sim {

    std::vector<std::byte> saveWorld(const World& world) {
        core::BinaryWriter writer;
        writer.writeHeader(kWorldSaveMagic, kWorldSaveVersion);
        core::SaveArchive archive(writer);
        World::visit(archive, world);
        return writer.takeBuffer();
    }

    core::ReadError loadWorld(std::span<const std::byte> bytes, World& world) {
        core::BinaryReader reader(bytes);
        // readHeader() accepts every version up to the given one; older ones have no loader yet.
        if (reader.readHeader(kWorldSaveMagic, kWorldSaveVersion) != kWorldSaveVersion) {
            reader.fail(core::ReadError::UnsupportedVersion);
            return reader.error();
        }
        // World::visit commits as soon as the world itself loads; trailing bytes are found only after that,
        // so it loads into a copy that keeps `world`'s definitions.
        World loaded = world;
        core::LoadArchive archive(reader);
        World::visit(archive, loaded);
        if (reader.ok() && reader.remaining() != 0) {
            reader.fail(core::ReadError::InvalidValue);
        }
        if (reader.ok()) {
            world = std::move(loaded);
        }
        return reader.error();
    }

    std::uint64_t worldSchemaFingerprint(const World& world) {
        core::StateHasher hasher;
        core::SchemaArchive archive(hasher);
        World::visit(archive, world);
        return archive.fingerprint();
    }

}
