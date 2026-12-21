#include "sound_director.hpp"

#include <kr/audio/spatial.hpp>
#include <kr/sim/combat_policy.hpp>

#include <algorithm>
#include <chrono>
#include <type_traits>
#include <variant>

namespace kr::game {

    namespace {

        // Ordinals of TKMSoundEffectOriginal (R:12-68); the melee tables are Remake's
        // MELEE_SOUND_HIT and MELEE_SOUND_MISS (KM_UnitActionFight.pas:52-60).
        constexpr std::size_t kTreeDown = 28;
        constexpr std::size_t kHouseDestroy = 71;
        constexpr std::size_t kMessageNotice = 33;
        constexpr std::size_t kPlaceMarker = 8;
        constexpr std::size_t kClick = 9;
        constexpr std::size_t kCantPlace = 30;
        constexpr std::size_t kMessageOpen = 31;
        constexpr std::size_t kMessageClose = 32;
        // Remake's music fade for victory and defeat (KM_Music.pas:110).
        constexpr float kMusicFadeSeconds = 2.0F;
        constexpr std::array<std::size_t, 15> kMeleeHit{34, 35, 36, 41, 42, 44, 45, 46,
                                                        47, 48, 49, 50, 55, 56, 57};
        constexpr std::array<std::size_t, 9> kMeleeMiss{37, 38, 39, 40, 43, 51, 52, 53, 54};
        // By data::ProjectileKind (Arrow, Bolt, SlingRock): the aim sound (Remake's MakeSound), the launch
        // and the hit (KM_Projectiles.pas:68-69); 0 is none, a slinger's launch is its aim sound.
        constexpr std::array<std::size_t, 3> kDraw{58, 61, 73};
        constexpr std::array<std::size_t, 3> kLaunch{62, 60, 0};
        constexpr std::size_t kArrowHit = 59;
        // Positional unit voices (battle cry, death) play at gain 4 (sound.md "Voices").
        constexpr float kVoiceGain = 4.0F;
        // A strike or an aim sound carries a battle cry one time in this many (KM_UnitActionFight.pas:168).
        constexpr std::uint32_t kBattleCryChance = 20;

        constexpr std::array<std::string_view, 13> kSpeechNames{
            "select", "eat",    "left",   "right", "halve",  "join", "halt",
            "send",   "attack", "format", "storm", "battle", "death"};

        // The cry's roll and its variant take separate kinds: one hash would tie the variant to the roll.
        enum EventKind : std::uint32_t {
            KindStrike = 1,
            KindHouseStruck = 2,
            KindBattleCry = 3,
            KindDeath = 4,
            KindCryVoice = 5,
            KindAlert = 6,
            KindBeast = 7
        };

        // The spoken alert files by sim::AlertKind (Remake's NotificationSoundFile, KM_ResSound.pas:193).
        constexpr std::array<std::string_view, 3> kAlertNames{"citiz", "town", "units"};

        std::pair<float, float> centreOf(sim::TilePos tile) noexcept {
            return {static_cast<float>(tile.x) + 0.5F, static_cast<float>(tile.y) + 0.5F};
        }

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
        const auto load = [&](std::size_t ordinal) { loadEffect(bank, ordinal); };
        load(kTreeDown);
        load(kHouseDestroy);
        load(kMessageNotice);
        for (const std::size_t ordinal : {kPlaceMarker, kClick, kCantPlace, kMessageOpen, kMessageClose}) {
            load(ordinal);
        }
        for (const std::size_t ordinal : kMeleeHit) {
            load(ordinal);
        }
        for (const std::size_t ordinal : kMeleeMiss) {
            load(ordinal);
        }
        for (const auto& table : {kDraw, kLaunch}) {
            for (const std::size_t ordinal : table) {
                if (ordinal != 0) {
                    load(ordinal);
                }
            }
        }
        load(kArrowHit);
    }

    void SoundDirector::loadEffect(const data::SoundBank& bank, std::size_t ordinal) {
        if (ordinal < m_effects.size() && !m_effects[ordinal]) {
            if (const data::SoundClip* clip = bank.clip(ordinal)) {
                m_effects[ordinal] = m_audio.addSound(clip->samples, clip->sampleRate);
            }
        }
    }

