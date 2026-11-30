#include "legacy_profile.hpp"

void normalize_legacy_profile(companion::Json &profile) {
    using companion::Json;
    if (profile.contains("runtime")) return;
    if (profile.value("system", std::string("gba")) == "snes") {
        const auto ids = profile.value("status_identities", std::vector<std::string>{"super_nes"});
        profile["runtime"] = {{"memory", {{"command", "READ_CORE_RAM"}, {"address_base", 0x7e0000}, {"address_limit", 0x800000}}},
                              {"identity", {{"status_ids", ids}}}};
        return;
    }
    const auto code = profile.at("code").get<std::string>();
    const auto revision = profile.at("revision").get<int>();
    if (code.size() != 4 || revision < 0 || revision > 255)
        throw std::runtime_error("invalid legacy ROM identity");
    Json bytes = Json::array();
    for (unsigned char c : code) bytes.push_back(c);
    profile["runtime"] = {{"memory", {{"command", "READ_CORE_MEMORY"}, {"address_base", 0}, {"address_limit", uint64_t{1} << 32}}},
                          {"identity", {{"memory", Json::array({{{"address", 0x080000a0}, {"size", 32}, {"matches", Json::array({{{"offset", 12}, {"bytes", bytes}}, {{"offset", 28}, {"bytes", Json::array({revision})}}})}}})}}}};
}
