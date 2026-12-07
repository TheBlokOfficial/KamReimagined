#include <kr/core/binary_stream.hpp>
#include <kr/data/campaign_info.hpp>

#include <fstream>
#include <iterator>

namespace kr::data {

    namespace {

        CampaignPoint readPoint(core::BinaryReader& reader) {
            const int x = reader.readU16();
            const int y = reader.readU16();
            return {x, y};
        }

    }

    bool isValidCampaignId(std::string_view id) noexcept {
        if (id.size() != kCampaignIdLength) {
            return false;
        }
        for (const char c : id) {
            const bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
            if (!letter && !(c >= '0' && c <= '9')) {
                return false;
            }
        }
        return true;
    }

    std::optional<CampaignInfo> parseCampaignInfo(std::span<const std::byte> bytes) {
        core::BinaryReader reader(bytes);
        CampaignInfo info;
        const std::size_t idLength = reader.readU16();
        if (!reader.ok() || idLength != kCampaignIdLength || idLength > reader.remaining()) {
            return std::nullopt;
        }
        for (std::size_t i = 0; i < idLength; ++i) {
            info.id.push_back(static_cast<char>(reader.readU8()));
        }
        if (!isValidCampaignId(info.id)) {
            return std::nullopt;
        }
        const int count = reader.readU8();
        if (count > kMaxCampaignMissions) {
            return std::nullopt;
        }
        for (int mission = 0; mission < count && reader.ok(); ++mission) {
            CampaignMissionInfo entry;
            entry.flag = readPoint(reader);
            const int nodeCount = reader.readU8();
            for (int node = 0; node < nodeCount && reader.ok(); ++node) {
                entry.nodes.push_back(readPoint(reader));
            }
            const std::uint8_t corner = reader.readU8();
            if (corner > static_cast<std::uint8_t>(BriefingCorner::BottomLeft)) {
                return std::nullopt;
            }
            entry.briefingCorner = static_cast<BriefingCorner>(corner);
            info.missions.push_back(std::move(entry));
        }
        if (!reader.ok() || reader.remaining() != 0 || info.id.empty()) {
            return std::nullopt;
        }
        return info;
    }

    std::optional<CampaignInfo> readCampaignInfo(const std::filesystem::path& path) {
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return std::nullopt;
        }
        const std::vector<char> raw((std::istreambuf_iterator<char>(stream)),
                                    std::istreambuf_iterator<char>());
        return parseCampaignInfo(std::as_bytes(std::span(raw)));
    }

}
