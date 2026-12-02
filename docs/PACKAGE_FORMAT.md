# Compiled Plugin Package Format (`.lzpkg` / `LZPK v1`)

Luaz compiles `.luaz` plugins (and optional native Win64 `.dll` extensions) into a single binary **`.lzpkg`** package with SHA-256 integrity verification and stripped Lua 5.5.1 bytecode.

---

## CLI Workflow

```powershell
# 1. Compile a .luaz plugin into .lzpkg
.\bin\luaz.exe --pack examples\plugins\web_opener.luaz web_opener.lzpkg

# 2. Bundle an optional native C++ plugin DLL inside the package
.\bin\luaz.exe --pack examples\plugins\native_bridge.luaz native_bridge.lzpkg bin\sample_native_plugin.dll

# 3. Verify SHA-256 and inspect manifest + selectable UI options JSON
.\bin\luaz.exe --inspect web_opener.lzpkg

# 4. Execute a compiled .lzpkg directly
.\bin\luaz.exe --run-pkg web_opener.lzpkg
```

---

## Binary `LZPK v1` Layout (Little-Endian)

| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0` | 4 | `magic` | ASCII `"LZPK"` |
| `4` | 4 | `version` | `1` (`uint32`) |
| `8` | 4 | `flags` | Bit 0: stripped bytecode, Bit 1: envelope encoded |
| `12` | 4 | `manifest_len` | Length of UTF-8 JSON manifest + command options |
| `16` | 4 | `bytecode_len` | Length of compiled Lua 5.5.1 bytecode chunk |
| `20` | 4 | `dll_len` | Length of optional embedded Win64 native DLL |
| `24` | 8 | `nonce` | 64-bit CSPRNG envelope nonce |
| `32` | 32 | `sha256` | Windows CNG SHA-256 over `manifest || bytecode || dll` |
| `64` | variable | payload | `manifest || encoded_bytecode || dll` |

## C/C++ Host Loading API

```c
// Inspect manifest JSON & UI options without executing bytecode
luaz_inspect_package("plugins/web_opener.lzpkg", manifest_json, sizeof(manifest_json), err, sizeof(err));

// Verify SHA-256 and load compiled bytecode directly into VM
luaz_load_package(L, "plugins/web_opener.lzpkg");

// Or load directly from an in-memory buffer (e.g. received over network)
luaz_load_package_bytes(L, bytes, len, "web_opener.lzpkg");
```
