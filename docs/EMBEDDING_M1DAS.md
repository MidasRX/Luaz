# Embedding Luaz inside M1das (`M1das_x64.exe`)

Luaz ships with [`include/luaz.h`](../include/luaz.h) and both static (`bin/luaz_static.lib`) and shared (`bin/luaz.dll` + `bin/luaz.lib`) build targets.

- **Use `luaz.dll` + `luaz.lib`** when your host needs to load native C/C++ Luaz Plugin DLLs (`dll.load_plugin`), because plugins must share the single `luaz.dll` VM instance.
- **Use `luaz_static.lib`** when building a strict single-file executable (such as standalone `M1das_x64.exe`) running `.luaz` plugins and `dll.bind` FFI calls without external runtime DLLs.

---

## Wiring `LuazHostApi` in C++

```cpp
#include "luaz.h"
#include <stdio.h>

static void OnLuazLog(void *ud, const char *level, const char *msg) {
    // Route directly to M1das CLog::Write(...)
    printf("[M1das:%s] %s\n", level, msg);
}

static size_t OnListClients(void *ud, LuazHostClientInfo *out, size_t max_count) {
    // Fill out[0..n-1] from CMainWnd / CKernelSrv active client list
    return 0;
}

static int OnSendPacket(void *ud, uint64_t client_id, uint32_t event_id,
                        const uint8_t *data, size_t len) {
    // Forward packet through CClient::Send(...)
    return 0;
}

void InitM1dasPlugins() {
    lua_State *L = luaz_newstate();
    luaz_openlibs_ex(L, LUAZ_CAP_ALL);

    LuazHostApi host = {};
    host.userdata     = nullptr;
    host.on_log       = OnLuazLog;
    host.list_clients = OnListClients;
    host.send_packet  = OnSendPacket;
    luaz_set_host_api(L, &host);

    // Load all *.luaz plugins from ./plugins/
    int count = luaz_load_plugins_dir(L, "plugins");
    printf("Loaded %d .luaz plugins\n", count);

    // Emit a M1das client login event to all plugins
    luaz_emit_event(L, "on_client_connect",
        "{\"id\":1,\"ip\":\"127.0.0.1\",\"hostname\":\"VM-WIN11\",\"user\":\"mouss\"}");

    // Dispatch a command registered by a .luaz plugin
    char result[4096] = {};
    if (luaz_dispatch_command(L, "sysinfo.snapshot", "{}", result, sizeof(result)) == LUA_OK) {
        printf("Plugin output: %s\n", result);
    }

    luaz_close(L);
}
```

---

## Capability Sandboxing (`luaz_openlibs_ex`)

Restrict which built-in modules are exposed to untrusted or scoped `.luaz` plugins via capability flags:

| Flag | Module Exposed |
| :--- | :--- |
| `LUAZ_CAP_PLUGIN` | `plugin.*` |
| `LUAZ_CAP_DLL` | `dll.*` |
| `LUAZ_CAP_M1DAS` | `m1das.*` |
| `LUAZ_CAP_JSON` | `json.*` |
| `LUAZ_CAP_CRYPTO` | `crypto.*` |
| `LUAZ_CAP_FS` | `fs.*` |
| `LUAZ_CAP_ALL` | All built-in Luaz libraries |

For example, a UI/audit-only plugin sandbox can omit `LUAZ_CAP_DLL | LUAZ_CAP_FS` while keeping `LUAZ_CAP_PLUGIN | LUAZ_CAP_M1DAS | LUAZ_CAP_JSON | LUAZ_CAP_CRYPTO`.
