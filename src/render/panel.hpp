#pragma once
#include "layout.hpp"
#include <SDL.h>
#include <functional>

namespace companion {
class Panel {
  public:
    Panel(const std::filesystem::path &assets = "profile",
          const std::filesystem::path &fixed_layout = {}, int scale = 1,
          const std::string &initial_profile = {}, bool hidden = false,
          int fullscreen_display = -1);
    ~Panel();
    bool events(bool reload_immediately = true);
    bool take_reload_request();
    bool take_repaint_request();
    void workshop_status(const std::string &);
    void reload_workshop(const std::filesystem::path &, const Sample &,
                         const std::function<void()> &before_commit);
    void draw(const Sample &);
    void capture(const std::filesystem::path &);
    void capture_snapshot(const std::filesystem::path &);
    void reload();
    void set_scale(int);

    int scale() const {
        return scale_;
    }

  private:
    void apply(const std::filesystem::path &, const Sample * = nullptr,
               const std::function<void()> &before_commit = {});
    void update_title();
    SDL_Window *window_ = nullptr;
    SDL_Renderer *renderer_ = nullptr;
    std::filesystem::path assets_, fixed_layout_;
    Layout layout_;
    int scale_ = 1;
    bool reload_requested_ = false, repaint_requested_ = true;
    std::string workshop_status_;
    std::string profile_;
    std::map<std::filesystem::path, SDL_Texture *> textures_;
};
} // namespace companion
