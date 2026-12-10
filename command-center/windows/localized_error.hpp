#pragma once
#include "default_error_catalog.hpp"
#include <exception>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

class WrappedError {
  public:
    virtual ~WrappedError() = default;
    virtual std::exception_ptr cause() const = 0;
};

inline std::string formatErrorDefault(const std::string &text,
                                      const std::map<std::string, std::string> &values) {
    std::string result;
    for (std::size_t cursor = 0; cursor < text.size();) {
        const auto open = text.find('{', cursor);
        if (open == std::string::npos) {
            result += text.substr(cursor);
            break;
        }
        result += text.substr(cursor, open - cursor);
        const auto close = text.find('}', open + 1);
        if (close == std::string::npos) {
            result += text.substr(open);
            break;
        }
        const auto value = values.find(text.substr(open + 1, close - open - 1));
        result += value == values.end() ? text.substr(open, close - open + 1) : value->second;
        cursor = close + 1;
    }
    return result;
}

class LocalizedError : public std::runtime_error {
  public:
    explicit LocalizedError(std::string key, std::map<std::string, std::string> values = {},
                            std::exception_ptr cause = {})
        : std::runtime_error(formatErrorDefault(defaultErrorMessage(key), values)),
          key_(std::move(key)), values_(std::move(values)), cause_(std::move(cause)) {}

    const std::string &key() const {
        return key_;
    }

    const std::map<std::string, std::string> &values() const {
        return values_;
    }

    std::exception_ptr cause() const {
        return cause_;
    }

  private:
    std::string key_;
    std::map<std::string, std::string> values_;
    std::exception_ptr cause_;
};
