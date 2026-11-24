#include "companion.hpp"
#include <algorithm>
#include <fstream>
#include <tuple>

namespace companion {
Json Sample::json() const {
    return Json{{"state", state},
                {"title", title},
                {"profile", profile},
                {"values", values},
                {"error", error}};
}

std::vector<Json> load_profiles(const std::filesystem::path &dir) {
    std::vector<Json> result;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(dir)) {
        if (entry.path().extension() != ".json")
            continue;
        std::ifstream stream(entry.path());
        Json profile;
        stream >> profile;
        // FE8 needs its own pointer/lifecycle interpreter; never route it through Metroid.
        if (profile.at("kind") != "metroid" && profile.at("kind") != "super_metroid" &&
            profile.at("kind") != "super_mario_world")
            continue;
        profile.at("id").get<std::string>();
        if ((profile.at("kind") == "metroid" &&
             profile.at("code").get<std::string>().size() != 4) ||
            profile.at("fields").empty())
            throw std::runtime_error("invalid profile: " + entry.path().string());
        result.push_back(std::move(profile));
    }
    if (result.empty())
        throw std::runtime_error("no supported profiles in " + dir.string());
    return result;
}

Values read_fields(Reader &reader, const Json &fields) {
    struct Field {
        uint32_t address;
        size_t size;
        std::string key;
        bool sign;
    };

    std::vector<Field> specs;
    for (auto it = fields.begin(); it != fields.end(); ++it) {
        const auto &spec = it.value();
        auto text = spec.at("address").get<std::string>();
        size_t used = 0;
        auto address = std::stoull(text, &used, 0);
        auto size = spec.at("size").get<size_t>();
        if (used != text.size() || address > UINT32_MAX || (size != 1 && size != 2 && size != 4) ||
            address + size > (uint64_t{1} << 32))
            throw std::runtime_error("invalid profile field " + it.key());
        specs.push_back(
            {static_cast<uint32_t>(address), size, it.key(), spec.value("signed", false)});
    }
    std::sort(specs.begin(), specs.end(),
              [](const Field &a, const Field &b) { return a.address < b.address; });
    Regions regions;
    for (const auto &f : specs) {
        if (!regions.empty() &&
            uint64_t(f.address) <= uint64_t(regions.back().first) + regions.back().second + 16 &&
            uint64_t(f.address) + f.size - regions.back().first <= 512)
            regions.back().second =
                std::max(regions.back().second, size_t(f.address - regions.back().first) + f.size);
        else
            regions.push_back({f.address, f.size});
    }
    auto blocks = reader.regions(regions);
    Values values;
    for (const auto &f : specs) {
        auto it = blocks.upper_bound(f.address);
        if (it == blocks.begin())
            throw ProtocolError("missing memory block");
        --it;
        auto offset = f.address - it->first;
        if (offset + f.size > it->second.size())
            throw ProtocolError("short memory block");
        uint64_t value = 0;
        for (size_t i = 0; i < f.size; ++i)
            value |= uint64_t(it->second[offset + i]) << (i * 8);
        int64_t decoded = static_cast<int64_t>(value);
        if (f.sign && (value & (uint64_t{1} << (f.size * 8 - 1))))
            decoded -= int64_t{1} << (f.size * 8);
        values[f.key] = decoded;
    }
    return values;
}

