#include <kr/data/deflate.hpp>
#include <kr/host/map_receiver.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

using namespace kr;

namespace {

    namespace fs = std::filesystem;
    using Chunk = host::MapReceiver::Chunk;

    // A bundle of a .map and a .dat, three bytes each, which no map reader accepts.
    std::vector<std::byte> bundleBytes() {
        std::vector<std::byte> raw{std::byte{2}};
        for (const auto kind : {content::MapFileKind::Map, content::MapFileKind::Dat}) {
            raw.push_back(static_cast<std::byte>(kind));
            raw.insert(raw.end(), 3, std::byte{0}); // no language
            raw.insert(raw.end(), {std::byte{3}, std::byte{0}, std::byte{0}, std::byte{0}});
            raw.insert(raw.end(), 3, std::byte{'x'});
        }
        return raw;
    }

}

TEST_CASE("The map receiver refuses oversize, out-of-order and wrong-hash input", "[host][lobby]") {
    const data::HouseTypeTable houses{};
    const data::UnitTypeTable units{};
    const data::WareTable wares{};
    const data::FieldStages fields{};
    const content::KrMapRules rules{.tiles = {},
                                    .houses = houses,
                                    .units = units,
                                    .wares = wares,
                                    .fieldStages = fields,
                                    .playerColors = {}};
    const fs::path dir = fs::temp_directory_path() / "kr_map_receiver_test";
    fs::remove_all(dir);

    const std::vector<std::byte> raw = bundleBytes();
    const std::vector<std::byte> packed = data::deflate(raw);
    const net::MapOffer offer{.transferId = 5,
                              .mapHash = 1,
                              .packedBytes = static_cast<std::uint32_t>(packed.size()),
                              .rawBytes = static_cast<std::uint32_t>(raw.size())};
    host::MapReceiver receiver;

    net::MapOffer huge = offer;
    huge.packedBytes = static_cast<std::uint32_t>(net::kMaxMapPackedBytes) + 1;
    CHECK_FALSE(receiver.start(huge));
    huge = offer;
    huge.rawBytes = static_cast<std::uint32_t>(net::kMaxMapRawBytes) + 1;
    CHECK_FALSE(receiver.start(huge));
    CHECK(receiver.transferId() == 0);

    REQUIRE(receiver.start(offer));
    CHECK(receiver.take({.transferId = 4, .offset = 0, .bytes = packed}) == Chunk::Ignored);
    CHECK(receiver.take({.transferId = 5, .offset = 1, .bytes = {std::byte{0}}}) == Chunk::Refused);
    CHECK(receiver.take({.transferId = 5, .offset = 0, .bytes = packed}) == Chunk::Ignored); // dropped

    REQUIRE(receiver.start(offer));
    std::vector<std::byte> longer = packed;
    longer.push_back(std::byte{0});
    CHECK(receiver.take({.transferId = 5, .offset = 0, .bytes = longer}) == Chunk::Refused);

    const auto install = [&](const net::MapOffer& asked) {
        REQUIRE(receiver.start(asked));
        REQUIRE(receiver.take({.transferId = 5, .offset = 0, .bytes = packed}) == Chunk::Complete);
        return receiver.install(dir, "Duel", rules).error;
    };
    CHECK(install(offer) == content::MapInstallError::HashMismatch);
    net::MapOffer small = offer;
    small.rawBytes -= 1; // inflates past what was offered
    CHECK(install(small) == content::MapInstallError::BadMap);
    CHECK_FALSE(fs::exists(dir / content::downloadedMapName("Duel", offer.mapHash)));
    CHECK_FALSE(fs::exists(dir / ".incoming"));
    fs::remove_all(dir);
}
