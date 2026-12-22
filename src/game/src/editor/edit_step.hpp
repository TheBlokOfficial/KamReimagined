#pragma once

#include "map_tool.hpp"

#include <kr/mapdoc/editor_document.hpp>

namespace kr::game {

    // Makes `write` (called with the open mapdoc::Stroke) one undo step and shows it. Does nothing while a
    // stroke is already open.
    template <typename Write> void editStep(EditorSession& session, const Write& write) {
        if (session.document.strokeOpen()) {
            return;
        }
        mapdoc::Stroke& stroke = session.document.beginStroke();
        write(stroke);
        session.apply(stroke.takeChange());
        session.document.endStroke();
    }

}
