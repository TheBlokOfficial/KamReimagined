#include <kr/game/hand_name.hpp>

namespace kr::game {

    std::string handOwnerName(std::uint8_t hand, std::uint8_t localHand, const data::LocalizedTexts& texts) {
        if (hand == localHand) {
            return texts.text(kHandYouText);
        }
        std::string name = texts.text(kHandClassicAiText);
        if (const std::size_t at = name.find("%d"); at != std::string::npos) {
            name.replace(at, 2, std::to_string(hand + 1));
        }
        return name;
    }

}
