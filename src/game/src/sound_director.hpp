#pragma once

#include <kr/audio/audio.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_event.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace kr::game {

    // Turns the frame's sim events into world sounds (ADR-0028). It holds the listener (the camera) and the
    // effect handles; the slot and distance limits are `audio`'s. Nothing here enters the sim state.
    class SoundDirector {
    public:
        // Registers the effects it plays from `bank` on `audio`, which outlives it; a missing clip stays
        // mute.
        SoundDirector(audio::Audio& audio, const data::SoundBank& bank);

        // `tick` is the world's tick count after the frame; the listener is the camera centre in tiles.
        // Strikes in the fog of `localHand` stay mute. An empty `events` (a paused frame) plays nothing.
        void onFrame(std::uint32_t tick, std::span<const sim::WorldEvent> events, const sim::World& world,
                     std::uint8_t localHand, float listenerX, float listenerY);

        // The effect picked by a stateless hash of (tick, entity slot, event kind), so the same events give
        // the same sound on every run; `count` > 0.
        [[nodiscard]] static std::uint32_t pick(std::uint32_t tick, std::uint32_t entity, std::uint32_t kind,
                                                std::uint32_t count) noexcept;

    private:
        void play(std::size_t ordinal, float tileX, float tileY);
        void playStrike(bool hit, std::uint32_t tick, std::uint32_t attacker, sim::TilePos tile);

        audio::Audio& m_audio;
        // Indexed by the effect's ordinal in sounds.dat (TKMSoundEffectOriginal).
        std::array<std::optional<audio::SoundId>, 73> m_effects;
    };

}
