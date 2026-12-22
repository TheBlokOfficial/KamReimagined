#pragma once

#include <kr/content/map_document.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/mapdoc/stroke.hpp>
#include <kr/sim/world.hpp>

#include <optional>

namespace kr::mapdoc {

    // A world that shows a document. It is never ticked, saved or sent: read it for drawing and placement
    // checks only, as ids, unit slots and tree ages may differ from a match loaded from the same map.
    // Every hand has every house type released.
    class DisplayWorld {
    public:
        // Builds the world of `document`. `sim` and `log` are borrowed and must outlive this object. What
        // the world cannot take in from the document is reported on `log`.
        DisplayWorld(const content::MapDocument& document, const content::SimData& sim, core::Logger& log);

        [[nodiscard]] const sim::World& world() const noexcept { return *m_world; }
        // Brings the world up to `document` after `change`; with `change.removedEntities` it is built
        // anew, which invalidates every reference into the old world. Object, overlay and deposit writes
        // reach passability and connectivity at settle().
        void mirror(const content::MapDocument& document, const Change& change);
        void settle();

    private:
        void build(const content::MapDocument& document);

        const content::SimData* m_sim;
        core::Logger* m_log;
        std::optional<sim::World> m_world; // always holds one after construction
    };

}
