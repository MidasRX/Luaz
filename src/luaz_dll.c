/*
** Luaz Full Win64 FFI, C Structs & Native DLL Integration (`dll` built-in library)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
**
** Features:
**   - dll.load(path)                  Load any Win64 DLL (GC-managed)
**   - dll.bind(lib, func, sig)        Full Win64 FFI up to 12 mixed args:
**                                     void, bool, i8, u8, i16, u16, i32, u32,
**                                     i64, u64, f32, f64, ptr, str, wstr
**   - dll.struct(fields)              Typed C struct definitions with automatic alignment
**                                     (:new, :sizeof, :offsetof, .field access, passable as ptr)
**   - dll.buffer(size_or_str)         Bounds-checked native memory buffer (all primitive read/write)
**   - dll.load_plugin(path)           Load native C/C++ Luaz plugin DLL (ABI v1)
**   - dll.unload_plugin(id)           Unload native plugin DLL
**   - dll.list_plugins()              Inspect loaded native plugin DLLs
**   - dll.last_error()                Return Win32 GetLastError()
*/

#ifndef LUAZ_BUILD_DLL
#define LUAZ_BUILD_DLL
#endif
#include "luaz.h"
#include "luaz_plugin_abi.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#endif

extern uint64_t luaz_ffi_call_win64(void *fn, const uint64_t *slots, int argc, uint64_t *out_xmm0);

#define MT_DLL_LIB      "luaz.dll.lib"
#define MT_DLL_BUF      "luaz.dll.buf"
#define MT_DLL_FN       "luaz.dll.fn"
#define MT_DLL_STRUCT_T "luaz.dll.struct_type"
#define MT_DLL_STRUCT_I "luaz.dll.struct_inst"
#define REG_NATIVE_PL   "luaz.dll.native_plugins"

#define LUAZ_FFI_MAX_ARGS   12
#define LUAZ_STRUCT_MAX_FLD 48

typedef enum FfiType {
    FFI_VOID = 0,
    FFI_BOOL,
    FFI_I8,
    FFI_U8,
    FFI_I16,
    FFI_U16,
    FFI_I32,
    FFI_U32,
    FFI_I64,
    FFI_U64,
    FFI_F32,
    FFI_F64,
    FFI_PTR,
    FFI_STR,
    FFI_WSTR
} FfiType;

static FfiType parse_ffi_type(const char *s, size_t len) {
    if (len == 4 && _strnicmp(s, "void", 4) == 0)     return FFI_VOID;
    if (len == 4 && _strnicmp(s, "bool", 4) == 0)     return FFI_BOOL;
    if (len == 2 && _strnicmp(s, "i8", 2) == 0)       return FFI_I8;
    if (len == 2 && _strnicmp(s, "u8", 2) == 0)       return FFI_U8;
    if (len == 3 && _strnicmp(s, "i16", 3) == 0)      return FFI_I16;
    if (len == 3 && _strnicmp(s, "u16", 3) == 0)      return FFI_U16;
    if ((len == 3 && _strnicmp(s, "i32", 3) == 0) ||
        (len == 3 && _strnicmp(s, "int", 3) == 0))    return FFI_I32;
    if ((len == 3 && _strnicmp(s, "u32", 3) == 0) ||
        (len == 4 && _strnicmp(s, "uint", 4) == 0))   return FFI_U32;
    if (len == 3 && _strnicmp(s, "i64", 3) == 0)      return FFI_I64;
    if (len == 3 && _strnicmp(s, "u64", 3) == 0)      return FFI_U64;
    if ((len == 3 && _strnicmp(s, "f32", 3) == 0) ||
        (len == 5 && _strnicmp(s, "float", 5) == 0))  return FFI_F32;
    if ((len == 3 && _strnicmp(s, "f64", 3) == 0) ||
        (len == 6 && _strnicmp(s, "double", 6) == 0)) return FFI_F64;
    if (len == 3 && _strnicmp(s, "ptr", 3) == 0)      return FFI_PTR;
    if ((len == 3 && _strnicmp(s, "str", 3) == 0) ||
        (len == 4 && _strnicmp(s, "cstr", 4) == 0))   return FFI_STR;
    if (len == 4 && _strnicmp(s, "wstr", 4) == 0)     return FFI_WSTR;
    return (FfiType)-1;
}

static size_t ffi_type_size(FfiType t) {
    switch (t) {
    case FFI_BOOL: case FFI_I8: case FFI_U8:   return 1;
    case FFI_I16:  case FFI_U16:               return 2;
    case FFI_I32:  case FFI_U32: case FFI_F32: return 4;
    case FFI_I64:  case FFI_U64: case FFI_F64:
    case FFI_PTR:  case FFI_STR: case FFI_WSTR: return 8;
    default: return 0;
    }
}

/* ---------- Managed Native Memory Buffer ---------- */

typedef struct LuazBuffer {
    uint8_t *data;
    size_t   size;
} LuazBuffer;

static LuazBuffer *check_buf(lua_State *L, int idx) {
    return (LuazBuffer *)luaL_checkudata(L, idx, MT_DLL_BUF);
}

static void check_bounds(lua_State *L, LuazBuffer *b, size_t off, size_t n) {
    if (!b->data || off > b->size || n > b->size - off) {
        luaL_error(L, "dll.buffer out of bounds (off=%zu, len=%zu, size=%zu)", off, n, b->size);
    }
}

