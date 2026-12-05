#pragma once
#include "../layout_validation.hpp"
#include <filesystem>

LayoutValidationReport runLayoutValidation(const std::filesystem::path& cli,
                                           const std::filesystem::path& workspace,
                                           const std::wstring& gameId,
                                           std::wstring (*quoteArg)(const std::wstring&),
                                           const LocalizedText& text,
                                           const std::function<std::wstring(const std::string&)>& wide);
