#pragma once

#include <kr/content/map_catalog.hpp>

#include <string>

namespace kr::menu {

    // The memo text of a map in the menu: its long description, a blank line, then the author and version
    // lines under the given labels, each label coloured with markup. Parts the map lacks are left out.
    [[nodiscard]] inline std::string mapDescription(const content::MapTextInfo& info,
                                                    const std::string& authorLabel,
                                                    const std::string& versionLabel) {
        std::string text = info.bigDesc;
        if (!info.author.empty() || !info.version.empty()) {
            text += "\n\n";
        }
        if (!info.author.empty()) {
            text += "[$00B0FF]" + authorLabel + ":[] " + info.author + "\n";
        }
        if (!info.version.empty()) {
            text += "[$7070FF]" + versionLabel + ":[] " + info.version;
        }
        return text;
    }

}
