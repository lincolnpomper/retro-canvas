#include "capture_request.hpp"
#include <fstream>
#include <iostream>
#include <system_error>

namespace fs = std::filesystem;

namespace companion {
namespace {
void write_marker(const fs::path &path, const std::string &value) {
    std::ofstream out(path, std::ios::binary);
    out << value;
    out.close();
    if (!out)
        throw std::runtime_error("Cannot write capture status.");
}

void report_error(const fs::path &directory, const std::exception &error) {
    std::cerr << "Capture request failed: " << error.what() << '\n';
    try {
        write_marker(directory / "error", error.what());
    } catch (const std::exception &write_error) {
        std::cerr << "Cannot report capture failure: " << write_error.what() << '\n';
    }
}
} // namespace

void process_capture_request(const fs::path &directory, const std::function<void()> &send) {
    std::error_code ec;
    if (!fs::is_regular_file(directory / "pending", ec))
        return;
    fs::rename(directory / "pending", directory / "claimed", ec);
    if (ec) {
        std::cerr << "Cannot claim capture request: " << ec.message() << '\n';
        return;
    }
    try {
        send();
        write_marker(directory / "sent", "sent\n");
    } catch (const std::exception &error) {
        report_error(directory, error);
    }
}

void process_session_capture_request(const fs::path &directory, const std::function<void()> &verify,
                                     const std::function<void()> &send) {
    process_capture_request(directory, [&] {
        verify();
        send();
    });
}

void render_capture_request(const fs::path &directory,
                            const std::function<void(const fs::path &)> &render) {
    std::error_code ec;
    if (!fs::is_regular_file(directory / "sent", ec) || fs::exists(directory / "bottom.png", ec) ||
        fs::exists(directory / "error", ec))
        return;
    try {
        const auto temporary = directory / "bottom.tmp";
        render(temporary);
        fs::rename(temporary, directory / "bottom.png");
    } catch (const std::exception &error) {
        report_error(directory, error);
    }
}
} // namespace companion
