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
        // Brings the world up to `document` after `change`, erasing and inserting only the entities the
        // change names. The world is built anew instead, which invalidates every reference into the old one,
        // with `change.rebuild`, when the world could not take in all of the document, and when it refuses an
        // entity of the change. Object, overlay, deposit and field writes reach passability
        // and connectivity at settle().
        void mirror(const content::MapDocument& document, const Change& change);
        void settle();
        // How often the world has been built, construction included.
        [[nodiscard]] std::uint32_t builds() const noexcept { return m_builds; }

    private:
        void build(const content::MapDocument& document);
        // False if the world does not hold `entity` as given. `document` is the one after the change.
        [[nodiscard]] bool erase(const content::MapDocument& document, const Entity& entity);
        // False if the world refuses an entity of `added`. `document` is the one after the change.
        [[nodiscard]] bool insert(const content::MapDocument& document, const std::vector<Entity>& added);
        void mirrorTerrain(const content::MapDocument& document, const sim::TerrainDirty& dirty);
        // Explored tiles never close again, so after an erase the fog is started over as a build does.
        void restartFog(const content::MapDocument& document);

        const content::SimData* m_sim;
        core::Logger* m_log;
        std::optional<sim::World> m_world; // always holds one after construction
        std::uint32_t m_builds = 0;
        bool m_exact = false; // the last build took in everything the document holds
    };

}
