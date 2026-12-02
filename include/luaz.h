/*
** Luaz Public Embedding API (powered by Lua 5.5.1)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
**
** Embed inside any Zerdium C/C++ host application.
*/

#ifndef LUAZ_H
#define LUAZ_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#define LUAZ_VERSION_MAJOR  1
#define LUAZ_VERSION_MINOR  0
#define LUAZ_VERSION_PATCH  0
#define LUAZ_VERSION_STRING "Luaz 1.0.0 (Lua 5.5.1)"
#define LUAZ_EXTENSION      ".luaz"

#if defined(_WIN32) && defined(LUAZ_BUILD_DLL)
  #define LUAZ_API __declspec(dllexport)
#elif defined(_WIN32) && defined(LUAZ_USE_DLL)
  #define LUAZ_API __declspec(dllimport)
#else
  #define LUAZ_API extern
#endif

/* Sandbox / capability flags passed to luaz_openlibs_ex */
#define LUAZ_CAP_ALL          0xFFFFFFFFu
#define LUAZ_CAP_PLUGIN       (1u << 0)
#define LUAZ_CAP_DLL          (1u << 1)
#define LUAZ_CAP_M1DAS        (1u << 2)
#define LUAZ_CAP_JSON         (1u << 3)
#define LUAZ_CAP_CRYPTO       (1u << 4)
#define LUAZ_CAP_FS           (1u << 5)
#define LUAZ_CAP_THEME        (1u << 6)

/*
** Host callback table supplied by a Zerdium C/C++ host application
** so `.luaz` plugins can interact directly with live sessions.
*/
typedef struct LuazHostClientInfo {
    uint64_t    id;
    const char *ip;
    const char *hostname;
    const char *user;
    const char *os_name;
    const char *group;
    int         is_lite;
} LuazHostClientInfo;

typedef struct LuazHostApi {
    void *userdata;

    /* Called when a plugin calls m1das.log(level, msg) */
    void (*on_log)(void *ud, const char *level, const char *msg);

    /* Called when a plugin queries m1das.clients() -> return count written */
    size_t (*list_clients)(void *ud, LuazHostClientInfo *out_buf, size_t max_count);

    /* Called when a plugin calls m1das.send_packet(client_id, event_id, bytes, len) */
    int (*send_packet)(void *ud, uint64_t client_id, uint32_t event_id,
                       const uint8_t *data, size_t len);

    /* Called when a plugin executes a command on a consented client */
    int (*exec_client_cmd)(void *ud, uint64_t client_id, const char *cmd,
                           char *out_buf, size_t out_cap);
} LuazHostApi;

/* State lifecycle */
LUAZ_API lua_State *luaz_newstate(void);
LUAZ_API void       luaz_close(lua_State *L);
LUAZ_API void       luaz_openlibs(lua_State *L);
LUAZ_API void       luaz_openlibs_ex(lua_State *L, uint32_t caps);

/* Host integration */
LUAZ_API void       luaz_set_host_api(lua_State *L, const LuazHostApi *api);
LUAZ_API const LuazHostApi *luaz_get_host_api(lua_State *L);

/* Script & plugin helpers */
LUAZ_API int        luaz_dofile(lua_State *L, const char *path);
LUAZ_API int        luaz_dostring(lua_State *L, const char *code, const char *chunk_name);
LUAZ_API int        luaz_check_syntax(lua_State *L, const char *path, char *err_buf, size_t err_cap);
LUAZ_API int        luaz_load_plugin_file(lua_State *L, const char *path);
LUAZ_API int        luaz_load_plugins_dir(lua_State *L, const char *dir_path);

/* Custom compiled plugin package format (.lzpkg / LZPK v1) */
LUAZ_API int        luaz_pack_plugin(const char *luaz_path, const char *out_lzpkg_path,
                                     const char *opt_dll_path, char *err_buf, size_t err_cap);
LUAZ_API int        luaz_inspect_package(const char *lzpkg_path, char *manifest_out, size_t manifest_cap,
                                         char *err_buf, size_t err_cap);
LUAZ_API int        luaz_load_package(lua_State *L, const char *lzpkg_path);
LUAZ_API int        luaz_load_package_bytes(lua_State *L, const uint8_t *raw, size_t fsz, const char *chunk_name);

/* Dispatch host events into all loaded `.luaz` plugins */
LUAZ_API int        luaz_emit_event(lua_State *L, const char *event_name, const char *json_payload);
LUAZ_API int        luaz_dispatch_command(lua_State *L, const char *cmd_name,
                                          const char *json_args, char *out_buf, size_t out_cap);

/* Package (.lzpkg) & Theme (.ztheme) APIs */
LUAZ_API int        luaz_pack_plugin(const char *luaz_path, const char *out_lzpkg_path,
                                     const char *opt_dll_path, char *err_buf, size_t err_cap);
LUAZ_API int        luaz_inspect_package(const char *lzpkg_path, char *manifest_out, size_t manifest_cap,
                                         char *err_buf, size_t err_cap);
LUAZ_API int        luaz_load_package(lua_State *L, const char *lzpkg_path);
LUAZ_API int        luaz_load_package_bytes(lua_State *L, const uint8_t *raw, size_t len, const char *chunk_name);

/* Introspection (ideal for AI agents & tooling) */
LUAZ_API const char *luaz_version(void);
LUAZ_API const char *luaz_api_metadata_json(void);

/* Individual module openers (usable with luaL_requiref) */
LUAZ_API int luaopen_luaz_plugin(lua_State *L);
LUAZ_API int luaopen_luaz_dll(lua_State *L);
LUAZ_API int luaopen_luaz_m1das(lua_State *L);
LUAZ_API int luaopen_luaz_json(lua_State *L);
LUAZ_API int luaopen_luaz_crypto(lua_State *L);
LUAZ_API int luaopen_luaz_fs(lua_State *L);
LUAZ_API int luaopen_luaz_theme(lua_State *L);
LUAZ_API int luaopen_luaz_theme(lua_State *L);

#ifdef __cplusplus
}
#endif

#endif /* LUAZ_H */
