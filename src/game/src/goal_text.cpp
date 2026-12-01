#include <kr/game/goal_text.hpp>
#include <kr/game/group_panel.hpp>
#include <kr/game/hand_name.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <span>
#include <utility>

namespace kr::game {

    namespace {

        // The house names, or Troops for a set of several unit types, or the unit's name; and how many of
        // them the hand has now (finished houses plus living units, as the goal itself counts).
        std::string subjectOf(const sim::World& world, const sim::ConditionNode& node,
                              const data::LocalizedTexts& texts) {
            std::string houses;
            const auto& houseTypes = world.houseTypes().types;
            for (std::uint64_t bits = node.houses; bits != 0; bits &= bits - 1U) {
                const auto type = static_cast<std::size_t>(std::countr_zero(bits));
                houses +=
                    (houses.empty() ? "" : ", ") +
                    (type < houseTypes.size() ? texts.text(houseTypes[type].scriptId) : std::string("?"));
            }
            std::string subject = houses.empty() ? std::string() : texts.text(kGoalMainBuildingsText, houses);
            if (node.units != 0) {
                const auto& unitTypes = world.unitDefinitions().types.types;
                const auto first = static_cast<std::size_t>(std::countr_zero(node.units));
                const std::string units = std::popcount(node.units) > 1 || first >= unitTypes.size()
                                              ? texts.text(kGoalTroopsText)
                                              : texts.text(kUnitNameFirstText + unitTypes[first].datRecord);
                subject += (subject.empty() ? "" : ", ") + units;
            }
            return subject;
        }

        std::uint32_t countOf(const sim::HandStats& stats, const sim::ConditionNode& node) {
            std::uint32_t total = 0;
            for (std::uint64_t bits = node.houses; bits != 0; bits &= bits - 1U) {
                const auto type = static_cast<std::size_t>(std::countr_zero(bits));
                total += type < stats.houses.size() ? stats.houses[type].quantity : 0;
            }
            for (std::uint64_t bits = node.units; bits != 0; bits &= bits - 1U) {
                const auto type = static_cast<std::size_t>(std::countr_zero(bits));
                total += type < stats.units.size() ? stats.units[type].quantity : 0;
            }
            return total;
        }

        bool isLeaf(const sim::ConditionNode& node) {
            return node.kind != sim::ConditionKind::All && node.kind != sim::ConditionKind::Any;
        }

        bool compare(sim::CompareOp op, std::uint32_t value, std::uint32_t target) {
            switch (op) {
            case sim::CompareOp::Equal:
                return value == target;
            case sim::CompareOp::AtLeast:
                return value >= target;
            case sim::CompareOp::AtMost:
                return value <= target;
            }
            return false;
        }

        std::uint32_t countAt(const sim::World& world, const sim::ConditionNode& node, std::uint8_t hand) {
            return hand < sim::kMaxPlayers ? countOf(world.handStats(hand), node) : 0;
        }

        bool satisfied(const sim::World& world, const sim::ConditionNode& node, std::uint8_t hand) {
            switch (node.kind) {
            case sim::ConditionKind::Count:
                return compare(node.op, countAt(world, node, hand), node.value);
            case sim::ConditionKind::Outcome:
                return world.handOutcome(hand) == node.outcome;
            case sim::ConditionKind::Time:
                return compare(node.op, world.tickCount(), node.value);
            default:
                return false;
            }
        }

        // Minutes and seconds, "75:00": a goal clock runs in minutes, and the progress column is narrow.
        std::string formatMinutes(std::int64_t ticks) {
            const std::int64_t seconds = ticks / 10;
            return std::to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") +
                   std::to_string(seconds % 60);
        }

        // A leaf (or, for an unknown shape, a "..." placeholder) with the hands it stands for.
        struct Item {
            sim::ConditionNode leaf{};
            std::vector<std::uint8_t> hands{};
            std::uint8_t depth = 0;
            bool heading = false;
            bool unknown = false;
        };

        // A goal's rows that stay together when the groups are ordered: a leaf, or an Any heading with its
        // children.
        struct Block {
            sim::GoalKind kind = sim::GoalKind::Victory;
            std::vector<Item> items{};
        };

        Block leafBlock(sim::GoalKind kind, const sim::ConditionNode& node, bool unknown) {
            Block block{.kind = kind};
            Item item{.leaf = node, .unknown = unknown};
            item.hands.push_back(node.hand);
            block.items.push_back(std::move(item));
            return block;
        }

