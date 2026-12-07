/*
** Luaz Native JSON Codec (`json.encode` / `json.decode`)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
*/

#define LUAZ_BUILD_DLL
#include "luaz.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define JSON_MAX_DEPTH 64

/* ---------- Encoder ---------- */

typedef struct JsonBuf {
    char  *data;
    size_t len;
    size_t cap;
} JsonBuf;

static int jb_reserve(JsonBuf *B, size_t extra) {
    if (B->len + extra <= B->cap) return 1;
    size_t ncap = B->cap ? B->cap * 2 : 512;
    while (ncap < B->len + extra) ncap *= 2;
    char *nd = (char *)realloc(B->data, ncap);
    if (!nd) return 0;
    B->data = nd;
    B->cap = ncap;
    return 1;
}

static int jb_char(JsonBuf *B, char c) {
    if (!jb_reserve(B, 1)) return 0;
    B->data[B->len++] = c;
    return 1;
}

static int jb_lstr(JsonBuf *B, const char *s, size_t n) {
    if (!jb_reserve(B, n)) return 0;
    if (n > 0) memcpy(B->data + B->len, s, n);
    B->len += n;
    return 1;
}

static int jb_str(JsonBuf *B, const char *s) {
    return jb_lstr(B, s, strlen(s));
}

static int buf_append_escaped(JsonBuf *B, const char *s, size_t len) {
    if (!jb_char(B, '"')) return 0;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)s[i];
        int ok = 1;
        switch (c) {
        case '"':  ok = jb_lstr(B, "\\\"", 2); break;
        case '\\': ok = jb_lstr(B, "\\\\", 2); break;
        case '\b': ok = jb_lstr(B, "\\b",  2); break;
        case '\f': ok = jb_lstr(B, "\\f",  2); break;
        case '\n': ok = jb_lstr(B, "\\n",  2); break;
        case '\r': ok = jb_lstr(B, "\\r",  2); break;
        case '\t': ok = jb_lstr(B, "\\t",  2); break;
        default:
            if (c < 0x20) {
                char hex[8];
                int n = snprintf(hex, sizeof(hex), "\\u%04x", c);
                ok = jb_lstr(B, hex, (size_t)n);
            } else {
                ok = jb_char(B, (char)c);
            }
            break;
        }
        if (!ok) return 0;
    }
    return jb_char(B, '"');
}

static int is_array_table(lua_State *L, int idx, lua_Integer *out_len) {
    lua_Integer max_k = 0;
    lua_Integer count = 0;
    lua_pushnil(L);
    while (lua_next(L, idx) != 0) {
        lua_pop(L, 1);
        if (!lua_isinteger(L, -1)) {
            lua_pop(L, 1);
            return 0;
        }
        lua_Integer k = lua_tointeger(L, -1);
        if (k <= 0) {
            lua_pop(L, 1);
            return 0;
        }
        if (k > max_k) max_k = k;
        count++;
    }
    if (count == 0) { *out_len = 0; return 0; } /* empty table encodes as {} */
    if (max_k != count) return 0;
    *out_len = count;
    return 1;
}

static int encode_value(lua_State *L, int idx, JsonBuf *B, int depth, char *err_buf, size_t err_cap) {
    if (depth > JSON_MAX_DEPTH) {
        snprintf(err_buf, err_cap, "json.encode: maximum nesting depth exceeded");
        return 0;
    }
    idx = lua_absindex(L, idx);
    int t = lua_type(L, idx);
    switch (t) {
    case LUA_TNIL:
        if (!jb_lstr(B, "null", 4)) goto oom;
        break;
    case LUA_TBOOLEAN:
        if (lua_toboolean(L, idx)) { if (!jb_lstr(B, "true", 4)) goto oom; }
        else                       { if (!jb_lstr(B, "false", 5)) goto oom; }
        break;
    case LUA_TNUMBER:
        if (lua_isinteger(L, idx)) {
            char num[64];
            int n = snprintf(num, sizeof(num), "%lld", (long long)lua_tointeger(L, idx));
            if (!jb_lstr(B, num, (size_t)n)) goto oom;
        } else {
            double d = (double)lua_tonumber(L, idx);
            if (!isfinite(d)) {
                if (!jb_lstr(B, "null", 4)) goto oom;
            } else {
                char num[64];
                int n = snprintf(num, sizeof(num), "%.14g", d);
                if (!jb_lstr(B, num, (size_t)n)) goto oom;
            }
        }
        break;
    case LUA_TSTRING: {
        size_t len = 0;
        const char *s = lua_tolstring(L, idx, &len);
        if (!buf_append_escaped(B, s, len)) goto oom;
        break;
    }
    case LUA_TTABLE: {
        luaL_checkstack(L, 4, "json.encode stack overflow");
        lua_Integer arr_len = 0;
        if (is_array_table(L, idx, &arr_len)) {
            if (!jb_char(B, '[')) goto oom;
            for (lua_Integer i = 1; i <= arr_len; ++i) {
                if (i > 1 && !jb_char(B, ',')) goto oom;
                lua_geti(L, idx, i);
                int ok = encode_value(L, -1, B, depth + 1, err_buf, err_cap);
                lua_pop(L, 1);
                if (!ok) return 0;
            }
            if (!jb_char(B, ']')) goto oom;
        } else {
            if (!jb_char(B, '{')) goto oom;
            int first = 1;
            lua_pushnil(L);
            while (lua_next(L, idx) != 0) {
                if (lua_type(L, -2) == LUA_TSTRING) {
                    if (!first && !jb_char(B, ',')) { lua_pop(L, 2); goto oom; }
                    first = 0;
                    size_t klen = 0;
                    const char *k = lua_tolstring(L, -2, &klen);
                    if (!buf_append_escaped(B, k, klen) || !jb_char(B, ':')) { lua_pop(L, 2); goto oom; }
                    if (!encode_value(L, -1, B, depth + 1, err_buf, err_cap)) { lua_pop(L, 2); return 0; }
                }
                lua_pop(L, 1);
            }
            if (!jb_char(B, '}')) goto oom;
        }
        break;
    }
    default:
        snprintf(err_buf, err_cap, "json.encode: unsupported type '%s'", lua_typename(L, t));
        return 0;
    }
    return 1;
oom:
    snprintf(err_buf, err_cap, "json.encode: out of memory");
    return 0;
}

