#include "companion.hpp"
#include <iostream>
#include <fstream>
#include <functional>
#include <algorithm>
using namespace companion;

namespace {
int checks = 0;

void check(bool value, const char *message) {
    ++checks;
    if (!value)
        throw std::runtime_error(message);
}

void rejects(const std::function<void()> &action) {
    bool caught = false;
    try {
        action();
    } catch (const ProtocolError &) {
        caught = true;
    }
    check(caught, "malformed protocol accepted");
}

void rejects_unavailable(const std::function<void()> &action) {
    bool caught = false;
    try {
        action();
    } catch (const Unavailable &) {
        caught = true;
    }
    check(caught, "unverified session accepted");
}

struct Fixture : Reader {
    Json profile;
    std::map<uint32_t, uint8_t> memory;
    int polls = 0, reads = 0;
    bool changed = false, corrupt = false, fail = false, room_change = false, header_wrong = false,
         door_during_read = false, unit_change = false, pointer_change = false;
    int mario_state_during_read = -1;
    bool mario_level_during_read = false;
    std::string state = "PLAYING", crc, identity_override;
    bool trusted = true;

    explicit Fixture(Json p) : profile(std::move(p)), crc(profile.at("crc32")) {
        if (profile.at("id") == "gba-fire-emblem-sacred-stones") {
            std::string code = profile.at("code");
            for (unsigned i = 0; i < 4; ++i)
                memory[0x080000ac + i] = code[i];
            memory[0x080000bc] = profile.at("revision").get<uint8_t>();
            set("active_unit", 0x0202be94);
            for (const auto &[key, value] :
                 std::map<std::string, int>{{"character_data", 0x0880403c},
                                            {"class_data", 0x0880720c},
                                            {"level", 20},
                                            {"exp", 255},
                                            {"index", 2},
                                            {"state", 1},
                                            {"hp", 56},
                                            {"max_hp", 56},
                                            {"power", 27},
                                            {"skill", 26},
                                            {"speed", 24},
                                            {"defense", 23},
                                            {"resistance", 15},
                                            {"luck", 27}})
                set_unit(key, value);
            return;
        }
        if (profile.at("id") == "snes-super-mario-world") {
            for (const auto &[key, field] : profile.at("fields").items())
                set(key, 0);
            set("mode", 20);
            set("lives_raw", 4);
            set("timer_hundreds", 3);
            set("coins", 12);
            set("mario_score_lo", 1234);
            set("luigi_score_lo", 5678);
            return;
        }
        if (profile.contains("code")) {
            std::string code = profile.at("code");
            for (unsigned i = 0; i < 4; ++i)
                memory[0x080000ac + i] = code[i];
            memory[0x080000bc] = profile.at("revision").get<uint8_t>();
            set("submode", profile.at("gameplay_submode"));
        }
        for (const auto *key : {"mode", "area", "room"})
            set(key, 0);
        set("mode", profile.at("gameplay_mode"));
        set("energy", 499);
        set("max_energy", 499);
        set("missiles", 70);
        set("max_missiles", 70);
        set("power_bombs", 10);
        set("max_power_bombs", 10);
        set("x", 100);
        set("y", 200);
        set("hours", 1);
        set("minutes", 23);
        set("seconds", 45);
    }

    void set(const std::string &key, int value) {
        const auto &field = profile.at("fields").at(key);
        auto address =
            static_cast<uint32_t>(std::stoul(field.at("address").get<std::string>(), nullptr, 0));
        for (size_t i = 0; i < field.at("size").get<size_t>(); ++i)
            memory[address + i] = static_cast<uint8_t>(uint32_t(value) >> (i * 8));
    }

    void set_unit(const std::string &key, int value) {
        const auto &field = profile.at("indirect").at("fields").at(key);
        auto address = 0x0202be94u + field.at("offset").get<unsigned>();
        for (size_t i = 0; i < field.at("size").get<size_t>(); ++i)
            memory[address + static_cast<uint32_t>(i)] =
                static_cast<uint8_t>(uint32_t(value) >> (i * 8));
    }

