/*
** Luaz Command-Line Interface (`luaz.exe`)
** Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
*/

#ifndef LUAZ_USE_DLL
#define LUAZ_USE_DLL
#endif
#include "luaz.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(void) {
    printf(
        "%s — Zerdium Custom Scripting Runtime\n"
        "License: ZEC-1.0 (Free non-commercial; commercial use exclusively on Zerdium)\n\n"
        "Usage:\n"
        "  luaz <script.luaz> [args...]                Run a .luaz script\n"
        "  luaz -e \"<code>\"                            Execute inline Luaz snippet\n"
        "  luaz --check <file.luaz>                    Validate syntax without executing\n"
        "  luaz --pack <in.luaz> <out.lzpkg> [dll]     Compile .luaz into .lzpkg binary package\n"
        "  luaz --inspect <file.lzpkg>                 Verify SHA-256 and print .lzpkg manifest JSON\n"
        "  luaz --run-pkg <file.lzpkg>                 Load and execute a compiled .lzpkg package\n"
        "  luaz --check-theme <file.ztheme>            Validate a .ztheme theme file\n"
        "  luaz --pack-theme <in.ztheme> <out.ztheme>  Compile .ztheme into binary ZTHM v1\n"
        "  luaz --describe-api                         Print full JSON API catalog (AI-friendly)\n"
        "  luaz --new-plugin <id> [out.luaz]           Scaffold a .luaz plugin template\n"
        "  luaz --version                              Show Luaz & Lua base version\n"
        "  luaz                                        Start interactive REPL\n",
        luaz_version()
    );
}

static int scaffold_plugin(const char *id, const char *out_path) {
    char default_path[260];
    if (!out_path || !out_path[0]) {
        snprintf(default_path, sizeof(default_path), "%s.luaz", id);
        out_path = default_path;
    }
    FILE *f = fopen(out_path, "wb");
    if (!f) {
        fprintf(stderr, "luaz: cannot write '%s'\n", out_path);
        return 1;
    }
    fprintf(f,
        "-- M1das Luaz Plugin: %s\n"
        "-- Run: luaz %s\n\n"
        "return plugin.define({\n"
        "    id = \"%s\",\n"
        "    name = \"%s Plugin\",\n"
        "    version = \"1.0.0\",\n"
        "    author = \"Zerdium Developer\",\n"
        "    description = \"Custom M1das remote access plugin written in Luaz (.luaz)\",\n"
        "    permissions = { \"m1das.log\", \"m1das.commands\" },\n\n"
        "    on_load = function(self)\n"
        "        m1das.log(\"info\", \"Loaded plugin \" .. self.id .. \" v\" .. self.version)\n"
        "        m1das.register_command(\"%s.ping\", function(args)\n"
        "            return { ok = true, plugin = self.id, echo = args }\n"
        "        end, \"Health check command for %s\")\n"
        "    end,\n\n"
        "    on_client_connect = function(client)\n"
        "        m1das.log(\"info\", \"Client connected: \" .. tostring(client.hostname or client.ip))\n"
        "    end,\n\n"
        "    on_unload = function(self)\n"
        "        m1das.log(\"info\", \"Unloaded plugin \" .. self.id)\n"
        "    end,\n\n"
        "    exports = {\n"
        "        status = function() return { active = true, id = \"%s\" } end\n"
        "    }\n"
        "})\n",
        id, out_path, id, id, id, id, id
    );
    fclose(f);
    printf("Created plugin scaffold: %s\n", out_path);
    return 0;
}

static void push_args(lua_State *L, int argc, char **argv, int script_idx) {
    lua_newtable(L);
    for (int i = 0; i < argc; ++i) {
        lua_pushstring(L, argv[i]);
        lua_seti(L, -2, i - script_idx);
    }
    lua_setglobal(L, "arg");
}

