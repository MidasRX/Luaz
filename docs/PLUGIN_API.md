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

## Declarative Zero-Code UI & Dimensions (`m1das.register_command`)

The host UI (M1das Material 3 / DX12, Zerdium, Electron Lite) is already built in — plugin creators never write ImGui, HTML, or CSS. Declare widget `type`s and optional **dimensions / placement** (`w`, `h`, `row`, `inline`, `cols`, `span`, `label_w`, `min`, `max`), and the host renders the form automatically:

### Ready-Made Widgets (`type`)

| `type` | Rendered Control | Value in `args` |
| :--- | :--- | :--- |
| `"text"` | Single-line input (multiline if `h >= 44`) | `string` |
| `"textarea"` | Multiline box (`h` px tall, default `84`) | `string` |
| `"password"` | Masked secret input | `string` |
| `"number"` | Integer input (clamped to `[min, max]`) | `number` |
| `"slider"` | Range slider from `min` to `max` | `number` |
| `"checkbox"` | Material switch toggle | `boolean` |
| `"select"` | Dropdown combo from `choices = { ... }` | `string` |
| `"label"` | Section header *(UI-only, omitted from `args`)* | *(none)* |
| `"divider"` | Horizontal separator *(UI-only)* | *(none)* |
| `"layout"` | Optional card layout entry (`cols`, `h`, `label_w`) *(UI-only)* | *(none)* |

### Dimensions & Layout Keys

| Field | Scope | Meaning |
| :--- | :--- | :--- |
| `ui = { cols, h, w, label_w }` | Command | Optional command-level card layout & grid columns |
| `w` / `width` | Option | `0` = auto fill, `0 < w <= 1` = row fraction (e.g. `0.68`), `> 1` = exact pixels |
| `h` / `height` | Option / Command | Height in pixels (e.g. `textarea` height or card box height) |
| `row` | Option | Consecutive options sharing the same `row > 0` sit side-by-side |
| `inline` | Option | `true` / `1` places this option next to the previous one |
| `cols` / `span` | Command / Option | Multi-column grid (`cols = 2`) and column span (`span = 2`) |
| `label_w` | Option / Command | Label width in px (`0` = default `140`, `-1` = stack label above control) |
| `min`, `max` | Option | Bounds for `"slider"` and `"number"` |

```lua
m1das.register_command("ui.demo_apply", function(args)
    return { ok = true, host = args.host, port = args.port, quality = args.quality, tls = args.tls }
end, {
    label = "Apply Settings",
    category = "Network",
    description = "Zero-code M3 UI with dimensions & 2-column grid",
    target = "both",
    ui = { cols = 2, h = 215 },
    options = {
        { key = "host",    label = "Target Host", type = "text",     default = "127.0.0.1", w = 0.68, row = 1 },
        { key = "port",    label = "Port",        type = "number",   default = 8080, min = 1, max = 65535, w = 0.32, row = 1 },
        { key = "quality", label = "Quality (%)", type = "slider",   default = 75, min = 10, max = 100, span = 1 },
        { key = "tls",     label = "Enable TLS",  type = "checkbox", default = true, span = 1 },
        { key = "notes",   label = "Notes",       type = "textarea", placeholder = "Optional notes...", h = 68, span = 2 }
    }
})
```

See working examples in [`examples/plugins/ui_layout_demo.luaz`](../examples/plugins/ui_layout_demo.luaz), [`examples/plugins/web_opener.luaz`](../examples/plugins/web_opener.luaz), and [`examples/plugins/messagebox.luaz`](../examples/plugins/messagebox.luaz).


