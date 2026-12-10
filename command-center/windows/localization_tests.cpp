#include "localization.hpp"
#include "localization_references.hpp"
#include "layout_validation.hpp"
#include <fstream>
#include <filesystem>
#include <iostream>
#include <regex>
#include <stdexcept>
#include <nlohmann/json.hpp>

struct TestWrapper : std::runtime_error, WrappedError {
    explicit TestWrapper(std::exception_ptr error)
        : std::runtime_error("wrapped"), error_(std::move(error)) {}

    std::exception_ptr cause() const override {
        return error_;
    }

    std::exception_ptr error_;
};

int main(int argc, char **argv) {
    try {
        if (argc != 3)
            throw std::runtime_error("Expected localization catalog and source paths.");
        std::ifstream input(argv[1]);
        if (!input)
            throw std::runtime_error("Cannot open localization catalog.");
        const auto catalog = nlohmann::json::parse(input);
        const nlohmann::json valid = {{"ok", true}, {"layouts", nlohmann::json::array()}};
        const nlohmann::json issues = {{"ok", false}, {"layouts", nlohmann::json::array()}};
        if (classifyValidationReport(0, valid) != ValidationResult::valid ||
            classifyValidationReport(1, issues) != ValidationResult::issues ||
            classifyValidationReport(2, issues) != ValidationResult::issues ||
            classifyValidationReport(3, issues) != ValidationResult::unavailable ||
            classifyValidationReport(1, valid) != ValidationResult::unavailable ||
            classifyValidationReport(0, nlohmann::json::object()) != ValidationResult::unavailable)
            throw std::runtime_error("Validation status classification failed.");
        const LocalizedText validationText = [](const char *key) {
            if (std::string(key) == "windows.validation.outside_canvas")
                return std::wstring(L"Outside: {component}");
            if (std::string(key) == "windows.validation.overlap")
                return std::wstring(L"Overlap: {components}");
            throw std::runtime_error("Unexpected validation key.");
        };
        const auto validationWide = [](const std::string &value) {
            return std::wstring(value.begin(), value.end());
        };
        const auto report = nlohmann::json::parse(
            R"({"ok":false,"layouts":[{"error":"broken","issues":[{"kind":"invalid_layout","path":"layout.json","message":"bad"},{"component":"health"},{"components":["map","score"]}]}]})");
        const auto parsed = parseLayoutValidationReport(2, report, validationText, validationWide);
        if (parsed.state != ValidationResult::issues ||
            parsed.details !=
                L"\nbroken\nlayout.json: bad\nOutside: health\nOverlap: map + score" ||
            parseLayoutValidationReport(0, valid, validationText, validationWide).state !=
                ValidationResult::valid ||
            parseLayoutValidationReport(3, report, validationText, validationWide).state !=
                ValidationResult::unavailable)
            throw std::runtime_error("Validation report formatting failed.");
        for (auto item = catalog.begin(); item != catalog.end(); ++item) {
            if (item.key().rfind("windows.errors.", 0) == 0 &&
                (!item.value().is_string() ||
                 defaultErrorMessage(item.key()) != item.value().get<std::string>()))
                throw std::runtime_error("Generated default error catalog is out of date: " +
                                         item.key());
        }
        const auto references =
            localizationReferences("appText(\"windows.example_\"\n \"key\")\ntext(\"ui.save\")\n"
                                   "LocalizedError(\"windows.errors.missing\")");
        if (references !=
            std::vector<std::string>{"windows.example_key", "ui.save", "windows.errors.missing"})
            throw std::runtime_error("Localization reference parsing failed.");
        for (const auto &entry : std::filesystem::recursive_directory_iterator(argv[2])) {
            if (!entry.is_regular_file() ||
                (entry.path().extension() != ".cpp" && entry.path().extension() != ".hpp") ||
                entry.path().filename().string().find("_tests.") != std::string::npos)
                continue;
            std::ifstream source(entry.path());
            if (!source)
                throw std::runtime_error("Cannot read localization source file.");
            const std::string content((std::istreambuf_iterator<char>(source)),
                                      std::istreambuf_iterator<char>());
            for (const auto &key : localizationReferences(content)) {
                if (!catalog.contains(key) || !catalog.at(key).is_string() ||
                    catalog.at(key).get<std::string>().empty())
                    throw std::runtime_error("Missing localization: " + key);
            }
        }
        const char *keys[] = {"ui.workspace",
                              "ui.test_sessions",
                              "ui.screenshots",
                              "ui.retroarch",
                              "ui.retroarch_cores",
                              "ui.settings_2",
                              "ui.save",
                              "ui.cancel",
                              "ui.close",
                              "windows.settings.console_host",
                              "windows.settings.description",
                              "windows.settings.browse",
                              "windows.settings.not_saved",
                              "windows.sessions.title",
                              "windows.sessions.delete",
                              "windows.sessions.delete_permanently",
                              "windows.sessions.description",
                              "windows.sessions.empty",
                              "windows.sessions.save_available",
                              "windows.sessions.no_save",
                              "windows.sessions.process_running",
                              "windows.sessions.process_stopped",
                              "windows.sessions.activity_unknown",
                              "windows.sessions.show_in_explorer",
                              "windows.sessions.select_inactive",
                              "windows.sessions.confirm_delete",
                              "windows.sessions.confirm_move",
                              "windows.sessions.confirm_delete_title",
                              "windows.sessions.confirm_move_title",
                              "windows.sessions.remove_failed",
                              "windows.workspace.update_prompt",
                              "windows.workspace.update_title",
                              "windows.workspace.create_prompt",
                              "windows.workspace.create_title",
                              "windows.workspace.recover_failed",
                              "windows.workspace.unavailable",
                              "windows.workspace.unavailable_dev",
                              "windows.workspace.setup_failed",
                              "windows.workspace.settings_unreadable",
                              "windows.workspace.settings_unreadable_dev",
                              "windows.workspace.update_failed"};
        for (const auto *key : keys) {
            if (!catalog.contains(key) || !catalog.at(key).is_string() ||
                catalog.at(key).get<std::string>().empty())
                throw std::runtime_error(std::string("Missing localization: ") + key);
        }
        if (catalog.at("windows.settings.not_saved").get<std::string>().find("{error}") ==
                std::string::npos ||
            catalog.at("windows.sessions.title").get<std::string>().find("{game}") ==
                std::string::npos ||
            catalog.at("windows.sessions.confirm_delete").get<std::string>().find("{count}") ==
                std::string::npos ||
            catalog.at("windows.sessions.confirm_move").get<std::string>().find("{count}") ==
                std::string::npos ||
            catalog.at("windows.workspace.update_prompt").get<std::string>().find("{path}") ==
                std::string::npos ||
            catalog.at("windows.workspace.create_prompt").get<std::string>().find("{path}") ==
                std::string::npos ||
            catalog.at("windows.workspace.recover_failed").get<std::string>().find("{error}") ==
                std::string::npos ||
            catalog.at("windows.workspace.setup_failed").get<std::string>().find("{error}") ==
                std::string::npos ||
            catalog.at("windows.workspace.update_failed").get<std::string>().find("{error}") ==
                std::string::npos)
            throw std::runtime_error("Missing localization placeholder.");
        if (formatLocalized(L"{game}: {count}, {game}, {unknown}, {",
                            {{L"game", L"{count}"}, {L"count", L"2"}}) !=
            L"{count}: 2, {count}, {unknown}, {")
            throw std::runtime_error("Localization formatting failed.");
        const auto convert = [](const std::string &value) {
            return std::wstring(value.begin(), value.end());
        };
        const LocalizedText translated = [](const char *key) {
            if (std::string(key) == "windows.errors.sessions_moved_before_failure")
                return std::wstring(L"Count {count}: {error}");
            if (std::string(key) == "windows.errors.workspace_must_be_an_absolute_path")
                return std::wstring(L"Localized path error");
            throw std::runtime_error("Unexpected key.");
        };
        try {
            throw LocalizedError("windows.errors.workspace_must_be_an_absolute_path");
        } catch (const std::exception &nested) {
            if (std::string(nested.what()) != "Workspace must be an absolute path.")
                throw std::runtime_error("Default error message changed.");
            const auto cause = std::current_exception();
            const TestWrapper wrapped(cause);
            if (localizedException(wrapped, translated, convert) != L"Localized path error")
                throw std::runtime_error("Wrapped error was not localized.");
            const LocalizedError partial("windows.errors.sessions_moved_before_failure",
                                         {{"count", "2"}, {"error", nested.what()}}, cause);
            if (std::string(partial.what()) != "2 session(s) moved before the operation stopped: "
                                               "Workspace must be an absolute path." ||
                localizedException(partial, translated, convert) !=
                    L"Count 2: Localized path error")
                throw std::runtime_error("Nested error was not preserved.");
        }
        std::cout << "PASS: Windows localization\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
