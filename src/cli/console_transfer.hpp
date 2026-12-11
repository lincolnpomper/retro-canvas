#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace cli {
using TransferRunner = std::function<int(const std::vector<std::string> &)>;
// Internal transfer engine. Do not expose until the native console launcher is implemented.
void transfer_console(const std::filesystem::path &prepared, const std::filesystem::path &installer,
                      const std::string &host, const TransferRunner &runner);
} // namespace cli
