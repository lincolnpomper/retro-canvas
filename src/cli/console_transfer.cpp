#include "console_transfer.hpp"
#include "console_check.hpp"
#include "console_install.hpp"
#include <exception>
#include <fstream>
#include <regex>
#include <stdexcept>
namespace fs = std::filesystem;
using companion::Json;

namespace cli {
namespace {
void validate_host(const std::string &host) {
    if (host.empty() || host.front() == '-' ||
        !std::regex_match(host, std::regex("[A-Za-z0-9_@.:-]+")))
        throw std::runtime_error("Invalid SSH host.");
}
} // namespace

ConsoleIntegrationStatus console_integration_status(const std::string &host,
                                                    const TransferRunner &runner) {
    validate_host(host);
    const int result =
        runner({"ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=4", "-o",
                "StrictHostKeyChecking=yes", host,
                "f=/storage/.config/emulationstation/es_systems_zz_retro_canvas.cfg; "
                "if [ ! -e \"$f\" ] && [ ! -L \"$f\" ]; then exit 1; fi; "
                "if [ -f \"$f\" ] && [ ! -L \"$f\" ] && "
                "grep -Fqx '<!-- Retro Canvas managed launcher v1 -->' \"$f\" && "
                "[ -x /storage/retro-canvas-native/integration/retro-canvas-launch.sh ]; "
                "then exit 0; else exit 2; fi"});
    if (result == 0)
        return ConsoleIntegrationStatus::enabled;
    if (result == 1)
        return ConsoleIntegrationStatus::disabled;
    throw std::runtime_error("Could not verify console integration.");
}

void transfer_console_integration(const std::string &host, const std::string &action,
                                  const fs::path &renderer, const fs::path &script,
                                  const std::string &version, const TransferRunner &runner) {
    validate_host(host);
    const std::vector<std::string> ssh = {"ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10",
                                          host};
    auto command = [&](const std::string &remote_command) {
        auto args = ssh;
        args.push_back(remote_command);
        return runner(args);
    };
    if (action == "disable") {
        if (command("/storage/retro-canvas-native/integration/retro-canvas-launch.sh "
                    "--disable-rocknix") != 0)
            throw std::runtime_error("Could not disable console integration.");
        return;
    }
    if (action != "enable" || !std::regex_match(version, std::regex("[a-f0-9]{32}")))
        throw std::runtime_error("Invalid console integration request.");
    verify_console_binary(renderer);
    if (fs::is_symlink(fs::symlink_status(script)) || !fs::is_regular_file(script))
        throw std::runtime_error("Console integration script is missing.");
    const auto remote = "/storage/.cache/retro-canvas-integration-" + version;
    if (command("mkdir -- " + remote) != 0)
        throw std::runtime_error("Could not create integration staging directory.");
    std::exception_ptr failure;
    try {
        for (const auto &file : {std::pair<fs::path, std::string>{renderer, "retro-canvas"},
                                 {script, "retro-canvas-launch.sh"}}) {
            if (runner({"scp", "-q", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10",
                        fs::absolute(file.first).u8string(),
                        host + ":" + remote + "/" + file.second}) != 0)
                throw std::runtime_error("Could not transfer integration payload.");
        }
        if (command("sh " + remote + "/retro-canvas-launch.sh --install-rocknix " + remote) != 0)
            throw std::runtime_error("Console integration installation failed.");
    } catch (...) {
        failure = std::current_exception();
    }
    if (command("rm -rf -- " + remote) != 0)
        throw std::runtime_error("Could not remove integration staging directory: " + remote);
    if (failure)
        std::rethrow_exception(failure);
}

void transfer_console(const fs::path &prepared, const fs::path &installer, const std::string &host,
                      const TransferRunner &runner) {
    if (host.empty() || host.front() == '-' ||
        !std::regex_match(host, std::regex("[A-Za-z0-9_@.:-]+")))
        throw std::runtime_error("Invalid SSH host.");
    auto root = fs::absolute(prepared), payload = root / "payload",
         request_file = root / "request.json";
    if (fs::is_symlink(fs::symlink_status(request_file)) || !fs::is_regular_file(request_file) ||
        !fs::is_directory(payload))
        throw std::runtime_error("Prepared deployment is incomplete.");
    std::ifstream in(request_file);
    auto request = Json::parse(in);
    auto version = request.at("version").get<std::string>();
    if (!std::regex_match(version, std::regex("[a-f0-9]{32}")))
        throw std::runtime_error("Invalid deployment version.");
    verify_console_payload(payload, request.at("files"));
    verify_console_binary(installer);
    const auto remote = "/storage/.cache/retro-canvas-deploy-" + version;
    const std::vector<std::string> ssh = {"ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10",
                                          host};
    auto command = [&](const std::string &remote_command) {
        auto args = ssh;
        args.push_back(remote_command);
        return runner(args);
    };
    if (command("true") != 0)
        throw std::runtime_error("Could not connect to console.");
    if (command("mkdir -- " + remote) != 0)
        throw std::runtime_error("Could not create a new console staging directory.");
    std::exception_ptr failure;
    try {
        if (runner({"scp", "-q", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10", "-r",
                    payload.u8string(), host + ":" + remote + "/payload"}) != 0)
            throw std::runtime_error("Could not transfer deployment payload.");
        if (runner({"scp", "-q", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10",
                    request_file.u8string(), host + ":" + remote + "/request.json"}) != 0)
            throw std::runtime_error("Could not transfer deployment request.");
        if (runner({"scp", "-q", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10",
                    fs::absolute(installer).u8string(), host + ":" + remote + "/installer"}) != 0)
            throw std::runtime_error("Could not transfer native installer.");
        if (command("chmod 700 -- " + remote + "/installer && " + remote + "/installer " +
                    remote) != 0)
            throw std::runtime_error("Console installation failed.");
    } catch (...) {
        failure = std::current_exception();
    }
    int cleanup = 1;
    try {
        cleanup = command("rm -rf -- " + remote);
    } catch (...) {
        cleanup = 1;
    }
    if (cleanup != 0)
        throw std::runtime_error("Could not remove console staging directory: " + remote +
                                 (failure ? "; deployment also failed." : ""));
    if (failure)
        std::rethrow_exception(failure);
}
} // namespace cli