static int l_buf_gc(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    if (b->data) { free(b->data); b->data = NULL; b->size = 0; }
    return 0;
}

static int l_buf_size(lua_State *L) { lua_pushinteger(L, (lua_Integer)check_buf(L, 1)->size); return 1; }
static int l_buf_ptr(lua_State *L)  { lua_pushinteger(L, (lua_Integer)(uintptr_t)check_buf(L, 1)->data); return 1; }

#define DEFINE_BUF_INT_RW(name, ctype) \
static int l_buf_read_##name(lua_State *L) { \
    LuazBuffer *b = check_buf(L, 1); \
    size_t off = (size_t)luaL_optinteger(L, 2, 0); \
    check_bounds(L, b, off, sizeof(ctype)); \
    ctype v = 0; memcpy(&v, b->data + off, sizeof(ctype)); \
    lua_pushinteger(L, (lua_Integer)v); \
    return 1; \
} \
static int l_buf_write_##name(lua_State *L) { \
    LuazBuffer *b = check_buf(L, 1); \
    size_t off = (size_t)luaL_checkinteger(L, 2); \
    ctype v = (ctype)luaL_checkinteger(L, 3); \
    check_bounds(L, b, off, sizeof(ctype)); \
    memcpy(b->data + off, &v, sizeof(ctype)); \
    return 0; \
}

DEFINE_BUF_INT_RW(i8,  int8_t)
DEFINE_BUF_INT_RW(u8,  uint8_t)
DEFINE_BUF_INT_RW(i16, int16_t)
DEFINE_BUF_INT_RW(u16, uint16_t)
DEFINE_BUF_INT_RW(i32, int32_t)
DEFINE_BUF_INT_RW(u32, uint32_t)
DEFINE_BUF_INT_RW(i64, int64_t)
DEFINE_BUF_INT_RW(u64, uint64_t)

static int l_buf_read_f32(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    size_t off = (size_t)luaL_optinteger(L, 2, 0);
    check_bounds(L, b, off, 4);
    float v = 0; memcpy(&v, b->data + off, 4);
    lua_pushnumber(L, (lua_Number)v);
    return 1;
}
static int l_buf_write_f32(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    size_t off = (size_t)luaL_checkinteger(L, 2);
    float v = (float)luaL_checknumber(L, 3);
    check_bounds(L, b, off, 4);
    memcpy(b->data + off, &v, 4);
    return 0;
}
static int l_buf_read_f64(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    size_t off = (size_t)luaL_optinteger(L, 2, 0);
    check_bounds(L, b, off, 8);
    double v = 0; memcpy(&v, b->data + off, 8);
    lua_pushnumber(L, (lua_Number)v);
    return 1;
}
static int l_buf_write_f64(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    size_t off = (size_t)luaL_checkinteger(L, 2);
    double v = (double)luaL_checknumber(L, 3);
    check_bounds(L, b, off, 8);
    memcpy(b->data + off, &v, 8);
    return 0;
}

static int l_buf_read_str(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    size_t off = (size_t)luaL_optinteger(L, 2, 0);
    if (off >= b->size) { lua_pushstring(L, ""); return 1; }
    size_t max_len = (size_t)luaL_optinteger(L, 3, (lua_Integer)(b->size - off));
    if (max_len > b->size - off) max_len = b->size - off;
    const char *p = (const char *)(b->data + off);
    size_t n = 0;
    while (n < max_len && p[n] != '\0') ++n;
    lua_pushlstring(L, p, n);
    return 1;
}

static int l_buf_write_str(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    size_t off = (size_t)luaL_checkinteger(L, 2);
    size_t len = 0;
    const char *s = luaL_checklstring(L, 3, &len);
    check_bounds(L, b, off, len + 1);
    memcpy(b->data + off, s, len);
    b->data[off + len] = '\0';
    return 0;
}

static int l_buf_read_wstr(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    size_t off = (size_t)luaL_optinteger(L, 2, 0);
    if (off + 2 > b->size) { lua_pushstring(L, ""); return 1; }
    const wchar_t *wp = (const wchar_t *)(b->data + off);
    size_t max_w = (b->size - off) / sizeof(wchar_t);
    size_t wlen = 0;
    while (wlen < max_w && wp[wlen] != L'\0') ++wlen;
    if (wlen == 0) { lua_pushstring(L, ""); return 1; }
    int u8len = WideCharToMultiByte(CP_UTF8, 0, wp, (int)wlen, NULL, 0, NULL, NULL);
    if (u8len <= 0) { lua_pushstring(L, ""); return 1; }
    char *tmp = (char *)malloc((size_t)u8len);
    if (!tmp) return luaL_error(L, "out of memory");
    WideCharToMultiByte(CP_UTF8, 0, wp, (int)wlen, tmp, u8len, NULL, NULL);
    lua_pushlstring(L, tmp, (size_t)u8len);
    free(tmp);
    return 1;
}

static int l_buf_to_bytes(lua_State *L) {
    LuazBuffer *b = check_buf(L, 1);
    lua_pushlstring(L, (const char *)b->data, b->size);
    return 1;
}

