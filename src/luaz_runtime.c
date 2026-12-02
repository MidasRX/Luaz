/*
** Luaz Core Runtime (powered by Lua 5.5.1)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
*/

#define LUAZ_BUILD_DLL
#include "luaz.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#endif

static const char *const LUAZ_HOST_API_REGKEY = "luaz.host_api";

static void luaz_configure_paths(lua_State *L) {
    lua_getglobal(L, "package");
    if (lua_istable(L, -1)) {
#if defined(_WIN32)
        const char *luaz_path =
            ".\\?.luaz;.\\?\\init.luaz;"
            ".\\plugins\\?.luaz;.\\plugins\\?\\init.luaz;"
            "!\\plugins\\?.luaz;!\\plugins\\?\\init.luaz;"
            "!\\luaz\\?.luaz;!\\luaz\\?\\init.luaz;"
            "!\\?.luaz;!\\?\\init.luaz;"
            ".\\?.lua;.\\?\\init.lua";
        const char *luaz_cpath =
            ".\\?.dll;.\\plugins\\?.dll;"
            "!\\plugins\\?.dll;!\\?.dll";
#else
        const char *luaz_path =
            "./?.luaz;./?/init.luaz;"
            "./plugins/?.luaz;./plugins/?/init.luaz;"
            "./?.lua;./?/init.lua";
        const char *luaz_cpath = "./?.so;./plugins/?.so";
#endif
        lua_pushstring(L, luaz_path);
        lua_setfield(L, -2, "path");
        lua_pushstring(L, luaz_cpath);
        lua_setfield(L, -2, "cpath");
    }
    lua_pop(L, 1);
}

LUAZ_API lua_State *luaz_newstate(void) {
    return luaL_newstate();
}

LUAZ_API void luaz_close(lua_State *L) {
    if (L) lua_close(L);
}

LUAZ_API void luaz_openlibs_ex(lua_State *L, uint32_t caps) {
    luaL_openlibs(L);
    luaz_configure_paths(L);

    lua_pushstring(L, LUAZ_VERSION_STRING);
    lua_setglobal(L, "_LUAZ_VERSION");

    lua_pushstring(L, LUAZ_EXTENSION);
    lua_setglobal(L, "_LUAZ_EXTENSION");

    if (caps & LUAZ_CAP_JSON) {
        luaL_requiref(L, "json", luaopen_luaz_json, 1);
        lua_pop(L, 1);
    }
    if (caps & LUAZ_CAP_CRYPTO) {
        luaL_requiref(L, "crypto", luaopen_luaz_crypto, 1);
        lua_pop(L, 1);
    }
    if (caps & LUAZ_CAP_FS) {
        luaL_requiref(L, "fs", luaopen_luaz_fs, 1);
        lua_pop(L, 1);
    }
    if (caps & LUAZ_CAP_THEME) {
        luaL_requiref(L, "theme", luaopen_luaz_theme, 1);
        lua_pop(L, 1);
    }
    if (caps & LUAZ_CAP_DLL) {
        luaL_requiref(L, "dll", luaopen_luaz_dll, 1);
        lua_pop(L, 1);
    }
    if (caps & LUAZ_CAP_PLUGIN) {
        luaL_requiref(L, "plugin", luaopen_luaz_plugin, 1);
        lua_pop(L, 1);
    }
    if (caps & LUAZ_CAP_M1DAS) {
        luaL_requiref(L, "m1das", luaopen_luaz_m1das, 1);
        lua_pop(L, 1);
    }
    if (caps & LUAZ_CAP_THEME) {
        luaL_requiref(L, "theme", luaopen_luaz_theme, 1);
        lua_pop(L, 1);
    }
}

LUAZ_API void luaz_openlibs(lua_State *L) {
    luaz_openlibs_ex(L, LUAZ_CAP_ALL);
}

LUAZ_API void luaz_set_host_api(lua_State *L, const LuazHostApi *api) {
    if (!api) {
        lua_pushnil(L);
        lua_setfield(L, LUA_REGISTRYINDEX, LUAZ_HOST_API_REGKEY);
        return;
    }
    LuazHostApi *copy = (LuazHostApi *)lua_newuserdatauv(L, sizeof(LuazHostApi), 0);
    memcpy(copy, api, sizeof(LuazHostApi));
    lua_setfield(L, LUA_REGISTRYINDEX, LUAZ_HOST_API_REGKEY);
}

LUAZ_API const LuazHostApi *luaz_get_host_api(lua_State *L) {
    lua_getfield(L, LUA_REGISTRYINDEX, LUAZ_HOST_API_REGKEY);
    const LuazHostApi *api = (const LuazHostApi *)lua_touserdata(L, -1);
    lua_pop(L, 1);
    return api;
}

