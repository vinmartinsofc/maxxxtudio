# UI Theme Tokens

MaXXXtudio uses two neutral palettes selected in Preferences. Neutral Studio Graphite is the default.

## Semantic palette tokens

All values are opaque ARGB colors.

| Token | Neutral Studio Graphite | Dark Titanium & Warm Ash |
| --- | --- | --- |
| `bg_canvas` | `0xff0c0c0e` | `0xff100f0e` |
| `bg_panel` | `0xff151518` | `0xff181716` |
| `pill_inactive_bg` | `0xff1f1f24` | `0xff232220` |
| `bg_surface_hover` | `0xff2e2e36` | `0xff33312e` |
| `pill_inactive_border` | `0xff2b2b32` | `0xff312f2c` |
| `pill_inactive_fg` | `0xffececef` | `0xffeae7e1` |
| `pill_active_bg` | `0xff2e2e36` | `0xff33312e` |
| `pill_active_border` | `0xff5a5a66` | `0xff6e6a63` |
| `pill_active_fg` | `0xffffffff` | `0xfff5f3ef` |
| `accent_neutral` | `0xffd4d4dc` | `0xffc8c3b8` |
| `text_secondary` | `0xff858592` | `0xff8c877e` |

## Component state rules

- Selected tabs and enabled toggles use the active pill background, border, and foreground tokens. Unselected controls use the inactive tokens.
- Hovered and pressed surfaces use `bg_surface_hover`, independently of selected-state colors.
- Momentary buttons remain inactive when idle and use active pill tokens only while pressed.
- Inactive upper-toolbar icons use `text_secondary`; active icons use `pill_active_fg`.
- Knob and slider tracks use `pill_inactive_bg`; their active fill and the loop bar use `accent_neutral`.
- Play, Record, Mute, Solo, and level meters retain their semantic colors. User-assigned track, clip, and browser-folder colors remain dynamic.
- Theme changes do not alter layout, component bounds, or panel expansion behavior.
