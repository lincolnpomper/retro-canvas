#pragma once
#include "companion.hpp"

namespace companion {
// For a launcher-controlled session with a profile-verified ROM; addresses and
// accepted core identifiers come from the profile, not this adapter.
class VerifiedSessionReader final : public Reader {
  public:
    VerifiedSessionReader(Reader &, Bytes rom, std::string crc, std::string basename,
                          uint32_t rom_address, std::vector<std::string> core_ids);
    Status status() override;
    void configure(const Json &profile) override { source_.configure(profile); }
    Blocks regions(const Regions &ranges) override { return source_.regions(ranges); }
  private:
    Reader &source_;
    Bytes rom_;
    std::string crc_, basename_, verified_identity_;
    uint32_t rom_address_;
    std::vector<std::string> core_ids_;
    bool verified_ = false;
    void check(const Regions &, bool fast);
};
}
