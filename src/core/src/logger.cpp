#include <kr/core/logger.hpp>

#include <algorithm>
#include <fstream>

namespace kr::core {

    namespace {

        class ConsoleSink final : public LogSink {
        public:
            explicit ConsoleSink(std::FILE* stream) : m_stream(stream) {}

            void write(std::string_view line) override {
                std::fwrite(line.data(), 1, line.size(), m_stream);
                std::fputc('\n', m_stream);
                std::fflush(m_stream);
            }

        private:
            std::FILE* m_stream;
        };

        class FileSink final : public LogSink {
        public:
            explicit FileSink(const std::filesystem::path& file) : m_out(file, std::ios::trunc) {}

            [[nodiscard]] bool isOpen() const { return m_out.is_open(); }

            void write(std::string_view line) override {
                m_out << line << '\n';
                m_out.flush();
            }

        private:
            std::ofstream m_out;
        };

        [[nodiscard]] std::string_view levelPrefix(LogLevel level) {
            switch (level) {
            case LogLevel::Debug:
                return "debug: ";
            case LogLevel::Info:
                return "info: ";
            case LogLevel::Warning:
                return "warning: ";
            case LogLevel::Error:
                return "error: ";
            }
            return "";
        }

    }

    std::unique_ptr<LogSink> consoleSink(std::FILE* stream) {
        return std::make_unique<ConsoleSink>(stream);
    }

    std::unique_ptr<LogSink> fileSink(const std::filesystem::path& file) {
        auto sink = std::make_unique<FileSink>(file);
        if (!sink->isOpen()) {
            return nullptr;
        }
        return sink;
    }

    Logger::Logger(LogLevel minimum, std::vector<std::unique_ptr<LogSink>> sinks)
        : m_minimum(minimum), m_sinks(std::move(sinks)) {
        std::erase_if(m_sinks, [](const std::unique_ptr<LogSink>& sink) { return sink == nullptr; });
    }

    void Logger::write(LogLevel level, const std::string& text) {
        std::string line;
        line.reserve(text.size() + 10);
        line += levelPrefix(level);
        line += text;
        const std::lock_guard lock(m_mutex);
        for (const auto& sink : m_sinks) {
            sink->write(line);
        }
    }

}
