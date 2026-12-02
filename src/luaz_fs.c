/*
** Luaz Filesystem Library (`fs` built-in library)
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

static int l_fs_read(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    FILE *f = fopen(path, "rb");
    if (!f) {
        lua_pushnil(L);
        lua_pushfstring(L, "cannot open '%s'", path);
        return 2;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); lua_pushnil(L); return 1; }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return luaL_error(L, "out of memory"); }
    size_t got = (sz > 0) ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    lua_pushlstring(L, buf, got);
    free(buf);
    return 1;
}

static int l_fs_write(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    size_t len = 0;
    const char *data = luaL_checklstring(L, 2, &len);
    FILE *f = fopen(path, "wb");
    if (!f) {
        lua_pushboolean(L, 0);
        lua_pushfstring(L, "cannot write '%s'", path);
        return 2;
    }
    size_t wr = (len > 0) ? fwrite(data, 1, len, f) : 0;
    fclose(f);
    lua_pushboolean(L, wr == len ? 1 : 0);
    return 1;
}

static int l_fs_exists(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
#if defined(_WIN32)
    DWORD attr = GetFileAttributesA(path);
    lua_pushboolean(L, attr != INVALID_FILE_ATTRIBUTES);
#else
    FILE *f = fopen(path, "rb");
    if (f) { fclose(f); lua_pushboolean(L, 1); } else lua_pushboolean(L, 0);
#endif
    return 1;
}

static int l_fs_is_dir(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
#if defined(_WIN32)
    DWORD attr = GetFileAttributesA(path);
    lua_pushboolean(L, attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
#else
    (void)path; lua_pushboolean(L, 0);
#endif
    return 1;
}

static int l_fs_mkdir(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
#if defined(_WIN32)
    BOOL ok = CreateDirectoryA(path, NULL);
    lua_pushboolean(L, ok || GetLastError() == ERROR_ALREADY_EXISTS);
#else
    (void)path; lua_pushboolean(L, 0);
#endif
    return 1;
}

static int l_fs_remove(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    lua_pushboolean(L, remove(path) == 0);
    return 1;
}

static int l_fs_list(lua_State *L) {
    const char *dir = luaL_checkstring(L, 1);
    lua_newtable(L);
#if defined(_WIN32)
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof(pattern), "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 1;
    lua_Integer i = 1;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        lua_newtable(L);
        lua_pushstring(L, fd.cFileName); lua_setfield(L, -2, "name");
        lua_pushboolean(L, (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0); lua_setfield(L, -2, "is_dir");
        uint64_t sz = ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
        lua_pushinteger(L, (lua_Integer)sz); lua_setfield(L, -2, "size");
        lua_seti(L, -2, i++);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    (void)dir;
#endif
    return 1;
}

static const luaL_Reg fs_funcs[] = {
    { "read",   l_fs_read   },
    { "write",  l_fs_write  },
    { "exists", l_fs_exists },
    { "is_dir", l_fs_is_dir },
    { "mkdir",  l_fs_mkdir  },
    { "remove", l_fs_remove },
    { "list",   l_fs_list   },
    { NULL, NULL }
};

LUAZ_API int luaopen_luaz_fs(lua_State *L) {
    luaL_newlib(L, fs_funcs);
    return 1;
}
