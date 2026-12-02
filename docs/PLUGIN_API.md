# Luaz Plugin System (`plugin.*`)

The **Plugin Update** introduces a first-class plugin runtime inside Luaz so `.luaz` modules can register metadata, hook M1das remote access events, expose commands, call each other cleanly, and **hot-reload** without restarting the controller.

---

## Defining a Plugin (`plugin.define`)

Every `.luaz` plugin returns the result of `plugin.define(manifest)`:

```lua
return plugin.define({
    id = "zerdium.audit_guard",       -- required: unique slug
    name = "Session Audit Guard",     -- required: display name
    version = "1.0.0",                -- required: SemVer
    author = "MidasRX / Zerdium LLC",
    description = "Signs client login events with SHA-256",
    permissions = { "m1das.hooks", "crypto.sha256" },

    on_load = function(self)
        m1das.log("info", "Loaded " .. self.id .. " v" .. self.version)
    end,

    on_client_connect = function(client)
        local digest = crypto.sha256(json.encode(client))
        m1das.log("info", "Client " .. tostring(client.hostname) .. " digest=" .. digest)
    end,

    on_client_disconnect = function(client)
        m1das.log("warn", "Disconnected: " .. tostring(client.ip))
    end,

    on_unload = function(self)
        m1das.log("info", "Unloading " .. self.id)
    end,

    -- Optional custom event listeners
    hooks = {
        ["custom.alert"] = function(payload)
            m1das.log("warn", "Alert: " .. json.encode(payload))
        end
    },

    -- Public API callable from other plugins via plugin.call()
    exports = {
        ping = function() return "pong" end
    }
})
```

---

## Built-In Lifecycle Hooks

When present on a manifest table, `plugin.define()` automatically wires these events and detaches them cleanly on `plugin.unload()` or `plugin.reload()`:

| Hook | Trigger |
| :--- | :--- |
| `on_load(self)` | Invoked immediately when `plugin.define()` completes |
| `on_unload(self)` | Invoked before removal during `plugin.unload()` or `plugin.reload()` |
| `on_client_connect(client)` | Emitted by M1das when an authenticated consented client logs in |
| `on_client_disconnect(client)` | Emitted when a client disconnects |
| `on_command(cmd)` | Emitted when a remote command runs |
| `on_packet(pkt)` | Emitted for custom host packets |
| `on_tick(dt)` | Periodic host timer tick |

---

## API Reference

| Function | Description |
| :--- | :--- |
| `plugin.define(manifest)` | Validate, register, wire hooks, and run `on_load(manifest)` |
| `plugin.load(path)` | Execute a `.luaz` file and record its `_source` path for hot-reload |
| `plugin.reload(id)` | Unload old hooks (`on_unload`), re-execute `_source`, run `on_load` |
| `plugin.unload(id)` | Call `on_unload`, remove all event listeners owned by `id`, delete entry |
| `plugin.list()` | Return array of `{ id, name, version, author, description, _source }` |
| `plugin.get(id)` | Return full manifest table for `id` (or `nil`) |
| `plugin.on(event, fn, owner_id?)` | Manually subscribe to an event |
| `plugin.emit(event, ...)` | Dispatch event to all subscribers; returns count fired |
| `plugin.call(id, fn_name, ...)` | Invoke an exported function on plugin `id` |
| `plugin.validate(manifest)` | Return `true` or `false, err_msg` |

---

## Hot-Reload Workflow

```lua
plugin.load("examples\\plugins\\sysinfo.luaz")

-- Edit examples\plugins\sysinfo.luaz on disk, then:
plugin.reload("zerdium.sysinfo")
```

All previous hooks registered under `"zerdium.sysinfo"` are stripped before the updated file executes, preventing duplicate callbacks or stale state.

---

## Selectable UI Options (`m1das.register_command`)

Plugins can declare typed UI controls (`text`, `select`, `checkbox`, `number`) so host UIs (M1das, Zerdium M3, Electron Lite) automatically render forms, dropdowns, and checkboxes without hardcoded host code:

```lua
m1das.register_command("web.open", open_web_page, {
    label = "Open Web Page",
    category = "Browser",
    description = "Open an HTTP/HTTPS URL in the selected browser",
    target = "client",
    options = {
        { key = "url",       label = "Web Page URL", type = "text",     default = "https://github.com/MidasRX/Luaz", required = true },
        { key = "browser",   label = "Browser",      type = "select",   default = "default", choices = { "default", "edge", "chrome", "firefox" } },
        { key = "incognito", label = "Private Mode", type = "checkbox", default = false }
    }
})
```

See working examples in [`examples/plugins/web_opener.luaz`](../examples/plugins/web_opener.luaz) and [`examples/plugins/messagebox.luaz`](../examples/plugins/messagebox.luaz).

