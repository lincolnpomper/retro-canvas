#include "workshop.hpp"
#include <stb/stb_image.h>
#include <stb/stb_image_write.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace fs = std::filesystem;
using companion::Json;
using namespace std::chrono_literals;

namespace {
void write(const fs::path &path, const Json &value) {
    std::ofstream out(path);
    out << value.dump();
    if (!out)
        throw std::runtime_error("Cannot write " + path.string());
}

void atomic_write(const fs::path &path, const std::string &data) {
    auto pending = path;
    pending += ".saving";
    {
        std::ofstream out(pending, std::ios::binary);
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!out)
            throw std::runtime_error("Cannot write fixture");
    }
#ifdef _WIN32
    if (!MoveFileExW(pending.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot replace fixture");
#else
    fs::rename(pending, path);
#endif
}

std::string bytes(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("Cannot read fixture");
    return std::string(std::istreambuf_iterator<char>(in), {});
}

void check(bool value, const std::string &message) {
    if (!value)
        throw std::runtime_error(message);
}

struct Runner {
    std::atomic<bool> stop{false}, done{false};
    std::thread thread;
    std::mutex mutex;
    std::string error;

    explicit Runner(const companion::WorkshopOptions &options)
        : thread([this, options] {
              try {
                  if (companion::run_workshop(options, [this] { return stop.load(); }) != 0)
                      throw std::runtime_error("Workshop returned an error");
              } catch (const std::exception &e) {
                  std::lock_guard<std::mutex> lock(mutex);
                  error = e.what();
              }
              done = true;
          }) {}

    ~Runner() {
        stop = true;
        if (thread.joinable())
            thread.join();
    }
};

std::vector<Json> events(const fs::path &record) {
    std::vector<Json> result;
    std::ifstream in(record);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty())
            try {
                result.push_back(Json::parse(line));
            } catch (const Json::parse_error &) {
            }
    }
    return result;
}

Json wait_event(const fs::path &record, Runner &runner,
                const std::function<bool(const Json &)> &predicate) {
    auto deadline = std::chrono::steady_clock::now() + 5s;
    while (std::chrono::steady_clock::now() < deadline) {
        for (const auto &event : events(record))
            if (predicate(event))
                return event;
        if (runner.done) {
            std::lock_guard<std::mutex> lock(runner.mutex);
            throw std::runtime_error("Workshop stopped: " + runner.error);
        }
        std::this_thread::sleep_for(20ms);
    }
    throw std::runtime_error("Workshop event timed out");
}

Json revision(const fs::path &record, Runner &runner, int n) {
    return wait_event(record, runner, [&](const Json &e) {
        return e.value("workshop_revision", 0) == n &&
               e.value("event", std::string()) != "reload_rejected";
    });
}

void rejected(const fs::path &record, Runner &runner, int n) {
    wait_event(record, runner, [&](const Json &e) {
        return e.value("event", std::string()) == "reload_rejected" &&
               e.value("workshop_revision", 0) == n;
    });
}

std::array<unsigned char, 3> pixel(const fs::path &file, int x, int y, int canvas = 64,
                                   bool centered = true) {
    auto deadline = std::chrono::steady_clock::now() + 5s;
    while (std::chrono::steady_clock::now() < deadline) {
        int w = 0, h = 0, n = 0;
        auto *data = stbi_load(file.string().c_str(), &w, &h, &n, 4);
        if (data) {
            if (w != 320 || h != 240) {
                stbi_image_free(data);
                throw std::runtime_error("Unexpected screenshot dimensions");
            }
            if (centered) {
                x += (320 - canvas) / 2;
                y += (240 - canvas) / 2;
            }
            auto offset = (y * w + x) * 4;
            std::array<unsigned char, 3> result{data[offset], data[offset + 1], data[offset + 2]};
            stbi_image_free(data);
            return result;
        }
        std::this_thread::sleep_for(20ms);
    }
    throw std::runtime_error("Workshop screenshot not ready");
}
} // namespace