static int l_json_encode(lua_State *L) {
    luaL_checkany(L, 1);
    JsonBuf B = { NULL, 0, 0 };
    char err_buf[256] = { 0 };
    if (!encode_value(L, 1, &B, 0, err_buf, sizeof(err_buf))) {
        free(B.data);
        return luaL_error(L, "%s", err_buf[0] ? err_buf : "json.encode failed");
    }
    lua_pushlstring(L, B.data ? B.data : "", B.len);
    free(B.data);
    return 1;
}

/* ---------- Decoder ---------- */

typedef struct JsonParser {
    lua_State  *L;
    const char *s;
    size_t      len;
    size_t      pos;
    int         depth;
} JsonParser;

static void skip_ws(JsonParser *p) {
    while (p->pos < p->len) {
        unsigned char c = (unsigned char)p->s[p->pos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') p->pos++;
        else break;
    }
}

static void parse_value(JsonParser *p);

static void parse_string(JsonParser *p) {
    if (p->pos >= p->len || p->s[p->pos] != '"') {
        luaL_error(p->L, "json.decode: expected '\"' at byte %zu", p->pos);
    }
    p->pos++;
    luaL_Buffer B;
    luaL_buffinit(p->L, &B);
    while (p->pos < p->len) {
        char c = p->s[p->pos++];
        if (c == '"') {
            luaL_pushresult(&B);
            return;
        }
        if (c == '\\') {
            if (p->pos >= p->len) luaL_error(p->L, "json.decode: truncated escape");
            char e = p->s[p->pos++];
            switch (e) {
            case '"':  luaL_addchar(&B, '"');  break;
            case '\\': luaL_addchar(&B, '\\'); break;
            case '/':  luaL_addchar(&B, '/');  break;
            case 'b':  luaL_addchar(&B, '\b'); break;
            case 'f':  luaL_addchar(&B, '\f'); break;
            case 'n':  luaL_addchar(&B, '\n'); break;
            case 'r':  luaL_addchar(&B, '\r'); break;
            case 't':  luaL_addchar(&B, '\t'); break;
            case 'u': {
                if (p->pos + 4 > p->len) luaL_error(p->L, "json.decode: bad \\u escape");
                unsigned cp = 0;
                for (int i = 0; i < 4; ++i) {
                    char h = p->s[p->pos++];
                    cp <<= 4;
                    if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                    else luaL_error(p->L, "json.decode: invalid hex in \\u escape");
                }
                if (cp < 0x80) {
                    luaL_addchar(&B, (char)cp);
                } else if (cp < 0x800) {
                    luaL_addchar(&B, (char)(0xC0 | (cp >> 6)));
                    luaL_addchar(&B, (char)(0x80 | (cp & 0x3F)));
                } else {
                    luaL_addchar(&B, (char)(0xE0 | (cp >> 12)));
                    luaL_addchar(&B, (char)(0x80 | ((cp >> 6) & 0x3F)));
                    luaL_addchar(&B, (char)(0x80 | (cp & 0x3F)));
                }
                break;
            }
            default:
                luaL_error(p->L, "json.decode: invalid escape '\\%c'", e);
            }
        } else {
            luaL_addchar(&B, c);
        }
    }
    luaL_error(p->L, "json.decode: unterminated string");
}

static void parse_number(JsonParser *p) {
    size_t start = p->pos;
    int is_float = 0;
    if (p->s[p->pos] == '-') p->pos++;
    while (p->pos < p->len && isdigit((unsigned char)p->s[p->pos])) p->pos++;
    if (p->pos < p->len && p->s[p->pos] == '.') {
        is_float = 1;
        p->pos++;
        while (p->pos < p->len && isdigit((unsigned char)p->s[p->pos])) p->pos++;
    }
    if (p->pos < p->len && (p->s[p->pos] == 'e' || p->s[p->pos] == 'E')) {
        is_float = 1;
        p->pos++;
        if (p->pos < p->len && (p->s[p->pos] == '+' || p->s[p->pos] == '-')) p->pos++;
        while (p->pos < p->len && isdigit((unsigned char)p->s[p->pos])) p->pos++;
    }
    char tmp[128];
    size_t n = p->pos - start;
    if (n == 0 || n >= sizeof(tmp)) luaL_error(p->L, "json.decode: invalid number at %zu", start);
    memcpy(tmp, p->s + start, n);
    tmp[n] = '\0';
    if (!is_float) {
        char *ep = NULL;
        long long iv = strtoll(tmp, &ep, 10);
        if (ep && *ep == '\0') {
            lua_pushinteger(p->L, (lua_Integer)iv);
            return;
        }
    }
    lua_pushnumber(p->L, strtod(tmp, NULL));
}

static void parse_array(JsonParser *p) {
    p->pos++; /* '[' */
    lua_newtable(p->L);
    skip_ws(p);
    if (p->pos < p->len && p->s[p->pos] == ']') { p->pos++; return; }
    lua_Integer idx = 1;
    for (;;) {
        skip_ws(p);
        parse_value(p);
        lua_seti(p->L, -2, idx++);
        skip_ws(p);
        if (p->pos >= p->len) luaL_error(p->L, "json.decode: unterminated array");
        if (p->s[p->pos] == ']') { p->pos++; return; }
        if (p->s[p->pos] != ',') luaL_error(p->L, "json.decode: expected ',' or ']' at %zu", p->pos);
        p->pos++;
    }
}

static void parse_object(JsonParser *p) {
    p->pos++; /* '{' */
    lua_newtable(p->L);
    skip_ws(p);
    if (p->pos < p->len && p->s[p->pos] == '}') { p->pos++; return; }
    for (;;) {
        skip_ws(p);
        parse_string(p);
        skip_ws(p);
        if (p->pos >= p->len || p->s[p->pos] != ':') {
            luaL_error(p->L, "json.decode: expected ':' at %zu", p->pos);
        }
        p->pos++;
        skip_ws(p);
        parse_value(p);
        lua_settable(p->L, -3);
        skip_ws(p);
        if (p->pos >= p->len) luaL_error(p->L, "json.decode: unterminated object");
        if (p->s[p->pos] == '}') { p->pos++; return; }
        if (p->s[p->pos] != ',') luaL_error(p->L, "json.decode: expected ',' or '}' at %zu", p->pos);
        p->pos++;
    }
}

static void parse_value(JsonParser *p) {
    if (++p->depth > JSON_MAX_DEPTH) luaL_error(p->L, "json.decode: max depth exceeded");
    skip_ws(p);
    if (p->pos >= p->len) luaL_error(p->L, "json.decode: unexpected end of input");
    char c = p->s[p->pos];
    if (c == '"') {
        parse_string(p);
    } else if (c == '{') {
        parse_object(p);
    } else if (c == '[') {
        parse_array(p);
    } else if (c == '-' || isdigit((unsigned char)c)) {
        parse_number(p);
    } else if (p->pos + 4 <= p->len && memcmp(p->s + p->pos, "true", 4) == 0) {
        p->pos += 4;
        lua_pushboolean(p->L, 1);
    } else if (p->pos + 5 <= p->len && memcmp(p->s + p->pos, "false", 5) == 0) {
        p->pos += 5;
        lua_pushboolean(p->L, 0);
    } else if (p->pos + 4 <= p->len && memcmp(p->s + p->pos, "null", 4) == 0) {
        p->pos += 4;
        lua_pushnil(p->L);
    } else {
        luaL_error(p->L, "json.decode: unexpected char '%c' at %zu", c, p->pos);
    }
    p->depth--;
}

static int l_json_decode(lua_State *L) {
    size_t len = 0;
    const char *s = luaL_checklstring(L, 1, &len);
    JsonParser p = { L, s, len, 0, 0 };
    parse_value(&p);
    skip_ws(&p);
    if (p.pos != p.len) {
        return luaL_error(L, "json.decode: trailing garbage at byte %zu", p.pos);
    }
    return 1;
}

static const luaL_Reg json_funcs[] = {
    { "encode", l_json_encode },
    { "decode", l_json_decode },
    { NULL, NULL }
};

LUAZ_API int luaopen_luaz_json(lua_State *L) {
    luaL_newlib(L, json_funcs);
    return 1;
}
