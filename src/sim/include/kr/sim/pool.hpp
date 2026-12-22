#pragma once

#include <kr/sim/entity_id.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace kr::sim {

    // Lifecycle of a Pool slot; the values are part of the save format.
    enum class SlotState : std::uint8_t {
        Free = 0,
        Alive = 1,
        Dying = 2, // killed this tick: still resolvable, freed by the next sweep()
    };

    // Per-type entity storage (ADR-0002, point 6). Slots live in one vector and are never moved, so a slot
    // index is stable for the entity's whole life and doubles as the index of dense per-slot arrays (e.g. the
    // render snapshot). Everything is deterministic: freed slots are reused LIFO from an explicit free-list,
    // iteration is by increasing slot index, and the free-list order is saved with the slots.
    //
    // Death is two-step: kill() marks the entity Dying at once, so the rest of the tick still sees (and can
    // retarget away from) it; sweep() at the end of the tick frees every Dying slot.
    //
    // T must be default-constructible (freed slots are reset to T{}, loaded slots start as T{}) and provide
    // the archive visit() (core/archive.hpp) to be saved or hashed.
    template <class T> class Pool {
    public:
        using Id = EntityId<T>;

        // maxSlots caps the slot vector; create() fails once every slot is taken.
        explicit Pool(std::uint32_t maxSlots) noexcept : m_maxSlots(maxSlots) {}

        // Returns the empty id when the pool is full.
        Id create(T value) {
            if (!m_freeSlots.empty()) {
                const std::uint32_t index = m_freeSlots.back();
                Slot& slot = m_slots[index];
                slot.value = std::move(value);
                slot.state = SlotState::Alive;
                m_freeSlots.pop_back();
                ++m_aliveCount;
                return {index, slot.generation};
            }
            if (m_slots.size() >= m_maxSlots) {
                return {};
            }
            const auto index = static_cast<std::uint32_t>(m_slots.size());
            m_slots.push_back(Slot{.generation = 1, .state = SlotState::Alive, .value = std::move(value)});
            ++m_aliveCount;
            return {index, 1};
        }

        // nullptr for an empty, stale or freed id. A Dying entity still resolves (ADR-0002, point 6).
        [[nodiscard]] T* get(Id id) noexcept {
            Slot* slot = findSlot(id);
            return slot != nullptr ? &slot->value : nullptr;
        }
        [[nodiscard]] const T* get(Id id) const noexcept {
            const Slot* slot = findSlot(id);
            return slot != nullptr ? &slot->value : nullptr;
        }

        // False for Dying entities, unlike get().
        [[nodiscard]] bool isAlive(Id id) const noexcept {
            const Slot* slot = findSlot(id);
            return slot != nullptr && slot->state == SlotState::Alive;
        }

        // Marks a living entity Dying; returns false if the id is not alive (already dying, stale, empty).
        bool kill(Id id) noexcept {
            Slot* slot = findSlot(id);
            if (slot == nullptr || slot->state != SlotState::Alive) {
                return false;
            }
            slot->state = SlotState::Dying;
            --m_aliveCount;
            return true;
        }

        // Frees a living entity at once, leaving Dying ones as they are; its slot is the first reused. False
        // and no change if the id is not alive.
        bool erase(Id id) {
            if (!isAlive(id)) {
                return false;
            }
            --m_aliveCount;
            release(id.slot);
            return true;
        }

        // Frees every Dying slot in increasing slot order, so the highest one is the first reused.
        void sweep() {
            for (std::uint32_t index = 0; index < m_slots.size(); ++index) {
                if (m_slots[index].state == SlotState::Dying) {
                    release(index);
                }
            }
        }

        // f(Id, T&) for Alive and Dying entities, by increasing slot index. f must not create entities.
        template <class F> void forEach(F&& f) { forEachIn(*this, f, true); }
        template <class F> void forEach(F&& f) const { forEachIn(*this, f, true); }
        // Same, Alive entities only.
        template <class F> void forEachAlive(F&& f) { forEachIn(*this, f, false); }
        template <class F> void forEachAlive(F&& f) const { forEachIn(*this, f, false); }

        // Number of Alive entities (Dying ones are not counted).
        [[nodiscard]] std::size_t size() const noexcept { return m_aliveCount; }
        // Slots ever allocated, free ones included: the extent of per-slot arrays.
        [[nodiscard]] std::uint32_t slotCount() const noexcept {
            return static_cast<std::uint32_t>(m_slots.size());
        }
        [[nodiscard]] std::uint32_t maxSlots() const noexcept { return m_maxSlots; }
        // How many create() calls succeed from now on (Dying slots are not free until sweep()).
        [[nodiscard]] std::uint32_t capacityLeft() const noexcept {
            return static_cast<std::uint32_t>(m_freeSlots.size()) + (m_maxSlots - slotCount());
        }

        // The slot the next create() takes, while capacityLeft() > 0; lets a random stream keyed by the new
        // entity's slot decide whether to create it.
        [[nodiscard]] std::uint32_t nextSlot() const noexcept {
            return m_freeSlots.empty() ? slotCount() : m_freeSlots.back();
        }

        // Id of the entity in `slot` (Alive or Dying); the empty id for a free or unallocated slot.
        [[nodiscard]] Id idAt(std::uint32_t slot) const noexcept {
            if (slot >= m_slots.size() || m_slots[slot].state == SlotState::Free) {
                return {};
            }
            return {slot, m_slots[slot].generation};
        }

        // Archive description (core/archive.hpp). Slot numbers, holes, generations and the free-list order
        // are all preserved. A failed load leaves `self` unchanged.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            if constexpr (Ar::kLoading) {
                Pool loaded(self.m_maxSlots);
                visitFields(ar, loaded);
                if (ar.ok()) {
                    self = std::move(loaded);
                }
            } else {
                visitFields(ar, self);
            }
        }

    private:
        struct Slot {
            std::uint32_t generation = 0;
            SlotState state = SlotState::Free;
            T value{};
        };

        // Wrapping skips 0, the empty generation. An id kept across 2^32 reuses of one slot would resolve
        // again; that is accepted.
        static constexpr std::uint32_t nextGeneration(std::uint32_t generation) noexcept {
            return generation == std::numeric_limits<std::uint32_t>::max() ? 1 : generation + 1;
        }

        static constexpr bool isValidState(SlotState state) noexcept {
            return static_cast<std::uint8_t>(state) <= static_cast<std::uint8_t>(SlotState::Dying);
        }

        void release(std::uint32_t index) {
            Slot& slot = m_slots[index];
            slot.state = SlotState::Free;
            slot.value = T{};
            slot.generation = nextGeneration(slot.generation);
            m_freeSlots.push_back(index);
        }

        [[nodiscard]] const Slot* findSlot(Id id) const noexcept {
            if (id.empty() || id.slot >= m_slots.size()) {
                return nullptr;
            }
            const Slot& slot = m_slots[id.slot];
            return slot.state != SlotState::Free && slot.generation == id.generation ? &slot : nullptr;
        }
        [[nodiscard]] Slot* findSlot(Id id) noexcept {
            return const_cast<Slot*>(std::as_const(*this).findSlot(id));
        }

        template <class Self, class F> static void forEachIn(Self& self, F& f, bool includeDying) {
            // create() inside f could reallocate the slots under the reference passed to f.
            const std::size_t slotCount = self.m_slots.size();
            for (std::uint32_t index = 0; index < slotCount; ++index) {
                auto& slot = self.m_slots[index];
                if (slot.state == SlotState::Alive || (includeDying && slot.state == SlotState::Dying)) {
                    f(Id{index, slot.generation}, slot.value);
                    assert(self.m_slots.size() == slotCount && "Pool: entity created during forEach");
                }
            }
        }

        template <class Ar, class Self> static void visitFields(Ar& ar, Self& self) {
            ar.marker("pool");
            auto slotCount = static_cast<std::uint32_t>(self.m_slots.size());
            ar.count(slotCount, self.m_maxSlots);
            if constexpr (Ar::kLoading) {
                self.m_slots.resize(slotCount);
            }
            for (auto& slot : self.m_slots) {
                ar.value(slot.generation);
                ar.value(slot.state);
                ar.check(slot.generation != 0 && isValidState(slot.state));
                if (!ar.ok()) {
                    return;
                }
                if (slot.state != SlotState::Free) {
                    T::visit(ar, slot.value);
                }
            }

            auto freeCount = static_cast<std::uint32_t>(self.m_freeSlots.size());
            ar.count(freeCount, slotCount);
            if constexpr (Ar::kLoading) {
                self.m_freeSlots.resize(freeCount);
            }
            for (auto& index : self.m_freeSlots) {
                ar.value(index);
            }
            if constexpr (Ar::kLoading) {
                ar.check(self.freeListMatchesSlots());
                self.m_aliveCount = self.countSlots(SlotState::Alive);
            }
        }

        // The free-list must name every Free slot exactly once and nothing else; anything else would hand
        // out a live slot twice or leak a free one.
        [[nodiscard]] bool freeListMatchesSlots() const {
            std::vector<bool> listed(m_slots.size(), false);
            for (const std::uint32_t index : m_freeSlots) {
                if (index >= m_slots.size() || listed[index] || m_slots[index].state != SlotState::Free) {
                    return false;
                }
                listed[index] = true;
            }
            return m_freeSlots.size() == countSlots(SlotState::Free);
        }

        [[nodiscard]] std::size_t countSlots(SlotState state) const noexcept {
            std::size_t count = 0;
            for (const Slot& slot : m_slots) {
                count += slot.state == state ? 1U : 0U;
            }
            return count;
        }

        std::vector<Slot> m_slots;
        std::vector<std::uint32_t> m_freeSlots; // back() is reused first
        std::uint32_t m_maxSlots = 0;
        std::size_t m_aliveCount = 0;
    };

}
