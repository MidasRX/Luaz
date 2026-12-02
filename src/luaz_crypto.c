/*
** Luaz Native Cryptography Library (`crypto` — Windows CNG / BCrypt + M1das comms_magic)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
*/

#define LUAZ_BUILD_DLL
#include "luaz.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
  #include <bcrypt.h>
  #pragma comment(lib, "bcrypt.lib")
#endif

static const char HEX_DIGITS[] = "0123456789abcdef";

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int l_crypto_to_hex(lua_State *L) {
    size_t len = 0;
    const unsigned char *data = (const unsigned char *)luaL_checklstring(L, 1, &len);
    char *out = (char *)malloc(len * 2 + 1);
    if (!out) return luaL_error(L, "out of memory");
    for (size_t i = 0; i < len; ++i) {
        out[i * 2]     = HEX_DIGITS[data[i] >> 4];
        out[i * 2 + 1] = HEX_DIGITS[data[i] & 0x0F];
    }
    lua_pushlstring(L, out, len * 2);
    free(out);
    return 1;
}

static int l_crypto_from_hex(lua_State *L) {
    size_t len = 0;
    const char *hex = luaL_checklstring(L, 1, &len);
    if (len % 2 != 0) return luaL_error(L, "crypto.from_hex: odd hex length");
    size_t out_len = len / 2;
    unsigned char *out = (unsigned char *)malloc(out_len + 1);
    if (!out) return luaL_error(L, "out of memory");
    for (size_t i = 0; i < out_len; ++i) {
        int hi = hex_nibble(hex[i * 2]);
        int lo = hex_nibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) {
            free(out);
            return luaL_error(L, "crypto.from_hex: invalid hex char");
        }
        out[i] = (unsigned char)((hi << 4) | lo);
    }
    lua_pushlstring(L, (const char *)out, out_len);
    free(out);
    return 1;
}

static int l_crypto_sha256(lua_State *L) {
    size_t len = 0;
    const unsigned char *data = (const unsigned char *)luaL_checklstring(L, 1, &len);
#if defined(_WIN32)
    BCRYPT_ALG_HANDLE alg = NULL;
    unsigned char digest[32] = { 0 };
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0))) {
        return luaL_error(L, "crypto.sha256: BCryptOpenAlgorithmProvider failed");
    }
    NTSTATUS st = BCryptHash(alg, NULL, 0, (PUCHAR)data, (ULONG)len, digest, sizeof(digest));
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!BCRYPT_SUCCESS(st)) {
        return luaL_error(L, "crypto.sha256: BCryptHash failed");
    }
    char hex[65];
    for (int i = 0; i < 32; ++i) {
        hex[i * 2]     = HEX_DIGITS[digest[i] >> 4];
        hex[i * 2 + 1] = HEX_DIGITS[digest[i] & 0x0F];
    }
    hex[64] = '\0';
    lua_pushlstring(L, hex, 64);
    return 1;
#else
    return luaL_error(L, "crypto.sha256 requires Windows CNG");
#endif
}

static int l_crypto_random_bytes(lua_State *L) {
    lua_Integer n = luaL_checkinteger(L, 1);
    if (n <= 0 || n > 1048576) return luaL_error(L, "crypto.random_bytes: size must be 1..1048576");
    unsigned char *buf = (unsigned char *)malloc((size_t)n);
    if (!buf) return luaL_error(L, "out of memory");
#if defined(_WIN32)
    if (!BCRYPT_SUCCESS(BCryptGenRandom(NULL, buf, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG))) {
        free(buf);
        return luaL_error(L, "crypto.random_bytes: BCryptGenRandom failed");
    }
#endif
    lua_pushlstring(L, (const char *)buf, (size_t)n);
    free(buf);
    return 1;
}

static int l_crypto_comms_magic(lua_State *L) {
    /* Exact M1das Fleet PSK prelude magic: FNV-1a seeded with 0x4D314453 ("M1DS") */
    size_t klen = 0, clen = 0, slen = 0;
    const uint8_t *key = (const uint8_t *)luaL_checklstring(L, 1, &klen);
    const uint8_t *cn  = (const uint8_t *)luaL_checklstring(L, 2, &clen);
    const uint8_t *sn  = (const uint8_t *)luaL_checklstring(L, 3, &slen);
    if (klen != 32 || clen != 16 || slen != 16) {
        return luaL_error(L, "crypto.comms_magic expects (key[32], clientNonce[16], serverNonce[16])");
    }
    uint32_t h = 0x4D314453u;
    for (size_t i = 0; i < 32; ++i) { h ^= key[i]; h *= 16777619u; }
    for (size_t i = 0; i < 16; ++i) { h ^= cn[i];  h *= 16777619u; }
    for (size_t i = 0; i < 16; ++i) { h ^= sn[i];  h *= 16777619u; }
    lua_pushinteger(L, (lua_Integer)h);
    return 1;
}

static const luaL_Reg crypto_funcs[] = {
    { "sha256",       l_crypto_sha256       },
    { "random_bytes", l_crypto_random_bytes },
    { "to_hex",       l_crypto_to_hex       },
    { "from_hex",     l_crypto_from_hex     },
    { "comms_magic",  l_crypto_comms_magic  },
    { NULL, NULL }
};

LUAZ_API int luaopen_luaz_crypto(lua_State *L) {
    luaL_newlib(L, crypto_funcs);
    return 1;
}
