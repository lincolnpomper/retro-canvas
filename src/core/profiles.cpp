#include "companion.hpp"
#include <algorithm>
#include <fstream>
#include <tuple>

namespace companion {
Json Sample::json() const {
    Json fields = values;
    for (const auto &[key, value] : text_values) fields[key] = value;
    return Json{{"state", state},
                {"title", title},
                {"profile", profile},
                {"values", fields},
                {"error", error}};
}

void validate_runtime(const Json &profile) {
    const auto &runtime = profile.at("runtime");
    const auto &memory = runtime.at("memory");
    const auto command = memory.at("command").get<std::string>();
    const auto base = memory.at("address_base").get<uint64_t>();
    const auto limit = memory.at("address_limit").get<uint64_t>();
    if ((command != "READ_CORE_MEMORY" && command != "READ_CORE_RAM") ||
        base >= limit || limit > (uint64_t{1} << 32))
        throw std::runtime_error("invalid runtime memory settings");
    const auto &identity = runtime.at("identity");
    const auto ids = identity.value("status_ids", std::vector<std::string>{});
    const auto checks = identity.value("memory", Json::array());
    if (!checks.is_array() || checks.size() > 32 || ids.size() > 32 || (ids.empty() && checks.empty()))
        throw std::runtime_error("invalid runtime identity checks");
    for (const auto &id : ids)
        if (id.empty() || id.size() > 128 || id.find(',') != std::string::npos)
            throw std::runtime_error("invalid runtime status identity");
    for (const auto &check : checks) {
        const auto address = check.at("address").get<uint64_t>();
        const auto size = check.at("size").get<size_t>();
        const auto &matches = check.at("matches");
        if (!size || size > 512 || address < base || address >= limit || size > limit - address ||
            !matches.is_array() || matches.empty() || matches.size() > 32)
            throw std::runtime_error("invalid runtime memory identity range");
        for (const auto &match : matches) {
            const auto offset = match.at("offset").get<size_t>();
            const auto &bytes = match.at("bytes");
            if (!bytes.is_array() || bytes.empty() || offset > size || bytes.size() > size - offset)
                throw std::runtime_error("invalid runtime memory identity match");
            for (const auto &byte : bytes)
                if (!byte.is_number_integer() || byte.get<int64_t>() < 0 || byte.get<int64_t>() > 255)
                    throw std::runtime_error("invalid runtime memory identity byte");
        }
    }
}

std::vector<Json> load_profiles(const std::filesystem::path &dir, const std::function<void(Json &)> &normalize) {
    std::vector<Json> result;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(dir)) {
        if (entry.path().filename() != "profile.json")
            continue;
        std::ifstream stream(entry.path());
        Json profile;
        stream >> profile;
        // Profiles without an interpreter are not yet supported for live reads.
        if (!profile.contains("interpreter"))
            continue;
        if (normalize) normalize(profile);
        profile.at("id").get<std::string>();
        if (profile.contains("interpreter")) {
            const auto name = profile.at("interpreter").get<std::string>();
            if (std::filesystem::path(name).filename() != name ||
                std::filesystem::path(name).extension() != ".lua")
                throw std::runtime_error("invalid interpreter filename");
            const auto path = entry.path().parent_path() / name;
            if (!std::filesystem::is_regular_file(path))
                throw std::runtime_error("missing profile interpreter: " + path.string());
            profile["_interpreter_path"] = std::filesystem::absolute(path).string();
        }
        validate_runtime(profile);
        if (profile.at("fields").empty())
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

Sample TransitionRetainer::apply(Sample sample, std::chrono::steady_clock::time_point now) {
    if (sample.state == "HOLD") {
        if (!last_ || sample.profile.empty() || sample.profile != last_->profile ||
            sample.content_identity.empty() || sample.content_identity != last_->content_identity) {
            last_.reset(); started_.reset();
            return Sample{};
        }
        if (!started_) started_ = now;
        if (now - *started_ >= std::chrono::seconds(15)) {
            last_.reset(); started_.reset();
            return Sample{};
        }
        auto retained = *last_;
        retained.state = "TRANSITION";
        return retained;
    }
    started_.reset();
    if (sample.state == "LIVE" || sample.state == "MAP" || sample.state == "PAUSED")
        last_ = sample;
    else
        last_.reset();
    return sample;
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
        reader.configure(*profile);
        const auto &identity_checks = profile->at("runtime").at("identity");
        const auto accepted = identity_checks.value("status_ids", std::vector<std::string>{});
        if (!accepted.empty()) {
            const auto identity = status.identity.substr(0, status.identity.find(','));
            if (std::find(accepted.begin(), accepted.end(), identity) == accepted.end())
                throw Unavailable("core identity mismatch");
        }
        for (const auto &check : identity_checks.value("memory", Json::array())) {
            auto bytes = reader.read(check.at("address").get<uint32_t>(), check.at("size").get<size_t>());
            if (bytes.size() != check.at("size").get<size_t>()) throw ProtocolError("short identity read");
            for (const auto &match : check.at("matches")) {
                auto offset = match.at("offset").get<size_t>();
                for (const auto &expected : match.at("bytes"))
                    if (bytes.at(offset++) != expected.get<uint8_t>()) throw Unavailable("ROM identity mismatch");
            }
        }
        if (profile->contains("_interpreter_path")) {
            const auto &fields = profile->at("fields");
            Json guards = Json::object();
            for (const auto &key : profile->at("guards"))
                guards[key.get<std::string>()] = fields.at(key.get<std::string>());
            if (guards.empty())
                throw Unavailable("profile has no sampling guards");
            auto before = read_fields(reader, guards);
            auto values = read_fields(reader, fields);
            if (profile->contains("indirect")) {
                const auto &indirect = profile->at("indirect");
                const auto pointer = values.at(indirect.at("pointer").get<std::string>());
                const auto start = std::stoull(indirect.at("range_start").get<std::string>(), nullptr, 0);
                const auto end = std::stoull(indirect.at("range_end").get<std::string>(), nullptr, 0);
                const auto extent = indirect.at("size").get<size_t>();
                if (pointer < 0 || static_cast<uint64_t>(pointer) < start ||
                    static_cast<uint64_t>(pointer) + extent > end || pointer % 4 || extent == 0 || extent > 512)
                    throw Unavailable("active unit pointer unavailable or outside permitted memory");
                Json indirect_fields = Json::object();
                for (auto it = indirect.at("fields").begin(); it != indirect.at("fields").end(); ++it) {
                    const auto offset = it.value().at("offset").get<size_t>();
                    const auto size = it.value().at("size").get<size_t>();
                    if (offset > extent || size > extent - offset || values.count(it.key()))
                        throw std::runtime_error("invalid indirect field " + it.key());
                    auto spec = it.value();
                    spec.erase("offset");
                    spec["address"] = std::to_string(static_cast<uint64_t>(pointer) + offset);
                    indirect_fields[it.key()] = std::move(spec);
                }
                auto first = read_fields(reader, indirect_fields);
                auto second = read_fields(reader, indirect_fields);
                for (const auto &key : indirect.at("guards")) {
                    auto name = key.get<std::string>();
                    if (first.at(name) != second.at(name))
                        throw Unavailable("active unit changed during sample");
                }
                values.insert(first.begin(), first.end());
            }
            auto after = read_fields(reader, guards);
            if (!(reader.status() == status))
                throw Unavailable("content or pause state changed during sample");
            bool inconsistent = before != after;
            for (const auto &[key, value] : after)
                if (values.at(key) != value) inconsistent = true;
            if (inconsistent) {
                // Ask the profile whether either guarded state is a known transition.
                // Never publish data from an inconsistent snapshot.
                bool hold = false;
                for (const auto *guarded : {&before, &after}) {
                    try {
                        if (interpret_script(profile->at("_interpreter_path"), *guarded, status).state == "HOLD")
                            hold = true;
                    } catch (const Unavailable &) { /* Incomplete guards cannot be decoded. */ }
                }
                if (!hold) throw Unavailable("sampling guards changed");
                sample.state = "HOLD";
                sample.profile = profile->at("id");
                sample.content_identity = status.crc + "|" + status.identity;
                return sample;
            }
            sample = interpret_script(profile->at("_interpreter_path"), values, status);
            if (sample.state != "WAITING") {
                sample.title = profile->at("title");
                sample.profile = profile->at("id");
                sample.content_identity = status.crc + "|" + status.identity;
            }
            return sample;
        }
        throw Unavailable("profile interpreter missing");
    } catch (const Unavailable &error) {
        sample.error = error.what();
    } catch (const ProtocolError &error) {
        sample.state = "DISCONNECTED";
        sample.error = error.what();
    }
    return sample;
}
} // namespace companion
