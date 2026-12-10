#include "companion.hpp"
#include <iostream>

int main() {
    try {
        companion::UdpReader reader(55357);
        auto status = reader.status();
        std::cout << "status=" << status.state << " crc=" << status.crc << std::endl;
        auto header = reader.read(0x080000a0, 32);
        std::cout << "header_bytes=" << header.size() << std::endl;
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}
