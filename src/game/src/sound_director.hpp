#pragma once

#include <kr/audio/audio.hpp>
#include <kr/data/house_work_sounds.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/data/unit_voices.hpp>
#include <kr/data/worker_step_sounds.hpp>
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
            Storm,
            Battle,
            Death
        };

        // Registers the effects it plays from `bank` on `audio`, which outlives it; a missing clip stays
        // mute.
        SoundDirector(audio::Audio& audio, const data::SoundBank& bank);

        // `ticks[i]` is the tick `events[i]` was raised in (GameSession::frameEventTicks()); the listener is
        // the camera centre in tiles. Battle and economy sounds in the fog of `localHand` stay mute. An empty
        // `events` (a paused frame) plays nothing.
        void onFrame(std::span<const sim::WorldEvent> events, std::span<const std::uint32_t> ticks,
                     const sim::World& world, std::uint8_t localHand, float listenerX, float listenerY);

        // Turns on the unit voices (ADR-0028): `speechDir` is packs/speech/<loc> of the game's data. The
        // clips load on first use; without it, or for a missing file, units stay mute.
        void setVoices(std::filesystem::path speechDir, data::UnitVoiceTable table);

        // Turns on the house work sounds (ADR-0028) of `table`, registering its effects from `bank`.
        void setHouseWork(data::HouseWorkSoundTable table, const data::SoundBank& bank);

        // Turns on the worker step sounds (ADR-0028) of `table`, registering its effects from `bank`.
        void setWorkerSteps(data::WorkerStepSoundTable table, const data::SoundBank& bank);

        // Registers the market trade sound (Remake's Sounds\Buildings\MarketPlace\Trade.wav); without it
        // trades stay mute.
        void setTradeSound(const data::SoundClip& clip);

        enum class ChatCue : std::uint8_t { Open, Close, Arrive, Team, System };
        // Registers the clip for one chat cue. A cue without a loaded clip is silent.
        void setChatSound(ChatCue cue, const data::SoundClip& clip);
        // Plays a chat cue at full UI gain without distance attenuation.
        void playChat(ChatCue cue);

        // The local hand's group orders in `commands` speak with the voice of the group's first member.
        void onOrders(std::span<const sim::Command> commands, const sim::World& world);

        // The local player selected `unit` (the shown member of a group, or a citizen): its select speech.
        void onSelect(const sim::World& world, sim::EntityId<sim::Unit> unit);

        // An attack alert sounding (AlertTracker) in game tick `tick`: one of its spoken alerts
        // (`<citiz|town|units>NN.wav` in the speech dir), non-attenuated; mute without the files.
        void playAlert(sim::AlertKind kind, std::uint32_t tick);

        // Registers the victory or defeat sound (Remake's Sounds\Misc wav) the local hand's outcome plays.
        void setOutcomeSound(bool victory, const data::SoundClip& clip);

        // The message notice (Remake's gain 2, non-attenuated) of the local
        // hand's message, dropped when another one sounded within 100 ms. The present sim message events call
        // it (not for a lost hand); the HUD message slice calls it for the rest (troop hungry, script
        // messages). Script messages come at Remake's gain 4.
        void playMessageNotice(float gain = 2.0F);

        // The message window's Open (true) or Close (false) sound at gain 1.
        void playMessageWindow(bool open);

        // A non-attenuated UI sound by Remake ordinal (place marker, cant place, click) at `gain`; mute when
        // the clip is not loaded.
        void playUi(std::size_t ordinal, float gain);

        // Once per frame with the frame's wall-clock seconds: unfades the music when the outcome sound ends.
        void update(float seconds);

        // The effect picked by a stateless hash of (event tick, entity slot, event kind), so the same events
        // give the same sound on every run; `count` > 0.
        [[nodiscard]] static std::uint32_t pick(std::uint32_t tick, std::uint32_t entity, std::uint32_t kind,
                                                std::uint32_t count) noexcept;

    private:
        // A world position in tiles.
        using Spot = std::pair<float, float>;

        void play(std::size_t ordinal, Spot at);
        // Audio clamps only the final level (volume x attenuation x gain) to 1, as OpenAL did for Remake.
        void play(std::size_t ordinal, Spot at, float gain);
        void loadEffect(const data::SoundBank& bank, std::size_t ordinal);
        void playHouseWork(const sim::World& world, const sim::HouseWorkSound& sound);
        void playWorkerStep(const sim::World& world, const sim::WorkerStepSound& sound);
        void playBeastNoise(std::uint32_t tick, const sim::World& world, const sim::BeastNoise& noise);
        void playStrike(bool hit, std::uint32_t tick, std::uint32_t attacker, sim::TilePos tile);
        // Remake's MakeSound: the 1-in-20 battle cry of `attacker`, then its draw sound (a ranged unit) or
        // the strike (`strike` set: hit or miss), at `tile` and all mute in its fog.
        void playFight(std::uint32_t tick, const sim::World& world, std::uint8_t localHand,
                       sim::EntityId<sim::Unit> attacker, sim::TilePos tile, std::optional<bool> strike);
        void playDeath(std::uint32_t tick, const sim::World& world, const sim::UnitDied& died);

        // The variants of one (folder, speech): empty when the folder has none.
        const std::vector<audio::SoundId>& voiceClips(const std::string& folder, Speech speech);
        // `variant` is taken modulo the variant count, a random one when empty; `at` set: a world voice at
        // gain 4, else a non-attenuated one.
        void playVoice(const std::string& unitKey, Speech speech, std::optional<std::uint32_t> variant,
                       std::optional<Spot> at = std::nullopt);

        // The local hand won or lost: its outcome sound plays once, the music fades for its length.
        void playOutcome(bool victory);

        struct OutcomeSound {
            audio::SoundId id;
            float seconds = 0.0F;
        };

        audio::Audio& m_audio;
        std::optional<OutcomeSound> m_victory;
        std::optional<OutcomeSound> m_defeat;
        // Seconds the music stays faded; 0 when it is not.
        float m_fadeLeft = 0.0F;
        std::optional<std::int64_t> m_lastNoticeMs;
        std::optional<audio::SoundId> m_trade;
        std::array<std::optional<audio::SoundId>, static_cast<std::size_t>(ChatCue::System) + 1> m_chatSounds;
        std::filesystem::path m_speechDir;
        data::UnitVoiceTable m_voices;
        data::HouseWorkSoundTable m_houseWork;
        data::WorkerStepSoundTable m_workerSteps;
        std::map<std::pair<std::string, Speech>, std::vector<audio::SoundId>> m_voiceClips;
        // By sim::AlertKind, loaded on first use.
        std::array<std::optional<std::vector<audio::SoundId>>, 3> m_alertClips;
        // Picks the variant of a voice; presentation only, never the sim's RNG.
        std::uint32_t m_voiceRandom = 0x2545f491U;
        // Indexed by the effect's ordinal in sounds.dat (TKMSoundEffectOriginal).
        std::array<std::optional<audio::SoundId>, 74> m_effects;
    };

}
