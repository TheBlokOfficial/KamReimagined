#include "plan_svg.hpp"

#include <algorithm>
#include <array>

using namespace kr::mapgen::pencil;
using kr::mapgen::kSub;
using kr::mapgen::Point;

namespace {

    constexpr int kPixels = 4; // per tile
    constexpr int kCaption = 56;
    constexpr int kGap = 16;

    constexpr std::array<const char*, 12> kPlayerColours{"#e61e1e", "#285afa", "#e6d21e", "#f03cdc",
                                                         "#ff8c00", "#00c8c8", "#ffffff", "#141414",
                                                         "#960000", "#000096", "#966efa", "#46c846"};

    std::string n(std::int64_t value) {
        return std::to_string(value);
    }

    // A point of the plan in pixels, with one decimal.
    std::string px(std::int32_t sub) {
        const std::int32_t tenths = sub * kPixels * 10 / kSub;
        return n(tenths / 10) + "." + n(std::abs(tenths % 10));
    }

    const char* playerColour(std::int32_t player) {
        return kPlayerColours[static_cast<std::size_t>(player) % kPlayerColours.size()];
    }

    std::string rect(int x, int y, int w, int h, const std::string& style) {
        return "<rect x=\"" + n(x) + "\" y=\"" + n(y) + "\" width=\"" + n(w) + "\" height=\"" + n(h) + "\" " +
               style + "/>\n";
    }

    std::string text(int x, int y, int size, const std::string& value, const std::string& style = "") {
        return "<text x=\"" + n(x) + "\" y=\"" + n(y) + "\" font-size=\"" + n(size) + "\" " + style + ">" +
               value + "</text>\n";
    }

    std::string line(const std::string& x1, const std::string& y1, const std::string& x2,
                     const std::string& y2, const std::string& style) {
        return "<line x1=\"" + x1 + "\" y1=\"" + y1 + "\" x2=\"" + x2 + "\" y2=\"" + y2 + "\" " + style +
               "/>\n";
    }

    // Runs of neighbouring cells with the same fill along a row become one rectangle.
    template <class Fill> std::string cellRuns(const Plan& plan, const Fill& fill) {
        constexpr int kEdge = kCellTiles * kPixels;
        std::string out;
        for (std::int32_t y = 0; y < plan.cellsHigh; ++y) {
            std::int32_t from = 0;
            std::string current;
            for (std::int32_t x = 0; x <= plan.cellsWide; ++x) {
                const std::string next = x < plan.cellsWide ? fill(y * plan.cellsWide + x) : std::string();
                if (next != current) {
                    if (!current.empty()) {
                        out += rect(from * kEdge, y * kEdge, (x - from) * kEdge, kEdge, current);
                    }
                    from = x;
                    current = next;
                }
            }
        }
        return out;
    }

