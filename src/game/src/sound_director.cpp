#include "sound_director.hpp"

#include <kr/sim/combat_policy.hpp>

#include <type_traits>
#include <variant>

namespace kr::game {

    namespace {

        // Ordinals of TKMSoundEffectOriginal (R:12-68); the melee tables are Remake's
        // MELEE_SOUND_HIT and MELEE_SOUND_MISS (KM_UnitActionFight.pas:52-60).
        constexpr std::size_t kTreeDown = 28;
        constexpr std::size_t kHouseDestroy = 71;
        constexpr std::array<std::size_t, 15> kMeleeHit{34, 35, 36, 41, 42, 44, 45, 46,
                                                        47, 48, 49, 50, 55, 56, 57};
        constexpr std::array<std::size_t, 9> kMeleeMiss{37, 38, 39, 40, 43, 51, 52, 53, 54};

        enum EventKind : std::uint32_t { KindStrike = 1, KindHouseStruck = 2 };

        constexpr std::uint32_t mix(std::uint32_t value) noexcept {
            value ^= value >> 16;
            value *= 0x7feb352dU;
            value ^= value >> 15;
            value *= 0x846ca68bU;
            value ^= value >> 16;
            return value;
        }

    }

    SoundDirector::SoundDirector(audio::Audio& audio, const data::SoundBank& bank) : m_audio(audio) {
        const auto load = [&](std::size_t ordinal) {
            if (const data::SoundClip* clip = bank.clip(ordinal)) {
                m_effects[ordinal] = m_audio.addSound(clip->samples, clip->sampleRate);
            }
        };
        load(kTreeDown);
        load(kHouseDestroy);
        for (const std::size_t ordinal : kMeleeHit) {
            load(ordinal);
        }
        for (const std::size_t ordinal : kMeleeMiss) {
            load(ordinal);
        }
    }

    std::uint32_t SoundDirector::pick(std::uint32_t tick, std::uint32_t entity, std::uint32_t kind,
                                      std::uint32_t count) noexcept {
        return mix(mix(tick) ^ mix(entity * 0x9e3779b9U + kind)) % count;
    }

    void SoundDirector::play(std::size_t ordinal, float tileX, float tileY) {
        if (ordinal < m_effects.size() && m_effects[ordinal]) {
            (void)m_audio.playSoundAt(*m_effects[ordinal], tileX, tileY);
        }
    }

    void SoundDirector::playStrike(bool hit, std::uint32_t tick, std::uint32_t attacker, sim::TilePos tile) {
        const float x = static_cast<float>(tile.x) + 0.5F;
        const float y = static_cast<float>(tile.y) + 0.5F;
        if (hit) {
            play(kMeleeHit[pick(tick, attacker, KindStrike, kMeleeHit.size())], x, y);
        } else {
            play(kMeleeMiss[pick(tick, attacker, KindStrike, kMeleeMiss.size())], x, y);
        }
    }

    void SoundDirector::onFrame(std::uint32_t tick, std::span<const sim::WorldEvent> events,
                                const sim::World& world, std::uint8_t localHand, float listenerX,
                                float listenerY) {
        m_audio.setListener(listenerX, listenerY);
        for (const sim::WorldEvent& event : events) {
            std::visit(
                [&](const auto& e) {
                    using Event = std::decay_t<decltype(e)>;
                    // Battle sounds start only on a tile the local hand sees without fog (Remake's
                    // MakeSound, KM_UnitActionFight.pas:172).
                    if constexpr (std::is_same_v<Event, sim::MeleeStrike>) {
                        if (sim::fullyRevealed(world, localHand, e.tile)) {
                            playStrike(e.hit, tick, e.attacker.slot, e.tile);
                        }
                    } else if constexpr (std::is_same_v<Event, sim::HouseStruck>) {
                        // A warrior hitting a house plays the strike's hit sound at the attacker.
                        if (sim::fullyRevealed(world, localHand, e.tile)) {
                            playStrike(true, tick, e.attacker.slot + KindHouseStruck, e.tile);
                        }
                    } else if constexpr (std::is_same_v<Event, sim::HouseDestroyed>) {
                        play(kHouseDestroy, static_cast<float>(e.tiles.x0 + e.tiles.x1) * 0.5F,
                             static_cast<float>(e.tiles.y0 + e.tiles.y1) * 0.5F);
                    } else if constexpr (std::is_same_v<Event, sim::TreeFelled>) {
                        play(kTreeDown, static_cast<float>(e.tile.x) + 0.5F,
                             static_cast<float>(e.tile.y) + 0.5F);
                    }
                },
                event);
        }
    }

}