    void SoundDirector::setHouseWork(data::HouseWorkSoundTable table, const data::SoundBank& bank) {
        m_houseWork = std::move(table);
        for (const auto& [key, sounds] : m_houseWork.houses) {
            for (const data::HouseWorkSound& sound : sounds) {
                loadEffect(bank, sound.effect);
            }
        }
        for (const auto& [key, effects] : m_houseWork.beastNoises) {
            for (const std::uint8_t effect : effects) {
                loadEffect(bank, effect);
            }
        }
    }

    void SoundDirector::playBeastNoise(std::uint32_t tick, const sim::World& world,
                                       const sim::BeastNoise& noise) {
        const auto& types = world.houseTypes().types;
        if (noise.type >= types.size()) {
            return;
        }
        const auto house = m_houseWork.beastNoises.find(types[noise.type].key);
        if (house == m_houseWork.beastNoises.end()) {
            return;
        }
        // Remake's Random(4) per noise; the house and slot make the noises of one tick differ.
        const auto& effects = house->second;
        const std::uint32_t index = pick(tick, noise.house.slot * 8U + noise.slot, KindBeast,
                                         static_cast<std::uint32_t>(effects.size()));
        play(effects[index], centreOf(noise.tile));
    }

    void SoundDirector::setTradeSound(const data::SoundClip& clip) {
        m_trade = m_audio.addSound(clip.samples, clip.sampleRate);
    }

    void SoundDirector::setChatSound(ChatCue cue, const data::SoundClip& clip) {
        m_chatSounds[static_cast<std::size_t>(cue)] = m_audio.addSound(clip.samples, clip.sampleRate);
    }

    void SoundDirector::playChat(ChatCue cue) {
        if (const auto& sound = m_chatSounds[static_cast<std::size_t>(cue)]) {
            m_audio.playSound(*sound);
        }
    }

    void SoundDirector::playHouseWork(const sim::World& world, const sim::HouseWorkSound& sound) {
        const auto& types = world.houseTypes().types;
        if (sound.type >= types.size()) {
            return;
        }
        const auto house = m_houseWork.houses.find(types[sound.type].key);
        if (house == m_houseWork.houses.end()) {
            return;
        }
        for (const data::HouseWorkSound& entry : house->second) {
            if (entry.work == sound.work && std::ranges::find(entry.steps, sound.step) != entry.steps.end()) {
                play(entry.effect, centreOf(sound.tile), static_cast<float>(entry.gainPercent) / 100.0F);
            }
        }
    }

    void SoundDirector::setWorkerSteps(data::WorkerStepSoundTable table, const data::SoundBank& bank) {
        m_workerSteps = std::move(table);
        for (const auto& [key, sounds] : m_workerSteps.units) {
            for (const data::WorkerStepSound& sound : sounds) {
                loadEffect(bank, sound.effect);
            }
        }
    }

    void SoundDirector::playWorkerStep(const sim::World& world, const sim::WorkerStepSound& sound) {
        const auto& types = world.unitDefinitions().types.types;
        const auto type = static_cast<std::size_t>(sound.type);
        if (type >= types.size()) {
            return;
        }
        const auto unit = m_workerSteps.units.find(types[type].key);
        if (unit == m_workerSteps.units.end()) {
            return;
        }
        const auto facing = static_cast<data::UnitDirection>(sound.direction);
        for (const data::WorkerStepSound& entry : unit->second) {
            if (entry.anim == sound.anim && std::ranges::find(entry.steps, sound.step) != entry.steps.end() &&
                (entry.directions >> static_cast<unsigned>(facing) & 1U) != 0) {
                play(entry.effect, centreOf(sound.tile), static_cast<float>(entry.gainPercent) / 100.0F);
            }
        }
    }

    void SoundDirector::setVoices(std::filesystem::path speechDir, data::UnitVoiceTable table) {
        m_speechDir = std::move(speechDir);
        m_voices = std::move(table);
        m_voiceClips.clear();
        m_alertClips = {};
    }

