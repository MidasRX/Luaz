/*
** Sample Native C++ Plugin DLL for Luaz (ABI v1 + Raw C FFI Exports)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
**
** Demonstrates both integration paths in a single DLL:
**   1. Native Luaz Plugin API:   local mod = dll.load_plugin("bin/sample_native_plugin.dll")
**   2. Direct C/FFI DLL binding: local lib = dll.load("bin/sample_native_plugin.dll")
**                                local add = lib:bind("luaz_c_add", "i32(i32, i32)")
*/

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef LUA_BUILD_AS_DLL
#define LUA_BUILD_AS_DLL
#endif
#include "luaz_plugin_abi.h"

/* ---------- Path 1: Native Luaz Plugin ABI (zero-overhead Lua C API) ---------- */

static const LuazPluginInfo g_info = {
    LUAZ_PLUGIN_ABI_VERSION,
    "zerdium.sample_native",
    "Zerdium Sample Native DLL Plugin",
    "1.0.0",
    "MidasRX / Zerdium LLC",
    "Reference native C++ DLL plugin showing luaz_plugin_open and C FFI exports"
};

static int l_native_fast_xor(lua_State *L) {
    size_t len = 0;
    const char *src = luaL_checklstring(L, 1, &len);
    uint8_t key = (uint8_t)luaL_checkinteger(L, 2);
    luaL_Buffer B;
    char *dst = luaL_buffinitsize(L, &B, len);
    for (size_t i = 0; i < len; ++i) {
        dst[i] = (char)(((uint8_t)src[i]) ^ key);
    }
    luaL_pushresultsize(&B, len);
    return 1;
}

static int l_native_system_metrics(lua_State *L) {
    MEMORYSTATUSEX ms = { sizeof(ms) };
    GlobalMemoryStatusEx(&ms);
    SYSTEM_INFO si = {};
    GetNativeSystemInfo(&si);

    lua_newtable(L);
    lua_pushinteger(L, (lua_Integer)si.dwNumberOfProcessors);
    lua_setfield(L, -2, "logical_cores");
    lua_pushinteger(L, (lua_Integer)(ms.ullTotalPhys / (1024ull * 1024ull)));
    lua_setfield(L, -2, "ram_total_mb");
    lua_pushinteger(L, (lua_Integer)(ms.ullAvailPhys / (1024ull * 1024ull)));
    lua_setfield(L, -2, "ram_avail_mb");
    lua_pushinteger(L, (lua_Integer)GetTickCount64());
    lua_setfield(L, -2, "uptime_ms");
    return 1;
}

static int l_native_multiply_sum(lua_State *L) {
    lua_Number a = luaL_checknumber(L, 1);
    lua_Number b = luaL_checknumber(L, 2);
    lua_Number c = luaL_optnumber(L, 3, 0.0);
    lua_pushnumber(L, (a * b) + c);
    return 1;
}

static const luaL_Reg native_funcs[] = {
    { "fast_xor",       l_native_fast_xor       },
    { "system_metrics", l_native_system_metrics },
    { "multiply_sum",   l_native_multiply_sum   },
    { NULL, NULL }
};

extern "C" {

LUAZ_PLUGIN_EXPORT const LuazPluginInfo *luaz_plugin_info(void) {
    return &g_info;
}

LUAZ_PLUGIN_EXPORT int luaz_plugin_open(lua_State *L) {
    luaL_newlib(L, native_funcs);
    return 1;
}

LUAZ_PLUGIN_EXPORT void luaz_plugin_close(lua_State *L) {
    (void)L;
}

/* ---------- Path 2: Plain C Exports callable via dll.bind() ---------- */

LUAZ_PLUGIN_EXPORT int32_t luaz_c_add(int32_t a, int32_t b) {
    return a + b;
}

LUAZ_PLUGIN_EXPORT double luaz_c_hypot(double a, double b) {
    return sqrt(a * a + b * b);
}

LUAZ_PLUGIN_EXPORT int32_t luaz_c_fill_greeting(char *out_buf, uint32_t cap, const char *name) {
    if (!out_buf || cap == 0) return -1;
    return _snprintf_s(out_buf, cap, _TRUNCATE, "Hello from native DLL, %s!", name ? name : "Luaz");
}

} /* extern "C" */