static int l_dll_buffer(lua_State *L) {
    size_t sz = 0;
    const char *init = NULL;
    if (lua_type(L, 1) == LUA_TSTRING) {
        init = lua_tolstring(L, 1, &sz);
    } else {
        lua_Integer n = luaL_checkinteger(L, 1);
        if (n <= 0 || n > (64 * 1024 * 1024)) {
            return luaL_error(L, "dll.buffer size must be between 1 and 64MB");
        }
        sz = (size_t)n;
    }
    LuazBuffer *b = (LuazBuffer *)lua_newuserdatauv(L, sizeof(LuazBuffer), 0);
    b->data = (uint8_t *)calloc(1, sz + 2);
    if (!b->data) return luaL_error(L, "out of memory");
    b->size = sz;
    if (init && sz > 0) memcpy(b->data, init, sz);
    luaL_getmetatable(L, MT_DLL_BUF);
    lua_setmetatable(L, -2);
    return 1;
}

/* ---------- Typed C Structs (`dll.struct`) ---------- */

typedef struct LuazStructField {
    char    name[48];
    FfiType type;
    size_t  offset;
    size_t  size;
} LuazStructField;

typedef struct LuazStructType {
    int             count;
    size_t          total_size;
    size_t          align;
    LuazStructField fields[LUAZ_STRUCT_MAX_FLD];
} LuazStructType;

typedef struct LuazStructInst {
    uint8_t *data;
    size_t   size;
} LuazStructInst;

static int find_struct_field(const LuazStructType *st, const char *name) {
    for (int i = 0; i < st->count; ++i) {
        if (strcmp(st->fields[i].name, name) == 0) return i;
    }
    return -1;
}

static void write_field_from_lua(lua_State *L, uint8_t *ptr, FfiType t, int val_idx) {
    switch (t) {
    case FFI_BOOL: { uint8_t v = lua_toboolean(L, val_idx) ? 1 : 0; memcpy(ptr, &v, 1); break; }
    case FFI_I8:   { int8_t   v = (int8_t)luaL_checkinteger(L, val_idx);   memcpy(ptr, &v, 1); break; }
    case FFI_U8:   { uint8_t  v = (uint8_t)luaL_checkinteger(L, val_idx);  memcpy(ptr, &v, 1); break; }
    case FFI_I16:  { int16_t  v = (int16_t)luaL_checkinteger(L, val_idx);  memcpy(ptr, &v, 2); break; }
    case FFI_U16:  { uint16_t v = (uint16_t)luaL_checkinteger(L, val_idx); memcpy(ptr, &v, 2); break; }
    case FFI_I32:  { int32_t  v = (int32_t)luaL_checkinteger(L, val_idx);  memcpy(ptr, &v, 4); break; }
    case FFI_U32:  { uint32_t v = (uint32_t)luaL_checkinteger(L, val_idx); memcpy(ptr, &v, 4); break; }
    case FFI_I64:  { int64_t  v = (int64_t)luaL_checkinteger(L, val_idx);  memcpy(ptr, &v, 8); break; }
    case FFI_U64:
    case FFI_PTR:  { uint64_t v = (uint64_t)luaL_checkinteger(L, val_idx); memcpy(ptr, &v, 8); break; }
    case FFI_F32:  { float    v = (float)luaL_checknumber(L, val_idx);     memcpy(ptr, &v, 4); break; }
    case FFI_F64:  { double   v = (double)luaL_checknumber(L, val_idx);    memcpy(ptr, &v, 8); break; }
    default: luaL_error(L, "unsupported struct field type");
    }
}

static void push_field_to_lua(lua_State *L, const uint8_t *ptr, FfiType t) {
    switch (t) {
    case FFI_BOOL: { uint8_t  v = 0; memcpy(&v, ptr, 1); lua_pushboolean(L, v != 0); break; }
    case FFI_I8:   { int8_t   v = 0; memcpy(&v, ptr, 1); lua_pushinteger(L, v); break; }
    case FFI_U8:   { uint8_t  v = 0; memcpy(&v, ptr, 1); lua_pushinteger(L, v); break; }
    case FFI_I16:  { int16_t  v = 0; memcpy(&v, ptr, 2); lua_pushinteger(L, v); break; }
    case FFI_U16:  { uint16_t v = 0; memcpy(&v, ptr, 2); lua_pushinteger(L, v); break; }
    case FFI_I32:  { int32_t  v = 0; memcpy(&v, ptr, 4); lua_pushinteger(L, v); break; }
    case FFI_U32:  { uint32_t v = 0; memcpy(&v, ptr, 4); lua_pushinteger(L, v); break; }
    case FFI_I64:  { int64_t  v = 0; memcpy(&v, ptr, 8); lua_pushinteger(L, (lua_Integer)v); break; }
    case FFI_U64:
    case FFI_PTR:  { uint64_t v = 0; memcpy(&v, ptr, 8); lua_pushinteger(L, (lua_Integer)v); break; }
    case FFI_F32:  { float    v = 0; memcpy(&v, ptr, 4); lua_pushnumber(L, v); break; }
    case FFI_F64:  { double   v = 0; memcpy(&v, ptr, 8); lua_pushnumber(L, v); break; }
    default: lua_pushnil(L); break;
    }
}