    void SoundDirector::playAlert(sim::AlertKind kind, std::uint32_t tick) {
        const auto index = static_cast<std::size_t>(kind);
        if (m_speechDir.empty() || index >= m_alertClips.size()) {
            return;
        }
        auto& clips = m_alertClips[index];
        if (!clips) {
            // The variants are the consecutive files <name>00, <name>01, ... that exist.
            clips.emplace();
            for (int n = 0; n < 100; ++n) {
                const std::string name =
                    std::string(kAlertNames[index]) + (n < 10 ? "0" : "") + std::to_string(n) + ".wav";
                const auto wav = data::readWavFile(m_speechDir / name);
                if (!wav.clip) {
                    break;
                }
                clips->push_back(m_audio.addSound(wav.clip->samples, wav.clip->sampleRate));
            }
        }
        if (!clips->empty()) {
            const auto count = static_cast<std::uint32_t>(clips->size());
            m_audio.playSound((*clips)[pick(tick, static_cast<std::uint32_t>(index), KindAlert, count)]);
        }
    }

    const std::vector<audio::SoundId>& SoundDirector::voiceClips(const std::string& folder, Speech speech) {
        const auto [slot, fresh] = m_voiceClips.try_emplace({folder, speech});
        if (fresh) {
            // The variants are the consecutive files <speech>0, <speech>1, ... that exist.
            const std::string name(kSpeechNames[static_cast<std::size_t>(speech)]);
            for (int n = 0;; ++n) {
                const auto wav =
                    data::readWavFile(m_speechDir / folder / (name + std::to_string(n) + ".wav"));
                if (!wav.clip) {
                    break;
                }
                slot->second.push_back(m_audio.addSound(wav.clip->samples, wav.clip->sampleRate));
            }
        }
        return slot->second;
    }

    void SoundDirector::playVoice(const std::string& unitKey, Speech speech,
                                  std::optional<std::uint32_t> variant, std::optional<Spot> at) {
        if (m_speechDir.empty()) {
            return;
        }
        const auto folder = m_voices.folders.find(unitKey);
        if (folder == m_voices.folders.end()) {
            return;
        }
        const std::vector<audio::SoundId>* clips = &voiceClips(folder->second, speech);
        if (clips->empty()) {
            if (const auto backup = m_voices.backups.find(unitKey); backup != m_voices.backups.end()) {
                clips = &voiceClips(backup->second, speech);
            }
        }
        if (clips->empty()) {
            return;
        }
        std::size_t index = variant.value_or(0);
        if (!variant) {
            m_voiceRandom = m_voiceRandom * 1664525U + 1013904223U;
            index = (m_voiceRandom >> 8) % clips->size();
        }
        const audio::SoundId clip = (*clips)[index % clips->size()];
        if (at) {
            (void)m_audio.playSoundAt(clip, at->first, at->second, kVoiceGain);
        } else {
            m_audio.playSound(clip);
        }
    }

    namespace {

        // The unit key of `type`, empty when it is unknown.
        const std::string& keyOfType(const sim::World& world, std::size_t type) {
            static const std::string kNone;
            const auto& types = world.unitDefinitions().types.types;
            return type < types.size() ? types[type].key : kNone;
        }

        // The unit key of `unit`, empty when it is gone or its type is unknown.
        const std::string& keyOf(const sim::World& world, sim::EntityId<sim::Unit> unit) {
            const sim::Unit* found = world.units().get(unit);
            return keyOfType(world, found ? static_cast<std::size_t>(found->type) : SIZE_MAX);
        }

        struct GroupSpeech {
            sim::EntityId<sim::Group> group;
            SoundDirector::Speech speech;
        };