        // The direct children of nodes[index], by pre-order subtree sizes; a bad size cannot loop or overrun.
        std::vector<std::size_t> childrenOf(const std::vector<sim::ConditionNode>& nodes, std::size_t index) {
            std::vector<std::size_t> children;
            const std::size_t end =
                std::min(index + std::max<std::size_t>(nodes[index].size, 1), nodes.size());
            for (std::size_t at = index + 1; at < end; at += std::max<std::size_t>(nodes[at].size, 1)) {
                children.push_back(at);
            }
            return children;
        }

        void collect(const sim::Goal& goal, std::vector<Block>& blocks) {
            const auto& nodes = goal.nodes;
            if (nodes.empty()) {
                blocks.push_back(leafBlock(goal.kind, {}, true));
                return;
            }
            const auto anyBlock = [&](std::size_t index) {
                Block block{.kind = goal.kind};
                block.items.push_back({.heading = true});
                for (const std::size_t child : childrenOf(nodes, index)) {
                    Item item{.leaf = nodes[child], .depth = 1, .unknown = !isLeaf(nodes[child])};
                    item.hands.push_back(nodes[child].hand);
                    block.items.push_back(std::move(item));
                }
                blocks.push_back(std::move(block));
            };
            if (isLeaf(nodes[0])) {
                blocks.push_back(leafBlock(goal.kind, nodes[0], false));
            } else if (nodes[0].kind == sim::ConditionKind::Any) {
                anyBlock(0);
            } else {
                const std::vector<std::size_t> children = childrenOf(nodes, 0);
                if (children.empty()) {
                    blocks.push_back(leafBlock(goal.kind, {}, true));
                }
                for (const std::size_t child : children) {
                    if (isLeaf(nodes[child])) {
                        blocks.push_back(leafBlock(goal.kind, nodes[child], false));
                    } else if (nodes[child].kind == sim::ConditionKind::Any) {
                        anyBlock(child);
                    } else {
                        blocks.push_back(leafBlock(goal.kind, {}, true));
                    }
                }
            }
        }

        bool sameButHand(sim::ConditionNode a, sim::ConditionNode b) {
            a.hand = 0;
            b.hand = 0;
            return a == b;
        }

        // A lone leaf at the top level can take the hands of an equal one from another goal.
        bool mergeable(const Block& block) {
            return block.items.size() == 1 && !block.items.front().unknown;
        }

        // 0 own hand, 1 ally, 2 enemy, 3 no hand (Time, unknown).
        int rankOf(const sim::World& world, std::uint8_t local, const Block& block) {
            const Item& first =
                block.items.front().heading && block.items.size() > 1 ? block.items[1] : block.items.front();
            if (first.heading || first.unknown || first.leaf.kind == sim::ConditionKind::Time) {
                return 3;
            }
            int rank = 3;
            for (const std::uint8_t hand : first.hands) {
                const int own = hand == local                                        ? 0
                                : world.alliance(local, hand) == sim::Alliance::Ally ? 1
                                                                                     : 2;
                rank = std::min(rank, own);
            }
            return rank;
        }

        struct Owner {
            std::string name;
            std::string possessive;
        };

        // "You", "Allies" or "Enemies" when every hand of a merged row is of that kind, else one hand's name.
        Owner ownerOf(const sim::World& world, std::uint8_t local, const std::vector<std::uint8_t>& hands,
                      const data::LocalizedTexts& texts) {
            const auto all = [&](auto&& test) { return std::all_of(hands.begin(), hands.end(), test); };
            const auto possessive = [](const std::string& name) {
                return name + (name.ends_with('s') ? "'" : "'s");
            };
            if (all([&](std::uint8_t hand) { return hand == local; })) {
                const std::string you = handOwnerName(local, local, texts);
                return {you, "Your"};
            }
            if (hands.size() > 1 && all([&](std::uint8_t hand) {
                    return hand != local && world.alliance(local, hand) == sim::Alliance::Ally;
                })) {
                return {"Allies", "Allies'"};
            }
            if (hands.size() > 1 && all([&](std::uint8_t hand) {
                    return hand != local && world.alliance(local, hand) == sim::Alliance::Enemy;
                })) {
                return {"Enemies", "Enemies'"};
            }
            const std::string name =
                hands.size() == 1 ? handOwnerName(hands.front(), local, texts) : std::string("Players");
            return {name, possessive(name)};
        }

