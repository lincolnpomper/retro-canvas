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
        return state == b.state && identity == b.identity && crc == b.crc;
    }
};

struct Reader {
    virtual ~Reader() = default;
    virtual Status status() = 0;

    virtual void configure(const Json &) {}

    virtual Blocks regions(const Regions &) = 0;

    Bytes read(uint32_t address, size_t size) {
        return regions({{address, size}}).at(address);
    }
};

class UdpReader final : public Reader {
  public:
    explicit UdpReader(int port, bool fast_verified_session = false);
    Status status() override;
    Blocks regions(const Regions &) override;
    void configure(const Json &) override;
    static Status parse_status(const std::string &);
    static Bytes parse_memory(const std::string &, uint32_t, size_t,
                              const std::string &command = "READ_CORE_MEMORY");
    Blocks verification_regions(const Regions &);

  private:
    int port_;
    std::string memory_command_ = "READ_CORE_MEMORY";
    uint32_t bus_base_ = 0;
    uint64_t address_limit_ = uint64_t{1} << 32;
#ifdef _WIN32
    std::chrono::steady_clock::time_point last_exchange_{};
    std::chrono::milliseconds exchange_interval_{100};
#endif
    std::vector<std::string> exchange(const std::vector<std::string> &commands, bool verification = false);
    Blocks read_regions(const Regions &, bool verification);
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

std::vector<Json> load_profiles(const std::filesystem::path &,
                                const std::function<void(Json &)> &normalize = {});
void validate_runtime(const Json &);
Values read_fields(Reader &, const Json &fields);
Sample interpret_script(const std::string &, const Values &, const Status &);
Sample collect(Reader &, const std::vector<Json> &);
} // namespace companion