static int l_struct_inst_gc(lua_State *L) {
    LuazStructInst *inst = (LuazStructInst *)luaL_checkudata(L, 1, MT_DLL_STRUCT_I);
    if (inst->data) { free(inst->data); inst->data = NULL; inst->size = 0; }
    return 0;
}

static int l_struct_inst_ptr(lua_State *L) {
    LuazStructInst *inst = (LuazStructInst *)luaL_checkudata(L, 1, MT_DLL_STRUCT_I);
    lua_pushinteger(L, (lua_Integer)(uintptr_t)inst->data);
    return 1;
}

static int l_struct_inst_size(lua_State *L) {
    LuazStructInst *inst = (LuazStructInst *)luaL_checkudata(L, 1, MT_DLL_STRUCT_I);
    lua_pushinteger(L, (lua_Integer)inst->size);
    return 1;
}

static int l_struct_inst_index(lua_State *L) {
    LuazStructInst *inst = (LuazStructInst *)luaL_checkudata(L, 1, MT_DLL_STRUCT_I);
    const char *key = luaL_checkstring(L, 2);
    if (strcmp(key, "ptr") == 0)  { lua_pushcfunction(L, l_struct_inst_ptr);  return 1; }
    if (strcmp(key, "size") == 0) { lua_pushcfunction(L, l_struct_inst_size); return 1; }

    lua_getiuservalue(L, 1, 1);
    LuazStructType *st = (LuazStructType *)luaL_checkudata(L, -1, MT_DLL_STRUCT_T);
    int fi = find_struct_field(st, key);
    if (fi < 0) return luaL_error(L, "dll.struct: unknown field '%s'", key);
    push_field_to_lua(L, inst->data + st->fields[fi].offset, st->fields[fi].type);
    return 1;
}

static int l_struct_inst_newindex(lua_State *L) {
    LuazStructInst *inst = (LuazStructInst *)luaL_checkudata(L, 1, MT_DLL_STRUCT_I);
    const char *key = luaL_checkstring(L, 2);
    lua_getiuservalue(L, 1, 1);
    LuazStructType *st = (LuazStructType *)luaL_checkudata(L, -1, MT_DLL_STRUCT_T);
    int fi = find_struct_field(st, key);
    if (fi < 0) return luaL_error(L, "dll.struct: unknown field '%s'", key);
    write_field_from_lua(L, inst->data + st->fields[fi].offset, st->fields[fi].type, 3);
    return 0;
}

static int l_struct_type_sizeof(lua_State *L) {
    LuazStructType *st = (LuazStructType *)luaL_checkudata(L, 1, MT_DLL_STRUCT_T);
    lua_pushinteger(L, (lua_Integer)st->total_size);
    return 1;
}

static int l_struct_type_offsetof(lua_State *L) {
    LuazStructType *st = (LuazStructType *)luaL_checkudata(L, 1, MT_DLL_STRUCT_T);
    const char *name = luaL_checkstring(L, 2);
    int fi = find_struct_field(st, name);
    if (fi < 0) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, (lua_Integer)st->fields[fi].offset);
    return 1;
}

static int l_struct_type_new(lua_State *L) {
    LuazStructType *st = (LuazStructType *)luaL_checkudata(L, 1, MT_DLL_STRUCT_T);
    LuazStructInst *inst = (LuazStructInst *)lua_newuserdatauv(L, sizeof(LuazStructInst), 1);
    inst->size = st->total_size;
    inst->data = (uint8_t *)calloc(1, st->total_size > 0 ? st->total_size : 1);
    if (!inst->data) return luaL_error(L, "out of memory");

    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    luaL_getmetatable(L, MT_DLL_STRUCT_I);
    lua_setmetatable(L, -2);

    if (lua_istable(L, 2)) {
        lua_pushnil(L);
        while (lua_next(L, 2) != 0) {
            if (lua_type(L, -2) == LUA_TSTRING) {
                const char *k = lua_tostring(L, -2);
                int fi = find_struct_field(st, k);
                if (fi >= 0) {
                    write_field_from_lua(L, inst->data + st->fields[fi].offset, st->fields[fi].type, -1);
                }
            }
            lua_pop(L, 1);
        }
    }
    return 1;
}

static int l_dll_struct(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_Integer n = luaL_len(L, 1);
    if (n <= 0 || n > LUAZ_STRUCT_MAX_FLD) {
        return luaL_error(L, "dll.struct expects 1..%d fields", LUAZ_STRUCT_MAX_FLD);
    }

    LuazStructType *st = (LuazStructType *)lua_newuserdatauv(L, sizeof(LuazStructType), 0);
    memset(st, 0, sizeof(*st));
    st->align = 1;
    size_t off = 0;

    for (lua_Integer i = 1; i <= n; ++i) {
        lua_geti(L, 1, i);
        if (!lua_istable(L, -1)) return luaL_error(L, "dll.struct field #%lld must be {name, type}", (long long)i);
        lua_geti(L, -1, 1);
        lua_geti(L, -2, 2);
        const char *fname = luaL_checkstring(L, -2);
        size_t tlen = 0;
        const char *tname = luaL_checklstring(L, -1, &tlen);
        FfiType ft = parse_ffi_type(tname, tlen);
        size_t fsz = ffi_type_size(ft);
        if ((int)ft < 0 || fsz == 0) {
            return luaL_error(L, "dll.struct invalid field type '%s'", tname);
        }
        size_t align = fsz;
        if (align > st->align) st->align = align;
        off = (off + align - 1) & ~(align - 1);

        LuazStructField *f = &st->fields[st->count++];
        snprintf(f->name, sizeof(f->name), "%s", fname);
        f->type = ft;
        f->offset = off;
        f->size = fsz;
        off += fsz;
        lua_pop(L, 3);
    }
    st->total_size = (off + st->align - 1) & ~(st->align - 1);

    luaL_getmetatable(L, MT_DLL_STRUCT_T);
    lua_setmetatable(L, -2);
    return 1;
}

