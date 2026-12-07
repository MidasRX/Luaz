---@meta
--- Luaz 1.0.0 (Lua 5.5.1) Complete Type Definitions for LuaLS / EmmyLua & AI Agents
--- Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)

---@type string
_LUAZ_VERSION = "Luaz 1.0.0 (Lua 5.5.1)"

---@type string
_LUAZ_EXTENSION = ".luaz"

--- ============================================================================
--- Plugin System (`plugin`)
--- ============================================================================

---@class LuazClientInfo
---@field id integer
---@field ip string
---@field hostname string
---@field user string
---@field os_name string
---@field group string
---@field is_lite boolean

---@class LuazPluginManifest
---@field id string Unique plugin identifier (e.g. "zerdium.sysinfo")
---@field name string Human-readable plugin name
---@field version string SemVer string (e.g. "1.0.0")
---@field author? string Author or organization
---@field description? string Short summary
---@field permissions? string[] Declared capability list
---@field exports? table<string, function> Public functions callable via plugin.call()
---@field hooks? table<string, function> Custom event listeners
---@field on_load? fun(self: LuazPluginManifest)
---@field on_unload? fun(self: LuazPluginManifest)
---@field on_client_connect? fun(client: LuazClientInfo)
---@field on_client_disconnect? fun(client: LuazClientInfo)
---@field on_command? fun(cmd: table)
---@field on_packet? fun(pkt: table)
---@field on_tick? fun(dt: number)

---@class LuazPluginMeta
---@field id string
---@field name string
---@field version string
---@field author? string
---@field description? string
---@field _source? string

---@class LuazPluginLib
plugin = {}

---@param manifest LuazPluginManifest
---@return LuazPluginManifest
function plugin.define(manifest) end

---@param path string Path to a `.luaz` file
---@return any
function plugin.load(path) end

---@param id string Loaded plugin ID to hot-reload
---@return any
function plugin.reload(id) end

---@param id string Loaded plugin ID
---@return boolean
function plugin.unload(id) end

---@param id string
---@return LuazPluginManifest|nil
function plugin.get(id) end

---@return LuazPluginMeta[]
function plugin.list() end

---@param event string
---@param fn function
---@param owner_id? string
function plugin.on(event, fn, owner_id) end

---@param event string
---@param ... any
---@return integer fired_count
function plugin.emit(event, ...) end

---@param id string Target plugin ID
---@param fn_name string Exported function name
---@param ... any
---@return any ...
function plugin.call(id, fn_name, ...) end

---@param manifest table
---@return boolean ok
---@return string|nil err
function plugin.validate(manifest) end

--- ============================================================================
--- Native Win64 DLL Integration (`dll`)
--- ============================================================================

---@class LuazBuffer
local LuazBuffer = {}
---@return integer
function LuazBuffer:size() end
---@return integer
function LuazBuffer:ptr() end
---@param offset? integer
---@return integer
function LuazBuffer:read_u32(offset) end
---@param offset integer
---@param value integer
function LuazBuffer:write_u32(offset, value) end
---@param offset? integer
---@return integer
function LuazBuffer:read_u64(offset) end
---@param offset integer
---@param value integer
function LuazBuffer:write_u64(offset, value) end
---@param offset? integer
---@param max_len? integer
---@return string
function LuazBuffer:read_str(offset, max_len) end
---@param offset integer
---@param text string
function LuazBuffer:write_str(offset, text) end
---@param offset? integer
---@return string
function LuazBuffer:read_wstr(offset) end
---@return string
function LuazBuffer:to_bytes() end

---@class LuazDllHandle
local LuazDllHandle = {}
--- Bind an exported C/Win32 function using signature `"ret(arg1, arg2, ...)"`.
--- Supported types: `void`, `bool`, `i32`, `u32`, `i64`, `u64`, `f64`, `ptr`, `str`, `wstr` (up to 8 args).
---@param func_name string
---@param signature string
---@return fun(...: any): any
function LuazDllHandle:bind(func_name, signature) end
---@param func_name string
---@return integer|nil
function LuazDllHandle:sym(func_name) end
---@return string
function LuazDllHandle:path() end
function LuazDllHandle:close() end

---@class LuazNativePluginMeta
---@field id string
---@field name string
---@field version string
---@field author string
---@field path string

---@class LuazDllLib
dll = {}

---@param path string DLL path or system DLL name (e.g. "kernel32.dll")
---@return LuazDllHandle|nil lib
---@return string|nil err
function dll.load(path) end

---@param lib LuazDllHandle
---@param func_name string
---@param signature string
---@return fun(...: any): any
function dll.bind(lib, func_name, signature) end

--- Load a native C/C++ Luaz plugin DLL exporting `luaz_plugin_open(lua_State*)` (ABI v1).
---@param path string
---@return table module_table
function dll.load_plugin(path) end

---@param id string
---@return boolean
function dll.unload_plugin(id) end

---@return LuazNativePluginMeta[]
function dll.list_plugins() end

---@param size_or_bytes integer|string
---@return LuazBuffer
function dll.buffer(size_or_bytes) end

