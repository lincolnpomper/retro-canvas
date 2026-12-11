#pragma once
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include "localized_error.hpp"

using LocalizedText = std::function<std::wstring(const char *)>;

template <typename Values>
std::wstring formatLocalizedValues(const std::wstring &text, const Values &values) {
    std::wstring result;
    for (std::size_t cursor = 0; cursor < text.size();) {
        const auto open = text.find(L'{', cursor);
        if (open == std::wstring::npos) {
            result += text.substr(cursor);
            break;
        }
        result += text.substr(cursor, open - cursor);
        const auto close = text.find(L'}', open + 1);
        if (close == std::wstring::npos) {
            result += text.substr(open);
            break;
        }
        const auto name = text.substr(open + 1, close - open - 1);
        bool found = false;
        for (const auto &[key, value] : values) {
            if (key == name) {
                result += value;
                found = true;
                break;
            }
        }

        if (!found)
            result += text.substr(open, close - open + 1);
        cursor = close + 1;
    }
    return result;
}

inline std::wstring
formatLocalized(const std::wstring &text,
                std::initializer_list<std::pair<std::wstring, std::wstring>> values) {
    return formatLocalizedValues(text, values);
}

template <typename Convert>
std::wstring localizedException(const std::exception &error, const LocalizedText &text,
                                const Convert &convert) {
    if (const auto *wrapper = dynamic_cast<const WrappedError *>(&error);
        wrapper && wrapper->cause()) {
        try {
            std::rethrow_exception(wrapper->cause());
        } catch (const std::exception &nested) {
            return localizedException(nested, text, convert);
        }
    }
    if (const auto *localized = dynamic_cast<const LocalizedError *>(&error)) {
        std::map<std::wstring, std::wstring> values;
        for (const auto &[key, value] : localized->values())
            values.emplace(convert(key), convert(value));
        if (localized->cause()) {
            try {
                std::rethrow_exception(localized->cause());
            } catch (const std::exception &nested) {
                values[L"error"] = localizedException(nested, text, convert);
            }
        }
        return formatLocalizedValues(text(localized->key().c_str()), values);
    }
    return convert(error.what());
}
