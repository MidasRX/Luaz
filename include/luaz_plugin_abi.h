/*
** Luaz Native Plugin DLL ABI (v1)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
**
** Include this header in any C/C++ DLL built as a Luaz native plugin.
** Load from `.luaz` scripts with:
**     local mod = dll.load_plugin("my_plugin.dll")
*/

#ifndef LUAZ_PLUGIN_ABI_H
#define LUAZ_PLUGIN_ABI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "lua.h"
#include "lauxlib.h"

#define LUAZ_PLUGIN_ABI_VERSION 1u

#if defined(_WIN32)
  #define LUAZ_PLUGIN_EXPORT __declspec(dllexport)
#else
  #define LUAZ_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

typedef struct LuazPluginInfo {
    uint32_t    abi_version;   /* MUST be LUAZ_PLUGIN_ABI_VERSION */
    const char *id;            /* Unique reverse-domain or slug id, e.g. "zerdium.sysmon" */
    const char *name;          /* Human-readable display name */
    const char *version;       /* SemVer string, e.g. "1.0.0" */
    const char *author;        /* Author or organization */
    const char *description;   /* Short summary for AI/host discovery */
} LuazPluginInfo;

/*
** Optional metadata export:
**   LUAZ_PLUGIN_EXPORT const LuazPluginInfo* luaz_plugin_info(void);
**
** Required entrypoint export (must push 1 table onto the Lua stack and return 1):
**   LUAZ_PLUGIN_EXPORT int luaz_plugin_open(lua_State *L);
**
** Optional cleanup export called before FreeLibrary:
**   LUAZ_PLUGIN_EXPORT void luaz_plugin_close(lua_State *L);
*/
typedef const LuazPluginInfo *(*luaz_plugin_info_fn)(void);
typedef int (*luaz_plugin_open_fn)(lua_State *L);
typedef void (*luaz_plugin_close_fn)(lua_State *L);

#ifdef __cplusplus
}
#endif

#endif /* LUAZ_PLUGIN_ABI_H */
