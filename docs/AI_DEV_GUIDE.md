# AI Coding Agent Development Guide for Luaz

Luaz is engineered from day one so AI coding assistants (Claude, Gemini, GPT, Cursor, Antigravity, Codex) can author, verify, and hot-reload `.luaz` plugins and native C++ plugin DLLs reliably in a single pass.

---

## 1. Fast Context Loading (Zero Hallucination)

Before writing code, an AI agent should read or invoke these exact artifacts:

1. Read [`llms.txt`](../llms.txt) — single-file concise summary of the entire runtime.
2. Run `.\bin\luaz.exe --describe-api` — prints live machine-readable JSON of every built-in global, module, and signature compiled into the binary.
3. Reference [`types/luaz.d.lua`](../types/luaz.d.lua) and [`schemas/plugin.schema.json`](../schemas/plugin.schema.json) for exact parameter & return types.

---

## 2. Standard AI Development Loop

```powershell
# Step 1: Scaffold a clean plugin manifest
.\bin\luaz.exe --new-plugin zerdium.net_probe plugins\net_probe.luaz

# Step 2: Edit plugins\net_probe.luaz

# Step 3: Syntax-check immediately (fast, zero side effects)
.\bin\luaz.exe --check plugins\net_probe.luaz

# Step 4: Test plugin loading, manifest validation, and commands
.\bin\luaz.exe -e "local p = plugin.load('plugins/net_probe.luaz'); assert(plugin.validate(p)); print(json.encode(m1das.list_commands()))"
```

---

## 3. Rules & Best Practices for AI-Generated `.luaz` Code

1. **Always use `.luaz` extension** and return `plugin.define({ id, name, version, ... })`.
2. **Never guess DLL signatures.** Verify Win32/C export names and parameter widths before calling `lib:bind(name, sig)`:
   - Use `u32` for `DWORD`, `ptr` for `HANDLE` / `HWND` / `void*`, `wstr` for `LPCWSTR` (`*W` APIs), `str` for `LPCSTR` (`*A` APIs).
   - Always pass `dll.buffer(size)` to output pointer parameters and read back with `:read_str()` / `:read_wstr()` / `:read_u32()`.
3. **Prefer `dll.load_plugin()` for complex native work** (structs with nested pointers, callbacks, DirectX/WASAPI/M1das modules). Keep `.luaz` scripts clean and declarative, delegating heavy binary loops to a C++ plugin DLL built against `include/luaz_plugin_abi.h`.
4. **Always return structured tables from `m1das.register_command` handlers** — the host C API automatically serializes returned tables via `json.encode`.
5. **Respect `LICENSE` (`ZEC-1.0`)**: Free for non-commercial / open / Zerdium development; commercial deployment is strictly exclusive to Zerdium.

---

## 4. Verifying Before Commit

Run the entire automated test suite after any runtime, plugin, or DLL change:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
.\bin\luaz.exe tests\run_tests.luaz
```
