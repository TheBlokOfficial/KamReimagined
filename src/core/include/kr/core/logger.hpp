#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::core {

    enum class LogLevel : std::uint8_t { Debug, Info, Warning, Error };

    // Where finished log lines go. `write` gets one whole line without a trailing newline and appends its own
    // line ending. The Logger calls it under its mutex, so an implementation needs no locking of its own.
    class LogSink {
    public:
        virtual ~LogSink() = default;
        virtual void write(std::string_view line) = 0;
    };

    // Writes each line to `stream` (not owned, must outlive the sink) and flushes it, so a crash keeps the
    // line.
    [[nodiscard]] std::unique_ptr<LogSink> consoleSink(std::FILE* stream);

    // Creates or truncates `file` (one file per run) and flushes after each line. Returns null when the file
    // cannot be opened; the Logger ignores a null sink, so the caller may report the failure itself.
    [[nodiscard]] std::unique_ptr<LogSink> fileSink(const std::filesystem::path& file);

    // Levelled, thread-safe logger. An explicit instance owned by the application and passed by reference;
    // there is no global one. A line is "<level>: <text>" ("warning: ...", "error: ..."); callers pass the
    // text without the level prefix. A message below `minimum` is dropped. Each accepted line goes whole,
    // under one mutex, to every sink, so lines from several threads never interleave. Logging never throws on
    // a sink error. Not simulation state: it may be used from any thread and has no effect on determinism.
    class Logger {
    public:
        // Null entries in `sinks` are ignored.
        Logger(LogLevel minimum, std::vector<std::unique_ptr<LogSink>> sinks);

        // `fmt` is a std::format string; a bad format is a compile error.
        template <class... Args> void log(LogLevel level, std::format_string<Args...> fmt, Args&&... args) {
            if (level < m_minimum) {
                return;
            }
            write(level, std::format(fmt, std::forward<Args>(args)...));
        }

    private:
        void write(LogLevel level, const std::string& text);

        LogLevel m_minimum;
        std::vector<std::unique_ptr<LogSink>> m_sinks;
        std::mutex m_mutex;
    };

}