        std::optional<GroupSpeech> speechOf(const sim::Command& command) {
            using Speech = SoundDirector::Speech;
            return std::visit(
                [](const auto& c) -> std::optional<GroupSpeech> {
                    using Order = std::decay_t<decltype(c)>;
                    if constexpr (std::is_same_v<Order, sim::OrderGroupWalk>) {
                        return GroupSpeech{c.group, Speech::Send};
                    } else if constexpr (std::is_same_v<Order, sim::OrderGroupAttackUnit> ||
                                         std::is_same_v<Order, sim::OrderGroupAttackHouse>) {
                        return GroupSpeech{c.group, Speech::Attack};
                    } else if constexpr (std::is_same_v<Order, sim::OrderGroupHalt>) {
                        return GroupSpeech{c.group, Speech::Halt};
                    } else if constexpr (std::is_same_v<Order, sim::OrderGroupFormation>) {
                        if (c.turnSteps != 0) {
                            return GroupSpeech{c.group, c.turnSteps < 0 ? Speech::Left : Speech::Right};
                        }
                        if (c.rowDelta != 0) {
                            return GroupSpeech{c.group, Speech::Format};
                        }
                        return std::nullopt;
                    } else if constexpr (std::is_same_v<Order, sim::OrderGroupStorm>) {
                        return GroupSpeech{c.group, Speech::Storm};
                    } else if constexpr (std::is_same_v<Order, sim::OrderGroupFeed>) {
                        return GroupSpeech{c.group, Speech::Eat};
                    } else if constexpr (std::is_same_v<Order, sim::OrderGroupSplit>) {
                        return GroupSpeech{c.group, Speech::Halve};
                    } else if constexpr (std::is_same_v<Order, sim::OrderGroupLink>) {
                        return GroupSpeech{c.group, Speech::Join};
                    } else {
                        return std::nullopt;
                    }
                },
                command);
        }

    }

    void SoundDirector::onOrders(std::span<const sim::Command> commands, const sim::World& world) {
        for (const sim::Command& command : commands) {
            const auto order = speechOf(command);
            const sim::Group* group = order ? world.groups().get(order->group) : nullptr;
            if (group != nullptr && !group->members.empty()) {
                playVoice(keyOf(world, group->members.front()), order->speech, std::nullopt);
            }
        }
    }

    void SoundDirector::onSelect(const sim::World& world, sim::EntityId<sim::Unit> unit) {
        const std::string& key = keyOf(world, unit);
        if (const auto citizen = m_voices.citizens.find(key); citizen != m_voices.citizens.end()) {
            playVoice(citizen->second.voice, Speech::Select, citizen->second.select);
        } else {
            playVoice(key, Speech::Select, std::nullopt);
        }
    }
    std::uint32_t SoundDirector::pick(std::uint32_t tick, std::uint32_t entity, std::uint32_t kind,
                                      std::uint32_t count) noexcept {
        return mix(mix(tick) ^ mix(entity * 0x9e3779b9U + kind)) % count;
    }

    void SoundDirector::setOutcomeSound(bool victory, const data::SoundClip& clip) {
        (victory ? m_victory : m_defeat) =
            OutcomeSound{m_audio.addSound(clip.samples, clip.sampleRate),
                         static_cast<float>(clip.samples.size()) / static_cast<float>(clip.sampleRate)};
    }

