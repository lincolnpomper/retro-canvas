#include "format.hpp"
#include "process.hpp"
#include <algorithm>
#include <stdexcept>
#include <vector>
namespace fs = std::filesystem;

namespace cli {
size_t format_cpp(const fs::path &root, bool check, const fs::path &formatter) {
    auto source = root / "src";
    if (!fs::is_directory(source))
        throw std::runtime_error("Source directory is missing: " + source.string());
    std::vector<fs::path> files;
    for (const auto &entry : fs::recursive_directory_iterator(source))
        if (entry.is_regular_file() &&
            (entry.path().extension() == ".cpp" || entry.path().extension() == ".hpp"))
            files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    for (const auto &path : files) {
        std::vector<std::string> args = {formatter.u8string()};
        if (check) {
            args.push_back("--dry-run");
            args.push_back("--Werror");
        } else
            args.push_back("-i");
        args.push_back(path.u8string());
        if (run_process(args) != 0)
            throw std::runtime_error("clang-format failed for " + path.string());
    }
    return files.size();
}
} // namespace cli
