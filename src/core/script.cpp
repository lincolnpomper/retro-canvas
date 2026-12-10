#include "companion.hpp"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}
#include <cstdlib>
#include <memory>

namespace companion {
namespace {
struct Budget {
    size_t used = 0;
};

void *limited_alloc(void *context, void *ptr, size_t old_size, size_t new_size) {
    auto &budget = *static_cast<Budget *>(context);
    if (!ptr)
        old_size = 0;
    if (!new_size) {
        std::free(ptr);
        budget.used -= old_size;
        return nullptr;
    }
    if (new_size > old_size && new_size - old_size > 4 * 1024 * 1024 - budget.used)
        return nullptr;
    void *result = std::realloc(ptr, new_size);
    if (result)
        budget.used = budget.used - old_size + new_size;
    return result;
}

void stop_script(lua_State *L, lua_Debug *) {
    luaL_error(L, "instruction limit exceeded");
}
} // namespace

Sample interpret_script(const std::string &path, const Values &values, const Status &status) {
    Budget budget;
#if LUA_VERSION_NUM >= 505
    auto *raw = lua_newstate(limited_alloc, &budget, 0);
#else
    auto *raw = lua_newstate(limited_alloc, &budget);
#endif
    std::unique_ptr<lua_State, decltype(&lua_close)> lua(raw, lua_close);
    if (!lua)
        throw Unavailable("cannot create profile interpreter");
    lua_State *L = lua.get();
    // No standard libraries are opened: scripts cannot access files, network, or process state.
    lua_sethook(L, stop_script, LUA_MASKCOUNT, 100000);
    if (luaL_loadfilex(L, path.c_str(), "t") != LUA_OK || lua_pcall(L, 0, 1, 0) != LUA_OK)
        throw Unavailable(std::string("profile interpreter: ") +
                          (lua_tostring(L, -1) ? lua_tostring(L, -1) : "load failed"));
    if (!lua_isfunction(L, -1))
        throw Unavailable("profile interpreter must return a function");
    lua_createtable(L, 0, static_cast<int>(values.size()));
    for (const auto &[key, value] : values) {
        lua_pushinteger(L, static_cast<lua_Integer>(value));
        lua_setfield(L, -2, key.c_str());
    }
    lua_pushlstring(L, status.state.data(), status.state.size());
    if (lua_pcall(L, 2, 2, 0) != LUA_OK)
        throw Unavailable(std::string("profile interpreter: ") +
                          (lua_tostring(L, -1) ? lua_tostring(L, -1) : "execution failed"));
    if (lua_type(L, -2) != LUA_TSTRING)
        throw Unavailable("invalid interpreter state");
    std::string state = lua_tostring(L, -2);
    Sample sample;
    if (state == "WAITING")
        return sample;
    if (state == "HOLD") {
        sample.state = "HOLD";
        return sample;
    }
    if (state != "LIVE" && state != "PAUSED" && state != "MAP")
        throw Unavailable("invalid interpreter state");
    if (!lua_istable(L, -1))
        throw Unavailable("invalid interpreter values");
    sample.state = state;
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        if (lua_type(L, -2) != LUA_TSTRING ||
            sample.values.size() + sample.text_values.size() >= 128)
            throw Unavailable("invalid interpreter value");
        const auto key = std::string(lua_tostring(L, -2));
        if (key.size() > 128)
            throw Unavailable("invalid interpreter key");
        if (lua_isinteger(L, -1))
            sample.values[key] = static_cast<int64_t>(lua_tointeger(L, -1));
        else if (lua_type(L, -1) == LUA_TSTRING) {
            size_t length = 0;
            const char *text = lua_tolstring(L, -1, &length);
            if (length > 128 || std::string(text, length).find('\0') != std::string::npos)
                throw Unavailable("invalid interpreter text");
            sample.text_values[key] = std::string(text, length);
        } else
            throw Unavailable("invalid interpreter value");
        lua_pop(L, 1);
    }
    return sample;
}
} // namespace companion
