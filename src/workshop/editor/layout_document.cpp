#include "layout_document.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <unordered_set>

namespace companion::workshop::editor {
namespace {
class Parser {
  public:
    explicit Parser(const std::string &bytes) : bytes_(bytes) {}

    JsonValue parse() {
        whitespace();
        auto result = value(0);
        whitespace();
        if (position_ != bytes_.size())
            fail("unexpected trailing content");
        return result;
    }

  private:
    const std::string &bytes_;
    std::size_t position_ = 0;

    [[noreturn]] void fail(const char *message) const {
        throw std::runtime_error("Invalid JSON at byte " + std::to_string(position_) + ": " +
                                 message);
    }

    char peek() const {
        return position_ < bytes_.size() ? bytes_[position_] : '\0';
    }

    bool take(char c) {
        if (position_ < bytes_.size() && bytes_[position_] == c) {
            ++position_;
            return true;
        }
        return false;
    }

    void whitespace() {
        while (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n')
            ++position_;
    }

    void word(const char *text) {
        while (*text)
            if (!take(*text++))
                fail("invalid value");
    }

    static bool digit(char c) {
        return c >= '0' && c <= '9';
    }

    std::string string() {
        const auto start = position_;
        if (!take('"'))
            fail("expected string");
        bool escaped = false;
        while (position_ < bytes_.size()) {
            const auto c = static_cast<unsigned char>(bytes_[position_++]);
            if (!escaped && c == '"') {
                try {
                    return nlohmann::json::parse(bytes_.substr(start, position_ - start))
                        .get<std::string>();
                } catch (const nlohmann::json::exception &) {
                    fail("invalid string or UTF-8");
                }
            }
            if (!escaped && c < 0x20)
                fail("control character in string");
            if (!escaped && c == '\\')
                escaped = true;
            else
                escaped = false;
        }
        fail("unterminated string");
    }

    std::string number() {
        const auto start = position_;
        take('-');
        if (take('0')) {
            if (digit(peek()))
                fail("leading zero in number");
        } else {
            if (!digit(peek()))
                fail("invalid value");
            while (digit(peek()))
                ++position_;
        }
        if (take('.')) {
            if (!digit(peek()))
                fail("invalid number");
            while (digit(peek()))
                ++position_;
        }
        if (take('e') || take('E')) {
            if (!take('+'))
                take('-');
            if (!digit(peek()))
                fail("invalid number");
            while (digit(peek()))
                ++position_;
        }
        return bytes_.substr(start, position_ - start);
    }

    JsonValue value(unsigned depth) {
        if (depth >= 64)
            fail("nesting is too deep");
        JsonValue result;
        if (take('{')) {
            result.kind = JsonValue::Kind::object;
            whitespace();
            if (take('}'))
                return result;
            std::unordered_set<std::string> keys;
            for (;;) {
                whitespace();
                auto key = string();
                if (!keys.insert(key).second)
                    fail("duplicate object key");
                whitespace();
                if (!take(':'))
                    fail("expected ':'");
                whitespace();
                result.members.emplace_back(std::move(key), value(depth + 1));
                whitespace();
                if (take('}'))
                    return result;
                if (!take(','))
                    fail("expected ',' or '}'");
            }
        }
        if (take('[')) {
            result.kind = JsonValue::Kind::array;
            whitespace();
            if (take(']'))
                return result;
            for (;;) {
                whitespace();
                result.items.push_back(value(depth + 1));
                whitespace();
                if (take(']'))
                    return result;
                if (!take(','))
                    fail("expected ',' or ']'");
            }
        }
        if (peek() == '"') {
            result.kind = JsonValue::Kind::string;
            result.scalar = string();
            return result;
        }
        if (peek() == 't') {
            word("true");
            result.kind = JsonValue::Kind::boolean;
            result.boolean = true;
            return result;
        }
        if (peek() == 'f') {
            word("false");
            result.kind = JsonValue::Kind::boolean;
            return result;
        }
        if (peek() == 'n') {
            word("null");
            return result;
        }
        result.kind = JsonValue::Kind::number;
        result.scalar = number();
        return result;
    }
};
} // namespace

const JsonValue *JsonValue::find(const std::string &key) const {
    if (kind != Kind::object)
        return nullptr;
    for (const auto &member : members)
        if (member.first == key)
            return &member.second;
    return nullptr;
}

LayoutDocument::LayoutDocument(std::string bytes, JsonValue root)
    : bytes_(std::move(bytes)), root_(std::move(root)) {}

LayoutDocument LayoutDocument::parse(std::string bytes) {
    auto root = Parser(bytes).parse();
    if (root.kind != JsonValue::Kind::object)
        throw std::runtime_error("layout.json must contain a JSON object");
    return LayoutDocument(std::move(bytes), std::move(root));
}

LayoutDocument LayoutDocument::open(const std::filesystem::path &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot open layout document");
    std::string bytes((std::istreambuf_iterator<char>(input)), {});
    if (input.bad())
        throw std::runtime_error("Cannot read layout document");
    return parse(std::move(bytes));
}
} // namespace companion::workshop::editor
