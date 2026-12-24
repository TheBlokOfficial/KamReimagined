#include "layout_picture.hpp"

#include "image.hpp"

#include <kr/mapgen/compose.hpp>

#include <chrono>
#include <cstdint>
#include <cstdio>

namespace tool {

    namespace {

        namespace compose = kr::mapgen::compose;
        using kr::mapgen::Point;

        constexpr Color kLand{146, 168, 98};
        constexpr Color kWater{52, 96, 156};
        constexpr Color kRock{104, 98, 92};
        constexpr Color kMountain{128, 100, 74};
        constexpr Color kFoot{255, 236, 120};
        constexpr int kTownRadius = 16; // tiles

        // The layout with its longer edge `pixels` long.
        Image picture(const compose::Layout& layout, int pixels) {
            const int longer = std::max(layout.settings.width, layout.settings.height);
            const std::int64_t whole = std::int64_t{longer} * kr::mapgen::kSub;
            const auto px = [&](std::int64_t sub) { return static_cast<int>(sub * pixels / whole); };
            Image image(px(layout.settings.width * kr::mapgen::kSub),
                        px(layout.settings.height * kr::mapgen::kSub));
            image.fill(0, 0, image.width, image.height, kLand);
            // Everything within a radius, changing evenly from `ra` to `rb`, of the segment from a to b.
            const auto capsule = [&](Point a, Point b, int ra, int rb, Color color) {
                const int reach = std::max(ra, rb);
                const std::int64_t dx = b.x - a.x;
                const std::int64_t dy = b.y - a.y;
                const std::int64_t span = dx * dx + dy * dy;
                for (int y = px(std::min(a.y, b.y) - reach); y <= px(std::max(a.y, b.y) + reach); ++y) {
                    for (int x = px(std::min(a.x, b.x) - reach); x <= px(std::max(a.x, b.x) + reach); ++x) {
                        const std::int64_t wx = (2 * x + 1) * whole / (2 * pixels) - a.x;
                        const std::int64_t wy = (2 * y + 1) * whole / (2 * pixels) - a.y;
                        const std::int64_t along =
                            span == 0 ? 0
                                      : std::clamp<std::int64_t>((wx * dx + wy * dy) * 1024 / span, 0, 1024);
                        const std::int64_t ex = wx - dx * along / 1024;
                        const std::int64_t ey = wy - dy * along / 1024;
                        const std::int64_t radius = ra + (rb - ra) * along / 1024;
                        if (ex * ex + ey * ey <= radius * radius) {
                            image.set(x, y, color);
                        }
                    }
                }
            };
            for (const compose::Mass& mass : layout.masses) {
                const Color color = mass.role == compose::Role::TownMountain       ? kMountain
                                    : mass.material == kr::mapgen::Material::Water ? kWater
                                                                                   : kRock;
                for (std::size_t i = 0; i + 1 < mass.spine.size(); ++i) {
                    capsule(mass.spine[i], mass.spine[i + 1], mass.radius[i], mass.radius[i + 1], color);
                }
            }
            for (std::size_t p = 0; p < layout.homes.size(); ++p) {
                const auto team = static_cast<std::size_t>(layout.settings.teamOf(static_cast<int>(p)));
                const Color own = kPlayers[team % kPlayers.size()];
                const int cx = px(layout.homes[p].x);
                const int cy = px(layout.homes[p].y);
                const int radius = px(kTownRadius * kr::mapgen::kSub);
                for (int y = -radius; y <= radius; ++y) {
                    for (int x = -radius; x <= radius; ++x) {
                        const int square = x * x + y * y;
                        const int ix = cx + x;
                        const int iy = cy + y;
                        if (square > radius * radius || ix < 0 || iy < 0 || ix >= image.width ||
                            iy >= image.height) {
                            continue;
                        }
                        const auto i = static_cast<std::size_t>((iy * image.width + ix) * 3);
                        const bool rim = square > (radius - 2) * (radius - 2);
                        const int share = rim ? 100 : 35;
                        image.set(ix, iy,
                                  {image.pixels[i] + (own.r - image.pixels[i]) * share / 100,
                                   image.pixels[i + 1] + (own.g - image.pixels[i + 1]) * share / 100,
                                   image.pixels[i + 2] + (own.b - image.pixels[i + 2]) * share / 100});
                    }
                }
                image.disc(cx, cy, std::max(px(3 * kr::mapgen::kSub), 2), own);
            }
            for (const compose::MineFoot& foot : layout.feet) {
                capsule(foot.west, foot.east, kr::mapgen::kSub, kr::mapgen::kSub, kFoot);
            }
            return image;
        }