static int run_repl(lua_State *L) {
    printf("%s (Zerdium LLC) — type 'exit' or Ctrl+Z to quit\n", luaz_version());
    char line[4096];
    for (;;) {
        printf("luaz> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        size_t n = strlen(line);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = '\0';
        if (n == 0) continue;
        if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0) break;

        /* Try as expression first (`return <line>`), fallback to statement */
        char expr[4120];
        snprintf(expr, sizeof(expr), "return %s", line);
        int status = luaL_loadbuffer(L, expr, strlen(expr), "=stdin");
        if (status != LUA_OK) {
            lua_pop(L, 1);
            status = luaL_loadbuffer(L, line, n, "=stdin");
        }
        if (status == LUA_OK) {
            int base = lua_gettop(L) - 1;
            status = lua_pcall(L, 0, LUA_MULTRET, 0);
            if (status == LUA_OK) {
                int nres = lua_gettop(L) - base;
                for (int i = 1; i <= nres; ++i) {
                    const char *s = luaL_tolstring(L, base + i, NULL);
                    printf("%s%s", s ? s : "nil", (i < nres) ? "\t" : "\n");
                    lua_pop(L, 1);
                }
                lua_settop(L, base);
            }
        }
        if (status != LUA_OK) {
            fprintf(stderr, "error: %s\n", lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2) {
        if (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "-v") == 0) {
            printf("%s\n", luaz_version());
            return 0;
        }
        if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
            print_usage();
            return 0;
        }
        if (strcmp(argv[1], "--describe-api") == 0) {
            fputs(luaz_api_metadata_json(), stdout);
            return 0;
        }
        if (strcmp(argv[1], "--new-plugin") == 0) {
            if (argc < 3) {
                fprintf(stderr, "Usage: luaz --new-plugin <plugin_id> [output.luaz]\n");
                return 1;
            }
            return scaffold_plugin(argv[2], argc >= 4 ? argv[3] : NULL);
        }
        if (strcmp(argv[1], "--pack") == 0) {
            if (argc < 4) {
                fprintf(stderr, "Usage: luaz --pack <in.luaz> <out.lzpkg> [optional.dll]\n");
                return 1;
            }
            char err[512] = { 0 };
            int st = luaz_pack_plugin(argv[2], argv[3], argc >= 5 ? argv[4] : NULL, err, sizeof(err));
            if (st != LUA_OK) { fprintf(stderr, "pack error: %s\n", err); return 1; }
            printf("Packed %s -> %s\n", argv[2], argv[3]);
            return 0;
        }
        if (strcmp(argv[1], "--inspect") == 0) {
            if (argc < 3) {
                fprintf(stderr, "Usage: luaz --inspect <file.lzpkg>\n");
                return 1;
            }
            char man[16384] = { 0 }, err[512] = { 0 };
            int st = luaz_inspect_package(argv[2], man, sizeof(man), err, sizeof(err));
            if (st != LUA_OK) { fprintf(stderr, "inspect error: %s\n", err); return 1; }
            printf("%s\n", man);
            return 0;
        }
    }

    lua_State *L = luaz_newstate();
    if (!L) {
        fprintf(stderr, "luaz: cannot create Lua state\n");
        return 1;
    }
    luaz_openlibs(L);

    int rc = 0;
    if (argc < 2) {
        rc = run_repl(L);
    } else if (strcmp(argv[1], "--run-pkg") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Usage: luaz --run-pkg <file.lzpkg>\n");
            rc = 1;
        } else {
            push_args(L, argc, argv, 2);
            if (luaz_load_package(L, argv[2]) != LUA_OK) {
                fprintf(stderr, "luaz pkg error: %s\n", lua_tostring(L, -1));
                rc = 1;
            }
        }
    } else if (strcmp(argv[1], "--check-theme") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Usage: luaz --check-theme <file.ztheme>\n");
            rc = 1;
        } else {
            lua_getglobal(L, "theme");
            lua_getfield(L, -1, "load");
            lua_pushstring(L, argv[2]);
            if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
                fprintf(stderr, "THEME ERROR: %s\n", lua_tostring(L, -1));
                rc = 1;
            } else {
                lua_getfield(L, -1, "name");
                lua_getfield(L, -2, "mode");
                printf("OK THEME: %s (%s)\n", lua_tostring(L, -2), lua_tostring(L, -1));
            }
        }
    } else if (strcmp(argv[1], "--pack-theme") == 0) {
        if (argc < 4) {
            fprintf(stderr, "Usage: luaz --pack-theme <in.ztheme> <out.ztheme>\n");
            rc = 1;
        } else {
            lua_getglobal(L, "theme");
            lua_getfield(L, -1, "pack");
            lua_pushstring(L, argv[2]);
            lua_pushstring(L, argv[3]);
            if (lua_pcall(L, 2, 1, 0) != LUA_OK) {
                fprintf(stderr, "THEME PACK ERROR: %s\n", lua_tostring(L, -1));
                rc = 1;
            } else {
                printf("Packed ZTHM theme: %s -> %s\n", argv[2], argv[3]);
            }
        }
    } else if (strcmp(argv[1], "--check") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Usage: luaz --check <file.luaz>\n");
            rc = 1;
        } else {
            char err[1024] = { 0 };
            if (luaz_check_syntax(L, argv[2], err, sizeof(err)) == LUA_OK) {
                printf("OK: %s\n", argv[2]);
                rc = 0;
            } else {
                fprintf(stderr, "SYNTAX ERROR: %s\n", err);
                rc = 1;
            }
        }
    } else if (strcmp(argv[1], "-e") == 0) {
        if (argc < 3) {
            fprintf(stderr, "luaz: -e requires a code string\n");
            rc = 1;
        } else {
            push_args(L, argc, argv, 2);
            if (luaz_dostring(L, argv[2], "=(command line)") != LUA_OK) {
                fprintf(stderr, "luaz error: %s\n", lua_tostring(L, -1));
                rc = 1;
            }
        }
    } else {
        push_args(L, argc, argv, 1);
        if (luaz_dofile(L, argv[1]) != LUA_OK) {
            fprintf(stderr, "luaz error: %s\n", lua_tostring(L, -1));
            rc = 1;
        }
    }

    luaz_close(L);
    return rc;
}
