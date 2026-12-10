#include "workspace_watch.hpp"
#include <windows.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
namespace fs = std::filesystem;
using namespace std::chrono_literals;

int main() {
    wchar_t tmp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp);
    const auto root =
        fs::path(tmp) / (L"retro-canvas-watch-test-" + std::to_wstring(GetCurrentProcessId()) +
                         L"-" + std::to_wstring(GetTickCount64()));
    const auto game = root / L"profile/gba/game";
    try {
        fs::create_directories(game);
        fs::create_directories(root / L"unrelated");
        std::atomic<int> events{0}, failures{0};
        {
            WorkspaceWatch watch(root, game, [&](bool ok) {
                if (ok)
                    ++events;
                else
                    ++failures;
            });
            if (!watch.available())
                throw std::runtime_error("watch unavailable");
            std::this_thread::sleep_for(300ms);
            {
                std::ofstream f(root / L"unrelated/file.txt");
                f << "ignored";
            }
            std::this_thread::sleep_for(1500ms);
            if (events != 0 || failures != 0)
                throw std::runtime_error("unrelated change was reported");
            for (int i = 0; i < 3; ++i) {
                {
                    std::ofstream f(game / L"layout.json", std::ios::app);
                    f << i;
                }
                std::this_thread::sleep_for(200ms);
            }
            std::this_thread::sleep_for(1800ms);
            if (events != 1 || failures != 0)
                throw std::runtime_error("relevant burst was not debounced to one event");
        }
        fs::remove_all(root);
        std::cout << "PASS: Windows notifications and debounce\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        std::error_code ignored;
        fs::remove_all(root, ignored);
        return 1;
    }
}
