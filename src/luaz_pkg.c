/*
** Luaz Custom Compiled Plugin Package Format (`.lzpkg` / LZPK v1)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
**
** Binary layout (little-endian):
**   [0..3]    char     magic[4]       = "LZPK"
**   [4..7]    uint32_t version        = 1
**   [8..11]   uint32_t flags          = bit 0: bytecode stripped, bit 1: envelope encoded
**   [12..15]  uint32_t manifest_len   (UTF-8 JSON metadata)
**   [16..19]  uint32_t bytecode_len   (compiled Lua 5.5.1 chunk)
**   [20..23]  uint32_t dll_len        (optional embedded Win64 native plugin DLL)
**   [24..31]  uint64_t nonce          (envelope mask seed)
**   [32..63]  uint8_t  sha256[32]     (SHA-256 over manifest + bytecode + dll)
**   [64..]    manifest || bytecode || dll
*/

#ifndef LUAZ_BUILD_DLL
#define LUAZ_BUILD_DLL
#endif
#include "luaz.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
  #include <bcrypt.h>
#endif

#define LZPK_MAGIC_0 'L'
#define LZPK_MAGIC_1 'Z'
#define LZPK_MAGIC_2 'P'
#define LZPK_MAGIC_3 'K'
#define LZPK_VERSION 1u
#define LZPK_FLAG_STRIPPED 1u
#define LZPK_FLAG_ENVELOPE 2u

#pragma pack(push, 1)
typedef struct LzpkHeader {
    char     magic[4];
    uint32_t version;
    uint32_t flags;
    uint32_t manifest_len;
    uint32_t bytecode_len;
    uint32_t dll_len;
    uint64_t nonce;
    uint8_t  sha256[32];
} LzpkHeader;
#pragma pack(pop)

typedef struct ByteVec {
    uint8_t *data;
    size_t   len;
    size_t   cap;
} ByteVec;

static int bv_append(ByteVec *v, const void *src, size_t n) {
    if (v->len + n > v->cap) {
        size_t ncap = v->cap ? v->cap * 2 : 4096;
        while (ncap < v->len + n) ncap *= 2;
        uint8_t *nd = (uint8_t *)realloc(v->data, ncap);
        if (!nd) return 0;
        v->data = nd;
        v->cap = ncap;
    }
    memcpy(v->data + v->len, src, n);
    v->len += n;
    return 1;
}

static int lua_dump_writer(lua_State *L, const void *p, size_t sz, void *ud) {
    (void)L;
    return bv_append((ByteVec *)ud, p, sz) ? 0 : 1;
}

static void lzpk_envelope_xor(uint8_t *buf, size_t len, uint64_t nonce) {
    uint64_t s = nonce ^ 0x5A45524449554D31ull;
    for (size_t i = 0; i < len; ++i) {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        buf[i] ^= (uint8_t)(s >> 33);
    }
}

static int compute_sha256(const uint8_t *data, size_t len, uint8_t out[32]) {
#if defined(_WIN32)
    BCRYPT_ALG_HANDLE alg = NULL;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0))) return 0;
    NTSTATUS st = BCryptHash(alg, NULL, 0, (PUCHAR)data, (ULONG)len, out, 32);
    BCryptCloseAlgorithmProvider(alg, 0);
    return BCRYPT_SUCCESS(st) ? 1 : 0;
#else
    (void)data; (void)len; memset(out, 0, 32); return 1;
#endif
}

static uint8_t *read_entire_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = (sz > 0) ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    buf[got] = 0;
    *out_len = got;
    return buf;
}

static int pack_stub_blocked(lua_State *L) {
    const char *name = lua_tostring(L, lua_upvalueindex(1));
    return luaL_error(L, "sandbox: '%s' is disabled during controller packing", name ? name : "api");
}

