#include <kr/menu/server_port.hpp>

namespace kr::menu {

    std::optional<std::uint16_t> parsePort(std::string_view text) noexcept {
        while (!text.empty() && text.front() == ' ') {
            text.remove_prefix(1);
        }
        while (!text.empty() && text.back() == ' ') {
            text.remove_suffix(1);
        }
        if (text.empty()) {
            return std::nullopt;
        }
        unsigned value = 0;
        for (const char c : text) {
            if (c < '0' || c > '9') {
                return std::nullopt;
            }
            value = value * 10 + static_cast<unsigned>(c - '0');
            if (value > 65535) {
                return std::nullopt; // stops a long digit string from overflowing
            }
        }
        if (value == 0) {
            return std::nullopt;
        }
        return static_cast<std::uint16_t>(value);
    }

}
