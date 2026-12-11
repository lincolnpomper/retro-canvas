// Test fixture only: RetroArch 1.22.2 BSV v1, no checkpoint/rewind support.
// Timeline: increasing frame numbers and hexadecimal libretro joypad masks.
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

static void le(std::ostream &out, uint32_t value, unsigned bytes) {
    for (unsigned i = 0; i < bytes; ++i)
        out.put(static_cast<char>(value >> (8 * i)));
}

int main(int argc, char **argv) {
    try {
        if (argc != 5)
            throw std::runtime_error("Usage: make-test-replay timeline.txt NEW.bsv CRC32 frames");
        if (std::filesystem::exists(argv[2]))
            throw std::runtime_error("output exists");
        uint32_t crc = static_cast<uint32_t>(std::stoul(argv[3], nullptr, 16));
        int frames = std::stoi(argv[4]);
        if (frames < 1)
            throw std::runtime_error("invalid frame count");
        std::ifstream input(argv[1]);
        if (!input)
            throw std::runtime_error("cannot open timeline");
        std::vector<std::pair<int, uint16_t>> changes;
        std::string line;
        while (std::getline(input, line)) {
            if (line.empty() || line[0] == '#')
                continue;
            std::istringstream in(line);
            int frame;
            uint32_t mask;
            if (!(in >> frame >> std::hex >> mask) || frame < 0 || mask > 65535 ||
                (!changes.empty() && frame <= changes.back().first))
                throw std::runtime_error("invalid timeline");
            changes.push_back({frame, static_cast<uint16_t>(mask)});
        }
        if (changes.empty())
            throw std::runtime_error("empty timeline");
        std::ofstream out(argv[2], std::ios::binary);
        if (!out)
            throw std::runtime_error("cannot open output");
        for (uint32_t value : {0x42535632u, 1u, crc, 0u, 1u, 0u, 0u, 0u, 0u, 0u})
            le(out, value, 4);
        size_t index = 0;
        uint16_t mask = 0;
        for (int frame = 0; frame < frames + 2; ++frame) {
            while (index < changes.size() && changes[index].first <= frame)
                mask = changes[index++].second;
            le(out, 0, 1);
            le(out, 17, 2);
            for (unsigned button = 0; button < 17; ++button) {
                le(out, 0, 1);
                le(out, 1, 1);
                le(out, 0, 1);
                le(out, 0, 1);
                le(out, button == 16 ? 256 : button, 2);
                le(out, button == 16 ? mask : ((mask >> button) & 1), 2);
            }
            out.put('f');
        }
        if (!out)
            throw std::runtime_error("replay write failed");
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
