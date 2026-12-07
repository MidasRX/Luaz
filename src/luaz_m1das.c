/*
** Luaz M1das Remote Access Bridge (`m1das` built-in library)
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

static const char *const REG_CMDS = "luaz.m1das.commands";

static void get_cmds_table(lua_State *L) {
    lua_getfield(L, LUA_REGISTRYINDEX, REG_CMDS);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, REG_CMDS);
    }
}

static int l_m1das_log(lua_State *L) {
    const char *level = luaL_checkstring(L, 1);
    const char *msg   = luaL_checkstring(L, 2);
    const LuazHostApi *api = luaz_get_host_api(L);
    if (api && api->on_log) {
        api->on_log(api->userdata, level, msg);
    } else {
        fprintf(stderr, "[m1das:%s] %s\n", level, msg);
    }
    return 0;
}

static int l_m1das_clients(lua_State *L) {
    lua_newtable(L);
    const LuazHostApi *api = luaz_get_host_api(L);
    if (!api || !api->list_clients) {
        return 1;
    }

    LuazHostClientInfo buf[256];
    memset(buf, 0, sizeof(buf));
    size_t n = api->list_clients(api->userdata, buf, 256);
    if (n > 256) n = 256;

    for (size_t i = 0; i < n; ++i) {
        lua_newtable(L);
        lua_pushinteger(L, (lua_Integer)buf[i].id);                       lua_setfield(L, -2, "id");
        lua_pushstring(L, buf[i].ip       ? buf[i].ip       : "");        lua_setfield(L, -2, "ip");
        lua_pushstring(L, buf[i].hostname ? buf[i].hostname : "");        lua_setfield(L, -2, "hostname");
        lua_pushstring(L, buf[i].user     ? buf[i].user     : "");        lua_setfield(L, -2, "user");
        lua_pushstring(L, buf[i].os_name  ? buf[i].os_name  : "");        lua_setfield(L, -2, "os_name");
        lua_pushstring(L, buf[i].group    ? buf[i].group    : "");        lua_setfield(L, -2, "group");
        lua_pushboolean(L, buf[i].is_lite ? 1 : 0);                       lua_setfield(L, -2, "is_lite");
        lua_seti(L, -2, (lua_Integer)(i + 1));
    }
    return 1;
}

static int l_m1das_send_packet(lua_State *L) {
    uint64_t client_id = (uint64_t)luaL_checkinteger(L, 1);
    uint32_t event_id  = (uint32_t)luaL_checkinteger(L, 2);
    size_t len = 0;
    const char *bytes  = luaL_optlstring(L, 3, "", &len);

    const LuazHostApi *api = luaz_get_host_api(L);
    if (!api || !api->send_packet) {
        lua_pushboolean(L, 0);
        lua_pushstring(L, "no host session attached (standalone CLI mode)");
        return 2;
    }
    int rc = api->send_packet(api->userdata, client_id, event_id, (const uint8_t *)bytes, len);
    lua_pushboolean(L, rc == 0 ? 1 : 0);
    return 1;
}

static int l_m1das_exec(lua_State *L) {
    uint64_t client_id = (uint64_t)luaL_checkinteger(L, 1);
    const char *cmd    = luaL_checkstring(L, 2);

    const LuazHostApi *api = luaz_get_host_api(L);
    if (!api || !api->exec_client_cmd) {
        lua_pushnil(L);
        lua_pushstring(L, "no host session attached (standalone CLI mode)");
        return 2;
    }
    char *out = (char *)calloc(1, 65536);
    if (!out) return luaL_error(L, "out of memory");
    int rc = api->exec_client_cmd(api->userdata, client_id, cmd, out, 65536);
    lua_pushboolean(L, rc == 0 ? 1 : 0);
    lua_pushstring(L, out);
    free(out);
    return 2;
}

static int l_m1das_register_command(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);

    get_cmds_table(L);
    lua_newtable(L);
    lua_pushstring(L, name); lua_setfield(L, -2, "name");
    lua_pushvalue(L, 2);     lua_setfield(L, -2, "handler");

    if (lua_istable(L, 3)) {
        lua_getfield(L, 3, "label");
        if (!lua_isstring(L, -1)) { lua_pop(L, 1); lua_pushstring(L, name); }
        lua_setfield(L, -2, "label");

        lua_getfield(L, 3, "category");
        if (!lua_isstring(L, -1)) { lua_pop(L, 1); lua_pushstring(L, "General"); }
        lua_setfield(L, -2, "category");

        lua_getfield(L, 3, "description");
        if (!lua_isstring(L, -1)) { lua_pop(L, 1); lua_pushstring(L, ""); }
        lua_setfield(L, -2, "description");

        lua_getfield(L, 3, "target");
        if (!lua_isstring(L, -1)) { lua_pop(L, 1); lua_pushstring(L, "client"); }
        lua_setfield(L, -2, "target");

        lua_getfield(L, 3, "options");
        if (lua_istable(L, -1)) {
            lua_setfield(L, -2, "options");
        } else {
            lua_pop(L, 1);
            lua_newtable(L);
            lua_setfield(L, -2, "options");
        }

        static const char *const ui_fields[] = {
            "ui", "cols", "columns", "w", "width", "h", "height", "label_w", "label_width", NULL
        };
        for (int uf = 0; ui_fields[uf]; ++uf) {
            lua_getfield(L, 3, ui_fields[uf]);
            if (!lua_isnil(L, -1)) {
                lua_setfield(L, -2, ui_fields[uf]);
            } else {
                lua_pop(L, 1);
            }
        }
    } else {
        const char *desc = luaL_optstring(L, 3, "");
        lua_pushstring(L, name);      lua_setfield(L, -2, "label");
        lua_pushstring(L, "General"); lua_setfield(L, -2, "category");
        lua_pushstring(L, desc);      lua_setfield(L, -2, "description");
        lua_pushstring(L, "client");  lua_setfield(L, -2, "target");
        lua_newtable(L);              lua_setfield(L, -2, "options");
    }

    lua_setfield(L, -2, name);
    lua_pop(L, 1);
    return 0;
}

static int l_m1das_list_commands(lua_State *L) {
    lua_newtable(L);
    lua_Integer i = 1;
    get_cmds_table(L);
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (lua_istable(L, -1)) {
            lua_newtable(L);
            static const char *const fields[] = {
                "name", "label", "category", "description", "target", "options",
                "ui", "cols", "columns", "w", "width", "h", "height", "label_w", "label_width", NULL
            };
            for (int f = 0; fields[f]; ++f) {
                lua_getfield(L, -2, fields[f]);
                if (!lua_isnil(L, -1)) {
                    lua_setfield(L, -2, fields[f]);
                } else {
                    lua_pop(L, 1);
                }
            }
            lua_seti(L, -5, i++);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return 1;
}

static int l_m1das_dispatch_command(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    get_cmds_table(L);
    lua_getfield(L, -1, name);
    if (!lua_istable(L, -1)) {
        return luaL_error(L, "m1das.dispatch_command: unknown command '%s'", name);
    }
    lua_getfield(L, -1, "handler");
    if (!lua_isfunction(L, -1)) {
        return luaL_error(L, "m1das.dispatch_command: invalid handler for '%s'", name);
    }
    if (lua_gettop(L) >= 2) lua_pushvalue(L, 2);
    else lua_newtable(L);
    lua_call(L, 1, 1);
    return 1;
}

static int l_m1das_host_info(lua_State *L) {
    lua_newtable(L);
    lua_pushstring(L, LUAZ_VERSION_STRING); lua_setfield(L, -2, "runtime");
    lua_pushstring(L, "x64");               lua_setfield(L, -2, "arch");
#if defined(_WIN32)
    lua_pushstring(L, "windows");           lua_setfield(L, -2, "os");
    char host[256] = { 0 };
    DWORD sz = sizeof(host);
    GetComputerNameA(host, &sz);
    lua_pushstring(L, host);                lua_setfield(L, -2, "hostname");

    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);
    lua_pushinteger(L, (lua_Integer)si.dwNumberOfProcessors); lua_setfield(L, -2, "cores");
    lua_pushinteger(L, (lua_Integer)GetCurrentProcessId());   lua_setfield(L, -2, "pid");
#else
    lua_pushstring(L, "posix");             lua_setfield(L, -2, "os");
#endif
    const LuazHostApi *api = luaz_get_host_api(L);
    lua_pushboolean(L, api != NULL);        lua_setfield(L, -2, "host_attached");
    return 1;
}

static const luaL_Reg m1das_funcs[] = {
    { "log",              l_m1das_log              },
    { "clients",          l_m1das_clients          },
    { "send_packet",      l_m1das_send_packet      },
    { "exec",             l_m1das_exec             },
    { "register_command", l_m1das_register_command },
    { "list_commands",    l_m1das_list_commands    },
    { "dispatch_command", l_m1das_dispatch_command },
    { "host_info",        l_m1das_host_info        },
    { NULL, NULL }
};

LUAZ_API int luaopen_luaz_m1das(lua_State *L) {
    luaL_newlib(L, m1das_funcs);
    lua_pushstring(L, LUAZ_VERSION_STRING);
    lua_setfield(L, -2, "version");
    return 1;
}
