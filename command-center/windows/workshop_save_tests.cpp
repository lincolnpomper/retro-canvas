#include "Workshop/Editor/workshop_save.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#define NOMINMAX
#include <windows.h>
namespace fs = std::filesystem;
using namespace retro_canvas::windows::workshop;

struct Temp {
    fs::path path;

    ~Temp() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

std::string read(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

void write(const fs::path &p, const std::string &s) {
    std::ofstream f(p, std::ios::binary);
    f << s;
    if (!f)
        throw std::runtime_error("fixture write failed");
}

int main() {
    try {
        Temp dir{fs::temp_directory_path() /
                 ("retro-workshop-save-test-" +
                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))};
        fs::create_directories(dir.path);
        auto path = dir.path / "layout.json";
        write(path, "original");
        auto result = saveLayout(path, "original", "edited");
        if (result.status != SaveStatus::saved || read(path) != "edited")
            throw std::runtime_error("save failed: " + result.error);
        result = saveLayout(path, "edited", "edited again");
        if (result.status != SaveStatus::saved || read(path) != "edited again")
            throw std::runtime_error("second save failed");
        HANDLE lock = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (lock == INVALID_HANDLE_VALUE)
            throw std::runtime_error("could not lock fixture");
        result = saveLayout(path, "edited again", "new draft");
        CloseHandle(lock);
        if (result.status != SaveStatus::failed || read(path) != "edited again")
            throw std::runtime_error("locked file was modified");
        write(path, "external");
        result = saveLayout(path, "edited again", "new draft");
        if (result.status != SaveStatus::changed || read(path) != "external")
            throw std::runtime_error("external edit not preserved");
        fs::remove(path);
        result = saveLayout(path, "external", "new draft");
        if (result.status != SaveStatus::changed || fs::exists(path))
            throw std::runtime_error("deleted layout was recreated");
        for (auto const &entry : fs::directory_iterator(dir.path))
            throw std::runtime_error("temporary file left behind");
        std::cout << "Workshop save tests passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
