#pragma once
#include <filesystem>
#include <string>
#include <vector>
struct RuntimeIssue {
    std::wstring message;
    bool settingsAction = false;
};
struct RuntimePaths {
    std::filesystem::path cli, panel, retroarch, cores, profile, sessions;
};
// Checks the files needed by an enabled Windows game test. Does not launch
// external programs, verify ROM identity, or promise runtime compatibility.
std::vector<RuntimeIssue> checkGameRuntime(const RuntimePaths& paths);