---@return integer
function dll.last_error() end

--- ============================================================================
--- M1das Remote Access Host Bridge (`m1das`)
--- ============================================================================

---@class LuazHostInfo
---@field runtime string
---@field arch string
---@field os string
---@field hostname string
---@field cores integer
---@field pid integer
---@field host_attached boolean

---@class LuazCommandUiLayout
---@field cols? integer Number of auto-grid columns (e.g. 2)
---@field columns? integer Alias for cols
---@field w? number Optional container width in px
---@field width? number Alias for w
---@field h? number Optional card/container height in px
---@field height? number Alias for h
---@field label_w? number Default label width in px (0=auto, <0=stacked above)
---@field label_width? number Alias for label_w

---@class LuazCommandOption
---@field key? string Argument key passed to the handler table (optional for label/divider/layout)
---@field label? string UI field label
---@field type "text"|"textarea"|"password"|"select"|"checkbox"|"number"|"slider"|"label"|"divider"|"layout" Control widget type
---@field default? any Default value
---@field choices? string[] Selectable dropdown options (when type == "select")
---@field placeholder? string Input placeholder text
---@field required? boolean
---@field w? number Width: 0=auto, 0<w<=1 fraction of row, >1 pixels
---@field width? number Alias for w
---@field h? number Height in pixels (textarea, tall text, or layout card)
---@field height? number Alias for h
---@field label_w? number Label column width in px (0=auto, <0=stacked above)
---@field label_width? number Alias for label_w
---@field row? integer Consecutive options with matching row > 0 render side-by-side
---@field inline? boolean|integer Place option on same horizontal line as previous option
---@field same_line? boolean|integer Alias for inline
---@field cols? integer Grid columns when type == "layout"
---@field span? integer Number of grid columns spanned (default 1)
---@field min? number Minimum value for slider/number
---@field max? number Maximum value for slider/number

---@class LuazCommandSpec
---@field label? string Display label in UI
---@field category? string Grouping category (e.g. "Browser", "User Interface")
---@field description? string Short help text
---@field target? "client"|"host"|"both"
---@field ui? LuazCommandUiLayout Optional command-level UI dimensions & grid layout
---@field cols? integer Shorthand for ui.cols
---@field h? number Shorthand for ui.h
---@field label_w? number Shorthand for ui.label_w
---@field options? LuazCommandOption[] Declarative fields & layout rendered by host UI

---@class LuazCommandMeta
---@field name string
---@field label string
---@field category string
---@field description string
---@field target string
---@field ui? LuazCommandUiLayout
---@field cols? integer
---@field h? number
---@field label_w? number
---@field options LuazCommandOption[]

---@class LuazM1dasLib
---@field version string
m1das = {}

---@param level "info"|"warn"|"error"|"debug"
---@param message string
function m1das.log(level, message) end

---@return LuazClientInfo[]
function m1das.clients() end

---@param name string
---@param handler fun(args: table): any
---@param spec_or_desc? string|LuazCommandSpec
function m1das.register_command(name, handler, spec_or_desc) end

---@return LuazCommandMeta[]
function m1das.list_commands() end

---@param name string
---@param args? table
---@return any
function m1das.dispatch_command(name, args) end

---@param client_id integer
---@param event_id integer
---@param bytes? string
---@return boolean ok
---@return string|nil err
function m1das.send_packet(client_id, event_id, bytes) end

---@param client_id integer
---@param cmd string
---@return boolean|nil ok
---@return string output_or_err
function m1das.exec(client_id, cmd) end

---@return LuazHostInfo
function m1das.host_info() end

--- ============================================================================
--- Native JSON (`json`), Crypto (`crypto`), Filesystem (`fs`)
--- ============================================================================

---@class LuazJsonLib
json = {}
---@param value any
---@return string
function json.encode(value) end
---@param text string
---@return any
function json.decode(text) end

---@class LuazCryptoLib
crypto = {}
---@param bytes string
---@return string hex_64
function crypto.sha256(bytes) end
---@param count integer
---@return string
function crypto.random_bytes(count) end
---@param bytes string
---@return string
function crypto.to_hex(bytes) end
---@param hex string
---@return string
function crypto.from_hex(hex) end
---@param bytes string
---@param seed? integer Optional 32-bit FNV-1a seed
---@return integer uint32_hash
function crypto.fnv1a32(bytes, seed) end

---@class LuazFsEntry
---@field name string
---@field is_dir boolean
---@field size integer

---@class LuazFsLib
fs = {}
---@param path string
---@return string|nil data
---@return string|nil err
function fs.read(path) end
---@param path string
---@param data string
---@return boolean ok
---@return string|nil err
function fs.write(path, data) end
---@param path string
---@return boolean
function fs.exists(path) end
---@param path string
---@return boolean
function fs.is_dir(path) end
---@param path string
---@return boolean
function fs.mkdir(path) end
---@param path string
---@return boolean
function fs.remove(path) end
---@param dir string
---@return LuazFsEntry[]
function fs.list(dir) end