LUAZ_API int luaz_dofile(lua_State *L, const char *path) {
    return luaL_dofile(L, path);
}

LUAZ_API int luaz_dostring(lua_State *L, const char *code, const char *chunk_name) {
    int status = luaL_loadbuffer(L, code, strlen(code), chunk_name ? chunk_name : "luaz");
    if (status != LUA_OK) return status;
    return lua_pcall(L, 0, LUA_MULTRET, 0);
}

LUAZ_API int luaz_check_syntax(lua_State *L, const char *path, char *err_buf, size_t err_cap) {
    int status = luaL_loadfile(L, path);
    if (status != LUA_OK) {
        if (err_buf && err_cap > 0) {
            const char *msg = lua_tostring(L, -1);
            snprintf(err_buf, err_cap, "%s", msg ? msg : "syntax error");
        }
        lua_pop(L, 1);
        return status;
    }
    lua_pop(L, 1); /* discard compiled chunk */
    if (err_buf && err_cap > 0) err_buf[0] = '\0';
    return LUA_OK;
}

LUAZ_API int luaz_load_plugin_file(lua_State *L, const char *path) {
    lua_getglobal(L, "plugin");
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        return LUA_ERRRUN;
    }
    lua_getfield(L, -1, "load");
    lua_remove(L, -2);
    lua_pushstring(L, path);
    if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
        return LUA_ERRRUN;
    }
    lua_pop(L, 1);
    return LUA_OK;
}

LUAZ_API int luaz_load_plugins_dir(lua_State *L, const char *dir_path) {
#if defined(_WIN32)
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof(pattern), "%s\\*.luaz", dir_path);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int loaded = 0;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            char full[MAX_PATH];
            snprintf(full, sizeof(full), "%s\\%s", dir_path, fd.cFileName);
            if (luaz_load_plugin_file(L, full) == LUA_OK) {
                loaded++;
            } else {
                lua_pop(L, 1);
            }
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return loaded;
#else
    (void)L; (void)dir_path;
    return 0;
#endif
}

LUAZ_API int luaz_emit_event(lua_State *L, const char *event_name, const char *json_payload) {
    lua_getglobal(L, "plugin");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return LUA_ERRRUN; }
    lua_getfield(L, -1, "emit");
    lua_remove(L, -2);
    lua_pushstring(L, event_name);

    if (json_payload && json_payload[0]) {
        lua_getglobal(L, "json");
        lua_getfield(L, -1, "decode");
        lua_remove(L, -2);
        lua_pushstring(L, json_payload);
        if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
            lua_pop(L, 1);
            lua_pushstring(L, json_payload);
        }
    } else {
        lua_newtable(L);
    }

    if (lua_pcall(L, 2, 0, 0) != LUA_OK) {
        return LUA_ERRRUN;
    }
    return LUA_OK;
}

LUAZ_API int luaz_dispatch_command(lua_State *L, const char *cmd_name,
                                   const char *json_args, char *out_buf, size_t out_cap) {
    lua_getglobal(L, "m1das");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return LUA_ERRRUN; }
    lua_getfield(L, -1, "dispatch_command");
    lua_remove(L, -2);
    lua_pushstring(L, cmd_name);

    if (json_args && json_args[0]) {
        lua_getglobal(L, "json");
        lua_getfield(L, -1, "decode");
        lua_remove(L, -2);
        lua_pushstring(L, json_args);
        if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
            lua_pop(L, 1);
            lua_pushstring(L, json_args);
        }
    } else {
        lua_newtable(L);
    }

    if (lua_pcall(L, 2, 1, 0) != LUA_OK) {
        if (out_buf && out_cap > 0) {
            const char *err = lua_tostring(L, -1);
            snprintf(out_buf, out_cap, "%s", err ? err : "command error");
        }
        lua_pop(L, 1);
        return LUA_ERRRUN;
    }

    if (out_buf && out_cap > 0) {
        if (lua_istable(L, -1)) {
            lua_getglobal(L, "json");
            lua_getfield(L, -1, "encode");
            lua_remove(L, -2);
            lua_pushvalue(L, -2);
            if (lua_pcall(L, 1, 1, 0) == LUA_OK) {
                const char *s = lua_tostring(L, -1);
                snprintf(out_buf, out_cap, "%s", s ? s : "{}");
                lua_pop(L, 1);
            } else {
                lua_pop(L, 1);
                snprintf(out_buf, out_cap, "{}");
            }
        } else if (lua_isnil(L, -1)) {
            out_buf[0] = '\0';
        } else {
            const char *s = luaL_tolstring(L, -1, NULL);
            snprintf(out_buf, out_cap, "%s", s ? s : "");
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    return LUA_OK;
}

LUAZ_API const char *luaz_version(void) {
    return LUAZ_VERSION_STRING;
}
