#include "match_saver.hpp"

#include "game_session.hpp"
#include "notice_log.hpp"

#include <kr/core/state_hasher.hpp>
#include <kr/core/version.hpp>
#include <kr/game/autosave.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <chrono>
#include <utility>

namespace kr::game {

    namespace {

        // The Load page's version column: short, as the column is narrow.
        std::string buildId() {
            const core::Version version = core::engineVersion();
            return std::to_string(version.major) + "." + std::to_string(version.minor) + "." +
                   std::to_string(version.patch);
        }

        // `base` with the running match's world, history and session state as they are now, without its
        // turns.
        content::SaveFile matchSave(content::SaveFile base, const GameSession& session,
                                    const Camera& camera) {
            content::SaveFile save = std::move(base);
            save.header.buildId = buildId(); // also for a resumed save: the build that wrote this file
            save.header.saveTime = std::chrono::duration_cast<std::chrono::seconds>(
                                       std::chrono::system_clock::now().time_since_epoch())
                                       .count();
            save.header.gameTicks = session.world().tickCount();
            save.session.camera = {.centreX = camera.centreX, .centreY = camera.centreY, .zoom = camera.zoom};
            save.startSnapshot = session.startSnapshot();
            save.commandLog = session.commandLog();
            save.world = sim::saveWorld(session.world());
            save.controllers = session.savedControllers();
            save.session.deletedMessages = session.deletedMessages();
            storeNotices(session.notices(), save.session);
            return save;
        }

    }

    void fillNetMatch(content::SaveNetMatch& match, const net::MatchStart& start, std::uint64_t stateHash,
                      const std::function<bool(std::uint8_t hand)>& inMatch) {
        match.mapKey = start.mapKey;
        match.mapHash = start.mapHash;
        match.speedTenths = start.speedTenths;
        match.stateHash = stateHash;
        for (const net::MatchStartSlot& slot : start.slots) {
            if (slot.kind == net::LobbySlotKind::Human) {
                match.hands.push_back({.hand = slot.hand,
                                       .location = slot.location,
                                       .team = slot.team,
                                       .color = slot.color,
                                       .name = slot.name,
                                       .inMatch = inMatch(slot.hand)});
            }
        }
    }

    MatchSaver::MatchSaver(std::optional<content::SaveFile> saveTemplate, content::SaveFile diagnosticBase,
                           std::filesystem::path savesDir, std::filesystem::path savesMpDir,
                           const data::GameplaySettings& gameplay, core::Logger& log)
        : m_saveTemplate(std::move(saveTemplate)), m_diagnosticBase(std::move(diagnosticBase)),
          m_savesDir(std::move(savesDir)), m_savesMpDir(std::move(savesMpDir)), m_gameplay(gameplay),
          m_log(log) {
    }

    bool MatchSaver::canSave() const noexcept {
        return m_saveTemplate.has_value();
    }

    const std::filesystem::path& MatchSaver::directory(const GameSession& session) const noexcept {
        return session.isNetworkMatch() ? m_savesMpDir : m_savesDir;
    }

    std::string MatchSaver::lastSaveName() const {
        return m_saveTemplate ? m_saveTemplate->session.lastSaveName : std::string{};
    }

    bool MatchSaver::saveAs(const std::string& name, GameSession& session, const Camera& camera) {
        if (!canSave()) {
            return false;
        }
        content::SaveFile save = currentSave(session, camera);
        save.session.lastSaveName = name;
        if (!writeNamedSave(directory(session), name, save)) {
            m_log.log(core::LogLevel::Warning, "cannot write the save {}", name);
            return false;
        }
        if (session.isNetworkMatch()) {
            m_events.lobbySavesChanged = true;
        } else {
            m_events.lastSaveName = name;
        }
        return true;
    }

    void MatchSaver::autosave(GameSession& session, const Camera& camera) {
        if (!canSave() || !m_gameplay.autosave) {
            return; // read at call time: the settings form can switch it during the match
        }
        const std::filesystem::path& target = directory(session);
        if (!writeAutosave(target, currentSave(session, camera))) {
            m_log.log(core::LogLevel::Warning, "cannot write an autosave to {}", target.string());
        } else if (session.isNetworkMatch()) {
            m_events.lobbySavesChanged = true;
        }
    }

    std::string MatchSaver::writeDiagnostic(std::uint64_t desyncTick, const GameSession& session,
                                            const Camera& camera) {
        const DiagnosticSaveResult written = writeDiagnosticSave(
            m_savesDir, desyncTick,
            matchSave(m_saveTemplate ? *m_saveTemplate : m_diagnosticBase, session, camera));
        if (!written.error.empty()) {
            m_log.log(core::LogLevel::Error, "cannot write the diagnostic save {}: {}", written.path.string(),
                      written.error);
            return {};
        }
        m_log.log(core::LogLevel::Info, "diagnostic save of the desync written to {}", written.path.string());
        return written.path.string();
    }

    SaveEvents MatchSaver::takeEvents() noexcept {
        return std::exchange(m_events, {});
    }

    content::SaveFile MatchSaver::currentSave(GameSession& session, const Camera& camera) const {
        // The saved world owns turn T, so the hash and turns block must both come after the seal.
        session.sealForSave();
        content::SaveFile save = matchSave(*m_saveTemplate, session, camera);
        save.turns = session.savedTurns();
        if (const auto& start = session.networkStart()) {
            core::StateHasher hasher;
            session.world().hashState(hasher);
            fillNetMatch(save.session.netMatch, *start, hasher.value(), [&session](std::uint8_t hand) {
                return session.world().handOutcome(hand) == sim::HandOutcome::Playing &&
                       !session.handDeparted(hand);
            });
        }
        return save;
    }

}
