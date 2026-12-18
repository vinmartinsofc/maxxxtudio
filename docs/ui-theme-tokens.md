# UI Theme Tokens

MaXXXtudio uses a unified dark palette: **Matte Studio Graphite** (`mx::MxTheme::matteStudioGraphitePalette` exposed through `theme::ThemeColors`).

## Surface & Text Tokens

| Token | Matte Studio Graphite |
|---|---|
| `bg_canvas` | `#0d0f13` |
| `bg_panel` | `#16181e` |
| `pill_inactive_bg` / `bg_surface` | `#1c1f27` |
| `bg_surface_hover` | `#2a2e38` |
| `pill_inactive_border` / `border_subtle` | `#282c36` |
| `pill_inactive_fg` / `text_primary` | `#edf0f5` |
| `pill_active_bg` / `bg_surface_active` | `#2a2e38` |
| `pill_active_border` / `border_active` | `#3b4150` |
| `pill_active_fg` | `#ffffff` |
| `accent_neutral` | `#8ec5f0` |
| `text_secondary` | `#8d95a5` |

## Semantic & Metering Tokens

| Token | Hex |
|---|---|
| `state_active` | `#218fc5` |
| `state_warning` | `#e3a23b` |
| `state_clip` | `#dd4b4b` |
| `meter_green` / `transport_play` | `#34d399` |
| `meter_yellow` | `#facc15` |
| `meter_red` / `transport_record` | `#ef4444` |
| `mute` | `#d97706` |
| `solo` | `#38bdf8` |
| `scale_highlight` | `#8279a8` |

## Component Rules

- All buttons and pills are flat (`cornerRadius = 4 px`, `1 px` stroke, no drop shadow).
- Interactive buttons disable keyboard focus on click (`setMouseClickGrabsKeyboardFocus(false)`) unless intentionally focused for keyboard navigation.
- Accent colours are reserved for transport, active toggles, metering, selection highlights, and track swatches.
