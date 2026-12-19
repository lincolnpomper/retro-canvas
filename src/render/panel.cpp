#include "panel.hpp"
#include <stb/stb_image.h>
#include <stb/stb_image_write.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iostream>
#include <utility>

namespace companion {
static const char *const alphabet = FontAlphabet;

Panel::Panel(const std::filesystem::path &assets, const std::filesystem::path &fixed_layout,
             int scale, const std::string &initial_profile, bool hidden, int fullscreen_display)
    : assets_(assets), fixed_layout_(fixed_layout), scale_(scale), profile_(initial_profile) {
    auto path = fixed_layout_.empty() ? resolve_layout(assets_, initial_profile) : fixed_layout_;
    SDL_SetMainReady();
#ifdef __APPLE__
    if (hidden)
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0)
        throw std::runtime_error(SDL_GetError());
    if (fullscreen_display >= SDL_GetNumVideoDisplays()) {
        SDL_Quit();
        throw std::runtime_error("Requested fullscreen display is unavailable");
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    const int x =
        fullscreen_display >= 0 ? SDL_WINDOWPOS_CENTERED_DISPLAY(fullscreen_display) : 980;
    const int y = fullscreen_display >= 0 ? SDL_WINDOWPOS_CENTERED_DISPLAY(fullscreen_display) : 80;
    const Uint32 flags = SDL_WINDOW_ALLOW_HIGHDPI | (hidden ? SDL_WINDOW_HIDDEN : 0) |
                         (fullscreen_display >= 0 ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    window_ =
        SDL_CreateWindow("Retro Canvas", x, y, ScreenWidth * scale_, ScreenHeight * scale_, flags);
    renderer_ = window_ ? SDL_CreateRenderer(window_, -1,
                                             SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC)
                        : nullptr;
    if (window_ && !renderer_)
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    try {
        if (!renderer_)
            throw std::runtime_error(SDL_GetError());
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        apply(path);
    } catch (...) {
        if (renderer_)
            SDL_DestroyRenderer(renderer_);
        if (window_)
            SDL_DestroyWindow(window_);
        SDL_Quit();
        throw;
    }
}

Panel::~Panel() {
    for (auto &[path, texture] : textures_) {
        (void)path;
        SDL_DestroyTexture(texture);
    }
    SDL_DestroyRenderer(renderer_);
    SDL_DestroyWindow(window_);
    SDL_Quit();
}

void Panel::apply(const std::filesystem::path &path, const Sample *sample,
                  const std::function<void()> &before_commit) {
    auto next = load_layout(path, assets_);
    if (sample)
        for (const auto &e : next.elements)
            if (visible(e, *sample)) {
                if (e.type == "text")
                    format_text(e.text, *sample);
                if ((e.type == "image_bar" || e.type == "state_image") &&
                    !sample->values.count(e.field))
                    throw std::runtime_error("missing workshop data: " + e.field);
                if (e.type == "image_bar" && !sample->values.count(e.maximum))
                    throw std::runtime_error("missing workshop data: " + e.maximum);
            }
    std::map<std::filesystem::path, SDL_Texture *> textures;
    try {
        std::set<std::filesystem::path> files{assets_ / "shared/font.png"};
        if (!next.background_image.empty())
            files.insert(next.background_image);
        for (const auto &e : next.elements) {
            for (const auto &[value, file] : e.states) {
                (void)value;
                files.insert(file);
            }
            if (!e.image.empty())
                files.insert(e.image);
            if (!e.empty_image.empty())
                files.insert(e.empty_image);
        }
        for (const auto &file : files) {

            int width = 0, height = 0, channels = 0;
            auto pixels = stbi_load(file.string().c_str(), &width, &height, &channels, 4);
            if (!pixels)
                throw std::runtime_error("PNG " + file.string() + ": " + stbi_failure_reason());
            SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormatFrom(
                pixels, width, height, 32, width * 4, SDL_PIXELFORMAT_RGBA32);
            SDL_Texture *texture =
                surface ? SDL_CreateTextureFromSurface(renderer_, surface) : nullptr;
            if (surface)
                SDL_FreeSurface(surface);
            stbi_image_free(pixels);
            if (!texture)
                throw std::runtime_error(SDL_GetError());
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
            textures[file] = texture;
        }
        if (before_commit)
            before_commit();
    } catch (...) {
        for (auto &[name, texture] : textures) {
            (void)name;
            SDL_DestroyTexture(texture);
        }
        throw;
    }
    for (auto &[name, texture] : textures_) {
        (void)name;
        SDL_DestroyTexture(texture);
    }
    textures_ = std::move(textures);
    layout_ = std::move(next);
    update_title();
    SDL_RenderSetLogicalSize(renderer_, ScreenWidth, ScreenHeight);
    SDL_RenderSetIntegerScale(renderer_, SDL_TRUE);
}

void Panel::set_scale(int scale) {
    if (scale < 1 || scale > 16)
        throw std::invalid_argument("scale outside 1..16");
    if (scale_ == scale)
        return;
    scale_ = scale;
    update_title();
    SDL_SetWindowSize(window_, ScreenWidth * scale_, ScreenHeight * scale_);
}

void Panel::update_title() {
    std::string name = workshop_status_.empty() ? "Retro Canvas" : "Workshop";
    auto title = name + " - " + std::to_string(scale_) + "x";
    if (!workshop_status_.empty())
        title += " - " + workshop_status_;
#ifdef __APPLE__
    else
        title += " - Read Only";
#endif
    SDL_SetWindowTitle(window_, title.c_str());
}

void Panel::workshop_status(const std::string &status) {
    workshop_status_ = status;
    update_title();
}

void Panel::reload_workshop(const std::filesystem::path &path, const Sample &sample,
                            const std::function<void()> &before_commit) {
    apply(path, &sample, before_commit);
}

bool Panel::take_reload_request() {
    return std::exchange(reload_requested_, false);
}

bool Panel::take_repaint_request() {
    return std::exchange(repaint_requested_, false);
}

void Panel::reload() {
    apply(layout_.path);
}

bool Panel::events(bool reload_immediately) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT || (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE))
            return false;
        if (ev.type == SDL_WINDOWEVENT)
            repaint_requested_ = true;
        if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_F5) {
            if (!reload_immediately) {
                reload_requested_ = true;
                continue;
            }
            try {
                reload();
                std::cerr << "Reloaded " << layout_.path << '\n';
            } catch (const std::exception &e) {
                std::cerr << "Layout reload rejected; previous layout kept: " << e.what() << '\n';
            }
        }
    }
    return true;
}

