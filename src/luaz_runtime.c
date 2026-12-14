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

static int sandbox_getenv_stub(lua_State *L) {
    (void)L;
    lua_pushnil(L);
    return 1;
}

static int sandbox_blocked_api(lua_State *L) {
    const char *name = lua_tostring(L, lua_upvalueindex(1));
    return luaL_error(L, "sandbox: '%s' is disabled in server sandbox", name ? name : "api");
}

static int sandbox_safe_load(lua_State *L) {
    /* Allow text-only Lua chunks; reject binary bytecode ('b' mode or 0x1B header) */
    size_t len = 0;
    const char *chunk = luaL_checklstring(L, 1, &len);
    const char *chunkname = luaL_optstring(L, 2, "=(load)");
    const char *mode = luaL_optstring(L, 3, "t");
    if (strchr(mode, 'b') != NULL || (len > 0 && (unsigned char)chunk[0] == 0x1Bu)) {
        lua_pushnil(L);
        lua_pushstring(L, "sandbox: binary bytecode loading is disabled");
        return 2;
    }
    int env = (!lua_isnone(L, 4));
    int status = luaL_loadbufferx(L, chunk, len, chunkname, "t");
    if (status != LUA_OK) {
        lua_pushnil(L);
        lua_insert(L, -2);
        return 2;
    }
    if (env) {
        lua_pushvalue(L, 4);
        if (!lua_setupvalue(L, -2, 1)) {
            lua_pop(L, 1);
        }
    }
    return 1;
}

static void sandbox_instruction_hook(lua_State *L, lua_Debug *ar) {
    (void)ar;
    luaL_error(L, "sandbox: instruction limit exceeded");
}

LUAZ_API void luaz_apply_sandbox(lua_State *L, uint32_t max_instructions) {
    if (!L) return;

    /* 1. Replace `os` with a strict read-only time-only table (no execute/exit/remove/rename/getenv) */
    lua_getglobal(L, "os");
    if (lua_istable(L, -1)) {
        lua_newtable(L);
        static const char *const kSafeOs[] = { "clock", "date", "difftime", "time", NULL };
        for (int i = 0; kSafeOs[i]; ++i) {
            lua_getfield(L, -2, kSafeOs[i]);
            if (!lua_isnil(L, -1)) {
                lua_setfield(L, -2, kSafeOs[i]);
            } else {
                lua_pop(L, 1);
            }
        }
        lua_pushcfunction(L, sandbox_getenv_stub);
        lua_setfield(L, -2, "getenv");
        lua_setglobal(L, "os");
    }
    lua_pop(L, 1);

    /* 2. Remove dangerous standard & native globals completely */
    static const char *const kDropGlobals[] = {
        "io", "debug", "package", "dll", "fs",
        "dofile", "loadfile", "require",
        "crypt_nt", "net", "webproxy_native", "face3d_native",
        NULL
    };
    for (int i = 0; kDropGlobals[i]; ++i) {
        lua_pushnil(L);
        lua_setglobal(L, kDropGlobals[i]);
    }

    /* 3. Purge restricted libraries from registry._LOADED so nothing can re-acquire them */
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
    if (lua_istable(L, -1)) {
        static const char *const kDropLoaded[] = {
            "io", "os", "debug", "package", "dll", "fs",
            "crypt_nt", "net", "webproxy_native", "face3d_native",
            NULL
        };
        for (int i = 0; kDropLoaded[i]; ++i) {
            lua_pushnil(L);
            lua_setfield(L, -2, kDropLoaded[i]);
        }
    }
    lua_pop(L, 1);

    /* 4. Strip file-loading / file-writing sub-functions from `plugin` and `theme` */
    lua_getglobal(L, "plugin");
    if (lua_istable(L, -1)) {
        lua_pushstring(L, "plugin.load");
        lua_pushcclosure(L, sandbox_blocked_api, 1);
        lua_setfield(L, -2, "load");

        lua_pushstring(L, "plugin.reload");
        lua_pushcclosure(L, sandbox_blocked_api, 1);
        lua_setfield(L, -2, "reload");
    }
    lua_pop(L, 1);

    lua_getglobal(L, "theme");
    if (lua_istable(L, -1)) {
        lua_pushstring(L, "theme.load");
        lua_pushcclosure(L, sandbox_blocked_api, 1);
        lua_setfield(L, -2, "load");

        lua_pushstring(L, "theme.pack");
        lua_pushcclosure(L, sandbox_blocked_api, 1);
        lua_setfield(L, -2, "pack");
    }
    lua_pop(L, 1);

    /* 5. Replace `load` with text-only loader (forbids crafted binary Lua VM bytecode) */
    lua_pushcfunction(L, sandbox_safe_load);
    lua_setglobal(L, "load");

    /* 6. Install instruction-count watchdog to prevent infinite-loop DoS */
    if (max_instructions > 0) {
        int count = (max_instructions > 0x7FFFFFFFu) ? 0x7FFFFFFF : (int)max_instructions;
        lua_sethook(L, sandbox_instruction_hook, LUA_MASKCOUNT, count);
    }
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
