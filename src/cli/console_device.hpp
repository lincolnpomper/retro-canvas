#pragma once
#include "companion.hpp"
#include <stdexcept>
#include <string>

namespace cli {
inline void validate_console_displays(const companion::Json &outputs, const std::string &device) {
    if (device != "rg-ds" && device != "rg-ds-plus")
        throw std::runtime_error("Unsupported console model.");
    if (!outputs.is_array())
        throw std::runtime_error("Cannot inspect console displays.");
    const int width = device == "rg-ds" ? 640 : 1024;
    const int height = device == "rg-ds" ? 480 : 768;
    for (const auto *name : {"DSI-1", "DSI-2"}) {
        bool found = false;
        for (const auto &output : outputs)
            if (output.value("name", std::string()) == name && output.value("active", false) &&
                output.contains("current_mode") && output["current_mode"].is_object() &&
                output["current_mode"].value("width", 0) == width &&
                output["current_mode"].value("height", 0) == height)
                found = true;
        if (!found)
            throw std::runtime_error("Console displays do not match the selected model (" + device +
                                     ").");
    }
}
} // namespace cli
