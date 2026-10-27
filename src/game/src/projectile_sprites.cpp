#include <kr/game/projectile_sprites.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace kr::game {

    namespace {

        float tiles(std::int32_t raw) noexcept {
            return static_cast<float>(raw) / static_cast<float>(core::Fixed::kOneRaw);
        }

        // Eight sectors clockwise from the top of the screen: N, NE, E, SE, S, SW, W, NW.
        data::UnitDirection directionOf(float dx, float dy) noexcept {
            const float degrees = std::atan2(dy, dx) * 180.0F / std::numbers::pi_v<float>;
            const long rounded = std::lround(degrees + 90.0F + 22.5F);
            return static_cast<data::UnitDirection>(((rounded % 360 + 360) % 360) / 45);
        }

    }

    std::optional<ProjectilePlacement> placeProjectile(const sim::ProjectileSnapshot& snapshot,
                                                       std::size_t slot, std::uint16_t maxRange100) {
        const float startX = tiles(snapshot.startX[slot]);
        const float startY = tiles(snapshot.startY[slot]);
        const float dx = tiles(snapshot.endX[slot]) - startX;
        const float dy = tiles(snapshot.endY[slot]) - startY;
        if (dx == 0.0F && dy == 0.0F) {
            return std::nullopt;
        }
        // Drawn from the flight's progress, jumping each tick (ADR-0011 pkt 15). The arc is in screen tiles
        // as it is, without heightScale1e4.
        const float u = tiles(snapshot.progress[slot]);
        const float lift = tiles(snapshot.arc[slot]) * std::sin(std::numbers::pi_v<float> * u) + 0.4F;
        ProjectilePlacement place;
        place.x = startX + dx * u;
        place.y = startY + dy * u - lift;
        place.direction = directionOf(dx, dy);
        const float fromX = tiles(snapshot.fromX[slot]);
        const float fromY = tiles(snapshot.fromY[slot]);
        place.tileX = fromX + (tiles(snapshot.targetX[slot]) - fromX) * u;
        place.tileY = fromY + (tiles(snapshot.targetY[slot]) - fromY) * u;
        // Not the track length: a short shot only shows the start of the animation.
        place.phase =
            maxRange100 == 0 ? 1.0F : std::min(tiles(snapshot.travelled[slot]) * 100.0F / maxRange100, 1.0F);
        place.sortY = place.tileY + (0.5F - std::abs(place.phase - 0.5F)) - 0.5F;
        return place;
    }

    std::size_t projectileFrame(float phase, std::size_t count) noexcept {
        return count == 0 ? 0
                          : static_cast<std::size_t>(std::min(phase, 1.0F) * static_cast<float>(count - 1));
    }

}
