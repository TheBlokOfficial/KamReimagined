#include <kr/game/pending_view.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <type_traits>
#include <variant>

namespace kr::game {

    namespace {

        // The tests of the sim's World::apply for one house, kept here so a command it would drop is not
        // shown; the drift test in tests/game/pending_view_test.cpp holds the two together.
        class Fold {
        public:
            Fold(const sim::World& world, sim::House& house) : m_world(world), m_house(house) {}

            template <class T> void operator()([[maybe_unused]] const T& command) {
                if constexpr (std::is_same_v<T, sim::SetRepair>) {
                    if (command.house == m_id) {
                        m_house.repair = command.on;
                    }
                } else if constexpr (std::is_same_v<T, sim::SetClosedForWorker>) {
                    foldClosed(command);
                } else if constexpr (std::is_same_v<T, sim::SetDeliveryMode>) {
                    if (command.house == m_id && done() && type().acceptsWares() &&
                        command.mode <= sim::DeliveryMode::TakeOut) {
                        m_house.pendingMode = command.mode;
                    }
                } else if constexpr (std::is_same_v<T, sim::SetWoodcutterMode>) {
                    foldWoodcutter(command);
                } else if constexpr (std::is_same_v<T, sim::SetHouseAccept>) {
                    foldAccept(command);
                } else if constexpr (std::is_same_v<T, sim::SetHouseTakeOut>) {
                    foldTakeOut(command);
                } else if constexpr (std::is_same_v<T, sim::SetBarracksRecruitAccept>) {
                    if (command.house == m_id && !type().equips.empty()) {
                        m_house.notAcceptRecruit = !command.accept;
                    }
                } else if constexpr (std::is_same_v<T, sim::SetWareOrder>) {
                    if (command.house == m_id && type().orders && command.slot < type().outputs.size() &&
                        command.slot < m_house.order.size()) {
                        m_house.order[command.slot] =
                            static_cast<std::uint16_t>(std::clamp(m_house.order[command.slot] + command.delta,
                                                                  0, static_cast<int>(sim::kMaxWareOrder)));
                    }
                } else if constexpr (std::is_same_v<T, sim::SetMarketWares>) {
                    foldMarketWares(command);
                }
            }

            void bind(sim::EntityId<sim::House> id) noexcept { m_id = id; }

        private:
            [[nodiscard]] const data::HouseTypeDefinition& type() const {
                return m_world.houseTypes().types[m_house.type];
            }
            [[nodiscard]] bool done() const noexcept { return m_house.buildState == sim::BuildState::Done; }
            [[nodiscard]] bool storeOrBarracks(bool& barracks) const {
                barracks = done() && type().accepts == data::HouseAccepts::Arms;
                return barracks || (done() && type().accepts == data::HouseAccepts::Any);
            }
            [[nodiscard]] bool arms(std::uint8_t ware) const {
                const auto& wares = m_world.wares().types;
                return ware < wares.size() && wares[ware].group == data::WareGroup::Arms;
            }

            void foldClosed(const sim::SetClosedForWorker& command) {
                const auto& economy = m_world.houseEconomy();
                bool barracks = false;
                static_cast<void>(storeOrBarracks(barracks));
                if (command.house == m_id && done() && m_house.type < economy.size() &&
                    economy[m_house.type].worker.has_value() && !barracks) {
                    m_house.closedForWorker = !m_house.closedForWorker;
                }
            }

            void foldWoodcutter(const sim::SetWoodcutterMode& command) {
                const auto& economy = m_world.houseEconomy();
                if (command.house != m_id || !done() || m_house.type >= economy.size() ||
                    command.mode > sim::WoodcutterMode::PlantOnly) {
                    return;
                }
                const auto works = [&](data::FieldWorkKind kind) {
                    const auto& fieldWork = economy[m_house.type].fieldWork;
                    return std::ranges::find(fieldWork, kind, &data::FieldWork::kind) != fieldWork.end();
                };
                if (works(data::FieldWorkKind::Chop) && works(data::FieldWorkKind::Plant)) {
                    m_house.woodcutterMode = command.mode;
                }
            }

            void foldAccept(const sim::SetHouseAccept& command) {
                if (command.house != m_id || command.ware >= sim::kWareCount) {
                    return;
                }
                if (done() && type().inputToggle) {
                    // The armor workshop flags its own inputs one by one.
                    const auto& economy = m_world.houseEconomy();
                    if (!command.all && m_house.type < economy.size() &&
                        std::ranges::find(economy[m_house.type].inputs, command.ware) !=
                            economy[m_house.type].inputs.end()) {
                        m_house.notAccept[command.ware] = !command.accept;
                    }
                    return;
                }
                setFlags(m_house.notAccept, command.ware, command.all, !command.accept);
            }

            void foldTakeOut(const sim::SetHouseTakeOut& command) {
                if (command.house == m_id && command.ware < sim::kWareCount) {
                    setFlags(m_house.notTakeOut, command.ware, command.all, !command.allow);
                }
            }

            // A store flags any ware, a barracks the arms wares only; `all` writes every ware it takes.
            void setFlags(std::array<bool, sim::kWareCount>& flags, std::uint8_t ware, bool all, bool value) {
                bool barracks = false;
                if (!storeOrBarracks(barracks) || (barracks && !arms(ware))) {
                    return;
                }
                for (std::uint8_t each = 0; each < sim::kWareCount; ++each) {
                    if (all ? !barracks || arms(each) : each == ware) {
                        flags[each] = value;
                    }
                }
            }

            void foldMarketWares(const sim::SetMarketWares& command) {
                const auto valid = [](std::uint8_t ware) {
                    return ware < sim::kWareCount || ware == sim::kNoWare;
                };
                if (command.house != m_id || !done() || !type().market ||
                    m_world.marketRatios().wareKeys.empty() || m_house.marketAmount > 0 ||
                    !valid(command.ware) || command.side > sim::MarketSide::To) {
                    return;
                }
                const bool from = command.side == sim::MarketSide::From;
                std::uint8_t& side = from ? m_house.marketFrom : m_house.marketTo;
                std::uint8_t& other = from ? m_house.marketTo : m_house.marketFrom;
                if (command.ware != sim::kNoWare && other == command.ware) {
                    other = sim::kNoWare;
                }
                side = command.ware;
            }

            const sim::World& m_world;
            sim::House& m_house;
            sim::EntityId<sim::House> m_id{};
        };

    }

    std::optional<sim::House> pendingHouse(const sim::World& world, sim::EntityId<sim::House> id) {
        if (!world.houses().isAlive(id)) {
            return std::nullopt;
        }
        std::optional<sim::House> view = *world.houses().get(id);
        Fold fold(world, *view);
        fold.bind(id);
        for (const sim::IssuedCommand& issued : world.pendingCommands()) {
            // The sim runs a command with its issuer's hand, so only the owner's commands reach the house.
            if (issued.hand == view->owner) {
                std::visit(fold, issued.command);
            }
        }
        return view;
    }

}
