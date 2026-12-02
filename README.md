# Luaz — Custom Lua 5.5.1 Runtime for M1das & Zerdium

**Luaz** (`.luaz`) is a Win64-native scripting runtime and plugin platform built on official **Lua 5.5.1**, designed specifically for **M1das Remote Access** and the **Zerdium** ecosystem — featuring first-class **hot-reloadable `.luaz` plugins**, **native Win64 DLL integration**, and an **AI-first developer workflow**.

---

## Highlights

- **Latest Lua 5.5.1 Core (`lua-core/`)**: Full Lua 5.5.1 language and VM with native `.luaz` extension and plugin search paths.
- **Plugin Update Engine (`plugin.*`)**: Structured manifests (`plugin.define`), validation (`plugin.validate`), lifecycle hooks (`on_load`, `on_unload`, `on_client_connect`, `on_client_disconnect`, `on_command`, `on_packet`), event bus (`plugin.on` / `plugin.emit`), inter-plugin RPC (`plugin.call`), and **hot-reload** (`plugin.reload`).
- **Native Win64 DLL Integration (`dll.*`)**:
  - **Dynamic x64 FFI (`dll.load` + `dll.bind`)**: Call Win32 (`kernel32.dll`, `user32.dll`, etc.) or plain C exports directly from `.luaz` with typed signatures (`void`, `bool`, `i32`, `u32`, `i64`, `u64`, `f64`, `ptr`, `str`, `wstr`) and GC-managed bounds-checked `dll.buffer()` memory.
  - **Native C/C++ Plugin DLL ABI (`dll.load_plugin`)**: Write high-performance C/C++ DLL plugins using [`include/luaz_plugin_abi.h`](include/luaz_plugin_abi.h) (`luaz_plugin_open` / `luaz_plugin_info` / `luaz_plugin_close`) sharing the live `luaz.dll` VM.
- **Built-In M1das & System Standard Libraries**:
  - `m1das` — Host bridge for `M1das_x64.exe` (`register_command`, `dispatch_command`, `clients`, `send_packet`, `exec`, `log`, `host_info`).
  - `json` — Native RFC 8259 `json.encode` / `json.decode`.
  - `crypto` — Windows CNG/BCrypt `sha256`, `random_bytes`, `to_hex`, `from_hex`, and `comms_magic` (matching M1das Fleet PSK).
  - `fs` — File and directory I/O (`read`, `write`, `exists`, `is_dir`, `mkdir`, `list`, `remove`).
- **Built for AI Coding Agents**:
  - [`llms.txt`](llms.txt) + [`docs/AI_DEV_GUIDE.md`](docs/AI_DEV_GUIDE.md)
  - [`types/luaz.d.lua`](types/luaz.d.lua) (complete LuaLS/EmmyLua type definitions)
  - [`schemas/plugin.schema.json`](schemas/plugin.schema.json)
  - CLI introspection & linting: `luaz --describe-api`, `luaz --check file.luaz`, `luaz --new-plugin <id>`

---

## Quick Start (Windows x64 / MSVC 2022)

```powershell
# 1. Build luaz.dll, luaz.lib, luaz_static.lib, luaz.exe, luazc.exe, and sample_native_plugin.dll
powershell -ExecutionPolicy Bypass -File .\build.ps1

# 2. Run the full 39-check automated test suite
.\bin\luaz.exe tests\run_tests.luaz

# 3. Run an example .luaz script
.\bin\luaz.exe examples\hello.luaz

# 4. Scaffold and syntax-check a new M1das plugin
.\bin\luaz.exe --new-plugin zerdium.my_tool my_tool.luaz
.\bin\luaz.exe --check my_tool.luaz

# 5. Dump machine-readable API catalog for AI agents
.\bin\luaz.exe --describe-api
```

---

## Minimal `.luaz` Plugin with Win32 DLL Binding

```lua
local k32 = assert(dll.load("kernel32.dll"))
local GetCurrentProcessId = k32:bind("GetCurrentProcessId", "u32()")

return plugin.define({
    id = "zerdium.sysinfo",
    name = "System Info",
    version = "1.0.0",
    author = "MidasRX / Zerdium LLC",
    permissions = { "dll.load", "m1das.commands" },

    on_load = function(self)
        m1das.register_command("sysinfo.pid", function()
            return { pid = GetCurrentProcessId(), host = m1das.host_info() }
        end, "Return controller PID and host metadata")
    end
})
```

---

## Repository Structure

| Path | Description |
| :--- | :--- |
| `lua-core/` | Official Lua 5.5.1 C virtual machine source |
| `include/luaz.h` | Public C/C++ embedding API for `M1das_x64.exe` |
| `include/luaz_plugin_abi.h` | Stable C ABI v1 header for native C/C++ DLL plugins |
| `src/` | Luaz runtime, `plugin`, `dll`, `m1das`, `json`, `crypto`, `fs`, CLI, API metadata |
| `types/luaz.d.lua` | Complete EmmyLua / LuaLS type annotations |
| `schemas/plugin.schema.json` | JSON Schema for plugin manifests |
| `examples/` | Sample `.luaz` scripts, M1das plugins, and C++ `sample_native_plugin.cpp` |
| `tests/run_tests.luaz` | End-to-end automated verification suite |
| `docs/` | Full documentation set |

---

## Documentation

- [Getting Started & CLI Reference](docs/GETTING_STARTED.md)
- [Plugin System & Hot-Reload API](docs/PLUGIN_API.md)
- [Native Win64 DLL Integration & C++ Plugin Authoring](docs/DLL_INTEGRATION.md)
- [Embedding Luaz in M1das (`M1das_x64.exe`)](docs/EMBEDDING_M1DAS.md)
- [AI Coding Agent Development Guide](docs/AI_DEV_GUIDE.md)
- [AI Single-File Context (`llms.txt`)](llms.txt)

---

## License

Luaz is licensed under the **Luaz Public & Zerdium Exclusive Commercial License (`ZEC-1.0`)** — see [`LICENSE`](LICENSE).

- **Allowed freely:** Personal, educational, research, non-commercial open-source use, and building plugins/integrations for Zerdium / M1das.
- **Commercialization:** Permitted **exclusively on and through Zerdium** (Zerdium LLC / MidasRX).
- **Prohibited:** Using or commercializing Luaz in any third-party / non-Zerdium commercial project without written authorization from Zerdium LLC.
- Upstream Lua 5.5.1 (`lua-core/`) retains its original MIT license notice.