void Panel::draw(const Sample &sample) {
    if (fixed_layout_.empty() && !sample.profile.empty() && sample.profile != profile_) {
        apply(resolve_layout(assets_, sample.profile));
        profile_ = sample.profile;
    }
    SDL_RenderSetClipRect(renderer_, nullptr);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    const int origin_x = (ScreenWidth - layout_.width) / 2,
              origin_y = (ScreenHeight - layout_.height) / 2;
    SDL_Rect canvas{origin_x, origin_y, layout_.width, layout_.height};
    SDL_RenderSetClipRect(renderer_, &canvas);
    // Only the user-configured canvas color is a fill; components remain PNGs.
    SDL_SetRenderDrawColor(renderer_, layout_.background[0], layout_.background[1],
                           layout_.background[2], layout_.background[3]);
    if (SDL_RenderFillRect(renderer_, &canvas) != 0)
        throw std::runtime_error(SDL_GetError());
    auto copy = [&](SDL_Texture *texture, const SDL_Rect *source, const SDL_Rect &box) {
        if (SDL_RenderCopy(renderer_, texture, source, &box) != 0)
            throw std::runtime_error(SDL_GetError());
    };
    if (!layout_.background_image.empty())
        copy(textures_.at(layout_.background_image), nullptr, canvas);
    for (const auto &e : layout_.elements)
        if (visible(e, sample)) {
            SDL_Rect box{origin_x + e.x, origin_y + e.y, e.width, e.height};
            if (e.type == "text") {
                auto *font = textures_.at(assets_ / "shared/font.png");
                SDL_SetTextureColorMod(font, e.color[0], e.color[1], e.color[2]);
                SDL_SetTextureAlphaMod(font, e.color[3]);
                auto label = format_text(e.text, sample);
                int x = origin_x + e.x;
                for (unsigned char ch : label) {
                    if (x + 3 * e.scale > origin_x + layout_.width)
                        break;
                    auto *glyph = strchr(alphabet, std::toupper(ch));
                    if (glyph) {
                        SDL_Rect src{static_cast<int>(glyph - alphabet) * 4, 0, 3, 5},
                            dst{x, origin_y + e.y, 3 * e.scale, 5 * e.scale};
                        copy(font, &src, dst);
                    }
                    x += 4 * e.scale;
                }
            } else if (e.type == "image") {
                copy(textures_.at(e.image), nullptr, box);
            } else if (e.type == "state_image") {
                auto *texture = textures_.at(e.states.at(sample.values.at(e.field)));
                if (layout_.native_pixels &&
                    SDL_QueryTexture(texture, nullptr, nullptr, &box.w, &box.h) != 0)
                    throw std::runtime_error(SDL_GetError());
                copy(texture, nullptr, box);
            } else if (e.type == "image_bar") {
                auto maximum = sample.values.at(e.maximum), current = sample.values.at(e.field);
                double fraction =
                    maximum > 0 ? static_cast<double>(current) / static_cast<double>(maximum) : 0;
                int filled = static_cast<int>(e.width * std::clamp(fraction, 0.0, 1.0));
                // Draw complete textures under a clip: filling never compresses/stretch-morphs the
                // PNG.
                auto layer = [&](const std::filesystem::path &file, int clip_width) {
                    if (!clip_width)
                        return;
                    SDL_Rect clip{origin_x + e.x, origin_y + e.y, clip_width, e.height};
                    SDL_RenderSetClipRect(renderer_, &clip);
                    int step = e.tile_width ? e.tile_width : e.width;
                    for (int x = 0; x < e.width; x += step) {
                        SDL_Rect tile{origin_x + e.x + x, origin_y + e.y, step, e.height};
                        copy(textures_.at(file), nullptr, tile);
                    }
                    SDL_RenderSetClipRect(renderer_, &canvas);
                };
                layer(e.empty_image, e.width);
                layer(e.image, filled);
            }
        }
}

void Panel::capture_snapshot(const std::filesystem::path &path) {
    if (!path.empty()) {
        int width = 0, height = 0;
        SDL_GetRendererOutputSize(renderer_, &width, &height);
        SDL_Surface *surface =
            SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
        if (!surface)
            throw std::runtime_error(SDL_GetError());
        if (SDL_RenderReadPixels(renderer_, nullptr, surface->format->format, surface->pixels,
                                 surface->pitch) != 0) {
            const std::string error = SDL_GetError();
            SDL_FreeSurface(surface);
            throw std::runtime_error(error);
        }
        std::ofstream output(path, std::ios::binary);
        auto write = [](void *context, void *data, int size) {
            static_cast<std::ofstream *>(context)->write(static_cast<const char *>(data), size);
        };
        const bool ok = output && stbi_write_png_to_func(write, &output, width, height, 4,
                                                         surface->pixels, surface->pitch) != 0;
        SDL_FreeSurface(surface);
        output.close();
        if (!ok || !output)
            throw std::runtime_error("could not write PNG capture: " + path.string());
    }
}

void Panel::capture(const std::filesystem::path &path) {
    capture_snapshot(path);
    SDL_RenderPresent(renderer_);
}
} // namespace companion
