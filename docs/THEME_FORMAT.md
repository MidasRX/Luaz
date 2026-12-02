# Custom Theme Format (`.ztheme` / `ZTHM` v1)

Zerdium & Luaz use the **`.ztheme`** format so users and AI agents can author, share, validate, and apply custom UI themes dynamically without recompiling the host application.

---

## Format Modes

1. **Readable `.ztheme` (JSON)** — Easy to edit by hand or generate with an AI.
2. **Compiled Binary `.ztheme` (`ZTHM` v1)** — Packed with `luaz --pack-theme in.ztheme out.ztheme` for compact distribution with a SHA-256 integrity header:
   - `[0..3]` Magic `"ZTHM"`
   - `[4..7]` Version (`uint32` = `1`)
   - `[8..11]` Normalized JSON byte length (`uint32`)
   - `[12..43]` SHA-256 digest (`32` bytes)
   - `[44..]` Payload JSON

Both forms are loaded transparently by `theme.load(path)` and the host Theme Manager.

---

## Schema Specification

```json
{
  "id": "zerdium.emerald_cyber",
  "name": "Emerald Cyber",
  "version": "1.0.0",
  "author": "Your Name",
  "mode": "dark",
  "colors": {
    "background": "#0A1210",
    "surface": "#101D19",
    "surface_container": "#152621",
    "surface_high": "#1C322B",
    "primary": "#34D399",
    "on_primary": "#05261A",
    "primary_container": "#124232",
    "secondary": "#6EE7B7",
    "text": "#E6F5EF",
    "text_muted": "#8FB3A6",
    "border": "#244339",
    "success": "#4ADE80",
    "warning": "#FBBF24",
    "error": "#F87171"
  },
  "metrics": {
    "card_radius": 16,
    "button_radius": 10,
    "input_radius": 8,
    "window_padding": 16,
    "font_scale": 1.0
  }
}
```

### Required Fields
- `id`, `name`, `version` (non-empty strings)
- `mode`: `"dark"` or `"light"`
- `colors.background`, `colors.surface`, `colors.primary`, `colors.text`, `colors.border` (`#RRGGBB` or `#RRGGBBAA`)

---

## CLI Validation & Packing

```powershell
# Validate a theme
.\bin\luaz.exe --check-theme examples\themes\emerald_cyber.ztheme

# Pack to binary ZTHM v1 with SHA-256 checksum
.\bin\luaz.exe --pack-theme examples\themes\emerald_cyber.ztheme bin\emerald_cyber.ztheme
```

## Using in `.luaz` Scripts

```lua
local t = theme.load("examples\\themes\\emerald_cyber.ztheme")
print(t.name, t.colors.primary)
```