    Status status() override {
        if (fail)
            throw ProtocolError("timeout");
        bool snes = profile.value("system", "gba") == "snes";
        return {state,
                !identity_override.empty() ? identity_override
                : changed && polls++
                    ? "other,content"
                    : (snes ? (header_wrong ? "GBA,wrong" : "super_nes,game") : "GBA,Fusion"),
                crc};
    }

    std::string session_profile() const override {
        return trusted ? profile.at("id").get<std::string>() : std::string{};
    }

    Blocks regions(const Regions &ranges) override {
        if (fail)
            throw ProtocolError("timeout");
        if (mario_state_during_read >= 0 && ++reads == 2) {
            set("player_state", mario_state_during_read);
            if (mario_level_during_read)
                set("level", 9);
        }
        if (unit_change && ++reads == 5)
            set_unit("index", 3);
        if (pointer_change && ++reads == 6)
            set("active_unit", 0);
        if ((room_change || door_during_read) && ++reads == 3) {
            if (door_during_read)
                set("mode", 11);
            else
                set(profile.at("id") == "snes-super-mario-world" ? "level" : "room", 9);
        }
        Blocks blocks;
        for (auto [address, size] : ranges) {
            Bytes bytes;
            for (size_t i = 0; i < size; ++i)
                bytes.push_back(memory[address + static_cast<uint32_t>(i)]);
            if (header_wrong && address == 0x080000a0)
                bytes[12] = 'X';
            if (corrupt && !bytes.empty())
                bytes.pop_back();
            blocks[address] = std::move(bytes);
        }
        return blocks;
    }
};

struct SessionRomFixture : Reader {
    Bytes bytes = Bytes(2048, 0x42);
    std::string name = "core-test,fixture";
    std::string state = "PLAYING";
    bool fail = false;

    Status status() override {
        if (fail)
            throw ProtocolError("timeout");
        return {state, name, ""};
    }

    Blocks regions(const Regions &ranges) override {
        if (fail)
            throw ProtocolError("timeout");
        Blocks result;
        for (auto [address, size] : ranges) {
            size_t offset = address - 0x01234000u;
            if (offset + size > bytes.size())
                throw ProtocolError("outside ROM");
            result[address] = Bytes(bytes.begin() + offset, bytes.begin() + offset + size);
        }
        return result;
    }
};
} // namespace

