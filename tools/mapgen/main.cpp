// Generates maps without the game: the map and a top-down terrain picture per seed, and with --sheet one
// picture of all the seeds side by side. Built to judge the generator by eye.

#include <kr/content/kr_map.hpp>
#include <kr/mapgen/generate.hpp>
#include <kr/sim/build_query.hpp>

#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace kr;

namespace {

    struct Color {
        int r = 0;
        int g = 0;
        int b = 0;
    };

    struct Image {
        int width = 0;
        int height = 0;
        std::vector<unsigned char> pixels;

        Image(int w, int h) : width(w), height(h), pixels(static_cast<std::size_t>(w * h * 3), 30) {}

        void set(int x, int y, Color color) {
            if (x < 0 || y < 0 || x >= width || y >= height) {
                return;
            }
            const auto i = static_cast<std::size_t>((y * width + x) * 3);
            pixels[i] = static_cast<unsigned char>(std::clamp(color.r, 0, 255));
            pixels[i + 1] = static_cast<unsigned char>(std::clamp(color.g, 0, 255));
            pixels[i + 2] = static_cast<unsigned char>(std::clamp(color.b, 0, 255));
        }
        void fill(int x, int y, int w, int h, Color color) {
            for (int dy = 0; dy < h; ++dy) {
                for (int dx = 0; dx < w; ++dx) {
                    set(x + dx, y + dy, color);
                }
            }
        }
        void disc(int cx, int cy, int radius, Color color) {
            for (int y = -radius; y <= radius; ++y) {
                for (int x = -radius; x <= radius; ++x) {
                    if (x * x + y * y <= radius * radius) {
                        set(cx + x, cy + y, color);
                    }
                }
            }
        }
        // Digits in a 3 by 5 font, `scale` pixels per dot.
        void number(int x, int y, const std::string& digits, int scale) {
            static constexpr std::array<int, 10> kGlyphs{075557, 026227, 071747, 071717, 055711,
                                                         074717, 074757, 071111, 075757, 075717};
            for (const char c : digits) {
                if (c >= '0' && c <= '9') {
                    for (int row = 0; row < 5; ++row) {
                        for (int column = 0; column < 3; ++column) {
                            const int bit = (4 - row) * 3 + (2 - column);
                            if ((kGlyphs[static_cast<std::size_t>(c - '0')] >> bit) & 1) {
                                fill(x + column * scale, y + row * scale, scale, scale, {255, 255, 255});
                            }
                        }
                    }
                }
                x += 4 * scale;
            }
        }
        bool save(const fs::path& path) const {
            return stbi_write_png(path.string().c_str(), width, height, 3, pixels.data(), width * 3) != 0;
        }
    };

    constexpr std::array<Color, 12> kPlayers{{{230, 30, 30},
                                              {40, 90, 250},
                                              {250, 230, 40},
                                              {240, 60, 220},
                                              {255, 140, 0},
                                              {0, 220, 220},
                                              {255, 255, 255},
                                              {20, 20, 20},
                                              {150, 0, 0},
                                              {0, 0, 150},
                                              {150, 110, 250},
                                              {120, 255, 120}}};

    constexpr int kScale = 3; // picture pixels per tile

    Color kindColor(sim::TerrainKind kind) {
        using sim::TerrainKind;
        switch (kind) {
        case TerrainKind::Water:
            return {52, 96, 156};
        case TerrainKind::CoastSand:
            return {190, 172, 118};
        case TerrainKind::GrassDirt:
            return {116, 124, 58};
        case TerrainKind::Dirt:
            return {136, 110, 68};
        case TerrainKind::Stone:
            return {128, 128, 124};
        case TerrainKind::IronMount:
        case TerrainKind::GoldMount:
            return {112, 90, 72};
        case TerrainKind::Iron:
            return {128, 92, 76};
        case TerrainKind::Gold:
            return {142, 112, 66};
        case TerrainKind::Coal:
            return {60, 56, 52};
        default:
            return {84, 128, 52};
        }
    }

