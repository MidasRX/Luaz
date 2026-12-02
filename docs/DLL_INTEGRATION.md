# Native Win64 DLL Integration (`dll.*`)

Luaz provides **two complementary ways** to integrate native Windows DLLs into `.luaz` scripts and M1das plugins:

1. **Direct Win32 / C Export FFI (`dll.load` + `dll.bind` + `dll.buffer`)** — Call any Win32 or plain C DLL export with zero glue code.
2. **Native C/C++ Luaz Plugin DLLs (`dll.load_plugin`)** — Author high-speed C/C++ extensions with full Lua 5.5.1 C API access using [`include/luaz_plugin_abi.h`](../include/luaz_plugin_abi.h).

---

## 1. Dynamic Win64 FFI (`dll.load` & `dll.bind`)

### Loading and Binding Exports

```lua
local k32 = assert(dll.load("kernel32.dll"))
local GetCurrentProcessId = k32:bind("GetCurrentProcessId", "u32()")
local GetTickCount64      = k32:bind("GetTickCount64", "u64()")

print("PID:", GetCurrentProcessId())
print("Uptime (ms):", GetTickCount64())
```

### Signature Grammar

`"<return_type>(<arg1_type>, <arg2_type>, ...)"` (up to **8 arguments**, Microsoft x64 ABI):

| Type Token | C / Win64 Type | Lua Representation |
| :--- | :--- | :--- |
| `void` | `void` (return only) | no return value |
| `bool` | `BOOL` / `bool` | `boolean` |
| `i32` / `int` | `int32_t` | `integer` |
| `u32` / `uint` | `uint32_t` | `integer` |
| `i64` | `int64_t` | `integer` |
| `u64` | `uint64_t` | `integer` |
| `f64` / `double` | `double` | `number` |
| `ptr` | `void*` | `dll.buffer`, integer address, lightuserdata, or `nil` |
| `str` / `cstr` | `const char*` | UTF-8 / ANSI `string` or `nil` |
| `wstr` | `const wchar_t*` | Automatic UTF-8 ↔ UTF-16LE conversion (`*W` Win32 APIs) |

> Bound functions retain an internal GC reference to their parent `LuazDllHandle`, preventing premature `FreeLibrary` while the function is still reachable.

### Safe Native Memory Buffers (`dll.buffer`)

Use `dll.buffer(size_or_bytes)` whenever a C or Win32 function writes into an output pointer:

```lua
local lib = assert(dll.load("bin\\sample_native_plugin.dll"))
local fill_greeting = lib:bind("luaz_c_fill_greeting", "i32(ptr, u32, str)")

local buf = dll.buffer(128)
local n = fill_greeting(buf, buf:size(), "Zerdium")
print("Bytes:", n, "Text:", buf:read_str(0))
```

All buffer reads/writes (`read_u32`, `write_u32`, `read_u64`, `write_u64`, `read_str`, `write_str`, `read_wstr`, `to_bytes`) are bounds-checked and automatically freed by GC.

---

## 2. Writing Native C/C++ Luaz Plugin DLLs (`dll.load_plugin`)

For performance-critical code (video/audio processing, crypto, COM/D3D11, complex structs, M1das modules), author a native C/C++ DLL using [`include/luaz_plugin_abi.h`](../include/luaz_plugin_abi.h).

### Minimal C++ Plugin Example

```cpp
#define LUA_BUILD_AS_DLL
#include "luaz_plugin_abi.h"

static const LuazPluginInfo g_info = {
    LUAZ_PLUGIN_ABI_VERSION,
    "zerdium.my_native",
    "My Native Plugin",
    "1.0.0",
    "Zerdium Developer",
    "High-speed native extension for Luaz"
};

static int l_double_val(lua_State *L) {
    lua_Integer x = luaL_checkinteger(L, 1);
    lua_pushinteger(L, x * 2);
    return 1;
}

static const luaL_Reg kFuncs[] = {
    { "double_val", l_double_val },
    { NULL, NULL }
};

extern "C" {
    LUAZ_PLUGIN_EXPORT const LuazPluginInfo *luaz_plugin_info(void) { return &g_info; }
    LUAZ_PLUGIN_EXPORT int luaz_plugin_open(lua_State *L) {
        luaL_newlib(L, kFuncs);
        return 1;
    }
    LUAZ_PLUGIN_EXPORT void luaz_plugin_close(lua_State *L) { (void)L; }
}
```

### Compiling the Native Plugin DLL (MSVC x64)

Link against `bin/luaz.lib` so the plugin shares the exact same `luaz.dll` Lua 5.5.1 runtime heap:

```cmd
cl /nologo /O2 /MD /EHsc /DLUA_BUILD_AS_DLL /I lua-core /I include /LD my_native.cpp /Fe:my_native.dll /link bin\luaz.lib
```

### Loading & Unloading from `.luaz`

```lua
local native = dll.load_plugin("my_native.dll")
print(native._id, native._version, native.double_val(21)) -- 42

-- Inspect all loaded native plugin DLLs
print(json.encode(dll.list_plugins()))

-- Optional explicit unload (invokes luaz_plugin_close + FreeLibrary)
dll.unload_plugin("zerdium.my_native")
```

See the full working reference implementation in [`examples/native_plugin_dll/sample_native_plugin.cpp`](../examples/native_plugin_dll/sample_native_plugin.cpp).
