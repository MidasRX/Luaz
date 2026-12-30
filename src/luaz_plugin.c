/*
** Luaz Plugin System (`plugin` built-in library)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
**
** Supports:
**   - plugin.define(manifest)       Register a structured .luaz plugin
**   - plugin.load(file_path)        Load & initialize a .luaz plugin file
**   - plugin.reload(id)             Hot-reload a plugin (calls on_unload -> re-exec -> on_load)
**   - plugin.unload(id)             Unload a plugin and clean up its listeners
**   - plugin.list()                 List all loaded plugins (metadata array)
**   - plugin.get(id)                Return plugin manifest/table by id
**   - plugin.on(event, fn, [owner]) Subscribe to a host or custom event
**   - plugin.emit(event, payload)   Dispatch event to all hooks & listeners
**   - plugin.call(id, fn, ...)      Call an exported function on another plugin
**   - plugin.validate(manifest)     Validate manifest fields (AI & CI friendly)
*/

#define LUAZ_BUILD_DLL
#include "luaz.h"

#include <string.h>

static const char *const REG_PLUGINS   = "luaz.plugins.map";
static const char *const REG_LISTENERS = "luaz.plugins.listeners";
static const char *const REG_CUR_FILE  = "luaz.plugins.loading_file";

static void get_registry_table(lua_State *L, const char *key) {
    lua_getfield(L, LUA_REGISTRYINDEX, key);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, key);
    }
}

static int validate_manifest_impl(lua_State *L, int idx, const char **err_out) {
    idx = lua_absindex(L, idx);
    if (!lua_istable(L, idx)) {
        *err_out = "manifest must be a table";
        return 0;
    }

    lua_getfield(L, idx, "id");
    const char *id = lua_tostring(L, -1);
    if (!id || id[0] == '\0') {
        lua_pop(L, 1);
        *err_out = "manifest.id (non-empty string) is required";
        return 0;
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "name");
    const char *name = lua_tostring(L, -1);
    if (!name || name[0] == '\0') {
        lua_pop(L, 1);
        *err_out = "manifest.name (non-empty string) is required";
        return 0;
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "version");
    const char *ver = lua_tostring(L, -1);
    if (!ver || ver[0] == '\0') {
        lua_pop(L, 1);
        *err_out = "manifest.version (SemVer string) is required";
        return 0;
    }
    lua_pop(L, 1);

    *err_out = NULL;
    return 1;
}

static void remove_listeners_for_owner(lua_State *L, const char *owner_id) {
    get_registry_table(L, REG_LISTENERS); /* t */
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        /* key=-2, list=-1 */
        if (lua_istable(L, -1)) {
            lua_Integer len = luaL_len(L, -1);
            lua_Integer w = 1;
            for (lua_Integer r = 1; r <= len; ++r) {
                lua_geti(L, -1, r);
                lua_getfield(L, -1, "owner");
                const char *ow = lua_tostring(L, -1);
                int match = (ow && strcmp(ow, owner_id) == 0);
                lua_pop(L, 1);
                if (!match) {
                    if (w != r) lua_seti(L, -2, w);
                    else lua_pop(L, 1);
                    w++;
                } else {
                    lua_pop(L, 1);
                }
            }
            for (lua_Integer k = w; k <= len; ++k) {
                lua_pushnil(L);
                lua_seti(L, -2, k);
            }
        }
        lua_pop(L, 1); /* pop list */
    }
    lua_pop(L, 1); /* pop REG_LISTENERS */
}

static void register_listener(lua_State *L, const char *event_name, int fn_idx, const char *owner_id) {
    fn_idx = lua_absindex(L, fn_idx);
    get_registry_table(L, REG_LISTENERS);
    lua_getfield(L, -1, event_name);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, event_name);
    }
    lua_Integer n = luaL_len(L, -1);
    lua_newtable(L);
    lua_pushvalue(L, fn_idx);
    lua_setfield(L, -2, "fn");
    if (owner_id) {
        lua_pushstring(L, owner_id);
        lua_setfield(L, -2, "owner");
    }
    lua_seti(L, -2, n + 1);
    lua_pop(L, 2);
}

static int l_plugin_validate(lua_State *L) {
    const char *err = NULL;
    if (validate_manifest_impl(L, 1, &err)) {
        lua_pushboolean(L, 1);
        return 1;
    }
    lua_pushboolean(L, 0);
    lua_pushstring(L, err);
    return 2;
}

