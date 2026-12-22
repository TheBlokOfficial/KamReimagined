#pragma once

#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <string>

namespace kr::ui {

    // A number between a minus and a plus button. A left click steps by 1 and a right one by 10, with
    // Shift by 100 and 1000; a button held repeats its step. The owner holds the value and its range.
    class NumberField {
    public:
        // `box` is relative to `parent`; the buttons are squares of its height at its two ends.
        NumberField(UiTree& tree, Box box, ControlId parent);
        // The stepping of two buttons a page already has; only steps() may be called on it.
        NumberField(ControlId minus, ControlId plus) noexcept : m_minus(minus), m_plus(plus) {}

        // The hint of the whole field.
        void setHint(UiTree& tree, const std::string& hint) const;
        void setVisible(UiTree& tree, bool visible) const;
        void show(UiTree& tree, int value) const;

        // The change this frame asks for, 0 for none. Call once every frame the field is shown, with that
        // frame's update of `tree`.
        [[nodiscard]] int steps(const UiTree& tree, const UiUpdate& update, const platform::Input& input);

    private:
        ControlId m_minus = kNoControl;
        ControlId m_back = kNoControl;
        ControlId m_value = kNoControl;
        ControlId m_plus = kNoControl;
        ControlId m_held = kNoControl; // the button being held
        std::int64_t m_nextMs = 0;     // when it steps again
        bool m_repeated = false;       // the hold has stepped, so its release does not
    };

}
