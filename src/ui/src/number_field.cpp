#include <kr/ui/number_field.hpp>

namespace kr::ui {

    namespace {

        // The delay and the pace of a held button in the original.
        constexpr std::int64_t kRepeatDelayMs = 200;
        constexpr std::int64_t kRepeatMs = 100;

        int stepOf(platform::MouseButton button, bool shift) {
            const bool right = button == platform::MouseButton::Right;
            if (shift) {
                return right ? 1000 : 100;
            }
            return right ? 10 : 1;
        }

    }

    NumberField::NumberField(UiTree& tree, Box box, ControlId parent) {
        const int side = box.height;
        const Box middle{box.x + side, box.y, box.width - 2 * side, side};
        m_minus = tree.addButton({box.x, box.y, side, side}, render::kNoUiSprite, parent);
        m_back = tree.addBevel(middle, parent);
        m_value = tree.addLabel({middle.x, middle.y + 3, middle.width, side - 3}, {}, FontId::Grey, parent,
                                TextAlign::Center);
        m_plus = tree.addButton({box.x + box.width - side, box.y, side, side}, render::kNoUiSprite, parent);
        for (const auto& [id, sign] : {std::pair{m_minus, "-"}, std::pair{m_plus, "+"}}) {
            tree.control(id).text = sign;
            tree.control(id).font = FontId::Grey;
        }
    }

    void NumberField::setHint(UiTree& tree, const std::string& hint) const {
        for (const ControlId id : {m_minus, m_plus}) {
            tree.control(id).hint = hint;
        }
    }

    void NumberField::setVisible(UiTree& tree, bool visible) const {
        for (const ControlId id : {m_minus, m_back, m_value, m_plus}) {
            tree.control(id).visible = visible;
        }
    }

    void NumberField::show(UiTree& tree, int value) const {
        tree.control(m_value).text = std::to_string(value);
    }

    int NumberField::steps(const UiTree& tree, const UiUpdate& update, const platform::Input& input) {
        const auto signOf = [this](ControlId id) { return id == m_plus ? 1 : -1; };
        const ControlId pressed = tree.pressed();
        const bool mine = pressed == m_minus || pressed == m_plus;
        int result = 0;
        if (mine && pressed != m_held) {
            m_held = pressed;
            m_nextMs = tree.nowMs() + kRepeatDelayMs;
            m_repeated = false;
        } else if (mine && tree.hovered() == pressed && tree.nowMs() >= m_nextMs) {
            const auto button = input.isDown(platform::MouseButton::Right) ? platform::MouseButton::Right
                                                                           : platform::MouseButton::Left;
            result += signOf(pressed) * stepOf(button, input.isDown(platform::Key::Shift));
            m_nextMs = tree.nowMs() + kRepeatMs;
            m_repeated = true;
        }
        for (const UiClick& click : update.clicks) {
            if ((click.control == m_minus || click.control == m_plus) &&
                !(m_repeated && click.control == m_held)) {
                result += signOf(click.control) * stepOf(click.button, click.modifiers.shift);
            }
        }
        if (!mine) {
            m_held = kNoControl;
            m_repeated = false;
        }
        return result;
    }

}