static int l_plugin_define(lua_State *L) {
    const char *err = NULL;
    if (!validate_manifest_impl(L, 1, &err)) {
        return luaL_error(L, "plugin.define: %s", err);
    }

    lua_getfield(L, 1, "id");
    const char *id = lua_tostring(L, -1);
    lua_pop(L, 1);

    /* Attach source path if loaded via plugin.load() */
    lua_getfield(L, LUA_REGISTRYINDEX, REG_CUR_FILE);
    if (lua_isstring(L, -1)) {
        lua_setfield(L, 1, "_source");
    } else {
        lua_pop(L, 1);
    }

    /* Clean old hooks if re-defining same plugin id */
    remove_listeners_for_owner(L, id);

    /* Store manifest in registry map */
    get_registry_table(L, REG_PLUGINS);
    lua_pushvalue(L, 1);
    lua_setfield(L, -2, id);
    lua_pop(L, 1);

    /* Auto-wire standard M1das lifecycle hooks if present in manifest */
    static const char *const kStandardHooks[] = {
        "on_client_connect",
        "on_client_disconnect",
        "on_command",
        "on_packet",
        "on_tick",
        NULL
    };
    for (int i = 0; kStandardHooks[i] != NULL; ++i) {
        lua_getfield(L, 1, kStandardHooks[i]);
        if (lua_isfunction(L, -1)) {
            register_listener(L, kStandardHooks[i], -1, id);
        }
        lua_pop(L, 1);
    }

    /* Wire custom hooks table if manifest.hooks = { event_name = fn } */
    lua_getfield(L, 1, "hooks");
    if (lua_istable(L, -1)) {
        lua_pushnil(L);
        while (lua_next(L, -2) != 0) {
            if (lua_isstring(L, -2) && lua_isfunction(L, -1)) {
                register_listener(L, lua_tostring(L, -2), -1, id);
            }
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);

    /* Call on_load(manifest) immediately if provided */
    lua_getfield(L, 1, "on_load");
    if (lua_isfunction(L, -1)) {
        lua_pushvalue(L, 1);
        if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
            return lua_error(L);
        }
    } else {
        lua_pop(L, 1);
    }

    lua_pushvalue(L, 1);
    return 1;
}

static int l_plugin_load(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);

    /* Remember current file so plugin.define() records _source for hot-reload */
    lua_pushstring(L, path);
    lua_setfield(L, LUA_REGISTRYINDEX, REG_CUR_FILE);

    int status = luaL_loadfile(L, path);
    if (status == LUA_OK) {
        status = lua_pcall(L, 0, 1, 0);
    }

    lua_pushnil(L);
    lua_setfield(L, LUA_REGISTRYINDEX, REG_CUR_FILE);

    if (status != LUA_OK) {
        return lua_error(L);
    }
    return 1;
}

static int l_plugin_unload(lua_State *L) {
    const char *id = luaL_checkstring(L, 1);
    get_registry_table(L, REG_PLUGINS);
    lua_getfield(L, -1, id);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 2);
        lua_pushboolean(L, 0);
        return 1;
    }

    lua_getfield(L, -1, "on_unload");
    if (lua_isfunction(L, -1)) {
        lua_pushvalue(L, -2);
        lua_pcall(L, 1, 0, 0);
    } else {
        lua_pop(L, 1);
    }
    lua_pop(L, 1); /* pop manifest */

    remove_listeners_for_owner(L, id);

    lua_pushnil(L);
    lua_setfield(L, -2, id);
    lua_pop(L, 1);

    lua_pushboolean(L, 1);
    return 1;
}

static int l_plugin_reload(lua_State *L) {
    const char *id = luaL_checkstring(L, 1);
    get_registry_table(L, REG_PLUGINS);
    lua_getfield(L, -1, id);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 2);
        return luaL_error(L, "plugin.reload: unknown plugin '%s'", id);
    }
    lua_getfield(L, -1, "_source");
    const char *src = lua_tostring(L, -1);
    if (!src || !src[0]) {
        lua_pop(L, 3);
        return luaL_error(L, "plugin.reload: plugin '%s' has no source path", id);
    }
    lua_pushstring(L, src); /* copy path safely onto stack */
    lua_remove(L, -2); /* remove old _source */
    lua_remove(L, -2); /* remove manifest */
    lua_remove(L, -2); /* remove map */

    /* Unload first */
    lua_pushcfunction(L, l_plugin_unload);
    lua_pushstring(L, id);
    lua_call(L, 1, 0);

    /* Reload file */
    lua_pushcfunction(L, l_plugin_load);
    lua_pushvalue(L, -2);
    lua_call(L, 1, 1);
    return 1;
}

