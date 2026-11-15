// Offline generator of the market trade ratio table (assets_src/wares/market_ratios.json).
//
// Reproduces Remake's price formula and trade ratio rule with float32 (Delphi Single) arithmetic, in Remake's
// calculation order, so the game itself never computes a price or rounds at run time (G5 design note M1-M4).
// Usage: market_ratios <output.json>; the near-tie report (quotients close to x.5, where float rounding could
// flip the result) goes to stdout.

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

namespace {

    constexpr int kWareCount = 28;

    // Ware ids and keys, the order of assets_src/wares/wares.json.
    enum Ware : int {
        Trunk,
        Stone,
        Timber,
        IronOre,
        GoldOre,
        Coal,
        Iron,
        Gold,
        Wine,
        Corn,
        Bread,
        Flour,
        Leather,
        Sausage,
        Pig,
        Skin,
        WoodenShield,
        IronShield,
        LeatherArmor,
        IronArmor,
        Axe,
        Sword,
        Lance,
        Pike,
        Bow,
        Crossbow,
        Horse,
        Fish
    };

    constexpr std::array<const char*, kWareCount> kKeys{
        "trunk", "stone", "timber",        "iron_ore",    "gold_ore",      "coal",       "iron",
        "gold",  "wine",  "corn",          "bread",       "flour",         "leather",    "sausage",
        "pig",   "skin",  "wooden_shield", "iron_shield", "leather_armor", "iron_armor", "axe",
        "sword", "lance", "pike",          "bow",         "crossbow",      "horse",      "fish"};

    // Production rate in wares per minute, count over a 120-minute (pig and skin 180) test run.
    constexpr std::array<float, kWareCount> kCount{88,  414, 390, 160, 160, 155, 218, 330, 120, 138,
                                                   336, 162, 324, 510, 84,  84,  180, 155, 180, 155,
                                                   200, 195, 200, 195, 200, 195, 69,  122};
    constexpr std::array<float, kWareCount> kDenominator{120, 120, 120, 120, 120, 120, 120, 120, 120, 120,
                                                         120, 120, 120, 120, 180, 180, 120, 120, 120, 120,
                                                         120, 120, 120, 120, 120, 120, 120, 120};

    std::array<float, kWareCount> computePrices() {
        std::array<float, kWareCount> price{};
        const auto own = [](int ware) {
            const float rate =
                kCount[static_cast<std::size_t>(ware)] / kDenominator[static_cast<std::size_t>(ware)];
            return 1.0f / rate;
        };
        const float nonRenew = 1.25f;
        const float treeAddn = 0.15f;
        const float wineAddn = 0.1f;
        const float ironOreAddn = 0.2f;
        const float goldOreAddn = 0.3f;
        const auto set = [&](int ware, float value) { price[static_cast<std::size_t>(ware)] = value; };
        const auto get = [&](int ware) { return price[static_cast<std::size_t>(ware)]; };

        // Dependencies first: this is Remake's calculation order, not the id order.
        set(Trunk, own(Trunk) + treeAddn);
        set(Stone, own(Stone) * nonRenew);
        set(Timber, own(Timber) + 0.5f * get(Trunk));
        set(IronOre, own(IronOre) * nonRenew + ironOreAddn);
        set(GoldOre, own(GoldOre) * nonRenew + goldOreAddn);
        set(Coal, own(Coal) * nonRenew);
        set(Iron, own(Iron) + get(IronOre) + get(Coal));
        set(Gold, own(Gold) + 0.5f * (get(GoldOre) + get(Coal)));
        set(Wine, own(Wine) + wineAddn);
        set(Corn, own(Corn));
        set(Flour, own(Flour) + get(Corn));
        set(Bread, own(Bread) + 0.5f * get(Flour));
        set(Pig, own(Pig) + 0.5f * 4.0f * get(Corn));
        set(Skin, own(Skin) + 0.5f * 4.0f * get(Corn));
        set(Leather, own(Leather) + 0.5f * get(Skin));
        set(Sausage, own(Sausage) + get(Pig) / 3.0f);
        set(WoodenShield, own(WoodenShield) + get(Timber));
        set(IronShield, own(IronShield) + get(Iron) + get(Coal));
        set(LeatherArmor, own(LeatherArmor) + get(Leather));
        set(IronArmor, own(IronArmor) + get(Iron) + get(Coal));
        set(Axe, own(Axe) + 2.0f * get(Timber));
        set(Sword, own(Sword) + get(Iron) + get(Coal));
        set(Lance, own(Lance) + 2.0f * get(Timber));
        set(Pike, own(Pike) + get(Iron) + get(Coal));
        set(Bow, own(Bow) + 2.0f * get(Timber));
        set(Crossbow, own(Crossbow) + get(Iron) + get(Coal));
        set(Horse, own(Horse) + 4.0f * get(Corn));
        set(Fish, own(Fish) * nonRenew);
        return price;
    }

