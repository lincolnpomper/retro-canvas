#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#include <string>

struct WorkshopProcess {
    HANDLE process = nullptr;
    HANDLE monitor = nullptr;
};

WorkshopProcess startWorkshopProcess(const std::filesystem::path &cli,
                                     const std::filesystem::path &workspace,
                                     const std::wstring &gameId, int scale);
DWORD waitForWorkshopProcess(HANDLE monitor);