static int l_plugin_get(lua_State *L) {
    const char *id = luaL_checkstring(L, 1);
    get_registry_table(L, REG_PLUGINS);
    lua_getfield(L, -1, id);
    lua_remove(L, -2);
    return 1;
}

static int l_plugin_list(lua_State *L) {
    lua_newtable(L);
    lua_Integer idx = 1;
    get_registry_table(L, REG_PLUGINS);
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (lua_istable(L, -1)) {
            lua_newtable(L);
            static const char *const fields[] = { "id", "name", "version", "author", "description", "_source", "settings", NULL };
            for (int i = 0; fields[i]; ++i) {
                lua_getfield(L, -2, fields[i]);
                lua_setfield(L, -2, fields[i]);
            }
            lua_seti(L, -5, idx++);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return 1;
}

static int l_plugin_on(lua_State *L) {
    const char *ev = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const char *owner = luaL_optstring(L, 3, NULL);
    register_listener(L, ev, 2, owner);
    return 0;
}

static int l_plugin_emit(lua_State *L) {
    const char *ev = luaL_checkstring(L, 1);
    int nargs = lua_gettop(L) - 1;
    int fired = 0;

    get_registry_table(L, REG_LISTENERS);
    lua_getfield(L, -1, ev);
    if (lua_istable(L, -1)) {
        lua_Integer len = luaL_len(L, -1);
        for (lua_Integer i = 1; i <= len; ++i) {
            lua_geti(L, -1, i);
            lua_getfield(L, -1, "fn");
            if (lua_isfunction(L, -1)) {
                for (int a = 0; a < nargs; ++a) {
                    lua_pushvalue(L, 2 + a);
                }
                if (lua_pcall(L, nargs, 0, 0) != LUA_OK) {
                    const char *err = lua_tostring(L, -1);
                    lua_pop(L, 1);
                    return luaL_error(L, "plugin.emit('%s') listener error: %s", ev, err ? err : "unknown");
                }
                fired++;
            } else {
                lua_pop(L, 1);
            }
            lua_pop(L, 1); /* pop entry */
        }
    }
    lua_pop(L, 2);
    lua_pushinteger(L, fired);
    return 1;
}

static int l_plugin_call(lua_State *L) {
    const char *id = luaL_checkstring(L, 1);
    const char *fn_name = luaL_checkstring(L, 2);
    int nargs = lua_gettop(L) - 2;

    get_registry_table(L, REG_PLUGINS);
    lua_getfield(L, -1, id);
    if (!lua_istable(L, -1)) {
        return luaL_error(L, "plugin.call: plugin '%s' not loaded", id);
    }

    lua_getfield(L, -1, "exports");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, fn_name);
        lua_remove(L, -2);
    } else {
        lua_pop(L, 1);
        lua_getfield(L, -1, fn_name);
    }

    if (!lua_isfunction(L, -1)) {
        return luaL_error(L, "plugin.call: '%s.%s' is not a function", id, fn_name);
    }

    for (int i = 0; i < nargs; ++i) {
        lua_pushvalue(L, 3 + i);
    }
    lua_call(L, nargs, LUA_MULTRET);
    return lua_gettop(L) - (nargs + 2 + 2); /* subtract args + REG_PLUGINS + manifest */
}

static const luaL_Reg plugin_funcs[] = {
    { "define",   l_plugin_define   },
    { "load",     l_plugin_load     },
    { "reload",   l_plugin_reload   },
    { "unload",   l_plugin_unload   },
    { "get",      l_plugin_get      },
    { "list",     l_plugin_list     },
    { "on",       l_plugin_on       },
    { "emit",     l_plugin_emit     },
    { "call",     l_plugin_call     },
    { "validate", l_plugin_validate },
    { NULL, NULL }
};

LUAZ_API int luaopen_luaz_plugin(lua_State *L) {
    luaL_newlib(L, plugin_funcs);
    return 1;
}
