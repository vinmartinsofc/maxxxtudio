# UI Theme Specification: Neutral Studio Graphite (Achromatic Chrome)

## 1. Architectural Rules (Strict Constraints)
- **Achromatic Chrome:** Remove ALL hardcoded orange/amber (`0xff...`) from structural UI elements (Loop bar, Master panel border, active toggle buttons, rotary knob arcs, and toolbar icons).
- **Dynamic Track Colors:** Preserve dynamic user-assigned colors ONLY on track headers, clips, and browser folder tags.
- **Semantic Audio Exceptions:** Keep fixed colors ONLY for Transport Play (`#34D399`), Transport Record (`#EF4444`), Mute (`#D97706`), Solo (`#38BDF8`), and Level Meter gradients (Green/Yellow/Red).

## 2. Color Tokens (JUCE `juce::Colour` ARGB Hex)
- `bg_canvas` (Window background & panel gaps): `0xff0c0c0e`
- `bg_panel` (Browser, Arrangement, Piano Roll, Master, Spectrum, Imager): `0xff151518`
- `bg_surface` (Inactive buttons, dropdowns, inputs, knob track): `0xff1f1f24`
- `bg_surface_active` (Active buttons like Clip, Snap, Preview, Auto, selected tabs): `0xff2e2e36`
- `border_subtle` (1px panel borders & dividers, including Master panel): `0xff2b2b32`
- `border_active` (1px border on active/toggled buttons): `0xff5a5a66`
- `accent_neutral` (Rotary knob value arc, slider thumb, loop bar fill): `0xffd4d4dc`
- `text_primary` (Main labels, active tab/button text, values): `0xffececef`
- `text_secondary` (Inactive tab text, axis labels, hints): `0xff858592`

## 3. Implementation Target
- Centralize all tokens in a single `ThemeColors` struct/namespace.
- Provide runtime selection of Neutral Studio Graphite, Deep Carbon & Silver, and Dark Titanium & Ash in Preferences, and persist the selected variant.
- Update custom `juce::LookAndFeel` methods (`drawRotarySlider`, `drawButtonBackground`, `drawComboBox`, `drawTabButton`) and custom component `paint()` methods to reference `ThemeColors` exclusively.
- Build strictly with CMake, Ninja, C++, and JUCE.

## 4. Note

Audit and list all `.h` and `.cpp` files in the repository that still contain hardcoded colors (such as `Colours::orange` or old hexadecimal values) before editing any files.

Only after that, replace them with the `ThemeColors` struct. This ensures that no isolated component (such as the loop bar or the Master border) remains stuck with the old theme, and allows switching among the three neutral variants by changing only nine lines of code.