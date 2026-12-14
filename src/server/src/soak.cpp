#include <kr/content/command_loop.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/server/soak.hpp>

#include <charconv>
#include <format>
#include <utility>
#include <variant>

namespace kr::server {

    namespace {

        // The two ends of the loopback: the host's end reaches the observer under kObserverPeer, the
        // observer's end the host under kHostPeer.
        constexpr net::PeerId kHostPeer = 0;
        constexpr net::PeerId kObserverPeer = 1;

        bool parseNumber(std::string_view text, std::uint64_t& value) {
            const char* end = text.data() + text.size();
            const auto [ptr, error] = std::from_chars(text.data(), end, value);
            return !text.empty() && error == std::errc{} && ptr == end;
        }

        std::uint64_t stateHash(const sim::World& world) {
            core::StateHasher hasher;
            world.hashState(hasher);
            return hasher.value();
        }

    }

    std::string_view usage() noexcept {
        return "usage: kam_reimagined_server [options]\n"
               "  --data-dir <dir>     the game's data dir (with packs/)\n"
               "  --map <file.map>     the mission to run\n"
               "  --seed <n>           the match seed\n"
               "  --ticks <n>          ticks to run\n"
               "  --hash-every <n>     log the state hash every n ticks (n >= 1)\n"
               "  --log <file>         the log file, truncated per run\n"
               "  --dynamic-fog        dynamic fog of war\n"
               "  --help               this text\n";
    }

    ParsedOptions parseOptions(std::span<const std::string_view> args, const SoakOptions& defaults) {
        SoakOptions options = defaults;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string_view flag = args[i];
            if (flag == "--help") {
                return {.options = std::nullopt, .error = {}, .help = true};
            }
            if (flag == "--dynamic-fog") {
                options.dynamicFog = true;
                continue;
            }
            const bool takesValue = flag == "--data-dir" || flag == "--map" || flag == "--seed" ||
                                    flag == "--ticks" || flag == "--hash-every" || flag == "--log";
            if (!takesValue) {
                return {.options = std::nullopt,
                        .error = std::format("unknown argument '{}'", flag),
                        .help = false};
            }
            if (i + 1 == args.size()) {
                return {
                    .options = std::nullopt, .error = std::format("{} needs a value", flag), .help = false};
            }
            const std::string_view value = args[++i];
            if (flag == "--data-dir") {
                options.dataDir = value;
            } else if (flag == "--map") {
                options.mapPath = value;
            } else if (flag == "--log") {
                options.logFile = value;
            } else {
                std::uint64_t number = 0;
                if (!parseNumber(value, number) || (flag == "--hash-every" && number == 0)) {
                    return {.options = std::nullopt,
                            .error = std::format("{} has a bad value '{}'", flag, value),
                            .help = false};
                }
                if (flag == "--seed") {
                    options.seed = number;
                } else if (flag == "--ticks") {
                    options.ticks = number;
                } else {
                    options.hashEvery = number;
                }
            }
        }
        return {.options = std::move(options), .error = {}, .help = false};
    }

    std::string hashLineText(std::uint64_t tick, std::uint64_t hash) {
        return std::format("tick={} event=hash hash={:016x}", tick, hash);
    }

    SoakResult runSoak(const SoakOptions& options, core::Logger& log) {
        const std::filesystem::path packDir = options.dataDir / "packs";
        content::SimDataResult sim = content::loadSimData(options.dataDir, packDir);
        if (!sim.ok()) {
            log.log(core::LogLevel::Error, "event=load error=\"{}\"", sim.error);
            return {};
        }
        for (const std::string& warning : sim.warnings) {
            log.log(core::LogLevel::Warning, "event=load note=\"{}\"", warning);
        }
        content::ImportDataResult imported = content::loadImportData(options.dataDir, packDir, *sim.data);
        if (!imported.ok()) {
            log.log(core::LogLevel::Error, "event=load error=\"{}\"", imported.error);
            return {};
        }
        for (const std::string& warning : imported.warnings) {
            log.log(core::LogLevel::Warning, "event=load note=\"{}\"", warning);
        }

        content::MatchRequest request;
        request.mapPath = options.mapPath;
        request.seed = options.seed;
        request.dynamicFog = options.dynamicFog;
        content::AssembleResult assembled = content::assembleMatch(request, *sim.data, *imported.data, log);
        if (!assembled.ok()) {
            log.log(core::LogLevel::Error, "event=assemble error=\"{}\"", assembled.error);
            return {};
        }
        content::MatchSetup& setup = *assembled.setup;
        for (const std::string& note : setup.notes) {
            log.log(core::LogLevel::Warning, "event=assemble note=\"{}\"", note);
        }
        sim::World& world = setup.world;

        // The match runs the solo game's path (GameSession): the controllers submit to the host, which seals
        // a turn at D = 1 before each tick and sends it to its one peer, a receive-only observer standing in
        // for the player; the observer's bundles are what reaches the world.
        net::LoopbackPair link = net::makeLoopbackPair(kHostPeer, kObserverPeer);
        host::Host host(host::TurnScheduler(1, world.tickCount()));
        host.addPeer(*link.first, kObserverPeer, sim::kNoHand);
        host::TurnInbox inbox(world.tickCount());
        std::vector<ai::Assignment> controllers = host::makeControllers(setup.aiSetups, sim.data->aiTactics);
        const std::size_t controllerCount = controllers.size();
        host.setControllers(std::move(controllers));

        log.log(core::LogLevel::Info, "event=start map={} seed={} ticks={} hash_every={} controllers={}",
                setup.mapName, options.seed, options.ticks, options.hashEvery, controllerCount);

        const content::CommandSource runControllers = [&host](sim::World& ticked) {
            host.runControllers(ticked);
        };
        const content::CommandTick sources{
            .preTick =
                [&](sim::World& ticking) {
                    if (const std::optional<net::TurnBundle> bundle = inbox.take(ticking.tickCount())) {
                        for (const sim::IssuedCommand& issued : bundle->commands) {
                            ticking.enqueue(issued.hand, issued.command);
                        }
                    }
                },
            .log = nullptr,
            .observe =
                [&](const sim::World& ticked) {
                    const std::uint64_t tick = ticked.tickCount();
                    if (options.hashEvery != 0 && tick % options.hashEvery == 0) {
                        log.log(core::LogLevel::Info, "{}", hashLineText(tick, stateHash(ticked)));
                    }
                },
            .controllers = runControllers};

        content::startCommandLoop(world, runControllers);
        while (world.tickCount() < options.ticks) {
            host.poll();
            static_cast<void>(host.seal(world.tickCount()));
            static_cast<void>(inbox.receive(*link.second)); // the host sends an observer nothing else
            // The host seals at least turn tickCount() just above, so its turn is always here; a tick without
            // it would run without its commands, so the run stops instead.
            if (!inbox.ready(world.tickCount())) {
                log.log(core::LogLevel::Error, "event=turn_missing tick={}", world.tickCount());
                return {};
            }
            content::runCommandTick(world, sources);
        }

        const SoakResult result{.ok = true, .tick = world.tickCount(), .finalHash = stateHash(world)};
        log.log(core::LogLevel::Info, "event=end tick={} hash={:016x}", result.tick, result.finalHash);
        return result;
    }

}
