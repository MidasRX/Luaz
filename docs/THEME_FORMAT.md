# Custom Theme Format (`.ztheme` / `ZTHM v1`)

Zerdium UI and Luaz support custom themes authored in **`.ztheme`** format — either human/AI-readable JSON or compiled binary **`ZTHM v1`** (with SHA-256 verification).

---

## `.ztheme` Structure

```json
{
  "id": "zerdium.emerald_cyber",
  "name": "Emerald Cyber",
  "version": "1.0.0",
  "author": "Your Name",
  "mode": "dark",
  "colors": {
    "background": "#0A1210",
    "surface": "#101D1A",
    "surface_container": "#162824",
    "surface_high": "#1E3630",
    "primary": "#34D399",
    "on_primary": "#06281C",
    "primary_container": "#0F4C3A",
    "secondary": "#2DD4BF",
    "accent": "#6EE7B7",
    "text": "#E6F7F1",
    "text_muted": "#8CB8A8",
    "border": "#22443A",
    "success": "#4ADE80",
    "warning": "#FBBF24",
    "error": "#FB7185"
  },
  "metrics": {
    "card_radius": 16,
    "button_radius": 10,
    "input_radius": 8,
    "font_scale": 1.0,
    "animation_speed": 1.15
  }
}
```

### Required Fields
- `id` (string), `name` (string), `version` (SemVer string), `mode` (`"dark"` or `"light"`).
- `colors.background`, `colors.surface`, `colors.primary`, `colors.text`, `colors.border` — valid `#RRGGBB` or `#RRGGBBAA` hex colors.
- Optional extended roles (`surface_container`, `surface_high`, `on_primary`, `primary_container`, `secondary`, `accent`, `text_muted`, `success`, `warning`, `error`) and `metrics` (`card_radius`, `button_radius`, `input_radius`, `font_scale`, `animation_speed`).

---

## CLI Validation & Binary Compilation (`ZTHM v1`)

```powershell
# Validate a .ztheme file
.\bin\luaz.exe --check-theme examples\themes\emerald_cyber.ztheme

# Compile into integrity-checked binary ZTHM v1 (.ztheme)
.\bin\luaz.exe --pack-theme examples\themes\emerald_cyber.ztheme bin\emerald_cyber.ztheme
```

## Using `theme.*` from `.luaz`

```lua
local t = theme.load("examples\\themes\\zerdium_obsidian.ztheme")
print(t.name, t.colors.primary)
```

## Binary `ZTHM v1` Layout

| Offset | Size | Field |
| :--- | :--- | :--- |
| `0` | 4 | Magic `"ZTHM"` |
| `4` | 4 | Version (`1`) |
| `8` | 4 | Normalized JSON payload length (`uint32` LE) |
| `12` | 32 | SHA-256 digest of JSON payload |
| `44` | `json_len` | UTF-8 JSON theme payload |
