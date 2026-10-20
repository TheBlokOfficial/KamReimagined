#pragma once

#include <kr/core/archive.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Drives a state type's visit() through each archive.
namespace kr::sim::test {

    template <class T> std::vector<std::byte> saveState(const T& state) {
        core::BinaryWriter writer;
        core::SaveArchive archive(writer);
        T::visit(archive, state);
        return writer.takeBuffer();
    }

    template <class T> std::uint64_t hashOfState(const T& state) {
        core::StateHasher hasher;
        core::HashArchive archive(hasher);
        T::visit(archive, state);
        return hasher.value();
    }

    // Trailing bytes count as InvalidValue: a load must consume exactly what the save wrote.
    template <class T> core::ReadError loadState(std::span<const std::byte> bytes, T& state) {
        core::BinaryReader reader(bytes);
        core::LoadArchive archive(reader);
        T::visit(archive, state);
        if (reader.ok() && reader.remaining() != 0) {
            reader.fail(core::ReadError::InvalidValue);
        }
        return reader.error();
    }

}