        void paste(Image& sheet, const Image& source, int left, int top) {
            for (int y = 0; y < source.height; ++y) {
                for (int x = 0; x < source.width; ++x) {
                    const auto i = static_cast<std::size_t>((y * source.width + x) * 3);
                    sheet.set(left + x, top + y,
                              {source.pixels[i], source.pixels[i + 1], source.pixels[i + 2]});
                }
            }
        }

        struct Timed {
            compose::Layout layout;
            long long milliseconds = 0;
        };

        Timed composed(const compose::Settings& settings) {
            const auto started = std::chrono::steady_clock::now();
            Timed result{compose::composeLayout(settings, {})};
            result.milliseconds =
                static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                           std::chrono::steady_clock::now() - started)
                                           .count());
            const compose::Layout& layout = result.layout;
            std::printf(
                "seed %llu players %d teams %d size %dx%d weight %d %s anchor %d,%d heading %d: %lld ms",
                static_cast<unsigned long long>(settings.seed), settings.players, settings.teams,
                settings.width, settings.height, layout.intent.weight,
                layout.intent.material == kr::mapgen::Material::Water ? "water" : "rock",
                layout.intent.anchorX, layout.intent.anchorY, layout.intent.heading, result.milliseconds);
            for (const std::string& failure : layout.failures) {
                std::printf("; %s", failure.c_str());
            }
            std::printf("\n");
            return result;
        }

    }

    bool writeLayoutSheets(const std::filesystem::path& out) {
        std::filesystem::create_directories(out);

        // Width, height, players, teams.
        constexpr std::array<std::array<int, 4>, 7> kCases{{{128, 128, 2, 0},
                                                            {192, 112, 2, 0},
                                                            {144, 144, 3, 0},
                                                            {192, 144, 4, 2},
                                                            {160, 160, 5, 0},
                                                            {160, 256, 8, 2},
                                                            {256, 256, 12, 0}}};
        constexpr int kSeeds = 3;
        constexpr int kCell = 384;
        constexpr int kLabel = 18;
        Image cases(kSeeds * (kCell + 8), static_cast<int>(kCases.size()) * (kCell + kLabel + 8));
        for (std::size_t c = 0; c < kCases.size(); ++c) {
            for (int s = 0; s < kSeeds; ++s) {
                const compose::Settings settings{.seed = static_cast<std::uint64_t>(s + 1),
                                                 .width = kCases[c][0],
                                                 .height = kCases[c][1],
                                                 .players = kCases[c][2],
                                                 .teams = kCases[c][3]};
                const Timed timed = composed(settings);
                const int left = s * (kCell + 8);
                const int top = static_cast<int>(c) * (kCell + kLabel + 8);
                cases.text(left + 2, top + 4,
                           std::to_string(settings.seed) + "  p" + std::to_string(settings.players) + " t" +
                               std::to_string(settings.teams) + "  " + std::to_string(settings.width) + "x" +
                               std::to_string(settings.height) + "  w" +
                               std::to_string(timed.layout.intent.weight) + "  f" +
                               std::to_string(timed.layout.failures.size()) + "  " +
                               std::to_string(timed.milliseconds) + "ms",
                           2);
                paste(cases, picture(timed.layout, kCell), left, top + kLabel);
            }
        }

        constexpr int kColumns = 6;
        constexpr int kThumb = 96;
        Image thumbs(kColumns * (kThumb + 8), 4 * (kThumb + 20));
        for (int i = 0; i < 24; ++i) {
            const Timed timed = composed({.seed = static_cast<std::uint64_t>(i + 1),
                                          .width = 192,
                                          .height = 192,
                                          .players = 4,
                                          .teams = 2});
            const int left = i % kColumns * (kThumb + 8);
            const int top = i / kColumns * (kThumb + 20);
            thumbs.text(left + 2, top + 2, std::to_string(i + 1), 2);
            paste(thumbs, picture(timed.layout, kThumb), left, top + 14);
        }

        const bool first = cases.save(out / "layout-forms-cases.png");
        const bool second = thumbs.save(out / "layout-forms-24.png");
        return first && second;
    }

}
