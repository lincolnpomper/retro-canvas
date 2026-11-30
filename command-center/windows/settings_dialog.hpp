#pragma once
#include <windows.h>
#include <functional>
#include <nlohmann/json.hpp>

bool showSettingsDialog(HWND owner, const nlohmann::json& initial,
                        const std::function<void(const nlohmann::json&)>& save);