Sample collect(Reader &reader, const std::vector<Json> &profiles) {
    Sample sample;
    try {
        auto status = reader.status();
        if (status.state != "PLAYING" && status.state != "PAUSED")
            throw Unavailable("waiting for content");
        const Json *profile = nullptr;
        for (const auto &p : profiles)
            if (p.at("crc32") == status.crc) {
                if (profile)
                    throw Unavailable("ambiguous ROM identity");
                profile = &p;
            }
        if (!profile)
            throw Unavailable("unsupported ROM CRC32");
        const bool mario = profile->at("kind") == "super_mario_world";
        const bool snes = profile->value("system", "gba") == "snes";
        reader.configure(*profile);
        if (snes) {
            // Snes9x exposes WRAM through achievements, not ROM descriptors.
            // Runtime uses CRC + core system ID; dev launcher also requires SHA1.
            const auto identity = status.identity.substr(0, status.identity.find(','));
            const auto accepted =
                profile->value("status_identities", std::vector<std::string>{"super_nes"});
            if (std::find(accepted.begin(), accepted.end(), identity) == accepted.end())
                throw Unavailable("SNES core identity mismatch");
        } else {
            auto header = reader.read(0x080000a0, 32);
            if (header.size() != 32)
                throw ProtocolError("short ROM header");
            if (std::string(header.begin() + 12, header.begin() + 16) !=
                    profile->at("code").get<std::string>() ||
                header[28] != profile->at("revision").get<int>())
                throw Unavailable("ROM header mismatch");
        }
        if (mario) {
            const auto &fields = profile->at("fields");
            Json guards;
            for (const auto *key : {"mode", "level", "character", "pause", "intro", "player_state"})
                guards[key] = fields.at(key);
            auto before = read_fields(reader, guards);
            // Title demo, intro, overworld and death/pipe/power-up transitions are not live HUD
            // data.
            if (before.at("mode") != 20 || before.at("intro") != 0 ||
                before.at("player_state") != 0)
                throw Unavailable("waiting for gameplay");
            auto values = read_fields(reader, fields), after = read_fields(reader, guards);
            if (before != after)
                throw Unavailable("level or mode changed during sample");
            for (const auto &[key, value] : after)
                if (values.at(key) != value)
                    throw Unavailable("inconsistent guards");
            if (values.at("character") > 1 || values.at("pause") > 1 ||
                values.at("lives_raw") > 98 || values.at("coins") > 99 ||
                values.at("powerup") > 3 || values.at("item_box") > 4 ||
                values.at("timer_hundreds") > 9 || values.at("timer_tens") > 9 ||
                values.at("timer_ones") > 9)
                throw Unavailable("inconsistent Mario values");
            values["lives"] = values.at("lives_raw") + 1;
            values["time"] = 100 * values.at("timer_hundreds") + 10 * values.at("timer_tens") +
                             values.at("timer_ones");
            const std::string who = values.at("character") == 0 ? "mario" : "luigi";
            auto score = values.at(who + "_score_lo") + 65536 * values.at(who + "_score_hi");
            if (score > 999999)
                throw Unavailable("inconsistent Mario score");
            values["score"] = score;
            if (!(reader.status() == status))
                throw Unavailable("content or pause state changed during sample");
            sample.state = status.state == "PAUSED" || values.at("pause") ? "PAUSED" : "LIVE";
            sample.title = profile->at("title");
            sample.profile = profile->at("id");
            sample.values = std::move(values);
            return sample;
        }
        const auto &fields = profile->at("fields");
        Json guards;
        for (const auto *key : {"mode", "area", "room"})
            guards[key] = fields.at(key);
        if (!snes)
            guards["submode"] = fields.at("submode");
        auto before = read_fields(reader, guards);
        bool map = before.at("mode") == profile->at("map_mode").get<int>();
        if (!map && !(before.at("mode") == profile->at("gameplay_mode").get<int>() &&
                      (snes || before.at("submode") == profile->at("gameplay_submode").get<int>())))
            throw Unavailable("waiting for gameplay");
        auto values = read_fields(reader, fields), after = read_fields(reader, guards);
        if (before != after)
            throw Unavailable("room or mode changed during sample");
        for (const auto &[key, value] : after)
            if (values.at(key) != value)
                throw Unavailable("inconsistent guards");
        auto count = [&](const char *current, const char *maximum, int limit) {
            return values.at(current) >= 0 && values.at(current) <= values.at(maximum) &&
                   values.at(maximum) <= limit;
        };
        if (values.at("max_energy") <= 0 || !count("energy", "max_energy", snes ? 1499 : 2099) ||
            !count("missiles", "max_missiles",
                   snes ? 230 : (profile->at("id") == "metroid-fusion" ? 255 : 999)) ||
            !count("power_bombs", "max_power_bombs", snes ? 50 : 255) || values.at("minutes") < 0 ||
            values.at("minutes") >= 60 || values.at("seconds") < 0 || values.at("seconds") >= 60 ||
            values.at("area") < 0 || values.at("area") > 6 ||
            (values.count("supers") && !count("supers", "max_supers", snes ? 50 : 255)) ||
            (snes && !count("reserve_energy", "max_reserve_energy", 400)))
            throw Unavailable("inconsistent gameplay values");
        if (!(reader.status() == status))
            throw Unavailable("content or pause state changed during sample");
        sample.state = status.state == "PAUSED" ? "PAUSED" : (map ? "MAP" : "LIVE");
        sample.title = profile->at("title");
        sample.profile = profile->at("id");
        sample.values = std::move(values);
    } catch (const Unavailable &error) {
        sample.error = error.what();
    } catch (const ProtocolError &error) {
        sample.state = "DISCONNECTED";
        sample.error = error.what();
    }
    return sample;
}
} // namespace companion
