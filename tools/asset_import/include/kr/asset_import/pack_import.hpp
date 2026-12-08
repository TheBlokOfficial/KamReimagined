#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::asset_import {

    // The runtime packs and their provenance manifest (docs/design/runtime-packs.md, ADR-0035).

    // Names the importer's input in the manifest; a change of input changes this, not the formats.
    inline constexpr std::string_view kImportInput = "KaM Remake r16397";

    enum class Provenance : std::uint8_t { Original, Remake, Ours };

    [[nodiscard]] std::string_view toString(Provenance provenance) noexcept;

    struct ProvenanceRange {
        std::uint32_t from = 0; // inclusive sprite ids
        std::uint32_t to = 0;
        Provenance provenance = Provenance::Remake;
    };

    // One row of assets_src/import/provenance.json: the default class of a source (a path relative to the
    // Remake install, or a folder ending in '/') and its id-range overrides.
    struct ProvenanceRule {
        std::string source;
        Provenance provenance = Provenance::Remake;
        std::vector<ProvenanceRange> ranges;
    };

    struct ProvenanceTableResult {
        std::vector<ProvenanceRule> rules;
        std::string error; // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Rejects a `format` other than 1, an unknown class, overlapping or inverted ranges, a repeated source
    // and an `original` without a `basis`.
    [[nodiscard]] ProvenanceTableResult parseProvenanceTable(std::string_view text);

    // One thing the importer emitted: a pack entry, or a copied file or folder. `ids` are the sprite ids
    // present in the entry, ascending; empty when the item has no ids.
    struct EmittedItem {
        std::string path;  // under packs/, forward slashes
        std::string entry; // empty for a copied file or folder
        std::string source;
        std::vector<std::uint32_t> ids;
    };

    struct ManifestRow {
        std::string path;
        std::string entry;
        std::optional<std::uint32_t> from;
        std::optional<std::uint32_t> to;
        std::string source;
        Provenance provenance = Provenance::Remake;
    };

    struct ManifestResult {
        std::vector<ManifestRow> rows; // sorted by path, entry, from
        std::string error;             // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Classifies every item by its source's rule; a range override wins over the source's default, and an
    // absent id splits a range row. An item without a rule, or a range that matches no present id, is an
    // error.
    [[nodiscard]] ManifestResult classifyItems(std::span<const ProvenanceRule> rules,
                                               std::span<const EmittedItem> items);

    // manifest.json text: {"format": 1, "input": kImportInput, "rows": [...]}.
    [[nodiscard]] std::string writeManifest(std::span<const ManifestRow> rows);

    // Builds every pack into `outDir` (the game's data/packs) from the Remake install `kamDir` and the
    // repository's `assetsSrc`, then the manifest. Same inputs, same bytes. Returns the error, empty on
    // success.
    [[nodiscard]] std::string importPacks(const std::filesystem::path& kamDir,
                                          const std::filesystem::path& assetsSrc,
                                          const std::filesystem::path& outDir);

}