int main() {
    auto root = fs::temp_directory_path() /
                ("retro-workshop-test-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        auto assets = root / "assets", package = assets / "test", sampleFile = root / "sample.json",
             record = root / "events.jsonl", captures = root / "captures";
        fs::create_directories(package);
        fs::create_directories(assets / "shared");
        fs::copy_file(fs::path(TEST_SOURCE_DIR) / "profile/shared/font.png",
                      assets / "shared/font.png");
        fs::copy_file(fs::path(TEST_FIXTURE_DIR) / "green.png", package / "tile.png");
        write(assets / "index.json", {{"version", 1},
                                      {"default", "test/layout.json"},
                                      {"profiles", {{"test", "test/layout.json"}}}});
        Json definitions = {
            {"version", 1},
            {"profile", "test"},
            {"components",
             {{"icon", {{"type", "image"}, {"file", "tile.png"}, {"visible", "data"}}},
              {"counter",
               {{"type", "text"},
                {"text", "{energy}"},
                {"color", "#FFFFFF"},
                {"visible", "data"}}}}}};
        Json layout = {{"profile", "test"},
                       {"width", 64},
                       {"height", 64},
                       {"components", Json::array({{{"name", "icon"}, {"x", 4}, {"y", 4}},
                                                   {{"name", "counter"}, {"x", 24}, {"y", 20}}})}};
        Json sample = {
            {"version", 1}, {"profile", "test"}, {"title", "Test"}, {"values", {{"energy", 1}}}};
        write(package / "components.json", definitions);
        write(package / "layout.json", layout);
        write(sampleFile, sample);
        companion::WorkshopOptions options;
        options.assets = assets;
        options.profile = "test";
        options.sample_file = sampleFile;
        options.record = record;
        options.captures = captures;
        options.seconds = 30;
        {
            Runner runner(options);
            revision(record, runner, 1);
            check(pixel(captures / "workshop-1.png", 5, 5) ==
                      std::array<unsigned char, 3>{0, 255, 0},
                  "initial image");
            sample["values"]["energy"] = 2;
            atomic_write(sampleFile, sample.dump());
            check(revision(record, runner, 2).at("values").at("energy") == 2, "sample reload");
            layout["components"][0]["x"] = 12;
            atomic_write(package / "layout.json", layout.dump());
            revision(record, runner, 3);
            check(pixel(captures / "workshop-3.png", 5, 5) ==
                          std::array<unsigned char, 3>{0, 0, 0} &&
                      pixel(captures / "workshop-3.png", 13, 5) ==
                          std::array<unsigned char, 3>{0, 255, 0},
                  "layout movement");
            atomic_write(package / "tile.png", bytes(fs::path(TEST_FIXTURE_DIR) / "blue.png"));
            revision(record, runner, 4);
            check(pixel(captures / "workshop-4.png", 13, 5) ==
                      std::array<unsigned char, 3>{0, 0, 255},
                  "image reload");
            definitions["components"]["counter"]["text"] = "HP {energy}";
            atomic_write(package / "components.json", definitions.dump());
            revision(record, runner, 5);
            atomic_write(package / "layout.json", "{ incomplete");
            rejected(record, runner, 5);
            sample["values"]["energy"] = 3;
            atomic_write(sampleFile, sample.dump());
            std::this_thread::sleep_for(500ms);
            for (const auto &event : events(record))
                check(event.value("workshop_revision", 0) <= 5,
                      "invalid layout published new data");
            atomic_write(package / "layout.json", layout.dump());
            check(revision(record, runner, 6).at("values").at("energy") == 3, "layout recovery");
            fs::remove(package / "tile.png");
            rejected(record, runner, 6);
            atomic_write(package / "tile.png", bytes(fs::path(TEST_FIXTURE_DIR) / "green.png"));
            revision(record, runner, 7);
            check(pixel(captures / "workshop-7.png", 13, 5) ==
                      std::array<unsigned char, 3>{0, 255, 0},
                  "missing image recovery");
            atomic_write(package / "tile.png", "broken PNG");
            rejected(record, runner, 7);
            atomic_write(package / "tile.png", bytes(fs::path(TEST_FIXTURE_DIR) / "blue.png"));
            revision(record, runner, 8);
            check(pixel(captures / "workshop-8.png", 13, 5) ==
                      std::array<unsigned char, 3>{0, 0, 255},
                  "corrupted image recovery");
            std::vector<unsigned char> background(64 * 64 * 4);
            for (int y = 0; y < 64; ++y)
                for (int x = 32; x < 64; ++x) {
                    auto pos = (y * 64 + x) * 4;
                    background[pos] = 255;
                    background[pos + 3] = 128;
                }
            check(stbi_write_png((package / "background.png").string().c_str(), 64, 64, 4,
                                 background.data(), 64 * 4) != 0,
                  "background fixture");
            layout["background-color"] = "#0000FF";
            layout["background-image"] = "background.png";
            atomic_write(package / "layout.json", layout.dump());
            revision(record, runner, 9);
            check(pixel(captures / "workshop-9.png", 8, 40) ==
                      std::array<unsigned char, 3>{0, 0, 255},
                  "transparent background");
            auto mixed = pixel(captures / "workshop-9.png", 40, 40);
            check(mixed[0] >= 126 && mixed[0] <= 128 && mixed[1] == 0 && mixed[2] >= 126 &&
                      mixed[2] <= 128,
                  "blended background");
            layout["width"] = 321;
            atomic_write(package / "layout.json", layout.dump());
            rejected(record, runner, 9);
            layout["width"] = 65;
            atomic_write(package / "layout.json", layout.dump());
            rejected(record, runner, 9);
            layout["width"] = 80;
            layout["height"] = 80;
            layout["background-color"] = "#008000";
            layout.erase("background-image");
            atomic_write(package / "layout.json", layout.dump());
            revision(record, runner, 10);
            check(pixel(captures / "workshop-10.png", 13, 5, 80) ==
                      std::array<unsigned char, 3>{0, 0, 255},
                  "resized centered canvas");
            layout["width"] = 64;
            layout["height"] = 64;
            layout["background-image"] = "background.png";
            layout.erase("background-color");
            atomic_write(package / "layout.json", layout.dump());
            revision(record, runner, 11);
            layout["components"] = Json::array({{{"name", "counter"}, {"x", 24}, {"y", 20}}});
            layout["containers"] = Json::array(
                {{{"x", 12}, {"y", 4}, {"components", Json::array({{{"name", "icon"}}})}}});
            atomic_write(package / "layout.json", layout.dump());
            revision(record, runner, 12);
            check(pixel(captures / "workshop-12.png", 13, 5) ==
                      std::array<unsigned char, 3>{0, 0, 255},
                  "relative container");
            layout["containers"][0]["x"] = 20;
            layout["containers"][0]["y"] = 8;
            atomic_write(package / "layout.json", layout.dump());
            revision(record, runner, 13);
            check(pixel(captures / "workshop-13.png", 21, 9) ==
                      std::array<unsigned char, 3>{0, 0, 255},
                  "moved container");
            layout["containers"][0].erase("x");
            layout["containers"][0].erase("y");
            atomic_write(package / "layout.json", layout.dump());
            revision(record, runner, 14);
            check(pixel(captures / "workshop-14.png", 1, 1) ==
                      std::array<unsigned char, 3>{0, 0, 255},
                  "default container coordinates");
            layout.erase("components");
            layout.erase("containers");
            atomic_write(package / "layout.json", layout.dump());
            revision(record, runner, 15);
            sample["state"] = "WAITING";
            atomic_write(sampleFile, sample.dump());
            auto waiting = revision(record, runner, 16);
            check(waiting.at("state") == "WAITING" && waiting.at("values").empty(),
                  "waiting state");
            sample.erase("state");
            atomic_write(sampleFile, sample.dump());
            auto recovered = revision(record, runner, 17);
            check(recovered.at("state") == "WORKSHOP" && recovered.at("values").at("energy") == 3,
                  "sample recovery");
        }
        fs::remove_all(root);
        std::cout << "PASS: native Workshop reload, recovery, rendering and relative containers\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        fs::remove_all(root);
        return 1;
    }
}
