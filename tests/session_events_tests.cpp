#include "session_events.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
using namespace std::chrono_literals;

int main() {
    companion::SessionEvents events;
    companion::Sample sample;
    auto time = std::chrono::steady_clock::now();
    sample.state = "WAITING";
    if (!events.update(sample, time) || events.update(sample, time + 6s))
        throw std::runtime_error("repeated state was logged");
    sample.state = "LIVE";
    sample.profile = "snes-test";
    sample.values["coins"] = 1;
    if (events.update(sample, time + 1s))
        throw std::runtime_error("events exceeded rate limit");
    auto live = events.update(sample, time + 6s);
    if (!live || (*live)["values"]["coins"] != 1)
        throw std::runtime_error("live data not recorded");
    sample.values["coins"] = 2;
    if (events.update(sample, time + 7s) || !events.update(sample, time + 11s))
        throw std::runtime_error("changed data not rate limited");
    sample.state = "DISCONNECTED";
    sample.error = "timeout";
    auto failure = events.update(sample, time + 16s);
    if (!failure || (*failure)["error"] != "timeout")
        throw std::runtime_error("failure not recorded");
    std::cout << "PASS: concise session event log\n";
}