    Image terrainPicture(const content::MapDocument& document) {
        const sim::Terrain& terrain = document.map.terrain;
        const int size = terrain.width();
        Image image(size * kScale, size * kScale);
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                Color color;
                for (int corner = 0; corner < 4; ++corner) {
                    const Color c = kindColor(terrain.kindAt(x + corner % 2, y + corner / 2));
                    color.r += c.r / 4;
                    color.g += c.g / 4;
                    color.b += c.b / 4;
                }
                // Lit from the north west, and lighter the higher it lies, so that both the slopes and the
                // broad landforms show.
                const int slope = terrain.heightAt(x, y) + terrain.heightAt(x, y + 1) -
                                  terrain.heightAt(x + 1, y) - terrain.heightAt(x + 1, y + 1) +
                                  2 * (terrain.heightAt(x, y) - terrain.heightAt(x + 1, y + 1));
                const int level = (terrain.heightAt(x, y) - sim::scaleMapHeight(32)) * 7 / 10;
                const bool water = terrain.kindAt(x, y) == sim::TerrainKind::Water;
                const int shade = water ? 0 : std::clamp(slope * 3 / 2, -60, 60) + std::clamp(level, -45, 55);
                color = {color.r + shade, color.g + shade, color.b + shade};
                if (const auto deposit = sim::decodeDeposit(terrain.depositAt(x, y))) {
                    switch (deposit->resource) {
                    case data::DepositResource::Stone:
                        color = {200, 200, 196};
                        break;
                    case data::DepositResource::Coal:
                        color = {24, 24, 24};
                        break;
                    case data::DepositResource::Iron:
                        color = {186, 74, 48};
                        break;
                    case data::DepositResource::Gold:
                        color = {236, 196, 40};
                        break;
                    }
                }
                image.fill(x * kScale, y * kScale, kScale, kScale, color);
                if (terrain.objectAt(x, y) != sim::Terrain::kNoObject) {
                    image.disc(x * kScale + 1, y * kScale + 1, 2, {20, 62, 20});
                }
            }
        }
        for (std::size_t p = 0; p < document.meta.locations.size(); ++p) {
            if (const auto& start = document.map.centerScreens[p]) {
                image.disc(start->x * kScale, start->y * kScale, 9, {0, 0, 0});
                image.disc(start->x * kScale, start->y * kScale, 8, {255, 255, 255});
                image.disc(start->x * kScale, start->y * kScale, 6, kPlayers[p % kPlayers.size()]);
            }
        }
        return image;
    }

    void tintCalm(Image& image, const std::vector<std::uint8_t>& calm, int size) {
        for (int y = 0; y < image.height; ++y) {
            for (int x = 0; x < image.width; ++x) {
                const std::uint8_t owner = calm[static_cast<std::size_t>(y / kScale * size + x / kScale)];
                if (owner == 0) {
                    continue;
                }
                const auto i = static_cast<std::size_t>((y * image.width + x) * 3);
                const Color player = kPlayers[static_cast<std::size_t>(owner - 1) % kPlayers.size()];
                image.set(x, y,
                          {(image.pixels[i] + player.r) / 2, (image.pixels[i + 1] + player.g) / 2,
                           (image.pixels[i + 2] + player.b) / 2});
            }
        }
    }

    // The share of calm tiles and of the others whose slope allows a house.
    void printHouseShares(const content::MapDocument& document, const std::vector<std::uint8_t>& calm) {
        const sim::Terrain& terrain = document.map.terrain;
        std::array<int, 2> tiles{};
        std::array<int, 2> passing{};
        for (int y = 0; y < terrain.height(); ++y) {
            for (int x = 0; x < terrain.width(); ++x) {
                const auto part =
                    static_cast<std::size_t>(calm[static_cast<std::size_t>(y * terrain.width() + x)] == 0);
                ++tiles[part];
                passing[part] +=
                    sim::heightAllowsHouse({terrain.heightAt(x, y), terrain.heightAt(x + 1, y),
                                            terrain.heightAt(x + 1, y + 1), terrain.heightAt(x, y + 1)},
                                           sim::HeightScale::Terrain);
            }
        }
        std::printf("house rule: %.1f%% of calm tiles, %.1f%% of the others\n",
                    100.0 * passing[0] / std::max(tiles[0], 1), 100.0 * passing[1] / std::max(tiles[1], 1));
    }

    // Pastes `source` into `sheet`, scaled to fit a square of `cell` pixels at (x, y).
    void paste(Image& sheet, const Image& source, int x, int y, int cell) {
        for (int dy = 0; dy < cell; ++dy) {
            for (int dx = 0; dx < cell; ++dx) {
                const int sx = dx * source.width / cell;
                const int sy = dy * source.height / cell;
                const auto i = static_cast<std::size_t>((sy * source.width + sx) * 3);
                sheet.set(x + dx, y + dy, {source.pixels[i], source.pixels[i + 1], source.pixels[i + 2]});
            }
        }
    }

    int usage() {
        std::fprintf(stderr, "usage: mapgen [--seed a[..b]] [--players n] [--teams t] [--size s] [--sheet] "
                             "[--calm] [--without <element>]... [--out <dir>] [--data <dir>]\n");
        return 2;
    }

    int run(int argc, char** argv) {
        fs::path dataDir = KR_GAME_DATA_DIR;
        fs::path out = "mapgen-out";
        mapgen::GeneratorSettings settings;
        std::uint64_t last = 0;
        bool sheet = false;
        bool calm = false;
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            const char* value = i + 1 < argc ? argv[i + 1] : nullptr;
            if (arg == "--sheet") {
                sheet = true;
                continue;
            }
            if (arg == "--calm") {
                calm = true;
                continue;
            }
            if (value == nullptr) {
                return usage();
            }
            ++i;
            if (arg == "--seed") {
                settings.seed = std::strtoull(value, nullptr, 10);
                const std::string text = value;
                const std::size_t dots = text.find("..");
                last = dots == std::string::npos ? 0 : std::strtoull(value + dots + 2, nullptr, 10);
            } else if (arg == "--players") {
                settings.players = std::atoi(value);
            } else if (arg == "--teams") {
                settings.teams = std::atoi(value);
            } else if (arg == "--size") {
                settings.size = std::atoi(value);
            } else if (arg == "--without") {
                settings.without.emplace_back(value);
            } else if (arg == "--out") {
                out = value;
            } else if (arg == "--data") {
                dataDir = value;
            } else {
                return usage();
            }
        }

        const auto sim = content::loadSimData(dataDir, dataDir / "packs");
        if (!sim.ok()) {
            std::fprintf(stderr, "%s\n", sim.error.c_str());
            return 1;
        }
        const auto imported = content::loadImportData(dataDir, dataDir / "packs", *sim.data);
        if (!imported.ok()) {
            std::fprintf(stderr, "%s\n", imported.error.c_str());
            return 1;
        }
        const auto numbers = mapgen::loadGeneratorNumbers(dataDir);
        if (!numbers.ok()) {
            std::fprintf(stderr, "%s\n", numbers.error.c_str());
            return 1;
        }
        const mapgen::GeneratorRules rules{
            .sim = *sim.data, .import = *imported.data, .numbers = numbers.numbers};
        const content::KrMapRules mapRules{.tiles = imported.data->tileDefinitions,
                                           .houses = sim.data->houseTypes,
                                           .units = sim.data->unitDefinitions.types,
                                           .wares = sim.data->wares,
                                           .fieldStages = sim.data->fieldStages,
                                           .playerColors = imported.data->playerColors};
        fs::create_directories(out);

        constexpr int kColumns = 5;
        constexpr int kCell = 400;
        constexpr int kLabel = 24;
        const std::uint64_t first = settings.seed;
        const std::uint64_t count = std::max(last, first) - first + 1;
        const int rows = static_cast<int>((count + kColumns - 1) / kColumns);
        Image contact(sheet ? kColumns * (kCell + 6) : 0, sheet ? rows * (kCell + kLabel) : 0);
        int status = 0;
        for (std::uint64_t i = 0; i < count; ++i) {
            settings.seed = first + i;
            const auto before = std::chrono::steady_clock::now();
            const mapgen::GenerateResult result = mapgen::generate(settings, rules);
            const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - before;
            std::printf("seed %llu, players %d, teams %d, size %d: %s in %.0f ms\n",
                        static_cast<unsigned long long>(settings.seed), settings.players, settings.teams,
                        result.report.size, result.accepted ? "accepted" : "failed", took.count());
            for (const std::string& failure : result.report.failures) {
                std::printf("failed: %s\n", failure.c_str());
            }
            status = result.accepted ? status : 1;
            if (!result.map) {
                continue;
            }
            const std::string name = "seed-" + std::to_string(settings.seed) + "-p" +
                                     std::to_string(settings.players) + "t" + std::to_string(settings.teams) +
                                     "-" + std::to_string(result.report.size);
            for (const content::MapIssue& issue :
                 content::writeKrMap(out / name, name, *result.map, mapRules)) {
                std::fprintf(stderr, "%s: %s\n", issue.where.c_str(), issue.message.c_str());
                status = 1;
            }
            for (std::size_t p = 0; p < result.map->meta.locations.size(); ++p) {
                if (const auto& start = result.map->map.centerScreens[p]) {
                    std::printf("start %zu: %d,%d\n", p + 1, start->x, start->y);
                }
            }
            printHouseShares(*result.map, result.calm);
            Image terrain = terrainPicture(*result.map);
            if (calm) {
                tintCalm(terrain, result.calm, result.report.size);
            }
            if (!terrain.save(out / (name + "-terrain.png"))) {
                std::fprintf(stderr, "cannot write %s-terrain.png\n", name.c_str());
                status = 1;
            }
            if (sheet) {
                const int x = static_cast<int>(i % kColumns) * (kCell + 6);
                const int y = static_cast<int>(i / kColumns) * (kCell + kLabel);
                contact.number(x + 4, y + 4, std::to_string(settings.seed), 3);
                paste(contact, terrain, x, y + 22, kCell);
            }
        }
        if (sheet && !contact.save(out / "sheet-terrain.png")) {
            std::fprintf(stderr, "cannot write sheet-terrain.png\n");
            status = 1;
        }
        return status;
    }

}

int main(int argc, char** argv) {
    return run(argc, argv);
}