static int pack_stub_index(lua_State *L) {
    const char *mod = lua_tostring(L, lua_upvalueindex(1));
    const char *key = lua_tostring(L, 2);
    char label[96];
    snprintf(label, sizeof(label), "%s.%s", mod ? mod : "api", key ? key : "?");
    lua_pushstring(L, label);
    lua_pushcclosure(L, pack_stub_blocked, 1);
    return 1;
}

static void install_pack_client_stubs(lua_State *L) {
    /* Client plugins often probe `pcall(dll.load, ...)` or `pcall(io.open, ...)` at top-level.
       Providing non-nil dead stub tables lets `pcall(dll.load, ...)` return false cleanly
       instead of throwing `attempt to index a nil value (global 'dll')` before pcall runs,
       while still blocking 100% of native/FS/IO calls on the controller. */
    static const char *const kStubMods[] = { "dll", "fs", "io", "crypt_nt", "net", "webproxy_native", NULL };
    for (int i = 0; kStubMods[i]; ++i) {
        lua_newtable(L);
        lua_newtable(L);
        lua_pushstring(L, kStubMods[i]);
        lua_pushcclosure(L, pack_stub_index, 1);
        lua_setfield(L, -2, "__index");
        lua_setmetatable(L, -2);
        lua_setglobal(L, kStubMods[i]);
    }
}

