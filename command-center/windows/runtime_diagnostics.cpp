#include "runtime_diagnostics.hpp"
#include "windows_session_profile.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
namespace fs = std::filesystem;

namespace {
bool file(const fs::path &path) {
    std::error_code ec;
    return fs::is_regular_file(path, ec);
}

bool directory(const fs::path &path) {
    std::error_code ec;
    return fs::is_directory(path, ec);
}
} // namespace

std::vector<RuntimeIssue> checkGameRuntime(const RuntimePaths &p) {
    std::vector<RuntimeIssue> issues;
    if (!file(p.cli))
        issues.push_back({"runtime.windows.tools_missing"});
    if (!file(p.panel))
        issues.push_back({"runtime.windows.panel_missing"});
    if (!file(p.retroarch))
        issues.push_back({"runtime.windows.retroarch_missing", true});
    if (!directory(p.cores))
        issues.push_back({"runtime.windows.cores_missing", true});
    else {
        try {
            std::ifstream input(p.profile, std::ios::binary);
            auto profile = nlohmann::json::parse(input);
            auto name = cli::windows_session_core(profile);
            auto core = fs::u8path(name);
            if (!file(p.cores / core))
                issues.push_back({"runtime.windows.core_missing", true, {{"core", name}}});
        } catch (const std::exception &) {
            issues.push_back({"runtime.windows.profile_invalid"});
        }
    }
    std::error_code ec;
    const bool exists = fs::exists(p.sessions, ec);
    if (ec || (exists && !directory(p.sessions)))
        issues.push_back({"runtime.windows.sessions_invalid", true});
    return issues;
}