    struct Entry {
        int from = 1;
        int to = 1;
    };

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: market_ratios <output.json>\n");
        return 2;
    }
    constexpr float kTradeoffFactor = 2.2f; // MARKET_TRADEOFF_FACTOR
    const auto price = computePrices();

    std::array<std::array<Entry, kWareCount>, kWareCount> table{};
    std::string ties;
    int tieCount = 0;
    const auto nearTie = [](float quotient) {
        const float half = std::floor(quotient) + 0.5f;
        return std::fabs(quotient - half) <= 1e-5f * half;
    };

    for (int from = 0; from < kWareCount; ++from) {
        for (int to = 0; to < kWareCount; ++to) {
            if (from == to) {
                continue; // unselectable in game; stored as 1/1
            }
            const float costFrom = price[static_cast<std::size_t>(from)];
            const float costTo = price[static_cast<std::size_t>(to)] * kTradeoffFactor;
            const float cheaper = std::fmin(costFrom, costTo);
            const float quotientFrom = costTo / cheaper;
            const float quotientTo = costFrom / cheaper;
            // std::nearbyint rounds half to even in the default mode, like Delphi's Round.
            Entry entry{static_cast<int>(std::nearbyint(quotientFrom)),
                        static_cast<int>(std::nearbyint(quotientTo))};
            if (from == Trunk && to == GoldOre) {
                entry.from = 3; // Remake's hard-coded rule (r15472)
            }
            if (entry.from < 1 || entry.from > 255 || entry.to < 1 || entry.to > 255) {
                std::fprintf(stderr, "ratio out of range for %s -> %s\n", kKeys[from], kKeys[to]);
                return 1;
            }
            table[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)] = entry;
            for (const float quotient : {quotientFrom, quotientTo}) {
                if (quotient > 1.0f && nearTie(quotient)) {
                    ++tieCount;
                    char line[160];
                    std::snprintf(line, sizeof line, "%s -> %s: quotient %.7f\n", kKeys[from], kKeys[to],
                                  static_cast<double>(quotient));
                    std::fputs(line, stdout);
                    ties += std::string(ties.empty() ? "" : ", ") + "[\"" + kKeys[from] + "\", \"" +
                            kKeys[to] + "\"]";
                }
            }
        }
    }
    std::printf("near ties: %d\n", tieCount);

    std::ofstream out(argv[1], std::ios::binary);
    if (!out) {
        std::fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    out << "{\n  \"comment\": \"Generated by tools/market_ratios; do not edit. ratios[from][to] = "
           "[ratioFrom, ratioTo]"
           " (wares consumed, wares produced per trade), rows and columns in the order of 'wares'. The "
           "diagonal is 1/1."
           " nearTies lists pairs whose rounding sits within 1e-5 of x.5.\",\n";
    out << "  \"wares\": [";
    for (int i = 0; i < kWareCount; ++i) {
        out << (i ? ", " : "") << '"' << kKeys[i] << '"';
    }
    out << "],\n  \"ratios\": [\n";
    for (int from = 0; from < kWareCount; ++from) {
        out << "    [";
        for (int to = 0; to < kWareCount; ++to) {
            const Entry entry = table[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)];
            out << (to ? ", " : "") << '[' << entry.from << ',' << entry.to << ']';
        }
        out << ']' << (from + 1 < kWareCount ? "," : "") << '\n';
    }
    out << "  ],\n  \"nearTies\": [" << ties << "]\n}\n";
    return out ? 0 : 1;
}
