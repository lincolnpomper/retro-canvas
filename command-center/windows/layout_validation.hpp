#pragma once
#include <nlohmann/json.hpp>

enum class ValidationResult { unavailable, valid, issues };

inline ValidationResult classifyValidationReport(unsigned long exitCode, const nlohmann::json& report) {
    if (!report.is_object() || !report.contains("ok") || !report["ok"].is_boolean() ||
        !report.contains("layouts") || !report["layouts"].is_array()) return ValidationResult::unavailable;
    if (exitCode == 0 && report["ok"].get<bool>()) return ValidationResult::valid;
    if (exitCode <= 2 && !report["ok"].get<bool>()) return ValidationResult::issues;
    return ValidationResult::unavailable;
}