/* ---------- Full Win64 Dynamic DLL Loader & FFI Call Bridge ---------- */

typedef struct LuazDllHandle {
    HMODULE hmod;
    char    path[MAX_PATH];
} LuazDllHandle;

typedef struct LuazBoundFn {
    FARPROC proc;
    FfiType ret_type;
    int     argc;
    FfiType arg_types[LUAZ_FFI_MAX_ARGS];
    char    name[128];
} LuazBoundFn;

static int parse_signature(lua_State *L, const char *sig, LuazBoundFn *fn) {
    const char *lp = strchr(sig, '(');
    const char *rp = lp ? strchr(lp + 1, ')') : NULL;
    if (!lp || !rp) {
        return luaL_error(L, "dll.bind invalid signature '%s' (expected 'ret(arg1, ...)')", sig);
    }
    const char *rs = sig;
    while (rs < lp && isspace((unsigned char)*rs)) ++rs;
    const char *re = lp;
    while (re > rs && isspace((unsigned char)re[-1])) --re;

    FfiType rt = parse_ffi_type(rs, (size_t)(re - rs));
    if ((int)rt < 0) return luaL_error(L, "dll.bind unknown return type in '%s'", sig);
    fn->ret_type = rt;
    fn->argc = 0;

    const char *p = lp + 1;
    while (p < rp) {
        while (p < rp && isspace((unsigned char)*p)) ++p;
        if (p >= rp) break;
        const char *comma = p;
        while (comma < rp && *comma != ',') ++comma;
        const char *ae = comma;
        while (ae > p && isspace((unsigned char)ae[-1])) --ae;

        if (ae > p) {
            if (fn->argc >= LUAZ_FFI_MAX_ARGS) {
                return luaL_error(L, "dll.bind max %d arguments supported", LUAZ_FFI_MAX_ARGS);
            }
            if (ae - p == 4 && _strnicmp(p, "void", 4) == 0 && fn->argc == 0) break;
            FfiType at = parse_ffi_type(p, (size_t)(ae - p));
            if ((int)at < 0 || at == FFI_VOID) {
                return luaL_error(L, "dll.bind unknown arg type in '%s'", sig);
            }
            fn->arg_types[fn->argc++] = at;
        }
        p = (comma < rp) ? comma + 1 : rp;
    }
    return 1;
}

