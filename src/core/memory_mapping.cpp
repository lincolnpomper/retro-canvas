#include "companion.hpp"

namespace companion {
MemoryMapping MemoryMapping::for_profile(const Json &profile) {
    const auto system = profile.value("system", "gba");
    if (system == "gba")
        return MemoryMapping(0);
    if (system == "snes")
        return MemoryMapping(0x7e0000);
    throw Unavailable("unsupported memory mapping");
}

std::string MemoryMapping::command() const {
    return base_ ? "READ_CORE_RAM" : "READ_CORE_MEMORY";
}

uint32_t MemoryMapping::translate(uint32_t address, size_t size) const {
    if (!size || size > 512 || uint64_t(address) + size > (uint64_t{1} << 32))
        throw std::invalid_argument("invalid memory range");
    if (base_ && (address < base_ || uint64_t(address) + size > uint64_t(base_) + 0x20000))
        throw std::invalid_argument("SNES read outside WRAM");
    return address - base_;
}

uint32_t MemoryMapping::restore(uint32_t address) const {
    return address + base_;
}
} // namespace companion
