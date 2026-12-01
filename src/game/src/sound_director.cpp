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

        constexpr std::array<std::string_view, 11> kSpeechNames{
            "select", "eat", "left", "right", "halve", "join", "halt", "send", "attack", "format", "storm"};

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

    void SoundDirector::setVoices(std::filesystem::path speechDir, data::UnitVoiceTable table) {
        m_speechDir = std::move(speechDir);
        m_voices = std::move(table);
        m_voiceClips.clear();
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
                                  std::optional<std::uint8_t> variant) {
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
        m_audio.playSound((*clips)[index % clips->size()]);
    }

    namespace {

        // The unit key of `unit`, empty when it is gone or its type is unknown.
        const std::string& keyOf(const sim::World& world, sim::EntityId<sim::Unit> unit) {
            static const std::string kNone;
            const sim::Unit* found = world.units().get(unit);
            const auto& types = world.unitDefinitions().types.types;
            const auto index = found ? static_cast<std::size_t>(found->type) : types.size();
            return index < types.size() ? types[index].key : kNone;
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
