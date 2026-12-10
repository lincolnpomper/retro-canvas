#include "capture_windows.hpp"
#include "capture_request.hpp"
#include <chrono>
#include <atomic>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

static void check(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}

int main() {
    const auto root = fs::temp_directory_path() /
                      ("retro-capture-test-" +
                       std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        const auto session = root / fs::u8path("session-\xc3\xa9");
        const auto output = root / fs::u8path("screens-\xc3\xa9");
        const auto request = session / "capture-request";
        const fs::path fixture = fs::path(TEST_SOURCE_DIR) / "profile/shared/font.png";
        fs::create_directories(session / "captures");
        companion::Json settings = {{"screenshots", output.u8string()}};
        std::ostringstream result;
        auto *old = std::cout.rdbuf(result.rdbuf());
        std::atomic<int> sent{0}, rendered{0};
        std::thread panel([&] {
            for (int i = 0; i < 100; ++i) {
                if (fs::exists(request / "pending")) {
                    auto send = [&] {
                        ++sent;
                        fs::copy_file(fixture, session / "captures/game.png");
                    };
                    companion::process_capture_request(request, send);
                    companion::process_capture_request(request, send);
                    auto render = [&](const fs::path &path) {
                        ++rendered;
                        fs::copy_file(fixture, path);
                    };
                    companion::render_capture_request(request, render);
                    companion::render_capture_request(request, render);
                    return;
                }
                std::this_thread::sleep_for(10ms);
            }
        });
        try {
            cli::capture_windows(settings, session, true);
        } catch (...) {
            panel.join();
            std::cout.rdbuf(old);
            throw;
        }
        panel.join();
        std::cout.rdbuf(old);
        check(sent == 1 && rendered == 1, "Request was not processed exactly once");
        const auto event = companion::Json::parse(result.str());
        check(event.at("event") == "capture_complete", "Missing capture event");
        const auto top = fs::u8path(event.at("top").get<std::string>());
        const auto bottom = fs::u8path(event.at("bottom").get<std::string>());
        check(top.parent_path() == output && bottom.parent_path() == output &&
                  fs::is_regular_file(top) && fs::is_regular_file(bottom),
              "Missing screenshot pair");
        check(!fs::exists(request), "Request was not removed");
        std::ostringstream repeated;
        old = std::cout.rdbuf(repeated.rdbuf());
        std::thread secondPanel([&] {
            for (int i = 0; i < 100; ++i) {
                if (fs::exists(request / "pending")) {
                    companion::process_capture_request(
                        request, [&] { fs::copy_file(fixture, session / "captures/game-2.png"); });
                    companion::render_capture_request(
                        request, [&](const fs::path &path) { fs::copy_file(fixture, path); });
                    return;
                }
                std::this_thread::sleep_for(10ms);
            }
        });
        try {
            cli::capture_windows(settings, session, true);
        } catch (...) {
            secondPanel.join();
            std::cout.rdbuf(old);
            throw;
        }
        secondPanel.join();
        std::cout.rdbuf(old);
        const auto repeatedEvent = companion::Json::parse(repeated.str());
        const auto secondTop = fs::u8path(repeatedEvent.at("top").get<std::string>());
        const auto secondBottom = fs::u8path(repeatedEvent.at("bottom").get<std::string>());
        check(secondTop != top && secondBottom != bottom && fs::is_regular_file(top) &&
                  fs::is_regular_file(bottom) && fs::is_regular_file(secondTop) &&
                  fs::is_regular_file(secondBottom),
              "Repeated capture did not preserve both pairs");
        fs::create_directory(request);
        bool busy = false;
        try {
            cli::capture_windows(settings, session, false);
        } catch (const std::runtime_error &) {
            busy = true;
        }
        check(busy && fs::is_directory(request), "Concurrent request not rejected safely");
        fs::remove(request);
        fs::create_directory(request);
        std::ofstream(request / "pending") << "capture";
        std::string order;
        companion::process_session_capture_request(
            request, [&] { order += "verify "; }, [&] { order += "send"; });
        check(order == "verify send" && fs::is_regular_file(request / "sent"),
              "Session was not verified before screenshot request");
        fs::remove_all(request);
        fs::create_directory(request);
        std::ofstream(request / "pending") << "capture";
        bool sentUnverified = false;
        companion::process_session_capture_request(
            request, [] { throw std::runtime_error("invalid session"); },
            [&] { sentUnverified = true; });
        check(!sentUnverified && fs::is_regular_file(request / "error") &&
                  !fs::exists(request / "sent"),
              "Unverified session was allowed to capture");
        fs::remove_all(request);
        fs::create_directory(request);
        std::ofstream(request / "pending") << "capture";
        companion::process_capture_request(request,
                                           [] { throw std::runtime_error("send failed"); });
        check(fs::is_regular_file(request / "error"), "Send failure not reported");
        fs::remove_all(request);
        std::thread failingPanel([&] {
            for (int i = 0; i < 100; ++i) {
                if (fs::exists(request / "pending")) {
                    companion::process_capture_request(
                        request, [] { throw std::runtime_error("fixture send failure"); });
                    return;
                }
                std::this_thread::sleep_for(10ms);
            }
        });
        bool failed = false;
        try {
            cli::capture_windows(settings, session, false);
        } catch (const std::runtime_error &) {
            failed = true;
        }
        failingPanel.join();
        check(failed && !fs::exists(request), "Failed capture was not reported and cleaned up");
        fs::create_directory(request);
        std::ofstream(request / "sent") << "sent";
        companion::render_capture_request(
            request, [](const fs::path &) { throw std::runtime_error("render failed"); });
        check(fs::is_regular_file(request / "error"), "Render failure not reported");
        fs::remove_all(root);
        std::cout << "PASS: Windows capture requests and screenshot pair\n";
        return 0;
    } catch (const std::exception &error) {
        std::error_code ec;
        fs::remove_all(root, ec);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