static int l_bound_fn_call(lua_State *L) {
    LuazBoundFn *fn = (LuazBoundFn *)luaL_checkudata(L, 1, MT_DLL_FN);
    uint64_t slots[LUAZ_FFI_MAX_ARGS] = { 0 };
    wchar_t *wtemps[LUAZ_FFI_MAX_ARGS] = { NULL };

    for (int i = 0; i < fn->argc; ++i) {
        int arg_idx = i + 2;
        FfiType t = fn->arg_types[i];
        switch (t) {
        case FFI_BOOL: slots[i] = lua_toboolean(L, arg_idx) ? 1ull : 0ull; break;
        case FFI_I8:   slots[i] = (uint64_t)(int64_t)(int8_t)luaL_checkinteger(L, arg_idx); break;
        case FFI_U8:   slots[i] = (uint64_t)(uint8_t)luaL_checkinteger(L, arg_idx); break;
        case FFI_I16:  slots[i] = (uint64_t)(int64_t)(int16_t)luaL_checkinteger(L, arg_idx); break;
        case FFI_U16:  slots[i] = (uint64_t)(uint16_t)luaL_checkinteger(L, arg_idx); break;
        case FFI_I32:  slots[i] = (uint64_t)(int64_t)(int32_t)luaL_checkinteger(L, arg_idx); break;
        case FFI_U32:  slots[i] = (uint64_t)(uint32_t)luaL_checkinteger(L, arg_idx); break;
        case FFI_I64:
        case FFI_U64:  slots[i] = (uint64_t)luaL_checkinteger(L, arg_idx); break;
        case FFI_F32: {
            float fv = (float)luaL_checknumber(L, arg_idx);
            uint32_t bits = 0; memcpy(&bits, &fv, 4);
            slots[i] = (uint64_t)bits;
            break;
        }
        case FFI_F64: {
            double dv = (double)luaL_checknumber(L, arg_idx);
            memcpy(&slots[i], &dv, 8);
            break;
        }
        case FFI_PTR:
            if (lua_isnil(L, arg_idx)) {
                slots[i] = 0;
            } else if (lua_isinteger(L, arg_idx)) {
                slots[i] = (uint64_t)(uintptr_t)lua_tointeger(L, arg_idx);
            } else if (luaL_testudata(L, arg_idx, MT_DLL_BUF)) {
                slots[i] = (uint64_t)(uintptr_t)((LuazBuffer *)lua_touserdata(L, arg_idx))->data;
            } else if (luaL_testudata(L, arg_idx, MT_DLL_STRUCT_I)) {
                slots[i] = (uint64_t)(uintptr_t)((LuazStructInst *)lua_touserdata(L, arg_idx))->data;
            } else if (lua_islightuserdata(L, arg_idx)) {
                slots[i] = (uint64_t)(uintptr_t)lua_touserdata(L, arg_idx);
            } else {
                for (int k = 0; k < i; ++k) free(wtemps[k]);
                return luaL_argerror(L, arg_idx, "expected dll.buffer, dll.struct instance, integer ptr, lightuserdata, or nil");
            }
            break;
        case FFI_STR:
            slots[i] = lua_isnil(L, arg_idx) ? 0ull : (uint64_t)(uintptr_t)luaL_checkstring(L, arg_idx);
            break;
        case FFI_WSTR:
            if (lua_isnil(L, arg_idx)) {
                slots[i] = 0;
            } else {
                size_t slen = 0;
                const char *u8 = luaL_checklstring(L, arg_idx, &slen);
                int wn = MultiByteToWideChar(CP_UTF8, 0, u8, (int)slen, NULL, 0);
                wtemps[i] = (wchar_t *)calloc((size_t)(wn + 1), sizeof(wchar_t));
                if (wtemps[i] && wn > 0) MultiByteToWideChar(CP_UTF8, 0, u8, (int)slen, wtemps[i], wn);
                slots[i] = (uint64_t)(uintptr_t)wtemps[i];
            }
            break;
        default: break;
        }
    }

    uint64_t xmm0_bits = 0;
    uint64_t rax_val = luaz_ffi_call_win64((void *)fn->proc, slots, fn->argc, &xmm0_bits);

    for (int i = 0; i < fn->argc; ++i) free(wtemps[i]);

    switch (fn->ret_type) {
    case FFI_VOID: return 0;
    case FFI_BOOL: lua_pushboolean(L, rax_val != 0); return 1;
    case FFI_I8:   lua_pushinteger(L, (lua_Integer)(int8_t)rax_val); return 1;
    case FFI_U8:   lua_pushinteger(L, (lua_Integer)(uint8_t)rax_val); return 1;
    case FFI_I16:  lua_pushinteger(L, (lua_Integer)(int16_t)rax_val); return 1;
    case FFI_U16:  lua_pushinteger(L, (lua_Integer)(uint16_t)rax_val); return 1;
    case FFI_I32:  lua_pushinteger(L, (lua_Integer)(int32_t)rax_val); return 1;
    case FFI_U32:  lua_pushinteger(L, (lua_Integer)(uint32_t)rax_val); return 1;
    case FFI_I64:
    case FFI_U64:
    case FFI_PTR:  lua_pushinteger(L, (lua_Integer)rax_val); return 1;
    case FFI_F32: {
        uint32_t bits = (uint32_t)xmm0_bits;
        float fv = 0; memcpy(&fv, &bits, 4);
        lua_pushnumber(L, (lua_Number)fv);
        return 1;
    }
    case FFI_F64: {
        double dv = 0; memcpy(&dv, &xmm0_bits, 8);
        lua_pushnumber(L, (lua_Number)dv);
        return 1;
    }
    case FFI_STR:
        if (!rax_val) lua_pushnil(L);
        else lua_pushstring(L, (const char *)(uintptr_t)rax_val);
        return 1;
    case FFI_WSTR:
        if (!rax_val) {
            lua_pushnil(L);
        } else {
            const wchar_t *ws = (const wchar_t *)(uintptr_t)rax_val;
            int n = WideCharToMultiByte(CP_UTF8, 0, ws, -1, NULL, 0, NULL, NULL);
            if (n > 1) {
                char *buf = (char *)malloc((size_t)n);
                WideCharToMultiByte(CP_UTF8, 0, ws, -1, buf, n, NULL, NULL);
                lua_pushlstring(L, buf, (size_t)(n - 1));
                free(buf);
            } else {
                lua_pushstring(L, "");
            }
        }
        return 1;
    }
    return 0;
}

static LuazDllHandle *check_dll(lua_State *L, int idx) {
    return (LuazDllHandle *)luaL_checkudata(L, idx, MT_DLL_LIB);
}

static int l_dll_close(lua_State *L) {
    LuazDllHandle *h = check_dll(L, 1);
    if (h->hmod) { FreeLibrary(h->hmod); h->hmod = NULL; }
    return 0;
}
static int l_dll_path(lua_State *L) { lua_pushstring(L, check_dll(L, 1)->path); return 1; }
static int l_dll_sym(lua_State *L) {
    LuazDllHandle *h = check_dll(L, 1);
    const char *sym = luaL_checkstring(L, 2);
    if (!h->hmod) return luaL_error(L, "DLL handle is closed");
    FARPROC p = GetProcAddress(h->hmod, sym);
    if (!p) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, (lua_Integer)(uintptr_t)p);
    return 1;
}

