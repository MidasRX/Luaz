# Getting Started with Luaz

Luaz (`1.0.0`) embeds the official **Lua 5.5.1** VM and adds `.luaz` plugin loading, Win64 native DLL integration, M1das remote access hooks, native JSON, Windows CNG cryptography, and filesystem utilities.

---

## Prerequisites

- Windows 10 / 11 (x64)
- Visual Studio 2022 Community or Build Tools (`vcvars64.bat`, C/C++ x64 toolset)
- Optional: CMake 3.20+

## Building from Source

### Option A: PowerShell (`build.ps1`)

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

Pass `-Clean` for a full clean rebuild. Outputs placed in `bin/`:

| Artifact | Purpose |
| :--- | :--- |
| `bin/luaz.dll` | Shared Luaz runtime exporting Lua 5.5.1 + Luaz C APIs |
| `bin/luaz.lib` | Import library for linking `luaz.exe`, host apps, and native C++ plugin DLLs |
| `bin/luaz.exe` | Standalone CLI & REPL linked against `luaz.dll` |
| `bin/luaz_static.lib` | Static library for single-file embedding (e.g. `M1das_x64.exe`) |
| `bin/luazc.exe` | Luaz bytecode compiler (`luazc -o out.luazc script.luaz`) |
| `bin/sample_native_plugin.dll` | Reference native C++ plugin DLL |

### Option B: CMake

```powershell
cmake -B build -A x64
cmake --build build --config Release
```

---

## CLI Reference (`luaz.exe`)

| Command | Description |
| :--- | :--- |
| `luaz <script.luaz> [args...]` | Execute a `.luaz` script (`arg[0]` = script path, `arg[1..N]` = args) |
| `luaz -e "<code>"` | Execute an inline Luaz snippet |
| `luaz --check <file.luaz>` | Compile-check syntax without running code (exit `0` on success) |
| `luaz --describe-api` | Print full machine-readable JSON API specification |
| `luaz --new-plugin <id> [out.luaz]` | Generate a valid `.luaz` plugin scaffold |
| `luaz --version` | Display Luaz and Lua base version |
| `luaz` | Launch interactive REPL (`luaz> `) |

---

## `.luaz` Module Resolution

`package.path` automatically prioritizes `.luaz` files before `.lua`:

1. `.\?.luaz` and `.\?\init.luaz`
2. `.\plugins\?.luaz` and `.\plugins\?\init.luaz`
3. `<exe_dir>\plugins\?.luaz` and `<exe_dir>\luaz\?.luaz`
4. Fallback to `.lua`

Example:

```lua
-- loads .\plugins\helpers.luaz
local helpers = require("helpers")
```

## Compiling to Bytecode (`luazc.exe`)

```powershell
.\bin\luazc.exe -o bin\hello.luazc examples\hello.luaz
.\bin\luaz.exe bin\hello.luazc
```

## Running the Automated Test Suite

```powershell
.\bin\luaz.exe tests\run_tests.luaz
```
