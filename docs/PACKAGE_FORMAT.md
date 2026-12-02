# Compiled Plugin Package Format (`.lzpkg` / `LZPK` v1)

`.lzpkg` is Luaz's custom compiled binary format for distributing plugins cleanly and verifying integrity before loading in a host application.

---

## Binary Layout (Little-Endian)

| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0` | 4 | `magic` | ASCII `"LZPK"` |
| `4` | 4 | `version` | `uint32` = `1` |
| `8` | 4 | `flags` | Bit `0`: stripped bytecode, Bit `1`: envelope encoded |
| `12` | 4 | `manifest_len` | UTF-8 JSON metadata (plugin manifest + declared UI options) |
| `16` | 4 | `bytecode_len` | Precompiled Lua 5.5.1 chunk |
| `20` | 4 | `dll_len` | Optional bundled Win64 native plugin DLL |
| `24` | 8 | `nonce` | 64-bit random envelope seed |
| `32` | 32 | `sha256` | Windows CNG SHA-256 over `manifest || bytecode || dll` |
| `64` | `N` | `payload` | Concatenated `manifest`, encoded `bytecode`, optional `dll` |

---

## Packing, Inspecting & Running via CLI

```powershell
# Compile a .luaz plugin into a custom .lzpkg binary
.\bin\luaz.exe --pack examples\plugins\web_opener.luaz bin\web_opener.lzpkg

# Verify SHA-256 and print extracted manifest + selectable UI options JSON
.\bin\luaz.exe --inspect bin\web_opener.lzpkg

# Execute the compiled package directly
.\bin\luaz.exe --run-pkg bin\web_opener.lzpkg
```

## Loading from C/C++ Hosts

```cpp
// Inspect without running code (for UI plugin catalog / Enable switch)
char manifest[16384], err[512];
if (luaz_inspect_package("Plugins\\web_opener.lzpkg", manifest, sizeof(manifest), err, sizeof(err)) == LUA_OK) {
    // Parse manifest JSON -> display name, toggle switch, selectable options
}

// Verify SHA-256 & load compiled bytecode when user enables/runs plugin
luaz_load_package(L, "Plugins\\web_opener.lzpkg");
```