    std::string regions(const Plan& plan) {
        constexpr std::array<const char*, 6> kPlaceFills{"#cfd8a6", "#bfd09a", "#d9d2a0",
                                                         "#c4d8b4", "#d6dcbc", "#c9c794"};
        constexpr int kEdge = kCellTiles * kPixels;
        std::string out = cellRuns(plan, [&](std::int32_t c) -> std::string {
            const std::int32_t region = plan.cells[static_cast<std::size_t>(c)].region;
            if (region < 0) {
                return {};
            }
            const Node& node = plan.nodes[static_cast<std::size_t>(region)];
            if (node.kind == NodeKind::Settlement) {
                return "fill=\"#d4d6b4\"";
            }
            return std::string("fill=\"") +
                   kPlaceFills[static_cast<std::size_t>(region) % kPlaceFills.size()] + "\"";
        });
        for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
            const std::int32_t region = plan.cells[static_cast<std::size_t>(c)].region;
            const std::int32_t x = c % plan.cellsWide;
            const std::int32_t y = c / plan.cellsWide;
            const auto differs = [&](std::int32_t other) {
                const std::int32_t next = plan.cells[static_cast<std::size_t>(other)].region;
                return region >= 0 && next >= 0 && next != region;
            };
            const char* style = "stroke=\"#6e6e50\" stroke-width=\"1\"";
            if (x + 1 < plan.cellsWide && differs(c + 1)) {
                out += line(n((x + 1) * kEdge), n(y * kEdge), n((x + 1) * kEdge), n((y + 1) * kEdge), style);
            }
            if (y + 1 < plan.cellsHigh && differs(c + plan.cellsWide)) {
                out += line(n(x * kEdge), n((y + 1) * kEdge), n((x + 1) * kEdge), n((y + 1) * kEdge), style);
            }
        }
        return out;
    }

    std::string cellSquare(const Plan& plan, std::int32_t c, const std::string& style) {
        constexpr int kEdge = kCellTiles * kPixels;
        return rect(c % plan.cellsWide * kEdge, c / plan.cellsWide * kEdge, kEdge, kEdge, style);
    }

    // The room of each town as a faint wash, and each quarter in its own tint.
    std::string starts(const Plan& plan) {
        std::string out;
        for (std::size_t p = 0; p < plan.towns.size(); ++p) {
            const std::string style = std::string("fill=\"") + playerColour(static_cast<std::int32_t>(p)) +
                                      "\" fill-opacity=\"0.2\"";
            for (const std::int32_t c : plan.towns[p].cells) {
                out += cellSquare(plan, c, style);
            }
        }
        constexpr std::array<const char*, 4> kTints{"#9c6b4a", "#a9bccb", "#2f6b34", "#ecc93c"};
        for (const Quarter& quarter : plan.quarters) {
            const std::string style = std::string("fill=\"") +
                                      kTints[static_cast<std::size_t>(quarter.kind)] +
                                      "\" fill-opacity=\"0.6\"";
            for (const std::int32_t c : quarter.cells) {
                out += cellSquare(plan, c, style);
            }
        }
        return out;
    }

    std::string quarterNames(const Plan& plan) {
        constexpr std::array<const char*, 4> kNames{"przemysł", "kamień", "las", "pola"};
        std::string out;
        for (const Quarter& quarter : plan.quarters) {
            out += "<text x=\"" + px(quarter.centre.x) + "\" y=\"" + px(quarter.centre.y) +
                   "\" dy=\"4\" text-anchor=\"middle\" font-size=\"11\" font-weight=\"bold\" fill=\"#000\" " +
                   "stroke=\"#fff\" stroke-width=\"3\" paint-order=\"stroke\">" +
                   kNames[static_cast<std::size_t>(quarter.kind)] + "</text>\n";
        }
        return out;
    }

    std::string things(const Plan& plan) {
        std::string out;
        for (const Deposit& deposit : plan.deposits) {
            const char* fill = deposit.kind == DepositKind::Coal ? "fill=\"#2a2622\" fill-opacity=\"0.85\""
                                                                 : "fill=\"#f4f4ee\"";
            for (const std::int32_t c : deposit.cells) {
                out += cellSquare(plan, c, fill);
            }
        }
        for (const Line& barrier : plan.lines) {
            const char* colour = barrier.kind == LineKind::River ? "#3468b4" : "#7c7a76";
            for (std::size_t i = 1; i < barrier.points.size(); ++i) {
                const Point a = barrier.points[i - 1];
                const Point b = barrier.points[i];
                const int width = (barrier.widths[i - 1] + barrier.widths[i]) * kPixels / 2;
                out += line(px(a.x), px(a.y), px(b.x), px(b.y),
                            std::string("stroke=\"") + colour + "\" stroke-width=\"" + n(width) +
                                "\" stroke-linecap=\"round\"");
            }
        }
        for (const Line& barrier : plan.lines) {
            for (std::size_t end = 0; end < barrier.ends.size(); ++end) {
                const Point at = end == 0 ? barrier.points.front() : barrier.points.back();
                const std::string circle = "<circle cx=\"" + px(at.x) + "\" cy=\"" + px(at.y) + "\" r=\"" +
                                           n(kLakeRadius * kPixels) + "\" ";
                if (barrier.ends[end] == LineEnd::Lake) {
                    out += circle + "fill=\"#3468b4\"/>\n";
                } else if (barrier.ends[end] == LineEnd::Marsh) {
                    out += circle + "fill=\"#6f9a78\" fill-opacity=\"0.7\" stroke=\"#3468b4\" " +
                           "stroke-width=\"3\" stroke-dasharray=\"5 4\"/>\n";
                }
            }
        }
        for (const Mass& mass : plan.masses) {
            for (const std::int32_t c : mass.cells) {
                out +=
                    rect(c % plan.cellsWide * kCellTiles * kPixels, c / plan.cellsWide * kCellTiles * kPixels,
                         kCellTiles * kPixels, kCellTiles * kPixels, "fill=\"#8c8480\"");
            }
        }
        for (const Deposit& deposit : plan.deposits) {
            if (deposit.kind == DepositKind::Iron || deposit.kind == DepositKind::Gold) {
                const char* colour = deposit.kind == DepositKind::Iron ? "#b83c22" : "#f0c418";
                out += line(px(deposit.at.x), px(deposit.at.y), px(deposit.end.x), px(deposit.end.y),
                            std::string("stroke=\"") + colour + "\" stroke-width=\"5\"");
            }
        }
        char letter = 'A';
        for (const Node& node : plan.nodes) {
            const std::string x = px(node.centre.x);
            const std::string y = px(node.centre.y);
            const bool home = node.kind == NodeKind::Settlement;
            out += "<circle cx=\"" + x + "\" cy=\"" + y + "\" r=\"" + (home ? "13" : "10") + "\" fill=\"" +
                   (home ? playerColour(node.player) : "#ffffff") +
                   "\" stroke=\"#000\" stroke-width=\"2\"/>\n";
            const std::string label = home ? n(node.player + 1) : std::string(1, letter++);
            const bool dark = home && (node.player == 7 || node.player == 8 || node.player == 9);
            out += "<text x=\"" + x + "\" y=\"" + y + "\" dy=\"5\" text-anchor=\"middle\" font-size=\"14\" " +
                   "font-weight=\"bold\" fill=\"" + (dark ? "#fff" : "#000") + "\">" + label + "</text>\n";
        }
        return out;
    }

    std::string intentText(const Plan& plan) {
        const Intent& intent = plan.intent;
        const bool cut = std::ranges::any_of(plan.lines, [](const Line& barrier) {
            return barrier.ends[0] == LineEnd::Edge && barrier.ends[1] == LineEnd::Edge;
        });
        std::string result = intent.lead == Lead::River   ? "rzeka "
                             : intent.lead == Lead::Range ? "góry "
                                                          : "rzeka i góry ";
        const bool one = intent.lead == Lead::River;
        if (cut) {
            result += one ? "dzieli mapę" : "dzielą mapę";
        } else {
            result += one ? "osłania, da się obejść" : "osłaniają, da się je obejść";
        }
        result += intent.manner == Manner::Tight ? ", ciasne przejścia" : ", szerokie przejścia";
        return result;
    }

    std::string roomText(const Plan& plan) {
        std::string out;
        for (const Town& town : plan.towns) {
            out += (out.empty() ? ", miejsce na miasto: " : " / ") + n(town.tiles);
        }
        return out;
    }

    std::string caption(const Plan& plan) {
        const Settings& s = plan.settings;
        std::string teams = "każdy na każdego";
        if (s.teams >= 2 && s.teams < s.players) {
            teams = "drużyny: " + n(s.teams);
        }
        std::string out = text(0, 15, 14, intentText(plan), "font-weight=\"bold\"");
        out += text(0, 31, 12,
                    "seed " + n(static_cast<std::int64_t>(s.seed)) + ", graczy " + n(s.players) + ", " +
                        teams + ", " + n(s.width) + "x" + n(s.height) + roomText(plan));
        std::string trouble;
        for (const std::string& failure : plan.failures) {
            trouble += failure + " ";
        }
        for (const std::string& note : plan.notes) {
            trouble += note + " ";
        }
        out += text(0, 47, 11, trouble, "fill=\"#b00000\"");
        return out;
    }

}

