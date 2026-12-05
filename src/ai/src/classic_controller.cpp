#include <kr/ai/classic_controller.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/sim/group.hpp>

#include <algorithm>
#include <optional>
#include <utility>

namespace kr::ai {

    namespace {

        // Version 2: the group holding each defence position (S1a-3); version 1 had no state.
        constexpr std::uint32_t kStateVersion = 2;
        constexpr std::size_t kIdBytes = 8;

    }

    ClassicController::ClassicController(data::AiSetup setup)
        : m_setup(std::move(setup)), m_positionGroups(m_setup.defence.size()) {
    }

    void ClassicController::update(const sim::PlayerView& view, CommandSink& sink) {
        if (!isClassicCycleTick(view.tickCount(), sink.hand())) {
            return;
        }
        fillDefencePositions(view, sink);
    }

    void ClassicController::fillDefencePositions(const sim::PlayerView& view, CommandSink& sink) {
        std::vector<sim::EntityId<sim::Group>> living;
        std::vector<sim::EntityId<sim::Group>> idle;
        view.forEachOwnGroup([&](sim::EntityId<sim::Group> id, const sim::Group& group) {
            living.push_back(id);
            if (group.order == sim::GroupOrder::None) {
                idle.push_back(id);
            }
        });
        for (sim::EntityId<sim::Group>& holder : m_positionGroups) {
            if (!holder.empty() && std::ranges::find(living, holder) == living.end()) {
                holder = {};
            }
        }
        for (const sim::EntityId<sim::Group> group : idle) {
            const std::optional<data::UnitGroupType> type = view.groupType(group);
            const std::optional<sim::TilePos> from = view.leaderTile(group);
            if (!type || !from || std::ranges::find(m_positionGroups, group) != m_positionGroups.end()) {
                continue;
            }
            std::optional<std::size_t> best;
            std::int32_t bestDistance = 0;
            for (std::size_t index = 0; index < m_setup.defence.size(); ++index) {
                const data::AiDefencePosition& position = m_setup.defence[index];
                const sim::TilePos tile{position.x, position.y};
                if (!m_positionGroups[index].empty() || position.groupType != *type) {
                    continue;
                }
                // Strictly closer only, so a tie keeps the earlier position in the list.
                const std::int32_t distance = sim::diagLength100(*from, tile);
                if ((!best || distance < bestDistance) && view.canGroupWalkTo(group, tile)) {
                    best = index;
                    bestDistance = distance;
                }
            }
            if (best) {
                const data::AiDefencePosition& position = m_setup.defence[*best];
                m_positionGroups[*best] = group;
                static_cast<void>(sink.issue(
                    sim::OrderGroupWalk{.group = group,
                                        .tile = {position.x, position.y},
                                        .direction = static_cast<sim::Direction>(position.direction)}));
            }
        }
    }

    std::uint32_t ClassicController::kind() const noexcept {
        return kClassicControllerKind;
    }

    std::uint32_t ClassicController::setupVersion() const noexcept {
        return data::kAiSetupVersion;
    }

    std::vector<std::byte> ClassicController::saveSetup() const {
        return data::saveAiSetup(m_setup);
    }

    std::uint32_t ClassicController::stateVersion() const noexcept {
        return kStateVersion;
    }

    std::vector<std::byte> ClassicController::saveState() const {
        core::BinaryWriter writer;
        writer.writeU32(static_cast<std::uint32_t>(m_positionGroups.size()));
        for (const sim::EntityId<sim::Group> group : m_positionGroups) {
            writer.writeU32(group.slot);
            writer.writeU32(group.generation);
        }
        return writer.takeBuffer();
    }

    bool ClassicController::restoreState(std::uint32_t version, std::span<const std::byte> bytes) {
        if (version != kStateVersion) {
            return false;
        }
        core::BinaryReader reader(bytes);
        const std::uint32_t count = reader.readU32();
        if (!reader.ok() || count != m_setup.defence.size() || reader.remaining() != count * kIdBytes) {
            return false;
        }
        std::vector<sim::EntityId<sim::Group>> groups(count);
        for (sim::EntityId<sim::Group>& group : groups) {
            group.slot = reader.readU32();
            group.generation = reader.readU32();
            // One encoding of the empty id, and a group holds at most one position.
            if ((group.generation == 0 && group.slot != 0) ||
                (!group.empty() && std::ranges::count(groups, group) > 1)) {
                return false;
            }
        }
        m_positionGroups = std::move(groups);
        return true;
    }

    std::unique_ptr<Controller> makeController(std::uint32_t kind, std::uint32_t setupVersion,
                                               std::span<const std::byte> setup) {
        if (kind != kClassicControllerKind) {
            return nullptr;
        }
        std::optional<data::AiSetup> aiSetup = data::loadAiSetup(setupVersion, setup);
        if (!aiSetup) {
            return nullptr;
        }
        return std::make_unique<ClassicController>(std::move(*aiSetup));
    }

}
