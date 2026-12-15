#include "workshop.hpp"
#include "workshop_watch.hpp"
#include "panel.hpp"
#include <stb/stb_image.h>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <thread>

namespace companion {
namespace {
Sample prepare(const WorkshopOptions &options, const std::filesystem::path &path) {
    auto layout = load_layout(path, options.assets);
    auto data = options.sample_file.empty() ? sample_data_path(options.sample_data, options.profile)
                                            : options.sample_file;
    validate_sample_data(layout, data);
    auto sample = load_sample_data(data);
    if (sample.profile != options.profile)
        throw std::runtime_error("workshop profile does not match --workshop");
    return sample;
}

void check_images(const WorkshopOptions &options, const std::filesystem::path &path) {
    auto layout = load_layout(path, options.assets);
    std::set<std::filesystem::path> files{options.assets / "shared/font.png"};
    if (!layout.background_image.empty())
        files.insert(layout.background_image);
    for (const auto &e : layout.elements) {
        if (!e.image.empty())
            files.insert(e.image);
        if (!e.empty_image.empty())
            files.insert(e.empty_image);
        for (const auto &[value, file] : e.states) {
            (void)value;
            files.insert(file);
        }
    }
    for (const auto &file : files) {
        int w = 0, h = 0, channels = 0;
        auto *pixels = stbi_load(file.string().c_str(), &w, &h, &channels, 4);
        if (!pixels)
            throw std::runtime_error("PNG " + file.string() + ": " + stbi_failure_reason());
        stbi_image_free(pixels);
    }
}
} // namespace

int run_workshop(const WorkshopOptions &options, const std::function<bool()> &interrupted) {
    auto resolve = [&] {
        return options.layout.empty() ? resolve_layout(options.assets, options.profile)
                                      : options.layout;
    };
    auto path = resolve();
    auto sample = prepare(options, path);
    std::unique_ptr<Panel> panel;
    if (!options.headless) {
        panel = std::make_unique<Panel>(options.assets, path, options.scale, "", false,
                                        options.fullscreen_display);
        panel->workshop_status("watching");
    } else
        check_images(options, path);
    // Watching directories, rather than open file handles, also catches a PNG or
    // JSON replaced through an editor's temp-file + atomic-rename save strategy.
    auto data = options.sample_file.empty() ? sample_data_path(options.sample_data, options.profile)
                                            : options.sample_file;
    std::vector<std::filesystem::path> roots{options.assets,
                                             std::filesystem::absolute(data).parent_path()};
    if (!options.layout.empty())
        roots.push_back(options.layout.parent_path().empty() ? std::filesystem::path(".")
                                                             : options.layout.parent_path());
    WorkshopWatch watch(std::move(roots));
    std::ofstream record;
    if (!options.record.empty()) {
        if (std::filesystem::exists(options.record))
            throw std::runtime_error("record already exists");
        record.open(options.record);
        if (!record)
            throw std::runtime_error("cannot open record");
    }
    if (!options.captures.empty())
        std::filesystem::create_directories(options.captures);
    unsigned revision = 1, emitted = 0;
    auto start = WorkshopWatch::Clock::now();
    auto emit = [&](const std::string &event, const std::string &error = "") {
        auto j = sample.json();
        j["simulated"] = true;
        j["render_scale"] = options.scale;
        j["workshop_revision"] = revision;
        j["layout_file"] = path.string();
        j["sample_data_file"] = data.string();
        j["event"] = event;
        j["elapsed_ms"] = std::chrono::duration_cast<std::chrono::milliseconds>(
                              WorkshopWatch::Clock::now() - start)
                              .count();
        if (!error.empty())
            j["reload_error"] = error;
        if (record.is_open()) {
            record << j.dump() << '\n';
            record.flush();
            if (!record)
                throw std::runtime_error("record write failed");
        }
        if (options.headless)
            std::cout << j.dump() << std::endl;
        ++emitted;
    };
    std::cerr << "Workshop: " << options.profile << " / " << options.scale
              << "x; auto-reload enabled (100 ms scan, 200 ms debounce). F5 forces reload.\n";
    std::cerr << "Layout: " << path << "\nSample data: " << data << '\n';
    emit("loaded");
    bool dirty = true, capture_pending = true;
    while (!interrupted()) {
        auto now = WorkshopWatch::Clock::now();
        if (options.seconds && now - start >= std::chrono::seconds(options.seconds))
            break;
        bool force = false;
        if (panel) {
            if (!panel->events(false))
                break;
            force = panel->take_reload_request();
            dirty = panel->take_repaint_request() || dirty;
        }
        bool changed = watch.poll(now);
        if (force || changed) {
            try {
                auto before = watch.snapshot();
                auto candidate_path = resolve();
                auto candidate = prepare(options, candidate_path);
                auto stable = [&] {
                    if (watch.snapshot() != before)
                        throw std::runtime_error(
                            "files changed while loading; waiting for the save to finish");
                };
                if (panel)
                    panel->reload_workshop(candidate_path, candidate, stable);
                else {
                    check_images(options, candidate_path);
                    stable();
                }
                path = std::move(candidate_path);
                sample = std::move(candidate);
                ++revision;
                if (panel)
                    panel->workshop_status("watching");
                std::cerr << "Workshop: reloaded revision " << revision << " (" << path << ")\n";
                emit("reloaded");
                dirty = true;
                capture_pending = true;
            } catch (const std::exception &error) {
                if (panel)
                    panel->workshop_status("ERROR - last valid version kept; see terminal");
                std::cerr << "Workshop: reload rejected; last valid version kept: " << error.what()
                          << '\n';
                emit("reload_rejected", error.what());
                dirty = true;
            }
        }
        if (panel && dirty) {
            panel->draw(sample);
            std::filesystem::path capture;
            if (capture_pending && !options.captures.empty())
                capture = options.captures / ("workshop-" + std::to_string(revision) + ".png");
            panel->capture(capture);
            dirty = false;
            capture_pending = false;
        }
        if (options.samples && emitted >= static_cast<unsigned>(options.samples))
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    return 0;
}
} // namespace companion
