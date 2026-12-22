#pragma once

#include "map_tool.hpp"

#include <kr/platform/input.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // The whole milliseconds a frame adds, from two readings of a clock in nanoseconds. Over any run of
    // frames they add up to the time passed, so what a held tool does per second does not depend on the
    // frame rate, however short the frames are.
    [[nodiscard]] constexpr std::int32_t frameMs(std::int64_t previousNs, std::int64_t nowNs) noexcept {
        return static_cast<std::int32_t>(nowNs / 1'000'000 - previousNs / 1'000'000);
    }

    // Who has the pointer, and what that means for the tool. A press belongs to where it started, the map or
    // the interface (the side column and whatever floats over the map), until every button is up: one that
    // started on the interface never reaches the map, and a stroke that started on the map goes on across it.
    class MapPointer {
    public:
        // What to do this frame, in this order.
        struct Step {
            std::optional<platform::MouseButton> press; // open a stroke and press the tool
            bool drag = false;       // drag the stroke's tool to the tile under the pointer
            bool leave = false;      // the pointer is off the map
            bool release = false;    // release the tool and close the stroke
            bool select = false;     // a left press without a tool for it: select what is there
            bool rightClick = false; // a right press on the map with a tool that makes no stroke with it
            bool hover = false;      // the map has the pointer: outline the tile under it
        };

        // `overUi`: the pointer is over the interface. `onMap`: a tile is under it. `tool`: the one of the
        // shown page; a stroke ends when it changes. On the map the right button does not exist for a tool
        // that makes no stroke with it, so it starts nothing and holds the pointer for nobody.
        [[nodiscard]] Step step(const platform::Input& input, bool overUi, bool onMap,
                                const MapTool* tool) noexcept {
            using platform::MouseButton;
            Step step;
            const bool rightIdle = tool != nullptr && !tool->usesRightButton();
            const bool left = input.wasPressed(MouseButton::Left);
            step.rightClick = input.wasPressed(MouseButton::Right) && rightIdle && onMap && !overUi;
            const bool right = input.wasPressed(MouseButton::Right) && !step.rightClick;
            if (m_owner == Owner::None && (left || right)) {
                m_owner = overUi || !onMap ? Owner::Ui : Owner::Map;
                const bool leftTool = left && tool != nullptr && tool->usesLeftButton();
                if (m_owner == Owner::Map && tool != nullptr && (leftTool || right)) {
                    m_tool = tool;
                    m_button = leftTool ? MouseButton::Left : MouseButton::Right;
                    step.press = m_button;
                } else if (m_owner == Owner::Map && left) {
                    step.select = true;
                }
            }
            step.hover = onMap && (m_owner == Owner::Map || (m_owner == Owner::None && !overUi));
            if (m_tool != nullptr) {
                const bool hidden = tool != m_tool;
                step.drag = !hidden && onMap;
                step.leave = !hidden && !onMap;
                // A release after the window lost focus is made up by the window and ends the stroke too.
                step.release = hidden || !input.isDown(m_button) || input.focusLost();
                if (step.release) {
                    m_tool = nullptr;
                }
            }
            const bool rightHolds = input.isDown(MouseButton::Right) && !(rightIdle && m_owner == Owner::Map);
            if ((!input.isDown(MouseButton::Left) && !rightHolds) || input.focusLost()) {
                m_owner = Owner::None;
            }
            return step;
        }

        // The stroke was ended or taken back from outside; the press still owns the pointer.
        void dropStroke() noexcept { m_tool = nullptr; }

    private:
        enum class Owner : std::uint8_t { None, Map, Ui };

        Owner m_owner = Owner::None;
        const MapTool* m_tool = nullptr; // the running stroke's
        platform::MouseButton m_button = platform::MouseButton::Left;
    };

}
