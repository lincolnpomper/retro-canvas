#include "test_keys.hpp"
#include <iostream>
using companion::Json;

int main() {
    try {
        if (cli::test_key_code("a") != 45 || cli::test_key_code("start") != 28 ||
            cli::test_key_code("right") != 106)
            throw std::runtime_error("Wrong key mapping");
        bool rejected = false;
        try {
            cli::test_key_code("other");
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("Unknown key accepted");
        std::string devices = "N: Name=\"Other\"\nH: Handlers=event3\n\nN: Name=\"InputPlumber "
                              "Keyboard\"\nH: Handlers=kbd event17 leds\n\n";
        if (cli::test_keyboard_event(devices) != "event17")
            throw std::runtime_error("Wrong input device");
        rejected = false;
        try {
            cli::test_keyboard_event(devices +
                                     "N: Name=\"InputPlumber Keyboard\"\nH: Handlers=event22\n\n");
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected)
            throw std::runtime_error("Multiple keyboards accepted");
        Json tree = {{"nodes", Json::array({{{"pid", 42}, {"focused", true}}})},
                     {"floating_nodes", Json::array()}};
        if (!cli::test_window_focused(tree, 42) || cli::test_window_focused(tree, 41))
            throw std::runtime_error("Focus check failed");
        tree["nodes"][0]["focused"] = false;
        if (cli::test_window_focused(tree, 42))
            throw std::runtime_error("Unfocused process accepted");
        std::cout << "PASS: test key mappings, unique keyboard and focused PID checks\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
