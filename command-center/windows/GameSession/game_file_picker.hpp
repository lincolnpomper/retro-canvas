#pragma once
#include "../localization.hpp"
#include <filesystem>
#include <optional>

enum class GameFileKind { rom, save };
std::optional<std::filesystem::path> chooseGameFile(GameFileKind kind, const LocalizedText& text);