int main() {
    try {
        {
            auto gba = MemoryMapping::for_profile(Json{{"system", "gba"}});
            auto snes = MemoryMapping::for_profile(Json{{"system", "snes"}});
            check(gba.command() == "READ_CORE_MEMORY" &&
                      gba.translate(0x080000a0, 32) == 0x080000a0,
                  "GBA mapping preserves system addresses");
            check(snes.command() == "READ_CORE_RAM" && snes.translate(0x7e09c2, 2) == 0x9c2 &&
                      snes.restore(0x9c2) == 0x7e09c2,
                  "SNES WRAM mapping");
            check(snes.translate(0x7fffff, 1) == 0x1ffff, "SNES WRAM upper boundary");
            auto invalid = [](const std::function<void()> &action) {
                try {
                    action();
                } catch (const std::exception &) {
                    return true;
                }
                return false;
            };
            check(invalid([&] { (void)snes.translate(0x7dffff, 1); }), "SNES lower bound");
            check(invalid([&] { (void)snes.translate(0x7fffff, 2); }), "SNES upper bound");
            check(invalid([&] { (void)gba.translate(0xffffffff, 2); }), "GBA address overflow");
            check(invalid([] { (void)MemoryMapping::for_profile(Json{{"system", "unknown"}}); }),
                  "unknown mapping rejected");
        }
        auto status = UdpReader::parse_status("GET_STATUS PLAYING GBA,Fusion,crc32=6C75479C");
        check(status.crc.empty() && status.state == "PLAYING", "status ignores CRC");
        check(UdpReader::parse_status("GET_STATUS CONTENTLESS").state == "CONTENTLESS",
              "contentless");
        check(UdpReader::parse_status("GET_STATUS PLAYING GBA,Fusion,crc32=xyz").crc.empty(),
              "incorrect CRC ignored");
        check(UdpReader::parse_status("GET_STATUS PLAYING GBA,Fusion").crc.empty(),
              "missing CRC accepted");
        {
            SessionRomFixture source;
            bool alive = true;
            SessionReader verified(
                source, {"test-profile", "fixture", {"core-test"}, [&] { return alive; }});
            check(verified.session_profile().empty(), "identity unavailable before status");
            check(verified.status().crc.empty() && verified.session_profile() == "test-profile",
                  "session identity established without CRC");
            source.name = "core-test,other";
            bool rejected = false;
            try {
                (void)verified.status();
            } catch (const Unavailable &) {
                rejected = true;
            }
            check(rejected && verified.session_profile().empty(),
                  "content change invalidates session");
            source.name = "core-test,fixture";
            rejected = false;
            try {
                (void)verified.status();
            } catch (const Unavailable &) {
                rejected = true;
            }
            check(rejected, "invalid session cannot silently reconnect");
            SessionReader disconnected(
                source, {"test-profile", "fixture", {"core-test"}, [&] { return alive; }});
            (void)disconnected.status();
            alive = false;
            rejected = false;
            try {
                (void)disconnected.status();
            } catch (const Unavailable &) {
                rejected = true;
            }
            check(rejected && disconnected.session_profile().empty(),
                  "process or channel loss invalidates session");
            alive = true;
            SessionReader lost_before_publish(
                source, {"test-profile", "fixture", {"core-test"}, [&] { return alive; }});
            (void)lost_before_publish.status();
            alive = false;
            rejected = false;
            try {
                lost_before_publish.confirm_sample();
            } catch (const Unavailable &) {
                rejected = true;
            }
            check(rejected && lost_before_publish.session_profile().empty(),
                  "channel loss before publishing clears identity");
            alive = true;
            SessionReader retries(
                source, {"test-profile", "fixture", {"core-test"}, [&] { return alive; }});
            source.fail = true;
            rejects([&] { (void)retries.status(); });
            source.fail = false;
            (void)retries.status();
            retries.confirm_sample();
            source.fail = true;
            rejects([&] { (void)retries.status(); });
            source.fail = false;
            (void)retries.status();
            retries.confirm_sample();
            source.fail = true;
            rejects([&] { (void)retries.status(); });
            rejects([&] { (void)retries.status(); });
            rejects([&] { (void)retries.status(); });
            source.fail = false;
            check(retries.session_profile().empty(),
                  "transport failure withholds the session profile");
            rejects_unavailable([&] { retries.confirm_sample(); });
            (void)retries.status();
            retries.confirm_sample();
            check(retries.session_profile() == "test-profile",
                  "repeated transport failures recover after verification");
            source.fail = true;
            rejects([&] { (void)retries.status(); });
            source.fail = false;
            source.name = "other-core,fixture";
            rejected = false;
            try {
                (void)retries.status();
            } catch (const Unavailable &) {
                rejected = true;
            }
            check(rejected && retries.session_profile().empty(),
                  "changed core cannot recover after transport failure");
            source.name = "core-test,fixture";
            rejects_unavailable([&] { (void)retries.status(); });
            SessionReader memory_retry(
                source, {"test-profile", "fixture", {"core-test", "alternate-core"}, [&] {
                             return alive;
                         }});
            (void)memory_retry.status();
            memory_retry.confirm_sample();
            source.fail = true;
            rejects([&] { (void)memory_retry.regions({{0x01234000, 1}}); });
            check(memory_retry.session_profile().empty(), "memory timeout withdraws identity");
            source.fail = false;
            source.name = "alternate-core,fixture";
            rejects_unavailable([&] { (void)memory_retry.status(); });
            source.name = "core-test,fixture";
            rejects_unavailable([&] { (void)memory_retry.status(); });
            SessionReader contentless_retry(
                source, {"test-profile", "fixture", {"core-test"}, [&] { return alive; }});
            (void)contentless_retry.status();
            contentless_retry.confirm_sample();
            source.fail = true;
            rejects([&] { (void)contentless_retry.status(); });
            source.fail = false;
            source.state = "CONTENTLESS";
            rejects_unavailable([&] { (void)contentless_retry.status(); });
            source.state = "PLAYING";
            rejects_unavailable([&] { (void)contentless_retry.status(); });
            source.name = "wrong-core,fixture";
            SessionReader wrong_core(
                source, {"test-profile", "fixture", {"core-test"}, [&] { return alive; }});
            rejected = false;
            try {
                (void)wrong_core.status();
            } catch (const Unavailable &) {
                rejected = true;
            }
            check(rejected, "wrong core rejected");
        }
        check(UdpReader::parse_memory("READ_CORE_MEMORY 3001310 f3 01", 0x03001310, 2) ==
                  Bytes({0xf3, 0x01}),
              "memory bytes");
        rejects([] { UdpReader::parse_memory("READ_CORE_MEMORY 3001310 f3", 0x03001310, 2); });
        rejects(
            [] { UdpReader::parse_memory("READ_CORE_MEMORY 3001310 f3 01 00", 0x03001310, 2); });
        rejects([] { UdpReader::parse_memory("READ_CORE_MEMORY 3001312 f3 01", 0x03001310, 2); });
        rejects([] { UdpReader::parse_memory("READ_CORE_MEMORY 3001310 gg 01", 0x03001310, 2); });
        rejects([] {
            UdpReader::parse_memory("READ_CORE_MEMORY 3001310 -1 no memory map defined", 0x03001310,
                                    2);
        });
        auto profiles = load_profiles(TEST_PROFILE_DIR);
        check(profiles.size() == 5, "supported native profiles should load");
        for (const auto &profile : profiles)
            if (profile.at("id") == "snes-super-mario-world") {
                Fixture source(profile);
                source.crc.clear();
                bool alive = true;
                SessionReader session(
                    source,
                    {"snes-super-mario-world", "game", {"super_nes"}, [&] { return alive; }});
                check(collect(session, profiles).state == "LIVE",
                      "SNES session produces values without CRC");
                source.crc = "wrong";
                check(collect(session, profiles).state == "LIVE",
                      "CRC changes do not decide session identity");
                source.identity_override = "super_nes,other-game";
                check(collect(session, profiles).values.empty(),
                      "observed game change clears values");
                source.identity_override = "super_nes,game";
                check(collect(session, profiles).values.empty(),
                      "changed session requires restart");
                SessionReader disconnect(
                    source,
                    {"snes-super-mario-world", "game", {"super_nes"}, [&] { return alive; }});
                check(collect(disconnect, profiles).state == "LIVE", "new session starts");
                source.fail = true;
                check(collect(disconnect, profiles).values.empty(),
                      "disconnect clears live values");
                source.fail = false;
                check(collect(disconnect, profiles).state == "LIVE",
                      "temporary disconnect recovers");
                source.fail = true;
                for (int i = 0; i < 3; ++i)
                    check(collect(disconnect, profiles).values.empty(),
                          "repeated failures clear values");
                source.fail = false;
                check(collect(disconnect, profiles).state == "LIVE",
                      "repeated failures recover after session verification");
            }
        for (const auto &profile : profiles)
            if (profile.at("id") == "gba-fire-emblem-sacred-stones") {
                Fixture f(profile);
                auto sample = collect(f, profiles);
                check(sample.state == "LIVE" && sample.values.at("hp") == 56 &&
                          sample.values.at("max_hp") == 56 && sample.values.at("level") == 20 &&
                          sample.text_values.at("exp") == "--",
                      "selected unit is decoded");
                f.state = "PAUSED";
                check(collect(f, profiles).state == "PAUSED", "paused unit remains visible");
                f.state = "PLAYING";
                f.set_unit("state", 0);
                check(collect(f, profiles).values.empty(),
                      "stale pointer after deselection clears values");
                f.set_unit("state", 1);
                f.set("active_unit", 0);
                check(collect(f, profiles).values.empty(), "null pointer clears values");
                f.set("active_unit", 0x03000000);
                check(collect(f, profiles).values.empty(), "pointer outside EWRAM is rejected");
                f.set("active_unit", 0x0202be95);
                check(collect(f, profiles).values.empty(), "unaligned pointer is rejected");
                f.set("active_unit", 0x0202be94);
                f.set_unit("character_data", 0);
                check(collect(f, profiles).values.empty(), "invalid unit identity clears values");
                f.set_unit("character_data", 0x0880403c);
                f.set_unit("hp", 57);
                check(collect(f, profiles).values.empty(), "invalid HP clears values");
                f.set_unit("hp", 56);
                f.unit_change = true;
                f.reads = 0;
                check(collect(f, profiles).values.empty(),
                      "unit identity changing during sample clears values");
                f.unit_change = false;
                f.set_unit("index", 2);
                f.pointer_change = true;
                f.reads = 0;
                check(collect(f, profiles).values.empty(),
                      "pointer changing during sample clears values");
            }
        for (const auto &profile : profiles) {
            if (profile.at("id") == "snes-super-mario-world" ||
                profile.at("id") == "gba-fire-emblem-sacred-stones")
                continue;
            Fixture f(profile);
            auto sample = collect(f, profiles);
            check(sample.state == "LIVE" && sample.values.at("energy") == 499, "gameplay read");
            f.set("missiles", 67);
            check(collect(f, profiles).values.at("missiles") == 67, "changed missiles");
            f.set("mode", profile.at("map_mode"));
            check(collect(f, profiles).state == "MAP", "map remains valid");
            f.state = "PAUSED";
            check(collect(f, profiles).state == "PAUSED", "pause retains values");
            f.state = "PLAYING";
            f.set("mode", 0);
            sample = collect(f, profiles);
            check(sample.state == "WAITING" && sample.values.empty(), "menu clears values");
            f.set("mode", profile.at("gameplay_mode"));
            f.set("energy", 500);
            sample = collect(f, profiles);
            check(sample.state == "WAITING" && sample.values.empty(),
                  "invalid count clears values");
            f.set("energy", 499);
            f.changed = true;
            f.polls = 0;
            check(collect(f, profiles).values.empty(), "content swap invalidates sample");
            f.changed = false;
            f.header_wrong = true;
            check(collect(f, profiles).values.empty(), "wrong header rejected");
            f.header_wrong = false;
            f.corrupt = true;
            check(collect(f, profiles).state == "DISCONNECTED", "short block rejected");
            f.corrupt = false;
            f.room_change = true;
            f.reads = 0;
            check(collect(f, profiles).values.empty(), "room transition rejected");
            f.room_change = false;
            f.fail = true;
            sample = collect(f, profiles);
            check(sample.state == "DISCONNECTED" && sample.values.empty(), "timeout clears values");
            f.fail = false;
            f.trusted = false;
            check(collect(f, profiles).values.empty(), "unverified session rejected");
        }
        for (const auto &profile : profiles)
            if (profile.at("id") != "snes-super-mario-world" &&
                profile.at("id") != "gba-fire-emblem-sacred-stones") {
                Fixture f(profile);
                const bool snes = profile.value("system", "gba") == "snes";
                const int missile_limit =
                    snes ? 230 : (profile.at("id") == "gba-metroid-fusion" ? 255 : 999);
                const int energy_limit = snes ? 1499 : 2099;
                f.set("energy", energy_limit);
                f.set("max_energy", energy_limit);
                f.set("missiles", missile_limit);
                f.set("max_missiles", missile_limit);
                check(collect(f, profiles).state == "LIVE",
                      "valid Metroid capacity boundaries accepted");
                f.set("max_missiles", missile_limit + 1);
                check(collect(f, profiles).values.empty(), "Metroid missile limit enforced");
                f.set("max_missiles", missile_limit);
                f.set("max_energy", energy_limit + 1);
                check(collect(f, profiles).values.empty(), "Metroid energy limit enforced");
                f.set("max_energy", energy_limit);
                f.set("seconds", 60);
                check(collect(f, profiles).values.empty(), "Metroid timer limit enforced");
                f.set("seconds", 59);
                f.set("area", 7);
                check(collect(f, profiles).values.empty(), "Metroid area limit enforced");
                if (!snes) {
                    f.set("area", 0);
                    f.set("submode", 1);
                    check(collect(f, profiles).values.empty(),
                          "Metroid door transition clears sample");
                    f.set("mode", profile.at("map_mode"));
                    check(collect(f, profiles).state == "MAP", "Metroid map accepts its submode");
                }
            }
        for (const auto &profile : profiles)
            if (profile.at("id") == "snes-super-metroid") {
                using Clock = std::chrono::steady_clock;
                const auto now = Clock::now();
                Fixture f(profile);
                TransitionRetainer retainer;
                auto live = retainer.apply(collect(f, profiles), now);
                check(live.state == "LIVE" && live.values.at("energy") == 499,
                      "initial verified sample");
                f.set("mode", 11);
                f.set("energy", 0);
                f.set("max_energy", 0);
                auto held = retainer.apply(collect(f, profiles), now + std::chrono::seconds(1));
                check(held.state == "TRANSITION" && held.values.at("energy") == 499 &&
                          held.text_values.at("area_name") == "CRATERIA",
                      "door holds verified values even if transient memory clears");
                auto expired = retainer.apply(collect(f, profiles), now + std::chrono::seconds(16));
                check(expired.state == "WAITING" && expired.values.empty(),
                      "transition hold expires");
                check(retainer.apply(collect(f, profiles), now + std::chrono::seconds(17))
                          .values.empty(),
                      "expired hold cannot restart");
                f.set("mode", 8);
                f.set("energy", 480);
                f.set("max_energy", 499);
                check(retainer.apply(collect(f, profiles), now + std::chrono::seconds(18))
                              .values.at("energy") == 480,
                      "fresh gameplay replaces retained values");
                f.set("mode", 11);
                f.trusted = false;
                check(retainer.apply(collect(f, profiles), now + std::chrono::seconds(19))
                          .values.empty(),
                      "content change clears retained values");
                f.trusted = true;
                f.set("mode", 8);
                retainer.apply(collect(f, profiles), now + std::chrono::seconds(20));
                f.set("mode", 11);
                f.fail = true;
                check(retainer.apply(collect(f, profiles), now + std::chrono::seconds(21)).state ==
                          "DISCONNECTED",
                      "disconnect clears retained values");
                f.fail = false;
                check(retainer.apply(collect(f, profiles), now + std::chrono::seconds(22))
                          .values.empty(),
                      "no hold after disconnect");
                f.set("mode", 8);
                f.door_during_read = true;
                f.reads = 0;
                auto changing = collect(f, profiles);
                check(changing.state == "HOLD" && changing.values.empty(),
                      "guard changes in a door transition never expose partial data");
            }
        for (const auto &profile : profiles)
            if (profile.at("id") == "snes-super-metroid") {
                Fixture f(profile);
                const std::vector<std::string> names{"CRATERIA",     "BRINSTAR", "NORFAIR",
                                                     "WRECKED SHIP", "MARIDIA",  "TOURIAN",
                                                     "CERES"};
                for (size_t area = 0; area < names.size(); ++area) {
                    f.set("area", static_cast<int>(area));
                    auto sample = collect(f, profiles);
                    check(sample.state == "LIVE" &&
                              sample.text_values.at("area_name") == names[area],
                          "Super Metroid area name");
                    check(sample.json().at("values").at("area_name") == names[area],
                          "text included in recorded sample");
                }
                f.set("area", 7);
                check(collect(f, profiles).state == "WAITING",
                      "unknown Super Metroid area rejected");
            }
        for (const auto &profile : profiles)
            if (profile.at("id") == "snes-super-metroid") {
                Fixture f(profile);
                f.set("mode", 0x2a);
                check(collect(f, profiles).values.empty(),
                      "attract-mode demo must not become live gameplay");
                f.set("mode", 8);
                f.set("supers", 6);
                f.set("max_supers", 5);
                check(collect(f, profiles).values.empty(), "invalid SNES super missiles");
                f.set("supers", 5);
                f.set("reserve_energy", 401);
                f.set("max_reserve_energy", 400);
                check(collect(f, profiles).values.empty(), "invalid reserve energy");
            }
        for (const auto &profile : profiles)
            if (profile.value("system", "gba") == "snes") {
                Fixture f(profile);
                f.identity_override = "Snes9x,game";
                check(collect(f, profiles).state == "LIVE",
                      "ROCKNIX Snes9x identity with matching ROM");
                f.identity_override = "Snes9x-unverified,game";
                check(collect(f, profiles).values.empty(), "unrecognized core identity rejected");
                f.identity_override = "Snes9x,game";
                f.crc = "00000000";
                check(collect(f, profiles).state == "LIVE",
                      "session identity does not depend on CRC");
                f.trusted = false;
                check(collect(f, profiles).values.empty(), "unverified SNES session rejected");
            }
        check(UdpReader::parse_memory("READ_CORE_RAM 9c2 63 00", 0x9c2, 2, "READ_CORE_RAM") ==
                  Bytes({99, 0}),
              "SNES RAM response");
        rejects([] {
            UdpReader::parse_memory("READ_CORE_MEMORY 9c2 63 00", 0x9c2, 2, "READ_CORE_RAM");
        });
        for (const auto &profile : profiles)
            if (profile.at("id") == "snes-super-mario-world") {
                Fixture f(profile);
                auto sample = collect(f, profiles);
                check(sample.state == "LIVE" && sample.values.at("lives") == 5,
                      "Mario lives are stored minus one");
                check(sample.values.at("score") == 12340 && sample.values.at("time") == 300,
                      "Mario score and timer decode");
                f.set("mario_score_lo", 140);
                check(collect(f, profiles).values.at("score") == 1400,
                      "Mario score uses ten-point units");
                f.set("mario_score_lo", 1234);
                check(sample.values.at("dragon_coins") == 0, "Dragon Coin count starts at zero");
                f.set("dragon_coins", 3);
                check(collect(f, profiles).values.at("dragon_coins") == 3,
                      "Dragon Coin count updates");
                f.set("dragon_coins", 7);
                check(collect(f, profiles).values.at("dragon_coins") == 7,
                      "levels may contain more than five Dragon Coins");
                f.set("character", 1);
                check(collect(f, profiles).values.at("score") == 56780, "Luigi uses own score");
                f.set("luigi_score_lo", 0x423f);
                f.set("luigi_score_hi", 0x0f);
                check(collect(f, profiles).values.at("score") == 9999990,
                      "maximum stored score is expressed in points");
                f.set("luigi_score_lo", 0x4240);
                check(collect(f, profiles).values.empty(), "score above stored maximum rejected");
                f.set("luigi_score_lo", 5678);
                f.set("luigi_score_hi", 0);
                f.set("pause", 1);
                sample = collect(f, profiles);
                check(sample.state == "PAUSED" && sample.values.at("dragon_coins") == 7,
                      "Mario in-game pause retains Dragon Coins");
                f.set("pause", 0);
                f.state = "PAUSED";
                sample = collect(f, profiles);
                check(sample.state == "PAUSED" && sample.values.at("dragon_coins") == 7,
                      "RetroArch pause retains Dragon Coins");
                f.state = "PLAYING";
                for (int mode : {0, 7, 14, 19, 22}) {
                    f.set("mode", mode);
                    check(collect(f, profiles).values.empty(),
                          "Mario menus/demo/overworld clear data");
                }
                f.set("mode", 20);
                f.set("intro", 1);
                check(collect(f, profiles).values.empty(), "Mario intro rejected");
                f.set("intro", 0);
                f.set("player_state", 1);
                sample = collect(f, profiles);
                check(sample.state == "LIVE" && sample.values.at("coins") == 12,
                      "shrinking after damage keeps live values");
                f.set("player_state", 2);
                sample = collect(f, profiles);
                check(sample.state == "LIVE" && sample.values.at("coins") == 12,
                      "growth keeps live values");
                f.set("player_state", 3);
                sample = collect(f, profiles);
                check(sample.state == "LIVE" && sample.values.at("coins") == 12,
                      "cape growth keeps live values");
                f.set("player_state", 4);
                sample = collect(f, profiles);
                check(sample.state == "LIVE" && sample.values.at("coins") == 12,
                      "flower growth keeps live values");
                f.set("player_state", 9);
                sample = collect(f, profiles);
                check(sample.state == "LIVE" && sample.values.at("coins") == 12,
                      "Mario death keeps live values");
                f.set("mode", 14);
                check(collect(f, profiles).values.empty(),
                      "Mario overworld clears values after death");
                f.set("mode", 20);
                f.set("player_state", 0);
                for (int next : {1, 2, 3, 4, 9}) {
                    Fixture changing(profile);
                    TransitionRetainer retainer;
                    auto now = std::chrono::steady_clock::now();
                    retainer.apply(collect(changing, profiles), now);
                    changing.reads = 0;
                    changing.mario_state_during_read = next;
                    auto held = retainer.apply(collect(changing, profiles), now);
                    check(held.state == "TRANSITION" && held.values.at("coins") == 12,
                          "Mario transformation retains verified sample");
                    check(retainer.apply(collect(changing, profiles), now).state == "LIVE",
                          "Mario transformation resumes live samples");
                }
                Fixture changing_level(profile);
                changing_level.mario_state_during_read = 2;
                changing_level.mario_level_during_read = true;
                check(collect(changing_level, profiles).state == "WAITING",
                      "Mario level change during transformation never retains data");
                for (const auto &[key, value] : Values{{"coins", 100},
                                                       {"lives_raw", 255},
                                                       {"timer_ones", 10},
                                                       {"powerup", 4},
                                                       {"item_box", 5},
                                                       {"character", 2},
                                                       {"pause", 2},
                                                       {"mario_score_hi", 255}}) {
                    Fixture bad(profile);
                    bad.set(key, static_cast<int>(value));
                    check(collect(bad, profiles).values.empty(), "invalid Mario HUD data rejected");
                }
                f.room_change = true;
                f.reads = 0;
                check(collect(f, profiles).values.empty(), "Mario level transition rejected");
                f.room_change = false;
                f.changed = true;
                check(collect(f, profiles).values.empty(), "Mario content swap rejected");
                f.changed = false;
                f.header_wrong = true;
                check(collect(f, profiles).values.empty(), "Mario wrong core rejected");
                f.header_wrong = false;
                f.fail = true;
                check(collect(f, profiles).state == "DISCONNECTED",
                      "Mario disconnect clears values");
                f.fail = false;
                f.set("coins", 13);
                check(collect(f, profiles).values.at("coins") == 13,
                      "Mario recovers with fresh values");
            }
        // A broken or hostile profile must fail closed and remain bounded.
        auto script_path = std::filesystem::temp_directory_path() / "retro-canvas-script-test.lua";
        auto script_rejected = [&](const char *source) {
            {
                std::ofstream out(script_path);
                out << source;
            }
            bool rejected = false;
            try {
                (void)interpret_script(script_path.string(), {}, {"PLAYING", "", ""});
            } catch (const Unavailable &) {
                rejected = true;
            }
            check(rejected, "unsafe or invalid script accepted");
        };
        script_rejected("return function() while true do end end");
        script_rejected("return function() return os.execute('true') end");
        script_rejected("return function() return 'LIVE', {score = true} end");
        script_rejected("return function() return 'LIVE', {name = '\\0'} end");
        script_rejected("return function() return 'BOGUS', {} end");
        std::filesystem::remove(script_path);
        auto metroid = std::find_if(profiles.begin(), profiles.end(), [](const Json &p) {
            return p.at("id") == "gba-metroid-fusion";
        });
        Fixture locked_fusion(*metroid);
        locked_fusion.set("weaponsStatus", 0x11);
        auto locked_sample = collect(locked_fusion, profiles);
        check(locked_sample.state == "LIVE" && locked_sample.values.at("power_bombs") == 10 &&
                  locked_sample.values.at("power_bombs_unlocked") == 0,
              "Fusion retains ammo but marks Power Bombs locked");
        locked_fusion.set("weaponsStatus", 0x31);
        auto unlocked_sample = collect(locked_fusion, profiles);
        check(unlocked_sample.state == "LIVE" &&
                  unlocked_sample.values.at("power_bombs_unlocked") == 1,
              "Fusion marks unlocked Power Bombs available");
        Fixture signed_fixture(*metroid);
        Json fields = {{"signed", {{"address", "0x02000000"}, {"size", 2}, {"signed", true}}}};
        signed_fixture.memory[0x02000000] = 0xff;
        signed_fixture.memory[0x02000001] = 0xff;
        check(read_fields(signed_fixture, fields).at("signed") == -1, "signed little endian");
        std::cout << checks << " native checks passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