static int l_dll_bind(lua_State *L) {
    LuazDllHandle *h = check_dll(L, 1);
    const char *sym = luaL_checkstring(L, 2);
    const char *sig = luaL_checkstring(L, 3);
    if (!h->hmod) return luaL_error(L, "DLL handle is closed");
    FARPROC proc = GetProcAddress(h->hmod, sym);
    if (!proc) return luaL_error(L, "dll.bind: export '%s' not found in '%s' (err=%lu)", sym, h->path, GetLastError());

    LuazBoundFn *fn = (LuazBoundFn *)lua_newuserdatauv(L, sizeof(LuazBoundFn), 1);
    memset(fn, 0, sizeof(*fn));
    fn->proc = proc;
    snprintf(fn->name, sizeof(fn->name), "%s", sym);
    parse_signature(L, sig, fn);

    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    luaL_getmetatable(L, MT_DLL_FN);
    lua_setmetatable(L, -2);
    return 1;
}

static int l_dll_load(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    HMODULE hm = LoadLibraryA(path);
    if (!hm) {
        lua_pushnil(L);
        lua_pushfstring(L, "LoadLibraryA('%s') failed (Win32 error %d)", path, (int)GetLastError());
        return 2;
    }
    LuazDllHandle *h = (LuazDllHandle *)lua_newuserdatauv(L, sizeof(LuazDllHandle), 0);
    h->hmod = hm;
    snprintf(h->path, sizeof(h->path), "%s", path);
    luaL_getmetatable(L, MT_DLL_LIB);
    lua_setmetatable(L, -2);
    return 1;
}

/* ---------- Native C/C++ Luaz Plugin DLL Loader (ABI v1) ---------- */

typedef struct NativePluginRecord {
    HMODULE              hmod;
    luaz_plugin_close_fn close_fn;
    char                 id[128];
    char                 name[128];
    char                 version[64];
    char                 author[128];
    char                 path[MAX_PATH];
} NativePluginRecord;

static int l_native_plugin_gc(lua_State *L) {
    NativePluginRecord *rec = (NativePluginRecord *)lua_touserdata(L, 1);
    if (rec && rec->hmod) {
        if (rec->close_fn) rec->close_fn(L);
        FreeLibrary(rec->hmod);
        rec->hmod = NULL;
    }
    return 0;
}

static void get_native_plugins_table(lua_State *L) {
    lua_getfield(L, LUA_REGISTRYINDEX, REG_NATIVE_PL);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, REG_NATIVE_PL);
    }
}

static int l_dll_load_plugin(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    HMODULE hm = LoadLibraryA(path);
    if (!hm) return luaL_error(L, "dll.load_plugin: failed to load '%s' (err=%lu)", path, GetLastError());
    luaz_plugin_open_fn open_fn = (luaz_plugin_open_fn)GetProcAddress(hm, "luaz_plugin_open");
    if (!open_fn) { FreeLibrary(hm); return luaL_error(L, "dll.load_plugin: '%s' missing 'luaz_plugin_open'", path); }

    luaz_plugin_info_fn info_fn   = (luaz_plugin_info_fn)GetProcAddress(hm, "luaz_plugin_info");
    luaz_plugin_close_fn close_fn = (luaz_plugin_close_fn)GetProcAddress(hm, "luaz_plugin_close");
    const LuazPluginInfo *info = info_fn ? info_fn() : NULL;
    if (info && info->abi_version != LUAZ_PLUGIN_ABI_VERSION) {
        uint32_t got = info->abi_version;
        FreeLibrary(hm);
        return luaL_error(L, "dll.load_plugin: ABI mismatch (got %u, expected %u)", got, LUAZ_PLUGIN_ABI_VERSION);
    }

    NativePluginRecord *rec = (NativePluginRecord *)lua_newuserdatauv(L, sizeof(NativePluginRecord), 0);
    memset(rec, 0, sizeof(*rec));
    rec->hmod = hm;
    rec->close_fn = close_fn;
    snprintf(rec->path, sizeof(rec->path), "%s", path);
    snprintf(rec->id, sizeof(rec->id), "%s", (info && info->id) ? info->id : path);
    snprintf(rec->name, sizeof(rec->name), "%s", (info && info->name) ? info->name : rec->id);
    snprintf(rec->version, sizeof(rec->version), "%s", (info && info->version) ? info->version : "1.0.0");
    snprintf(rec->author, sizeof(rec->author), "%s", (info && info->author) ? info->author : "Unknown");

    lua_newtable(L);
    lua_pushcfunction(L, l_native_plugin_gc);
    lua_setfield(L, -2, "__gc");
    lua_setmetatable(L, -2);

    get_native_plugins_table(L);
    lua_pushvalue(L, -2);
    lua_setfield(L, -2, rec->id);
    lua_pop(L, 2);

    int nret = open_fn(L);
    if (nret < 1) { lua_newtable(L); nret = 1; }
    if (lua_istable(L, -1)) {
        lua_pushstring(L, rec->id);      lua_setfield(L, -2, "_id");
        lua_pushstring(L, rec->version); lua_setfield(L, -2, "_version");
        lua_pushstring(L, rec->path);    lua_setfield(L, -2, "_path");
    }
    return nret;
}

