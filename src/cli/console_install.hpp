#pragma once
#include "companion.hpp"
#include <filesystem>
#include <functional>
#include <string>

namespace cli {
void verify_console_payload(const std::filesystem::path &payload, const companion::Json &files);
// Internal transaction engine. No production transport or launcher is wired yet.
void install_console_transaction(const std::filesystem::path &payload,
                                 const companion::Json &request,
                                 const std::filesystem::path &storage,
                                 const std::function<void(const std::filesystem::path &,
                                                          const std::filesystem::path &)> &validate,
                                 const std::function<void(const std::string &)> &checkpoint = {});
} // namespace cli