PlanSheet drawPlanSheet(std::span<const Plan> plans) {
    PlanSheet sheet;
    if (plans.empty()) {
        return sheet;
    }
    const int mapWidth = plans.front().settings.width * kPixels;
    const int mapHeight = plans.front().settings.height * kPixels;
    const int cellWidth = std::max(mapWidth, 400);
    const int columns = std::min(static_cast<int>(plans.size()), cellWidth > 700 ? 2 : 3);
    const int rows = (static_cast<int>(plans.size()) + columns - 1) / columns;
    sheet.width = columns * (cellWidth + kGap) + kGap;
    sheet.height = rows * (mapHeight + kCaption + kGap) + kGap;
    sheet.svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + n(sheet.width) + "\" height=\"" +
                n(sheet.height) + "\" font-family=\"sans-serif\">\n" +
                rect(0, 0, sheet.width, sheet.height, "fill=\"#fff\"");
    for (std::size_t i = 0; i < plans.size(); ++i) {
        const Plan& plan = plans[i];
        const int x = kGap + static_cast<int>(i) % columns * (cellWidth + kGap);
        const int y = kGap + static_cast<int>(i) / columns * (mapHeight + kCaption + kGap);
        sheet.svg += "<g transform=\"translate(" + n(x) + "," + n(y) + ")\">\n" + caption(plan) +
                     "<svg y=\"" + n(kCaption) + "\" width=\"" + n(mapWidth) + "\" height=\"" + n(mapHeight) +
                     "\">\n" + rect(0, 0, mapWidth, mapHeight, "fill=\"#d8d8c8\"") + regions(plan) +
                     starts(plan) + things(plan) + quarterNames(plan) +
                     rect(0, 0, mapWidth, mapHeight, "fill=\"none\" stroke=\"#000\" stroke-width=\"2\"") +
                     "</svg>\n</g>\n";
    }
    sheet.svg += "</svg>\n";
    return sheet;
}