    void SoundDirector::playMessageNotice(float gain) {
        const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::steady_clock::now().time_since_epoch())
                               .count();
        if (!m_effects[kMessageNotice] || (m_lastNoticeMs && !audio::admitNotice(*m_lastNoticeMs, nowMs))) {
            return;
        }
        m_lastNoticeMs = nowMs;
        m_audio.playSound(*m_effects[kMessageNotice], gain);
    }

    void SoundDirector::playMessageWindow(bool open) {
        playUi(open ? kMessageOpen : kMessageClose, 1.0F);
    }

    void SoundDirector::playUi(std::size_t ordinal, float gain) {
        if (ordinal < m_effects.size() && m_effects[ordinal]) {
            m_audio.playSound(*m_effects[ordinal], gain);
        }
    }

    void SoundDirector::playOutcome(bool victory) {
        const auto& sound = victory ? m_victory : m_defeat;
        // Remake fades the music only for a sound that plays, which needs SFX volume above 0.
        if (!sound || m_audio.sfxVolume() <= 0.0F) {
            return;
        }
        m_audio.playSound(sound->id);
        m_audio.fadeMusic(kMusicFadeSeconds);
        m_fadeLeft = sound->seconds;
    }

    void SoundDirector::update(float seconds) {
        if (m_fadeLeft > 0.0F) {
            m_fadeLeft -= seconds;
            if (m_fadeLeft <= 0.0F) {
                m_audio.unfadeMusic(kMusicFadeSeconds);
            }
        }
    }

    void SoundDirector::play(std::size_t ordinal, Spot at) {
        play(ordinal, at, 1.0F);
    }

    void SoundDirector::play(std::size_t ordinal, Spot at, float gain) {
        if (ordinal != 0 && ordinal < m_effects.size() && m_effects[ordinal]) {
            (void)m_audio.playSoundAt(*m_effects[ordinal], at.first, at.second, gain);
        }
    }

    void SoundDirector::playStrike(bool hit, std::uint32_t tick, std::uint32_t attacker, sim::TilePos tile) {
        if (hit) {
            play(kMeleeHit[pick(tick, attacker, KindStrike, kMeleeHit.size())], centreOf(tile));
        } else {
            play(kMeleeMiss[pick(tick, attacker, KindStrike, kMeleeMiss.size())], centreOf(tile));
        }
    }

    void SoundDirector::playFight(std::uint32_t tick, const sim::World& world, std::uint8_t localHand,
                                  sim::EntityId<sim::Unit> attacker, sim::TilePos tile,
                                  std::optional<bool> strike) {
        // Rolled before the fog check, as Remake draws it on every call; stateless, so no stream advances.
        const bool cry = pick(tick, attacker.slot, KindBattleCry, kBattleCryChance) == 0;
        if (!world.fog().isVisible(localHand, tile)) {
            return;
        }
        if (cry) {
            playVoice(keyOf(world, attacker), Speech::Battle,
                      pick(tick, attacker.slot, KindCryVoice, UINT32_MAX), centreOf(tile));
        }
        if (strike) {
            playStrike(*strike, tick, attacker.slot, tile);
        } else if (const sim::Unit* unit = world.units().get(attacker)) {
            if (const data::RangedUnitRules* rules = sim::rangedRulesOf(world, *unit)) {
                play(kDraw[static_cast<std::size_t>(rules->projectile)], centreOf(tile));
            }
        }
    }

    void SoundDirector::playDeath(std::uint32_t tick, const sim::World& world, const sim::UnitDied& died) {
        // An evicted worker removed at once (no killer, no die animation) and animals stay mute.
        if (died.killerHand == sim::kNoHand || died.owner == sim::kNatureOwner) {
            return;
        }
        const std::string& key = keyOfType(world, static_cast<std::size_t>(died.type));
        if (const auto citizen = m_voices.citizens.find(key); citizen != m_voices.citizens.end()) {
            playVoice(citizen->second.voice, Speech::Death, citizen->second.death, centreOf(died.tile));
        } else {
            playVoice(key, Speech::Death, pick(tick, died.unit.slot, KindDeath, UINT32_MAX),
                      centreOf(died.tile));
        }
    }

    void SoundDirector::onFrame(std::span<const sim::WorldEvent> events, std::span<const std::uint32_t> ticks,
                                const sim::World& world, std::uint8_t localHand, float listenerX,
                                float listenerY) {
        m_audio.setListener(listenerX, listenerY);
        for (std::size_t i = 0; i < events.size() && i < ticks.size(); ++i) {
            const std::uint32_t tick = ticks[i];
            std::visit(
                [&](const auto& e) {
                    using Event = std::decay_t<decltype(e)>;
                    // Battle sounds start only on a tile the local hand sees without fog (Remake's
                    // MakeSound, KM_UnitActionFight.pas:172).
                    if constexpr (std::is_same_v<Event, sim::MeleeStrike>) {
                        playFight(tick, world, localHand, e.attacker, e.tile, e.hit);
                    } else if constexpr (std::is_same_v<Event, sim::RangedAim>) {
                        // The event has no tile: a shooter gone by the frame's end stays mute.
                        if (const sim::Unit* unit = world.units().get(e.unit)) {
                            playFight(tick, world, localHand, e.unit, unit->next, std::nullopt);
                        }
                    } else if constexpr (std::is_same_v<Event, sim::HouseStruck>) {
                        // A warrior hitting a house plays the strike's hit sound at the attacker.
                        if (world.fog().isVisible(localHand, e.tile)) {
                            playStrike(true, tick, e.attacker.slot + KindHouseStruck, e.tile);
                        }
                    } else if constexpr (std::is_same_v<Event, sim::ProjectileFired>) {
                        if (world.fog().isVisible(localHand, e.from)) {
                            play(kLaunch[static_cast<std::size_t>(e.type)], centreOf(e.from));
                        }
                    } else if constexpr (std::is_same_v<Event, sim::ProjectileNear>) {
                        if (world.fog().isVisible(localHand, e.target)) {
                            play(kArrowHit, centreOf(e.target));
                        }
                    } else if constexpr (std::is_same_v<Event, sim::UnitDied>) {
                        if (world.fog().isVisible(localHand, e.tile)) {
                            playDeath(tick, world, e);
                        }
                    } else if constexpr (std::is_same_v<Event, sim::HouseDestroyed>) {
                        play(kHouseDestroy, {static_cast<float>(e.tiles.x0 + e.tiles.x1) * 0.5F,
                                             static_cast<float>(e.tiles.y0 + e.tiles.y1) * 0.5F});
                    } else if constexpr (std::is_same_v<Event, sim::TreeFelled>) {
                        // Economy sounds are fog-gated too (KM_Terrain.pas:3244, KM_Houses.pas:2074).
                        if (world.fog().isVisible(localHand, e.tile)) {
                            play(kTreeDown, centreOf(e.tile));
                        }
                    } else if constexpr (std::is_same_v<Event, sim::HouseWorkSound>) {
                        if (world.fog().isVisible(localHand, e.tile)) {
                            playHouseWork(world, e);
                        }
                    } else if constexpr (std::is_same_v<Event, sim::WorkerStepSound>) {
                        if (world.fog().isVisible(localHand, e.tile)) {
                            playWorkerStep(world, e);
                        }
                    } else if constexpr (std::is_same_v<Event, sim::BeastNoise>) {
                        if (world.fog().isVisible(localHand, e.tile)) {
                            playBeastNoise(tick, world, e);
                        }
                    } else if constexpr (std::is_same_v<Event, sim::MarketTraded>) {
                        // Remake plays it at the entrance (KM_HouseMarket.pas:272) without its fog check; it
                        // is fog-gated like the other economy sounds. A market gone by the frame's end stays
                        // mute.
                        const sim::House* house = world.houses().get(e.house);
                        if (m_trade && house != nullptr) {
                            const sim::TilePos tile{.x = house->x, .y = house->y};
                            if (world.fog().isVisible(localHand, tile)) {
                                const Spot at = centreOf(tile);
                                (void)m_audio.playSoundAt(*m_trade, at.first, at.second, 1.0F);
                            }
                        }
                    } else if constexpr (std::is_same_v<Event, sim::HouseUnstaffed> ||
                                         std::is_same_v<Event, sim::HouseExhausted> ||
                                         std::is_same_v<Event, sim::WareOrderCompleted>) {
                        // Remake drops a message of a hand that has lost (KM_Game.pas ShowMessage).
                        if (e.owner == localHand && world.handOutcome(localHand) != sim::HandOutcome::Lost) {
                            playMessageNotice();
                        }
                    } else if constexpr (std::is_same_v<Event, sim::TroopHungry>) {
                        if (e.hand == localHand && world.handOutcome(localHand) != sim::HandOutcome::Lost) {
                            playMessageNotice();
                        }
                    } else if constexpr (std::is_same_v<Event, sim::HandWon> ||
                                         std::is_same_v<Event, sim::HandLost>) {
                        if (e.hand == localHand) {
                            playOutcome(std::is_same_v<Event, sim::HandWon>);
                        }
                    }
                },
                events[i]);
        }
    }

}
