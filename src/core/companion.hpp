#pragma once
#include <nlohmann/json.hpp>
#include <cstdint>
#include <chrono>
#include <optional>
#include <filesystem>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace companion {
using Json = nlohmann::json;
using Bytes = std::vector<uint8_t>;
using Regions = std::vector<std::pair<uint32_t, size_t>>;
using Blocks = std::map<uint32_t, Bytes>;
using Values = std::map<std::string, int64_t>;

struct ProtocolError : std::runtime_error {
    using runtime_error::runtime_error;
};

struct Unavailable : std::runtime_error {
    using runtime_error::runtime_error;
};

struct Status {
    std::string state, identity, crc;

    bool operator==(const Status &b) const {
        return state == b.state && identity == b.identity;
    }
};

struct Reader {
    virtual ~Reader() = default;
    virtual Status status() = 0;

    // A profile is trusted only when the launcher has bound it to this session.
    virtual std::string session_profile() const { return {}; }
    virtual void confirm_sample() {}

    virtual void configure(const Json &) {}

    virtual Blocks regions(const Regions &) = 0;

    Bytes read(uint32_t address, size_t size) {
        return regions({{address, size}}).at(address);
    }
};

struct SessionEvidence {
    std::string profile, basename;
    std::vector<std::string> core_ids;
    std::function<bool()> channel_alive;
};

// Translates profile addresses into the memory interface exposed by a core.
class MemoryMapping {
  public:
    static MemoryMapping for_profile(const Json &);
    std::string command() const;
    uint32_t translate(uint32_t address, size_t size) const;
    uint32_t restore(uint32_t address) const;
  private:
    explicit MemoryMapping(uint32_t base) : base_(base) {}
    uint32_t base_;
};

// Invalidates the session after repeated transport failures or an observed transition.
class SessionReader final : public Reader {
  public:
    SessionReader(Reader &, SessionEvidence);
    Status status() override;
    std::string session_profile() const override;
    void confirm_sample() override;
    void configure(const Json &profile) override { source_.configure(profile); }
    Blocks regions(const Regions &) override;
  private:
    Reader &source_;
    SessionEvidence evidence_;
    bool established_ = false, committed_ = false, invalid_ = false;
    unsigned consecutive_failures_ = 0;
    std::string identity_;
    void check_channel();
};

class UdpReader final : public Reader {
  public:
    explicit UdpReader(int port, bool launcher_session = false);
    Status status() override;
    Blocks regions(const Regions &) override;
    void request_screenshot();
    void configure(const Json &) override;
    static Status parse_status(const std::string &);
    static Bytes parse_memory(const std::string &, uint32_t, size_t,
                              const std::string &command = "READ_CORE_MEMORY");

  private:
    int port_;
    MemoryMapping mapping_ = MemoryMapping::for_profile(Json::object());
#ifdef _WIN32
    std::chrono::steady_clock::time_point last_exchange_{};
    std::chrono::milliseconds exchange_interval_{100};
#endif
    std::vector<std::string> exchange(const std::vector<std::string> &commands);
};

struct Sample {
    std::string state = "WAITING", title = "RETRO CANVAS", profile, error;
    Values values;
    std::map<std::string, std::string> text_values;
    std::string content_identity;
    Json json() const;
};

// Hold a verified sample briefly only when a profile explicitly identifies a transition.
class TransitionRetainer {
  public:
    Sample apply(Sample sample, std::chrono::steady_clock::time_point now);
  private:
    std::optional<Sample> last_;
    std::optional<std::chrono::steady_clock::time_point> started_;
};

std::vector<Json> load_profiles(const std::filesystem::path &);
Values read_fields(Reader &, const Json &fields);
Sample interpret_script(const std::string &, const Values &, const Status &);
Sample collect(Reader &, const std::vector<Json> &);
} // namespace companion