static int l_dll_unload_plugin(lua_State *L) {
    const char *id = luaL_checkstring(L, 1);
    get_native_plugins_table(L);
    lua_getfield(L, -1, id);
    NativePluginRecord *rec = (NativePluginRecord *)lua_touserdata(L, -1);
    if (!rec) { lua_pop(L, 2); lua_pushboolean(L, 0); return 1; }
    if (rec->hmod) { if (rec->close_fn) rec->close_fn(L); FreeLibrary(rec->hmod); rec->hmod = NULL; }
    lua_pop(L, 1);
    lua_pushnil(L);
    lua_setfield(L, -2, id);
    lua_pop(L, 1);
    lua_pushboolean(L, 1);
    return 1;
}

static int l_dll_list_plugins(lua_State *L) {
    lua_newtable(L);
    lua_Integer idx = 1;
    get_native_plugins_table(L);
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        NativePluginRecord *rec = (NativePluginRecord *)lua_touserdata(L, -1);
        if (rec && rec->hmod) {
            lua_newtable(L);
            lua_pushstring(L, rec->id);      lua_setfield(L, -2, "id");
            lua_pushstring(L, rec->name);    lua_setfield(L, -2, "name");
            lua_pushstring(L, rec->version); lua_setfield(L, -2, "version");
            lua_pushstring(L, rec->author);  lua_setfield(L, -2, "author");
            lua_pushstring(L, rec->path);    lua_setfield(L, -2, "path");
            lua_seti(L, -5, idx++);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return 1;
}

static int l_dll_last_error(lua_State *L) {
    lua_pushinteger(L, (lua_Integer)GetLastError());
    return 1;
}

static const luaL_Reg dll_lib_methods[] = {
    { "bind",  l_dll_bind  },
    { "sym",   l_dll_sym   },
    { "path",  l_dll_path  },
    { "close", l_dll_close },
    { "__gc",  l_dll_close },
    { NULL, NULL }
};

static const luaL_Reg dll_buf_methods[] = {
    { "size",      l_buf_size      }, { "ptr",       l_buf_ptr       },
    { "read_i8",   l_buf_read_i8   }, { "write_i8",  l_buf_write_i8  },
    { "read_u8",   l_buf_read_u8   }, { "write_u8",  l_buf_write_u8  },
    { "read_i16",  l_buf_read_i16  }, { "write_i16", l_buf_write_i16 },
    { "read_u16",  l_buf_read_u16  }, { "write_u16", l_buf_write_u16 },
    { "read_i32",  l_buf_read_i32  }, { "write_i32", l_buf_write_i32 },
    { "read_u32",  l_buf_read_u32  }, { "write_u32", l_buf_write_u32 },
    { "read_i64",  l_buf_read_i64  }, { "write_i64", l_buf_write_i64 },
    { "read_u64",  l_buf_read_u64  }, { "write_u64", l_buf_write_u64 },
    { "read_f32",  l_buf_read_f32  }, { "write_f32", l_buf_write_f32 },
    { "read_f64",  l_buf_read_f64  }, { "write_f64", l_buf_write_f64 },
    { "read_str",  l_buf_read_str  }, { "write_str", l_buf_write_str },
    { "read_wstr", l_buf_read_wstr }, { "to_bytes",  l_buf_to_bytes  },
    { "__gc",      l_buf_gc        },
    { NULL, NULL }
};

static const luaL_Reg struct_type_methods[] = {
    { "new",      l_struct_type_new      },
    { "sizeof",   l_struct_type_sizeof   },
    { "offsetof", l_struct_type_offsetof },
    { NULL, NULL }
};

static const luaL_Reg dll_funcs[] = {
    { "load",          l_dll_load          },
    { "bind",          l_dll_bind          },
    { "struct",        l_dll_struct        },
    { "buffer",        l_dll_buffer        },
    { "load_plugin",   l_dll_load_plugin   },
    { "unload_plugin", l_dll_unload_plugin },
    { "list_plugins",  l_dll_list_plugins  },
    { "last_error",    l_dll_last_error    },
    { NULL, NULL }
};

LUAZ_API int luaopen_luaz_dll(lua_State *L) {
    luaL_newmetatable(L, MT_DLL_LIB);
    lua_pushvalue(L, -1); lua_setfield(L, -2, "__index");
    luaL_setfuncs(L, dll_lib_methods, 0);
    lua_pop(L, 1);

    luaL_newmetatable(L, MT_DLL_BUF);
    lua_pushvalue(L, -1); lua_setfield(L, -2, "__index");
    luaL_setfuncs(L, dll_buf_methods, 0);
    lua_pop(L, 1);

    luaL_newmetatable(L, MT_DLL_STRUCT_T);
    lua_pushvalue(L, -1); lua_setfield(L, -2, "__index");
    luaL_setfuncs(L, struct_type_methods, 0);
    lua_pop(L, 1);

    luaL_newmetatable(L, MT_DLL_STRUCT_I);
    lua_pushcfunction(L, l_struct_inst_index);    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, l_struct_inst_newindex); lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, l_struct_inst_gc);       lua_setfield(L, -2, "__gc");
    lua_pop(L, 1);

    luaL_newmetatable(L, MT_DLL_FN);
    lua_pushcfunction(L, l_bound_fn_call); lua_setfield(L, -2, "__call");
    lua_pop(L, 1);

    luaL_newlib(L, dll_funcs);
    return 1;
}
