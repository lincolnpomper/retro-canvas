#include "verified_session.hpp"
#include <algorithm>
#include <random>

namespace companion {
VerifiedSessionReader::VerifiedSessionReader(Reader &source, Bytes rom, std::string crc,
                                             std::string basename, uint32_t rom_address,
                                             std::vector<std::string> core_ids)
    : source_(source), rom_(std::move(rom)), crc_(std::move(crc)), basename_(std::move(basename)),
      rom_address_(rom_address), core_ids_(std::move(core_ids)) {
    if (rom_.empty() || rom_.size() > 32 * 1024 * 1024 || crc_.size() != 8 || basename_.empty() ||
        uint64_t(rom_address_) + rom_.size() > (uint64_t{1} << 32) || core_ids_.empty())
        throw std::invalid_argument("invalid verified session ROM");
}

void VerifiedSessionReader::check(const Regions &ranges, bool fast) {
    Blocks blocks;
    if (fast) {
        if (auto udp = dynamic_cast<UdpReader *>(&source_)) blocks = udp->verification_regions(ranges);
        else blocks = source_.regions(ranges);
    } else blocks = source_.regions(ranges);
    for (auto [address, count] : ranges) {
        const auto offset = static_cast<size_t>(address - rom_address_);
        auto found = blocks.find(address);
        if (address < rom_address_ || offset + count > rom_.size() || found == blocks.end() ||
            found->second.size() != count ||
            !std::equal(found->second.begin(), found->second.end(), rom_.begin() + offset))
            throw Unavailable("loaded ROM does not match the verified session ROM");
    }
}

Status VerifiedSessionReader::status() {
    try {
        auto status = source_.status();
        if (!status.crc.empty()) { verified_ = false; return status; }
        const auto comma = status.identity.find(',');
        const auto core = status.identity.substr(0, comma);
        if ((status.state != "PLAYING" && status.state != "PAUSED") || comma == std::string::npos ||
            std::find(core_ids_.begin(), core_ids_.end(), core) == core_ids_.end() ||
            status.identity.substr(comma + 1) != basename_) {
            verified_ = false;
            return status;
        }
        if (!verified_ || verified_identity_ != status.identity) {
            verified_ = false;
            for (size_t offset = 0; offset < rom_.size();) {
                Regions ranges;
                while (ranges.size() < 32 && offset < rom_.size()) {
                    const auto count = std::min<size_t>(512, rom_.size() - offset);
                    ranges.emplace_back(rom_address_ + static_cast<uint32_t>(offset), count);
                    offset += count;
                }
                check(ranges, true);
            }
            if (!(source_.status() == status)) throw Unavailable("content changed during ROM verification");
            verified_identity_ = status.identity;
            verified_ = true;
        }
        // Recheck randomly chosen ROM bytes for each status, including the final
        // status after a sample. This detects accidental content changes with high
        // probability, but is not proof against a hostile local process.
        std::random_device random;
        Regions guards;
        const auto count = std::min<size_t>(512, rom_.size());
        for (size_t i = 0; i < 4; ++i) {
            auto offset = static_cast<size_t>(random()) % (rom_.size() - count + 1);
            auto address = rom_address_ + static_cast<uint32_t>(offset);
            if (std::none_of(guards.begin(), guards.end(), [address](const auto &r) { return r.first == address; }))
                guards.emplace_back(address, count);
        }
        check(guards, false);
        status.crc = crc_;
        return status;
    } catch (...) { verified_ = false; throw; }
}
} // namespace companion
