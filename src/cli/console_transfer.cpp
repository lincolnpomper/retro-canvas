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
    const int result = runner(
        {"ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=4", "-o", "StrictHostKeyChecking=yes",
         host,
         "if [ -f /etc/os-release ] && grep -q '^ID=buildroot$' /etc/os-release && "
         "[ -f /mnt/vendor/bin/dmenu.bin ]; then "
         "r=/userdata/retro-canvas-stock; l=/mnt/mod/ctrl/RA_launch.sh; "
         "if [ -f \"$r/original/RA_launch.sh\" ] && [ ! -L \"$r/original/RA_launch.sh\" ] && "
         "[ -f \"$r/original/RA_launch.sha256\" ] && [ ! -L \"$r/original/RA_launch.sha256\" ] && "
         "grep -Eq '^[0-9a-f]{64}$' \"$r/original/RA_launch.sha256\" && "
         "[ \"$(sha256sum \"$r/original/RA_launch.sh\" | awk '{print $1}')\" = "
         "\"$(cat \"$r/original/RA_launch.sha256\")\" ] && "
         "[ -f \"$r/retro-canvas-launch.sh\" ] && [ ! -L \"$r/retro-canvas-launch.sh\" ] && "
         "[ -f \"$l\" ] && [ ! -L \"$l\" ] && [ -x \"$r/retro-canvas\" ] && "
         "cmp -s \"$l\" \"$r/retro-canvas-launch.sh\"; then exit 4; fi; "
         "if [ ! -e \"$r/original\" ] && [ ! -L \"$r/original\" ] && "
         "[ -f \"$l\" ] && [ ! -L \"$l\" ] && "
         "{ [ ! -f \"$r/retro-canvas-launch.sh\" ] || ! cmp -s \"$l\" "
         "\"$r/retro-canvas-launch.sh\"; }; "
         "then exit 3; fi; exit 2; fi; "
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
    if (result == 3)
        return ConsoleIntegrationStatus::stock_disabled;
    if (result == 4)
        return ConsoleIntegrationStatus::stock_enabled;
    throw std::runtime_error("Could not verify console integration.");
}

void transfer_console_integration(const std::string &host, const std::string &action,
                                  const fs::path &renderer, const fs::path &script,
                                  const std::string &version, const TransferRunner &runner,
                                  bool stock, const fs::path &stock_launcher,
                                  const fs::path &stock_manager) {
    validate_host(host);
    const std::vector<std::string> ssh = {"ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10",
                                          host};
    auto command = [&](const std::string &remote_command) {
        auto args = ssh;
        args.push_back(remote_command);
        return runner(args);
    };
    if (action == "disable") {
        if (command(stock ? "sh /userdata/retro-canvas-stock/manage-integration.sh --disable"
                          : "/storage/retro-canvas-native/integration/retro-canvas-launch.sh "
                            "--disable-rocknix") != 0)
            throw std::runtime_error("Could not disable console integration.");
        return;
    }
    if (action != "enable" || !std::regex_match(version, std::regex("[a-f0-9]{32}")))
        throw std::runtime_error("Invalid console integration request.");
    verify_console_binary(renderer);
    if (stock) {
        for (const auto &file : {stock_launcher, stock_manager})
            if (fs::is_symlink(fs::symlink_status(file)) || !fs::is_regular_file(file))
                throw std::runtime_error("Stock integration script is missing.");
        const auto remote = "/userdata/.retro-canvas-integration-" + version;
        if (command("mkdir -- " + remote) != 0)
            throw std::runtime_error("Could not create stock integration staging directory.");
        std::exception_ptr failure;
        try {
            for (const auto &file : {std::pair<fs::path, std::string>{renderer, "retro-canvas"},
                                     {stock_launcher, "retro-canvas-launch.sh"},
                                     {stock_manager, "manage-integration.sh"}})
                if (runner({"scp", "-q", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10",
                            fs::absolute(file.first).u8string(),
                            host + ":" + remote + "/" + file.second}) != 0)
                    throw std::runtime_error("Could not transfer stock integration payload.");
            if (command("sh " + remote + "/manage-integration.sh --install " + remote) != 0)
                throw std::runtime_error("Stock integration installation failed.");
        } catch (...) {
            failure = std::current_exception();
        }
        if (command("rm -rf -- " + remote) != 0)
            throw std::runtime_error("Could not remove stock integration staging directory: " +
                                     remote);
        if (failure)
            std::rethrow_exception(failure);
        return;
    }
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
                      const TransferRunner &runner, bool stock) {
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
    if (stock && request.value("mode", std::string("port")) != "profile")
        throw std::runtime_error("Stock OS supports profile deployment only.");
    auto version = request.at("version").get<std::string>();
    if (!std::regex_match(version, std::regex("[a-f0-9]{32}")))
        throw std::runtime_error("Invalid deployment version.");
    verify_console_payload(payload, request.at("files"));
    verify_console_binary(installer);
    const auto remote = std::string(stock ? "/userdata/.retro-canvas-deploy-"
                                          : "/storage/.cache/retro-canvas-deploy-") +
                        version;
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
        if (command("chmod 700 -- " + remote + "/installer && " + remote + "/installer " + remote +
                    (stock ? " --stock" : "")) != 0)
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
