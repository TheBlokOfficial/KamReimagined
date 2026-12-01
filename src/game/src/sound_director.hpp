#pragma once

#include <kr/audio/audio.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/data/unit_voices.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_event.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::game {

    // Turns the frame's sim events into world sounds (ADR-0028). It holds the listener (the camera) and the
    // effect handles; the slot and distance limits are `audio`'s. Nothing here enters the sim state.
    class SoundDirector {
    public:
        // The speeches of a unit voice, named as their files (`<name><N>.wav`), in this order.
        enum class Speech : std::uint8_t {
            Select,
            Eat,
            Left,
            Right,
            Halve,
            Join,
            Halt,
            Send,
            Attack,
            Format,
            Storm
        };

        // Registers the effects it plays from `bank` on `audio`, which outlives it; a missing clip stays
        // mute.
        SoundDirector(audio::Audio& audio, const data::SoundBank& bank);

        // `tick` is the world's tick count after the frame; the listener is the camera centre in tiles.
        // Strikes in the fog of `localHand` stay mute. An empty `events` (a paused frame) plays nothing.
        void onFrame(std::uint32_t tick, std::span<const sim::WorldEvent> events, const sim::World& world,
                     std::uint8_t localHand, float listenerX, float listenerY);

        // Turns on the unit voices (ADR-0028): `speechDir` is data/sfx/speech.<loc> of the game install. The
        // clips load on first use; without it, or for a missing file, units stay mute.
        void setVoices(std::filesystem::path speechDir, data::UnitVoiceTable table);

        // The local hand's group orders in `commands` speak with the voice of the group's first member.
        void onOrders(std::span<const sim::Command> commands, const sim::World& world);

        // The local player selected `unit` (the shown member of a group, or a citizen): its select speech.
        void onSelect(const sim::World& world, sim::EntityId<sim::Unit> unit);

        // The effect picked by a stateless hash of (tick, entity slot, event kind), so the same events give
        // the same sound on every run; `count` > 0.
        [[nodiscard]] static std::uint32_t pick(std::uint32_t tick, std::uint32_t entity, std::uint32_t kind,
                                                std::uint32_t count) noexcept;

    private:
        void play(std::size_t ordinal, float tileX, float tileY);
        void playStrike(bool hit, std::uint32_t tick, std::uint32_t attacker, sim::TilePos tile);

        // The variants of one (folder, speech): empty when the folder has none.
        const std::vector<audio::SoundId>& voiceClips(const std::string& folder, Speech speech);
        void playVoice(const std::string& unitKey, Speech speech, std::optional<std::uint8_t> variant);

        audio::Audio& m_audio;
        std::filesystem::path m_speechDir;
        data::UnitVoiceTable m_voices;
        std::map<std::pair<std::string, Speech>, std::vector<audio::SoundId>> m_voiceClips;
        // Picks the variant of a voice; presentation only, never the sim's RNG.
        std::uint32_t m_voiceRandom = 0x2545f491U;
        // Indexed by the effect's ordinal in sounds.dat (TKMSoundEffectOriginal).
        std::array<std::optional<audio::SoundId>, 73> m_effects;
    };

}
