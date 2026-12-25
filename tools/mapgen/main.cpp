// Generates maps without the game: the map, a report, a plan picture, a terrain picture and the composition
// sketch beside the terrain per seed, or contact sheets of 20 maps. With --plan it draws one SVG sheet of
// the pencil plans of the seeds. Built to judge the generator by eye and to tune its numbers.

#include "plan_svg.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/mapgen/generate.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/passability.hpp>

#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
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
        // Digits, '/' and 'x' in a 3 by 5 font, `scale` pixels per dot.
        void text(int x, int y, const std::string& value, int scale) {
            static constexpr std::array<int, 12> kGlyphs{075557, 026227, 071747, 071717, 055711, 074717,
                                                         074757, 071111, 075757, 075717, 011244, 000525};
            for (const char c : value) {
                const int glyph = c >= '0' && c <= '9' ? c - '0' : (c == '/' ? 10 : (c == 'x' ? 11 : -1));
                if (glyph >= 0) {
                    for (int row = 0; row < 5; ++row) {
                        for (int column = 0; column < 3; ++column) {
                            const int bit = (4 - row) * 3 + (2 - column);
                            if ((kGlyphs[static_cast<std::size_t>(glyph)] >> bit) & 1) {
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

    // Height differences between neighbouring vertices along rows and columns, in map height units.
    struct Steps {
        std::vector<int> all;
        std::vector<int> buildable; // the edges of the tiles that take a house

        static int percentile(std::vector<int> values, int percent) {
            if (values.empty()) {
                return 0;
            }
            const auto nth =
                values.begin() + static_cast<std::ptrdiff_t>((values.size() - 1) * percent / 100);
            std::nth_element(values.begin(), nth, values.end());
            return *nth;
        }
        [[nodiscard]] std::string text() const {
            return "height step median/p90: map " + std::to_string(percentile(all, 50)) + "/" +
                   std::to_string(percentile(all, 90)) + ", buildable ground " +
                   std::to_string(percentile(buildable, 50)) + "/" +
                   std::to_string(percentile(buildable, 90));
        }
        void add(const sim::Terrain& terrain, const sim::PassabilityRules& rules) {
            const int width = terrain.width();
            const int height = terrain.height();
            const auto level = [&](int x, int y) {
                return static_cast<int>(sim::remakeHeightOf(terrain.heightAt(x, y)));
            };
            const auto takesHouse = [&](int x, int y) {
                return terrain.containsTile(x, y) &&
                       sim::groundAllowsHouse(sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain),
                                              rules);
            };
            for (int y = 0; y <= height; ++y) {
                for (int x = 0; x <= width; ++x) {
                    if (x < width) {
                        const int step = std::abs(level(x + 1, y) - level(x, y));
                        all.push_back(step);
                        if (takesHouse(x, y) || takesHouse(x, y - 1)) {
                            buildable.push_back(step);
                        }
                    }
                    if (y < height) {
                        const int step = std::abs(level(x, y + 1) - level(x, y));
                        all.push_back(step);
                        if (takesHouse(x, y) || takesHouse(x - 1, y)) {
                            buildable.push_back(step);
                        }
                    }
                }
            }
        }
    };

    Image terrainPicture(const mapgen::GenerateResult& result) {
        const sim::Terrain& terrain = result.map->map.terrain;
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
        for (std::size_t p = 0; p < result.plan.homes.size(); ++p) {
            const int x = result.plan.homes[p].x * kScale / mapgen::kSub;
            const int y = result.plan.homes[p].y * kScale / mapgen::kSub;
            image.disc(x, y, 9, {0, 0, 0});
            image.disc(x, y, 8, {255, 255, 255});
            image.disc(x, y, 6, kPlayers[p % kPlayers.size()]);
        }
        return image;
    }

    Image planPicture(const mapgen::GenerateResult& result) {
        const mapgen::Plan& plan = result.plan;
        const int side = plan.size + 1;
        Image image(plan.size * kScale, plan.size * kScale);
        const auto px = [](int sub) { return sub * kScale / mapgen::kSub; };
        for (int y = 0; y < plan.size; ++y) {
            for (int x = 0; x < plan.size; ++x) {
                const auto r = plan.regionOf[static_cast<std::size_t>(y * side + x)];
                const mapgen::Region& region = plan.regions[r];
                Color color{150, 150, 150};
                if (region.team >= 0) {
                    const Color team = kPlayers[static_cast<std::size_t>(region.team) % kPlayers.size()];
                    const int mix = region.kind == mapgen::RegionKind::Home ? 45 : 22;
                    color = {170 + (team.r - 170) * mix / 100, 170 + (team.g - 170) * mix / 100,
                             170 + (team.b - 170) * mix / 100};
                }
                if (region.kind == mapgen::RegionKind::Element) {
                    color = plan.sketch.element.material == mapgen::Material::Water ? Color{30, 70, 190}
                                                                                    : Color{100, 62, 30};
                }
                image.fill(x * kScale, y * kScale, kScale, kScale, color);
            }
        }
        const auto line = [&](mapgen::Point a, mapgen::Point b, int radius, Color color) {
            const int steps = std::max(std::abs(px(b.x) - px(a.x)), std::abs(px(b.y) - px(a.y))) + 1;
            for (int i = 0; i <= steps; ++i) {
                image.disc(px(a.x) + (px(b.x) - px(a.x)) * i / steps,
                           px(a.y) + (px(b.y) - px(a.y)) * i / steps, radius, color);
            }
        };
        for (const mapgen::Way& way : plan.ways) {
            for (std::size_t i = 1; i < way.points.size(); ++i) {
                line(way.points[i - 1], way.points[i], 0, {90, 90, 90});
            }
        }
        for (const mapgen::Border& border : plan.borders) {
            for (std::size_t i = 1; i < border.path.size(); ++i) {
                line(border.path[i - 1], border.path[i], 0, {60, 60, 60});
            }
            for (const mapgen::ClosedStretch& stretch : border.closed) {
                const Color color =
                    stretch.material == mapgen::Material::Water ? Color{30, 70, 190} : Color{100, 62, 30};
                for (std::size_t i = stretch.first + 1; i <= stretch.last; ++i) {
                    line(border.path[i - 1], border.path[i], px(stretch.radius), color);
                }
            }
            for (const mapgen::Opening& opening : border.openings) {
                image.disc(px(opening.centre.x), px(opening.centre.y), 5, {255, 240, 0});
            }
        }
        for (std::size_t p = 0; p < plan.homes.size(); ++p) {
            image.disc(px(plan.homes[p].x), px(plan.homes[p].y), 9, {0, 0, 0});
            image.disc(px(plan.homes[p].x), px(plan.homes[p].y), 7, kPlayers[p % kPlayers.size()]);
        }
        return image;
    }

    void stroke(Image& image, mapgen::Point a, mapgen::Point b, Color color) {
        const int ax = a.x * kScale / mapgen::kSub;
        const int ay = a.y * kScale / mapgen::kSub;
        const int bx = b.x * kScale / mapgen::kSub;
        const int by = b.y * kScale / mapgen::kSub;
        const int steps = std::max(std::abs(bx - ax), std::abs(by - ay)) + 1;
        for (int i = 0; i <= steps; ++i) {
            image.set(ax + (bx - ax) * i / steps, ay + (by - ay) * i / steps, color);
        }
    }

    // The composition sketch at the scale of the terrain picture: green calm, brown rough, grey stone, the
    // places as dots joined to their neighbours, towns in the colours of their players.
    Image sketchPicture(const mapgen::GenerateResult& result) {
        const mapgen::Sketch& sketch = result.plan.sketch;
        Image image(sketch.width * kScale, sketch.height * kScale);
        const auto mix = [](Color from, Color to, int share) {
            return Color{from.r + (to.r - from.r) * share / 255, from.g + (to.g - from.g) * share / 255,
                         from.b + (to.b - from.b) * share / 255};
        };
        for (int y = 0; y < sketch.height; ++y) {
            for (int x = 0; x < sketch.width; ++x) {
                const auto i = static_cast<std::size_t>(y * (sketch.width + 1) + x);
                const Color rough = mix({104, 160, 70}, {160, 100, 40}, sketch.rough[i]);
                Color color = mix(rough, {150, 150, 160}, sketch.stone[i]);
                if (!sketch.element.area.empty() && sketch.element.area[i] != 0) {
                    color = sketch.element.material == mapgen::Material::Water ? Color{52, 96, 156}
                                                                               : Color{90, 70, 60};
                }
                image.fill(x * kScale, y * kScale, kScale, kScale, color);
            }
        }
        for (const mapgen::Link& link : sketch.links) {
            stroke(image, sketch.places[static_cast<std::size_t>(link.a)].centre,
                   sketch.places[static_cast<std::size_t>(link.b)].centre, {40, 40, 40});
        }
        for (const mapgen::Place& place : sketch.places) {
            const int x = place.centre.x * kScale / mapgen::kSub;
            const int y = place.centre.y * kScale / mapgen::kSub;
            image.disc(x, y, 4, {0, 0, 0});
            if (place.player >= 0) {
                image.disc(x, y, 3, kPlayers[static_cast<std::size_t>(place.player) % kPlayers.size()]);
            }
        }
        for (std::size_t p = 0; p < result.plan.homes.size(); ++p) {
            const int x = result.plan.homes[p].x * kScale / mapgen::kSub;
            const int y = result.plan.homes[p].y * kScale / mapgen::kSub;
            image.disc(x, y, 9, {255, 255, 255});
            image.disc(x, y, 7, kPlayers[p % kPlayers.size()]);
        }
        return image;
    }

    // `left` and `right`, of equal size, next to each other.
    Image beside(const Image& left, const Image& right) {
        constexpr int kGap = 8;
        Image image(left.width + kGap + right.width, left.height);
        for (const auto& [source, offset] : {std::pair{&left, 0}, std::pair{&right, left.width + kGap}}) {
            for (int y = 0; y < source->height; ++y) {
                std::copy_n(source->pixels.begin() + y * source->width * 3, source->width * 3,
                            image.pixels.begin() + (y * image.width + offset) * 3);
            }
        }
        return image;
    }

    std::string reportText(const mapgen::GeneratorSettings& settings, const mapgen::GenerateResult& result,
                           long long milliseconds) {
        const mapgen::Report& report = result.report;
        const mapgen::Character& character = result.plan.character;
        const auto number = [](auto value) { return std::to_string(value); };
        std::string text =
            "seed " + number(settings.seed) + ", players " + number(settings.players) + ", teams " +
            number(settings.teams) + ", size " + number(report.size) + "\naccepted " +
            (result.accepted ? "yes" : "no") + ", attempt " + number(report.attempt) + ", maps built " +
            number(report.mapsBuilt) + ", " + number(milliseconds) + " ms\ncharacter (per mille): openness " +
            number(character.openness) + ", wetness " + number(character.wetness) + ", ruggedness " +
            number(character.ruggedness) + ", unevenness " + number(character.unevenness) + ", middle " +
            number(character.middle) + "\nshares (per mille): walkable " + number(report.walkable) +
            ", buildable " + number(report.buildable) + ", water " + number(report.water) + ", trees " +
            number(report.trees) + ", small objects (of land) " + number(report.smallObjects) +
            "\nopening widths:";
        for (const mapgen::Border& border : result.plan.borders) {
            for (const mapgen::Opening& opening : border.openings) {
                text += " " + number(opening.width);
            }
        }
        // Per river crossing: the strip's direction, its first line and first end as vertices, its
        // length, the water it crosses and how skewed its banks are.
        text += "\ncrossings:";
        for (const mapgen::Border& border : result.plan.borders) {
            for (const mapgen::Opening& opening : border.openings) {
                const mapgen::Crossing& crossing = opening.crossing;
                if (crossing.water > 0) {
                    text += std::string(crossing.bridge ? " bridge " : " causeway ") +
                            (crossing.northSouth ? "ns " : "we ") + number(crossing.firstLine) + "," +
                            number(crossing.from) + " length " + number(crossing.to - crossing.from) +
                            " water " + number(crossing.water) + " skew " + number(crossing.skew) + ";";
                }
            }
        }
        const mapgen::Element& element = result.plan.sketch.element;
        text += "\nelement: ";
        if (element.area.empty()) {
            text += "none";
        } else {
            text += element.material == mapgen::Material::Water ? "water, " : "rock, ";
            text += number(std::ranges::count(element.area, std::uint8_t{1})) + " vertices";
        }
        text += "\nhomes:";
        for (const mapgen::Point& home : result.plan.homes) {
            text += " " + number(home.x / mapgen::kSub) + "," + number(home.y / mapgen::kSub);
        }
        // Per player: the tiles, then each field's tiles with its walk to an iron and a gold mine.
        text += "\ncoal (reach " + number(report.coalReach) + "):";
        for (const mapgen::CoalHolding& holding : report.coal) {
            text += " " + number(holding.tiles) + "/" + number(holding.units) + " [";
            for (const mapgen::CoalField& field : holding.fields) {
                text += " " + number(field.tiles) + " (" + number(field.ironWalk) + "," +
                        number(field.goldWalk) + ")";
            }
            text += " ]";
        }
        text += "\n";
        for (const std::string& failure : report.failures) {
            text += "failed: " + failure + "\n";
        }
        return text;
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
                             "[--stats] [--out <dir>] [--data <dir>]\n"
                             "       mapgen --plan [--seed a[..b]] [--players n] [--teams t] [--width w] "
                             "[--height h] [--attempts n] [--stats] [--out <dir>] [--data <dir>]\n");
        return 2;
    }

    // The pencil plans of the seeds on one SVG sheet, and how many of them each failure stopped.
    int plans(const mapgen::pencil::Settings& first, std::uint64_t last,
              const mapgen::pencil::Numbers& numbers, const fs::path& out, bool stats, int attempts) {
        std::vector<mapgen::pencil::Plan> sheet;
        std::map<std::string, int> failures;
        int passed = 0;
        for (std::uint64_t seed = first.seed; seed <= std::max(last, first.seed); ++seed) {
            mapgen::pencil::Settings settings = first;
            settings.seed = seed;
            sheet.push_back(mapgen::pencil::composePlan(settings, numbers, attempts));
            passed += sheet.back().failures.empty() ? 1 : 0;
            for (const std::string& failure : sheet.back().failures) {
                ++failures[failure];
            }
        }
        const std::string name = "plan-p" + std::to_string(first.players) + "t" +
                                 std::to_string(first.teams) + "-" + std::to_string(first.width) + "x" +
                                 std::to_string(first.height);
        std::printf("%s: passed %d of %d\n", name.c_str(), passed, static_cast<int>(sheet.size()));
        for (const auto& [failure, count] : failures) {
            std::printf("  %d x %s\n", count, failure.c_str());
        }
        if (stats) {
            int atOnce = 0;
            std::int64_t sum = 0;
            std::int64_t most = 0;
            for (const mapgen::pencil::Plan& plan : sheet) {
                atOnce += plan.failures.empty() && plan.attempt == 0 ? 1 : 0;
                const auto rock = std::ranges::count_if(plan.cells, [&](const mapgen::pencil::Cell& cell) {
                    return cell.closed == mapgen::pencil::Closed::Mass ||
                           (cell.closed == mapgen::pencil::Closed::Line &&
                            plan.lines[static_cast<std::size_t>(cell.owner)].kind ==
                                mapgen::pencil::LineKind::Range);
                });
                const std::int64_t share = plan.cells.empty() ? 0 : rock * 1000 / std::ssize(plan.cells);
                sum += share;
                most = std::max(most, share);
            }
            std::printf("  at once %d, rock per mille mean %d max %d\n", atOnce,
                        static_cast<int>(sum / std::ssize(sheet)), static_cast<int>(most));
            return 0;
        }
        fs::create_directories(out);
        const PlanSheet drawn = drawPlanSheet(sheet);
        const fs::path path = out / (name + ".svg");
        std::FILE* file = std::fopen(path.string().c_str(), "wb");
        if (file == nullptr) {
            std::fprintf(stderr, "cannot write %s\n", path.string().c_str());
            return 1;
        }
        std::fputs(drawn.svg.c_str(), file);
        std::fclose(file);
        std::printf("%s %dx%d\n", path.string().c_str(), drawn.width, drawn.height);
        return 0;
    }

    int run(int argc, char** argv) {
        fs::path dataDir = KR_GAME_DATA_DIR;
        fs::path out = "mapgen-out";
        mapgen::GeneratorSettings settings;
        std::uint64_t last = 0;
        bool sheet = false;
        bool stats = false; // reports only, no files
        bool pencilSheet = false;
        int attempts = mapgen::pencil::kAttempts;
        mapgen::pencil::Settings pencil;
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            const char* value = i + 1 < argc ? argv[i + 1] : nullptr;
            if (arg == "--sheet") {
                sheet = true;
                continue;
            }
            if (arg == "--stats") {
                stats = true;
                continue;
            }
            if (arg == "--plan") {
                pencilSheet = true;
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
            } else if (arg == "--width") {
                pencil.width = std::atoi(value);
            } else if (arg == "--attempts") {
                attempts = std::atoi(value);
            } else if (arg == "--height") {
                pencil.height = std::atoi(value);
            } else if (arg == "--out") {
                out = value;
            } else if (arg == "--data") {
                dataDir = value;
            } else {
                return usage();
            }
        }

        if (pencilSheet) {
            const auto numbers = mapgen::loadGeneratorNumbers(dataDir);
            if (!numbers.ok()) {
                std::fprintf(stderr, "%s\n", numbers.error.c_str());
                return 1;
            }
            pencil.seed = settings.seed;
            pencil.players = settings.players;
            pencil.teams = settings.teams;
            const auto tiles = [&](data::DepositResource resource) {
                return numbers.numbers.deposits[static_cast<std::size_t>(resource)].tiles;
            };
            return plans(pencil, last,
                         {.coalTiles = tiles(data::DepositResource::Coal),
                          .stoneTiles = tiles(data::DepositResource::Stone)},
                         out, stats, attempts);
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

        std::vector<mapgen::GeneratorSettings> runs;
        if (sheet) {
            // Players, teams, size (0: from the players).
            constexpr std::array<std::array<int, 3>, 20> kSheet{
                {{2, 0, 0},   {2, 0, 128}, {2, 0, 192}, {3, 0, 0},  {4, 2, 0},  {4, 0, 0}, {4, 2, 192},
                 {4, 2, 256}, {5, 0, 0},   {6, 2, 0},   {6, 3, 0},  {6, 0, 0},  {7, 0, 0}, {8, 2, 0},
                 {8, 4, 0},   {8, 0, 0},   {8, 2, 256}, {10, 2, 0}, {12, 2, 0}, {12, 4, 0}}};
            for (std::size_t i = 0; i < kSheet.size(); ++i) {
                runs.push_back({.seed = settings.seed + i,
                                .players = kSheet[i][0],
                                .teams = kSheet[i][1],
                                .size = kSheet[i][2]});
            }
        } else {
            for (std::uint64_t seed = settings.seed; seed <= std::max(last, settings.seed); ++seed) {
                runs.push_back(settings);
                runs.back().seed = seed;
            }
        }

        constexpr int kColumns = 5;
        constexpr int kCell = 400;
        constexpr int kRows = 4;
        Image terrains(kColumns * (kCell + 6), kRows * (kCell + 24));
        Image plans(terrains.width, terrains.height);
        // Sketch and terrain side by side, two pairs to a row.
        constexpr int kPairs = 2;
        constexpr int kPair = 2 * kCell + 6;
        Image pairs(kPairs * (kPair + 24), (20 / kPairs) * (kCell + 24));
        int accepted = 0;
        int firstTry = 0;
        int built = 0;
        long long buildableShare = 0;
        Steps total;
        const sim::PassabilityRules passability(sim.data->terrainKinds, sim.data->mapElements,
                                                sim.data->deposits);
        for (std::size_t i = 0; i < runs.size(); ++i) {
            const mapgen::GeneratorSettings& wanted = runs[i];
            const auto started = std::chrono::steady_clock::now();
            const mapgen::GenerateResult result = mapgen::generate(wanted, rules);
            const auto milliseconds =
                static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                           std::chrono::steady_clock::now() - started)
                                           .count());
            if (!result.map) {
                std::fprintf(stderr, "settings out of range\n");
                return 1;
            }
            accepted += result.accepted ? 1 : 0;
            firstTry += result.accepted && result.report.attempt == 0 ? 1 : 0;
            const std::string name = "seed-" + std::to_string(wanted.seed) + "-p" +
                                     std::to_string(wanted.players) + "t" + std::to_string(wanted.teams) +
                                     "-" + std::to_string(result.report.size);
            built += result.report.mapsBuilt;
            buildableShare += result.report.buildable;
            Steps steps;
            steps.add(result.map->map.terrain, passability);
            total.add(result.map->map.terrain, passability);
            const std::string text = reportText(wanted, result, milliseconds) + steps.text() + "\n";
            std::printf("%s\n", text.c_str());
            if (stats) {
                continue;
            }
            if (std::FILE* file = std::fopen((out / (name + ".txt")).string().c_str(), "wb")) {
                std::fputs(text.c_str(), file);
                std::fclose(file);
            }
            for (const content::MapIssue& issue :
                 content::writeKrMap(out / name, name, *result.map, mapRules)) {
                std::fprintf(stderr, "%s: %s\n", issue.where.c_str(), issue.message.c_str());
            }
            const Image terrain = terrainPicture(result);
            const Image plan = planPicture(result);
            terrain.save(out / (name + "-terrain.png"));
            plan.save(out / (name + "-plan.png"));
            const Image sketch = sketchPicture(result);
            beside(sketch, terrain).save(out / (name + "-sketch.png"));
            if (sheet) {
                const int left = static_cast<int>(i) % kPairs * (kPair + 24);
                const int top = static_cast<int>(i) / kPairs * (kCell + 24);
                pairs.text(left + 4, top + 4, std::to_string(wanted.seed), 3);
                paste(pairs, sketch, left, top + 22, kCell);
                paste(pairs, terrain, left + kCell + 6, top + 22, kCell);
                const int x = static_cast<int>(i) % kColumns * (kCell + 6);
                const int y = static_cast<int>(i) / kColumns * (kCell + 24);
                const std::string label = std::to_string(wanted.seed) + "  " +
                                          std::to_string(wanted.players) + "/" +
                                          std::to_string(wanted.teams) + "  " +
                                          std::to_string(result.report.size) + (result.accepted ? "" : "  x");
                for (Image* target : {&terrains, &plans}) {
                    target->text(x + 4, y + 4, label, 3);
                    paste(*target, target == &terrains ? terrain : plan, x, y + 22, kCell);
                }
            }
        }
        if (sheet) {
            terrains.save(out / "sheet-terrain.png");
            plans.save(out / "sheet-plan.png");
            pairs.save(out / "sheet-sketch.png");
        }
        std::printf("accepted %d of %d, %d at the first attempt, %d maps built\n", accepted,
                    static_cast<int>(runs.size()), firstTry, built);
        std::printf("buildable %d per mille, %s\n",
                    static_cast<int>(buildableShare / static_cast<long long>(runs.size())),
                    total.text().c_str());
        return 0;
    }

}

int main(int argc, char** argv) {
    return run(argc, argv);
}
