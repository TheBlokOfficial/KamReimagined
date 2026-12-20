#pragma once

#include <string>
#include <string_view>

namespace kr::platform {

    // Access to the system clipboard as UTF-8 text. Main thread only.
    class Clipboard {
    public:
        virtual ~Clipboard() = default;

        // The current text; empty when the clipboard holds none.
        [[nodiscard]] virtual std::string text() const = 0;
        virtual void setText(std::string_view text) = 0;
    };

}
