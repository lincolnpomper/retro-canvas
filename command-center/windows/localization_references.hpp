#pragma once

#include <regex>
#include <string>
#include <vector>

// C++ joins adjacent string literals, including when a formatter wraps them.
inline std::vector<std::string> localizationReferences(const std::string &source) {
    const std::regex reference(
        R"regex((?:appText|text|LocalizedError)\(\s*((?:"[A-Za-z0-9_.-]+"\s*)+))regex");
    const std::regex fragment(R"regex("([A-Za-z0-9_.-]+)")regex");
    std::vector<std::string> keys;
    for (std::sregex_iterator match(source.begin(), source.end(), reference), end; match != end;
         ++match) {
        const auto literals = (*match)[1].str();
        std::string key;
        for (std::sregex_iterator part(literals.begin(), literals.end(), fragment); part != end;
             ++part)
            key += (*part)[1].str();
        keys.push_back(key);
    }
    return keys;
}