LUAZ_API int luaz_pack_plugin(const char *luaz_path, const char *out_lzpkg_path,
                              const char *opt_dll_path, char *err_buf, size_t err_cap) {
    lua_State *L = luaz_newstate();
    if (!L) { snprintf(err_buf, err_cap, "cannot allocate VM"); return LUA_ERRMEM; }
    luaz_openlibs_ex(L, LUAZ_CAP_PLUGIN | LUAZ_CAP_M1DAS | LUAZ_CAP_JSON | LUAZ_CAP_CRYPTO | LUAZ_CAP_THEME);
    luaz_apply_sandbox(L, 4000000u);
    install_pack_client_stubs(L);

    /* 1. Compile .luaz text source into Lua 5.5.1 bytecode (forbid disguised raw binary bytecode) */
    if (luaL_loadfilex(L, luaz_path, "t") != LUA_OK) {
        snprintf(err_buf, err_cap, "compile error: %s", lua_tostring(L, -1));
        luaz_close(L);
        return LUA_ERRSYNTAX;
    }
    ByteVec bc = { NULL, 0, 0 };
    if (lua_dump(L, lua_dump_writer, &bc, 1) != 0) {
        free(bc.data);
        snprintf(err_buf, err_cap, "lua_dump failed");
        luaz_close(L);
        return LUA_ERRRUN;
    }

    /* 2. Execute chunk in sandboxed introspection state to extract plugin manifest + registered command UI options */
    char *manifest_json = NULL;
    size_t man_len = 0;
    int run_rc = lua_pcall(L, 0, 1, 0);
    if (run_rc != LUA_OK) {
        lua_pop(L, 1); /* pop error; still inspect any plugin.define() / register_command() already registered */
    }
    {
        const char *meta_code =
            "local ps = plugin.list() or {}\n"
            "local cs = m1das.list_commands() or {}\n"
            "if #ps > 0 or #cs > 0 then\n"
            "  return json.encode({ plugins = ps, commands = cs })\n"
            "end\n"
            "return nil";
        if (luaz_dostring(L, meta_code, "=pack_meta") == LUA_OK && lua_isstring(L, -1)) {
            const char *ms = lua_tolstring(L, -1, &man_len);
            manifest_json = (char *)malloc(man_len + 1);
            if (manifest_json) {
                memcpy(manifest_json, ms, man_len);
                manifest_json[man_len] = '\0';
            }
        }
    }
    if (!manifest_json) {
        /* Fallback valid JSON using json.encode so Windows backslashes are properly escaped */
        lua_getglobal(L, "json");
        lua_getfield(L, -1, "encode");
        lua_newtable(L);
        lua_pushstring(L, luaz_path);
        lua_setfield(L, -2, "source");
        if (lua_pcall(L, 1, 1, 0) == LUA_OK && lua_isstring(L, -1)) {
            const char *ms = lua_tolstring(L, -1, &man_len);
            manifest_json = (char *)malloc(man_len + 1);
            if (manifest_json) {
                memcpy(manifest_json, ms, man_len);
                manifest_json[man_len] = '\0';
            }
        }
    }
    luaz_close(L);

    if (!manifest_json) {
        manifest_json = (char *)malloc(32);
        if (!manifest_json) {
            free(bc.data);
            snprintf(err_buf, err_cap, "out of memory");
            return LUA_ERRMEM;
        }
        man_len = (size_t)snprintf(manifest_json, 32, "{}");
    }

    /* 3. Optional native DLL payload */
    uint8_t *dll_bytes = NULL;
    size_t dll_len = 0;
    if (opt_dll_path && opt_dll_path[0]) {
        dll_bytes = read_entire_file(opt_dll_path, &dll_len);
        if (!dll_bytes) {
            free(bc.data);
            free(manifest_json);
            snprintf(err_buf, err_cap, "cannot read native dll '%s'", opt_dll_path);
            return LUA_ERRFILE;
        }
    }

    size_t payload_total = man_len + bc.len + dll_len;
    uint8_t *payload = (uint8_t *)malloc(payload_total ? payload_total : 1);
    if (!payload) {
        free(bc.data); free(dll_bytes); free(manifest_json);
        snprintf(err_buf, err_cap, "out of memory");
        return LUA_ERRMEM;
    }

    memcpy(payload, manifest_json, man_len);
    memcpy(payload + man_len, bc.data, bc.len);
    if (dll_len > 0) memcpy(payload + man_len + bc.len, dll_bytes, dll_len);
    free(manifest_json);
    free(bc.data);
    free(dll_bytes);

    LzpkHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic[0] = LZPK_MAGIC_0; hdr.magic[1] = LZPK_MAGIC_1;
    hdr.magic[2] = LZPK_MAGIC_2; hdr.magic[3] = LZPK_MAGIC_3;
    hdr.version      = LZPK_VERSION;
    hdr.flags        = LZPK_FLAG_STRIPPED | LZPK_FLAG_ENVELOPE;
    hdr.manifest_len = (uint32_t)man_len;
    hdr.bytecode_len = (uint32_t)(payload_total - man_len - dll_len);
    hdr.dll_len      = (uint32_t)dll_len;
#if defined(_WIN32)
    BCryptGenRandom(NULL, (PUCHAR)&hdr.nonce, sizeof(hdr.nonce), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
#else
    hdr.nonce = 0x1122334455667788ull;
#endif

    /* Encode bytecode section inside LZPK envelope so compiled chunk is protected in transit */
    lzpk_envelope_xor(payload + man_len, hdr.bytecode_len, hdr.nonce);
    compute_sha256(payload, payload_total, hdr.sha256);

    FILE *out = fopen(out_lzpkg_path, "wb");
    if (!out) {
        free(payload);
        snprintf(err_buf, err_cap, "cannot write '%s'", out_lzpkg_path);
        return LUA_ERRFILE;
    }
    fwrite(&hdr, 1, sizeof(hdr), out);
    fwrite(payload, 1, payload_total, out);
    fclose(out);
    free(payload);
    if (err_buf && err_cap > 0) err_buf[0] = '\0';
    return LUA_OK;
}

LUAZ_API int luaz_inspect_package(const char *lzpkg_path, char *manifest_out, size_t manifest_cap,
                                  char *err_buf, size_t err_cap) {
    size_t fsz = 0;
    uint8_t *raw = read_entire_file(lzpkg_path, &fsz);
    if (!raw || fsz < sizeof(LzpkHeader)) {
        free(raw);
        snprintf(err_buf, err_cap, "invalid or unreadable .lzpkg file");
        return LUA_ERRFILE;
    }
    LzpkHeader hdr;
    memcpy(&hdr, raw, sizeof(hdr));
    if (memcmp(hdr.magic, "LZPK", 4) != 0 || hdr.version != LZPK_VERSION) {
        free(raw);
        snprintf(err_buf, err_cap, "not a valid LZPK v1 package");
        return LUA_ERRSYNTAX;
    }
    size_t body_len = fsz - sizeof(LzpkHeader);
    if ((size_t)hdr.manifest_len + (size_t)hdr.bytecode_len + (size_t)hdr.dll_len != body_len) {
        free(raw);
        snprintf(err_buf, err_cap, "corrupt LZPK section lengths");
        return LUA_ERRSYNTAX;
    }
    uint8_t digest[32] = { 0 };
    compute_sha256(raw + sizeof(LzpkHeader), body_len, digest);
    if (memcmp(digest, hdr.sha256, 32) != 0) {
        free(raw);
        snprintf(err_buf, err_cap, "LZPK SHA-256 integrity check failed");
        return LUA_ERRSYNTAX;
    }

    if (manifest_out && manifest_cap > 0) {
        size_t cp = (hdr.manifest_len < manifest_cap - 1) ? hdr.manifest_len : (manifest_cap - 1);
        memcpy(manifest_out, raw + sizeof(LzpkHeader), cp);
        manifest_out[cp] = '\0';
    }
    free(raw);
    return LUA_OK;
}

LUAZ_API int luaz_load_package_bytes(lua_State *L, const uint8_t *raw, size_t fsz, const char *chunk_name) {
    if (!raw || fsz < sizeof(LzpkHeader)) {
        lua_pushstring(L, "luaz_load_package: invalid buffer");
        return LUA_ERRSYNTAX;
    }
    LzpkHeader hdr;
    memcpy(&hdr, raw, sizeof(hdr));
    if (memcmp(hdr.magic, "LZPK", 4) != 0 || hdr.version != LZPK_VERSION) {
        lua_pushstring(L, "luaz_load_package: invalid LZPK magic/version");
        return LUA_ERRSYNTAX;
    }
    size_t body_len = fsz - sizeof(LzpkHeader);
    if ((size_t)hdr.manifest_len + (size_t)hdr.bytecode_len + (size_t)hdr.dll_len != body_len) {
        lua_pushstring(L, "luaz_load_package: corrupt LZPK lengths");
        return LUA_ERRSYNTAX;
    }
    uint8_t digest[32] = { 0 };
    compute_sha256(raw + sizeof(LzpkHeader), body_len, digest);
    if (memcmp(digest, hdr.sha256, 32) != 0) {
        lua_pushstring(L, "luaz_load_package: SHA-256 verification failed");
        return LUA_ERRSYNTAX;
    }

    uint8_t *bc = (uint8_t *)malloc(hdr.bytecode_len ? hdr.bytecode_len : 1);
    if (!bc) { lua_pushstring(L, "out of memory"); return LUA_ERRMEM; }
    memcpy(bc, raw + sizeof(LzpkHeader) + hdr.manifest_len, hdr.bytecode_len);
    if (hdr.flags & LZPK_FLAG_ENVELOPE) {
        lzpk_envelope_xor(bc, hdr.bytecode_len, hdr.nonce);
    }

    int st = luaL_loadbufferx(L, (const char *)bc, hdr.bytecode_len,
                              chunk_name ? chunk_name : "=@lzpkg", "b");
    free(bc);
    if (st != LUA_OK) return st;
    return lua_pcall(L, 0, 1, 0);
}

LUAZ_API int luaz_load_package(lua_State *L, const char *lzpkg_path) {
    size_t fsz = 0;
    uint8_t *raw = read_entire_file(lzpkg_path, &fsz);
    if (!raw) {
        lua_pushfstring(L, "cannot open '%s'", lzpkg_path);
        return LUA_ERRFILE;
    }
    int st = luaz_load_package_bytes(L, raw, fsz, lzpkg_path);
    free(raw);
    return st;
}