        GoalRow describeItem(const sim::World& world, std::uint8_t local, const Item& item,
                             const data::LocalizedTexts& texts) {
            GoalRow row;
            row.depth = item.depth;
            if (item.heading) {
                row.heading = true;
                row.text = "One of:";
                return row;
            }
            if (item.unknown) {
                row.text = "...";
                return row;
            }
            const sim::ConditionNode& node = item.leaf;
            const Owner owner = ownerOf(world, local, item.hands, texts);
            row.met = std::all_of(item.hands.begin(), item.hands.end(),
                                  [&](std::uint8_t hand) { return satisfied(world, node, hand); });
            std::string progress;
            if (node.kind == sim::ConditionKind::Count) {
                std::uint32_t total = 0;
                std::uint32_t least = std::numeric_limits<std::uint32_t>::max();
                for (const std::uint8_t hand : item.hands) {
                    const std::uint32_t count = countAt(world, node, hand);
                    total += count;
                    least = std::min(least, count);
                }
                const std::string subject = subjectOf(world, node, texts);
                const std::string target = std::to_string(node.value);
                if (node.op == sim::CompareOp::Equal && node.value == 0) {
                    row.text = owner.possessive + " " + subject + " " + texts.text(kGoalDestroyedText);
                    progress = std::to_string(total) + " left";
                } else if (node.op == sim::CompareOp::AtLeast && node.value == 1 && item.hands.size() == 1 &&
                           item.hands.front() == local) {
                    row.text = owner.possessive + " " + subject + " " + texts.text(kGoalSavedText);
                } else if (node.op == sim::CompareOp::AtMost) {
                    row.text = owner.name + ": Keep " + subject + " at most " + target;
                    progress = std::to_string(least) + " now";
                } else {
                    row.text = owner.name + ": Have " + (node.op == sim::CompareOp::Equal ? "exactly " : "") +
                               target + " " + subject;
                    progress = std::to_string(least) + "/" + target;
                }
            } else if (node.kind == sim::ConditionKind::Time) {
                row.text = texts.text(kGoalTimeText) + " " + formatMinutes(node.value);
                if (world.tickCount() < node.value) {
                    progress = formatMinutes(node.value - world.tickCount()) + " left";
                }
            } else if (node.outcome == sim::HandOutcome::Won) {
                row.text = owner.name + " wins";
            } else {
                row.text = owner.name + " defeated";
                if (item.hands.size() > 1) {
                    const auto left =
                        std::count_if(item.hands.begin(), item.hands.end(), [&](std::uint8_t hand) {
                            return world.handOutcome(hand) != sim::HandOutcome::Lost;
                        });
                    progress = std::to_string(left) + " left";
                }
            }
            row.progress = row.met ? "done" : progress;
            return row;
        }

    }

    std::string describeGoalsBanner(const sim::World& world, std::uint8_t hand,
                                    const data::LocalizedTexts& texts) {
        const sim::HandOutcome outcome = world.handOutcome(hand);
        if (outcome == sim::HandOutcome::Playing) {
            return {};
        }
        return texts.text(outcome == sim::HandOutcome::Won ? kGoalVictoryText : kGoalDefeatText);
    }

    std::vector<GoalRow> describeGoals(const sim::World& world, std::uint8_t hand,
                                       const data::LocalizedTexts& texts) {
        std::vector<Block> blocks;
        for (const sim::Goal& goal : world.goals(hand)) {
            collect(goal, blocks);
        }
        // Equal leaves of different hands share one row, whichever goal they came from.
        std::vector<Block> merged;
        for (Block& block : blocks) {
            const auto same = std::find_if(merged.begin(), merged.end(), [&](const Block& other) {
                return mergeable(block) && mergeable(other) && other.kind == block.kind &&
                       sameButHand(other.items.front().leaf, block.items.front().leaf);
            });
            if (same == merged.end()) {
                merged.push_back(std::move(block));
                continue;
            }
            auto& hands = same->items.front().hands;
            if (std::find(hands.begin(), hands.end(), block.items.front().hands.front()) == hands.end()) {
                hands.push_back(block.items.front().hands.front());
            }
        }
        std::vector<std::pair<int, std::size_t>> order;
        for (std::size_t i = 0; i < merged.size(); ++i) {
            const int group = merged[i].kind == sim::GoalKind::Victory ? 0 : 1;
            order.emplace_back(group * 4 + rankOf(world, hand, merged[i]), i);
        }
        std::stable_sort(order.begin(), order.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        std::vector<GoalRow> rows;
        for (const auto& [key, index] : order) {
            for (const Item& item : merged[index].items) {
                GoalRow row = describeItem(world, hand, item, texts);
                row.group =
                    merged[index].kind == sim::GoalKind::Victory ? GoalGroup::Victory : GoalGroup::Defeat;
                rows.push_back(std::move(row));
            }
        }
        return rows;
    }

}
