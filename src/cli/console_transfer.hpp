#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace cli {
using TransferRunner = std::function<int(const std::vector<std::string> &)>;
enum class ConsoleIntegrationStatus { enabled, disabled, stock_enabled, stock_disabled };
// Internal transfer engine. Do not expose until the native console launcher is implemented.
void transfer_console(const std::filesystem::path &prepared, const std::filesystem::path &installer,
                      const std::string &host, const TransferRunner &runner, bool stock = false);
void transfer_console_integration(const std::string &host, const std::string &action,
                                  const std::filesystem::path &renderer,
                                  const std::filesystem::path &script, const std::string &version,
                                  const TransferRunner &runner, bool stock = false,
                                  const std::filesystem::path &stock_launcher = {},
                                  const std::filesystem::path &stock_manager = {});
ConsoleIntegrationStatus console_integration_status(const std::string &host,
                                                    const TransferRunner &runner);
} // namespace cli
