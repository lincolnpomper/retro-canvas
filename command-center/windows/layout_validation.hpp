#pragma once
#include "localization.hpp"
#include <nlohmann/json.hpp>
#include <functional>

enum class ValidationResult { unavailable, valid, issues };

inline ValidationResult classifyValidationReport(unsigned long exitCode,
                                                 const nlohmann::json &report) {
    if (!report.is_object() || !report.contains("ok") || !report["ok"].is_boolean() ||
        !report.contains("layouts") || !report["layouts"].is_array())
        return ValidationResult::unavailable;
    if (exitCode == 0 && report["ok"].get<bool>())
        return ValidationResult::valid;
    if (exitCode <= 2 && !report["ok"].get<bool>())
        return ValidationResult::issues;
    return ValidationResult::unavailable;
}

struct LayoutValidationReport {
    ValidationResult state = ValidationResult::unavailable;
    std::wstring details;
};

inline LayoutValidationReport
parseLayoutValidationReport(unsigned long exitCode, const nlohmann::json &report,
                            const LocalizedText &text,
                            const std::function<std::wstring(const std::string &)> &wide) {
    LayoutValidationReport result;
    result.state = classifyValidationReport(exitCode, report);
    if (result.state != ValidationResult::issues)
        return result;
    for (const auto &layout : report["layouts"]) {
        if (layout.contains("error") && layout["error"].is_string())
            result.details += L"\n" + wide(layout["error"].get<std::string>());
        if (!layout.contains("issues") || !layout["issues"].is_array())
            continue;
        for (const auto &issue : layout["issues"]) {
            if (issue.value("kind", std::string{}) == "invalid_layout" && issue.contains("path") &&
                issue["path"].is_string() && issue.contains("message") &&
                issue["message"].is_string()) {
                result.details += L"\n" + wide(issue["path"].get<std::string>()) + L": " +
                                  wide(issue["message"].get<std::string>());
            } else if (issue.contains("component") && issue["component"].is_string()) {
                result.details +=
                    L"\n" +
                    formatLocalized(text("windows.validation.outside_canvas"),
                                    {{L"component", wide(issue["component"].get<std::string>())}});
            } else if (issue.contains("components") && issue["components"].is_array()) {
                std::wstring components;
                bool first = true;
                for (const auto &name : issue["components"])
                    if (name.is_string()) {
                        if (!first)
                            components += L" + ";
                        components += wide(name.get<std::string>());
                        first = false;
                    }
                result.details += L"\n" + formatLocalized(text("windows.validation.overlap"),
                                                          {{L"components", components}});
            }
        }
    }
    return result;
}
