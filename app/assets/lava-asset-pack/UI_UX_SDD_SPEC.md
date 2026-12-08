# MXUI Lava — UI/UX Specification (SDD)

**Version:** 1.1  
**Target Platform:** Desktop Audio Plugin UI (`C++ / JUCE / CMake`)  
**Companion Assets:** `./ASSET_MANIFEST.md` & `./design_tokens.json`  
**Visual References:** *Carbon* (hero display + saturation/EQ layout), *Delay Master* (modular delay + stereo meters), *MXUI / Lava Knob Arcs* (knob sizing & arc progression).

---

## 1. Design Goals & Visual Identity

- **Aesthetic:** Dark anodized studio hardware with warm molten-lava illumination. High contrast without harsh white glare; active states emit subtle ember/amber light rather than flat solid fills.
- **Surface Hierarchy (Back to Front):**
  1. **Chassis Background:** `surfaces_and_panels/bg_brushed_diagonal_512.png` (or `bg_carbon_weave_512.png`) tiled seamlessly.
  2. **Module Cards:** `surfaces_and_panels/panel_card_9slice` (`10px` radius, `1px` subtle border, top edge bevel).
  3. **Recessed Wells:** Dropdowns (`dropdown_bg_*`), meter channels (`meter_well_bg`), and display screens (`display_screen_frame`) sit visually *below* card surfaces.
  4. **Elevated Controls:** Metallic bevel buttons (`button_metal_*`) and brushed dial caps (`knob_cap_*`) sit *above* card surfaces with subtle drop shadows and warm glow halos when active.

---

## 2. Window & Layout Grid

| Property | Value | Notes |
|---|---|---|
| **Default Size** | `920 × 620 px` | Logical (`@1x`) pixels |
| **Minimum / Maximum** | `780 × 520 px` / `1400 × 940 px` | Proportional scaling or responsive card grid |
| **Header Bar Height** | `48 px` | Full width, uses `surfaces_and_panels/header_bar_bg` |
| **Outer Canvas Padding** | `16 px` | Margin around all module cards |
| **Module Grid Gap** | `12 px` | Horizontal & vertical gutter between cards |
| **Card Internal Padding** | `16 px` | Inner margin from card border to content |

### 2.1 Header Bar Zone (`48 px` height)
Arranged left-to-right with `12 px` horizontal padding:
1. **Brand / Title Block (Left):**
   - Primary Title (`18 px` bold uppercase, tracking `+0.14em`, `#ECEFF5`).
   - Optional Version / Subtitle below or inline (`10 px` uppercase, `#6F7480`).
2. **Preset Bar (Center, `~280 × 30 px`):**
   - Previous Button (`toggles_and_buttons/icon_prev.svg` inside `28 × 30 px` hit area).
   - Preset Dropdown (`dropdowns_and_icons/dropdown_bg_normal` + centered preset name + `dropdown_chevron.svg`).
   - Next Button (`toggles_and_buttons/icon_next.svg`).
3. **Utility Cluster (Right):**
   - Link / Lock toggle (`icon_link.svg`, highlights `#FF8C3A` when active).
   - `A | B` state comparator (`button_metal_*` split pill).
   - Settings gear (`icon_settings.svg`).

### 2.2 Module Card Anatomy
Every module card (`panel_card_9slice`, 9-slice inset `14 px` @1x / `28 px` @2x) follows this vertical rhythm:
1. **Card Header (Top-Left):**
   - Module Title (`11 px` bold uppercase, tracking `+0.12em`, `#ECEFF5`).
   - Optional Descriptor Subtitle (`9 px` uppercase, tracking `+0.08em`, `#6F7480`, `2 px` below title).
2. **Control Body:** Centered grid or row of knobs, toggles, dropdowns, and meters with `14 px` minimum spacing between adjacent controls.
3. **Optional Card Footer Row:** Toggle switches or mode pills aligned cleanly along a shared baseline (`22 px` height for pill toggles, `32 px` height for mode pills).

---

## 3. Component Specifications & UX Behavior

### 3.1 Rotary Knobs (`knobs/`)
* **Size Roles:**
  * **Primary / Hero (`72 × 72 px`):** Main macro controls (`DRIVE`, `OUTPUT`, `CHARACTER`, `FEEDBACK`).
  * **Standard (`48 × 48 px`):** Core module parameters (`LOW`, `MID`, `HIGH`, `WIDTH`, `HIGH PASS`, `LOW PASS`, `DEPTH`, `RATE`, `WET / DRY`).
  * **Compact / Trim (`36 × 36 px`):** Secondary trims (`INPUT`, `MIX`, `LEFT TIME`, `RIGHT TIME`).
* **Geometry & Assets:**
  * Sweep angle: `-135°` (bottom-left, 7:30) to `+135°` (bottom-right, 4:30), total `270°`.
  * **Rendering Option A (Filmstrip):** Use `knobs/filmstrips/knob_lava_filmstrip_{36,48,72}_64f{,@2x}.png` (`64` vertical frames, `0%` top to `100%` bottom).
  * **Rendering Option B (Modular — Preferred for High-DPI Smoothness):** Draw `knob_backplate_*` static, draw dynamic glowing arc (`lava.emberDeep` → `lava.lavaOrange` → `lava.coreHighlight`) from `-135°` to current angle (or from center `0°` outward for bipolar controls like EQ gain `±dB` or Pan), then draw `knob_cap_*` rotated to the current angle.
* **Control Label & Value Stack:**
  * **Top or Bottom Label:** `10 px` semi-bold uppercase, tracking `+0.08em`, `#A5AAB4`, centered horizontally on the knob.
  * **Value Readout (Below Knob, `4 px` gap):** `11 px` tabular monospace/sans (`#ECEFF5`), formatted with unit (`42 %`, `0.0 dB`, `120 BPM`, `8.2 kHz`). Clicking the value readout optionally allows direct keyboard entry.
* **Interaction UX:**
  * Vertical drag (`200 px` drag distance = full `0%–100%` travel).
  * Hold `Shift` or `Ctrl/Cmd` during drag for `10×` fine precision.
  * `Double-click` (or `Alt/Option + click`) resets parameter to its default value.
  * Mouse wheel increments smoothly by `1%` per notch (`0.1%` with `Shift`).

### 3.2 Pill Toggle Switches (`toggles_and_buttons/pill_toggle_*`)
* **Dimensions:** `38 × 22 px` (`76 × 44 px` @2x).
* **Layout:** Pill switch on the left + `8 px` gap + uppercase label (`10 px` semi-bold, `#A5AAB4` when off, `#ECEFF5` when on).
* **Linked Bypass Behavior:** When a toggle disables a paired knob/filter (e.g., `HP ACTIVE` / `LP ACTIVE`), fade the linked knob & value readout to `42%` opacity while keeping it legible.

### 3.3 Mode Selector Pills (`toggles_and_buttons/mode_pill_*`)
* **Dimensions:** `112 × 32 px` base (9-slice horizontal stretchable, `16 px` left/right caps).
* **States:**
  * `Inactive`: `mode_pill_inactive`, text `#A5AAB4`.
  * `Active`: `mode_pill_active` (molten orange rim + subtle ember glow), text `#ECEFF5`.
* **Behavior:** Mutually exclusive radio group (e.g., `CLEAN` | `WARM` | `AGGRESSIVE` | `X-TREME`) with `8 px` spacing.

### 3.4 Action Buttons & LEDs (`toggles_and_buttons/button_metal_*`, `led_dot_*`)
* **Dimensions:** `116 × 32 px` base (9-slice `10 px` inset).
* **States:** `normal` → `hover` → `active` (when pressed or latched).
* **Optional LED:** Embed `led_dot_off` / `led_dot_on` (`16 × 16 px`) `8 px` from the right inner edge for buttons like `TAP TEMPO` (flashes at tempo) or `RESET` (momentary flash on press).

### 3.5 Dropdowns & Popups (`dropdowns_and_icons/dropdown_bg_*`)
* **Dimensions:** `164 × 30 px` base (9-slice `8 px` inset), flexible width to fit module column.
* **Content:** Left-aligned selected value (`11 px` uppercase, `#ECEFF5`, `12 px` left padding) + `dropdown_chevron.svg` (`16 × 16 px`, `10 px` from right edge).
* **Popup Menu Styling:** Background `#181A1F`, `1 px` border `#33363E`, highlighted item background `#FF5E1426` with `#FF8C3A` text or `#ECEFF5` bold text.

### 3.6 Stereo dB Meters (`meters_and_displays/`)
* **Assembly (Left to Right):**
  1. `meter_scale_db` (`36 × 180 px`, `0` down to `-48 dB`).
  2. `6 px` gap.
  3. Left Channel: `meter_well_bg` (`12 × 180 px`) containing `meter_fill_lava` (`8 × 174 px` inset `2 px` inside well).
  4. `4 px` gap.
  5. Right Channel: `meter_well_bg` + `meter_fill_lava`.
  6. Channel Labels below each bar (`L`, `R` in `9 px` `#A5AAB4`).
* **Meter Ballistics:**
  * **Attack:** Fast (`~5 ms`) so transients register immediately.
  * **Release / Decay:** Smooth (`~13 dB/s` or `~250 ms` falloff).
  * **Clip Indicator:** `10 × 4 px` indicator cap at top of well; latches red-orange (`#FF3B1F`) if signal exceeds `0.0 dBFS`, cleared on click.

### 3.7 Center Display Screen (`meters_and_displays/display_screen_frame`)
* **Dimensions:** Flexible width (`min 340 × 180 px`), 9-slice `12 px` inset.
* **Internal Header Strip (Inside Top of Display):**
  * Left: Mode tabs (`WAVE`, `SPECTRUM`, `DYNAMICS`) in `10 px` uppercase; active tab uses `#FF8C3A` text + `2 px` bottom underline.
  * Right: Compact selector (e.g., `OVERSAMPLE: 4x ▼`).
* **Visualization Styling:**
  * Subtle dark grid lines (`#FFFFFF0D`).
  * Primary waveform/curve stroke: `1.75 px` `#FF6A1A` with soft outer glow and vertical gradient fill beneath (`#FF5E1444` fading to `#FF5E1400`).
  * Frame rate: Target `60 FPS` only while the plugin editor window is open and visible.

---

## 4. Audio Icons & Visual Polish

* Place EQ curve icons (`icon_eq_lowshelf.svg`, `icon_eq_bell.svg`, `icon_eq_highshelf.svg`, `icon_stereo_width.svg`) centered `6 px` above their corresponding knob label.
* Render LFO waveform icons (`icon_lfo_sine.svg`, `icon_lfo_triangle.svg`, `icon_lfo_saw.svg`, `icon_lfo_square.svg`) inside or beside the LFO shape dropdown (`12 px` from right chevron).
* Always select `@2x` PNG assets automatically when the display scale factor is `>= 1.5x` (Retina / Windows HiDPI), or render SVG icons natively at the current scale factor.

---

## 5. Extended Studio Component Types & State Specifications (v1.1)

All extended components separate **neutral graphite hardware bodies** from **white-on-alpha illumination masks** (`*_mask*.png`). Host rendering MUST composite mask layers tinted with theme tokens (`lava.lavaOrange`, `lava.amberHot`, `lcd.backlightTint`, etc.) rather than baking colors into bitmaps.

### 5.1 Hero Macro Knobs (`knobs_hero/`)
* **Sizes:** `96 × 96 px` and `120 × 120 px` (`@2x`: `192` / `240 px`) for primary centerpiece controls (e.g., Master Drive, Threshold, Macro Morph).
* **Layer Stack (Bottom to Top):**
  1. `knob_hero_bezel_{96,120}` — Static recessed channel & graphite bezel (no baked ticks/arc/pointer).
  2. `knob_hero_glow_mask_{96,120}` — Optional ambient channel glow tinted with `lava.lavaOrange` (`alpha 0.0` when bypassed/zero, scaling up to `0.55–0.85` on hover/active/high values).
  3. **Procedural Value Arc & Tick Ring:** Drawn in code inside the recessed channel (`-135°` to `+135°`, or bipolar from `0°`), using `lava.emberDeep` → `lava.lavaOrange` → `lava.coreHighlight`.
  4. `knob_hero_cap_{96,120}` — Brushed radial graphite cap (no baked pointer), rotated by `lerp(-135°, +135°, normValue)`.
  5. **Procedural Pointer:** Drawn on the cap face in `lava.pointerTip` (`#FFDEA0`) or `#ECEFF5`, modulated by state.
* **States & Interaction:**
  * `normal`: Ambient glow scales smoothly with parameter value (`0.15 + 0.55 * normValue`).
  * `hover`: Boost glow mask alpha by `+0.18`; pointer brightens to `#FFFFFF`.
  * `active` (dragging): Full glow intensity (`0.85`), value readout highlights in `text.accent`.
  * `disabled`: Dim cap opacity to `states.disabledOpacity` (`0.42`), hide glow mask and procedural arc.
  * Drag travel: `240 px` vertical drag for full sweep (`10×` fine with `Shift`/`Ctrl`/`Cmd`), `double-click` resets to default.

### 5.2 LCD Glass Windows (`lcd/`)
* **Variants:**
  * **Small (`lcd_small_bg`, `24 px` height, 9-slice `6, 8, 6, 8`):** Inline numeric readouts, pitch/cents display, BPM/sync badge, or single-line parameter editors.
  * **Large (`lcd_large_bg`, `64 px` height, 9-slice `12, 12, 12, 12`):** Multi-line preset LCD, mini transfer-curve / envelope preview, or gain-reduction readout well.
* **States & Mask Behavior:**
  * `normal`: Draw `lcd_{small,large}_bg` stretched via 9-slice; render crisp tabular text (`typography.lcdReadout`, `lcd.textPrimary`) or `1.5 px` trace (`lcd.tracePrimary`) inside `6 px` (`small`) / `10 px` (`large`) inner padding.
  * `hover` / `focused` (inline keyboard edit or interactive LCD): Composite `lcd_{small,large}_glow_mask` tinted with `lcd.backlightTint` (`#FF5E1440` at `0.35–0.65` alpha) over the glass well.
  * `active` (editing / modulation active): Increase glow mask alpha (`0.65–0.85`); show cursor/caret or active waveform trace.
  * `disabled`: Omit glow mask; render text/trace in `lcd.textMuted` (`#7D8390`) at `0.42` opacity.

### 5.3 Tactile Pads, Compact Push Buttons & Segmented Controls (`buttons/`)

#### 5.3.1 Large Square TAP Pad (`tap_pad_*`, `64 × 64 px`, 9-slice `10 px`)
* **Use Cases:** `TAP TEMPO`, `TRIGGER`, `AUDITION`, `FREEZE`, `HOLD`.
* **States:**
  * `normal`: `tap_pad_normal`, centered uppercase label (`text.secondary` or `text.primary`).
  * `hover`: `tap_pad_hover`, label in `text.primary`.
  * `active` (pressed or latched): `tap_pad_active` + `tap_pad_glow_mask` tinted with `lava.lavaOrange` (or `lava.amberHot` for momentary beat flash decaying over `~180 ms`).
  * `disabled`: `tap_pad_disabled`, label in `text.muted` at `0.42` opacity; ignore pointer events.

#### 5.3.2 Small Push Button (`push_btn_small_*`, `56 × 22 px`, 9-slice `6, 7, 6, 7`)
* **Use Cases:** Compact utility toggles (`SYNC`, `MONO`, `HQ`, `MUTE`, `SOLO`, `LEARN`).
* **States:**
  * `normal`: `push_btn_small_normal` (`10 px` uppercase label, `text.secondary`).
  * `hover`: `push_btn_small_hover` (`text.primary`).
  * `active`: `push_btn_small_active` + `push_btn_small_glow_mask` tinted with `lava.lavaOrange` (`text.primary` or `text.accent`).
  * `disabled`: `push_btn_small_disabled` (`text.muted` at `0.42` opacity).

#### 5.3.3 Segmented Control (`seg_{left,mid,right}_*`, `28 px` height, 9-slice)
* **Assembly:** Join `seg_left_*` + `0..N` × `seg_mid_*` + `seg_right_*` horizontally with `0 px` gap (`flush` inner seams) so the selected molten rim mask frames each active segment cleanly without double-bright overlap.
* **States per Segment:**
  * `unselected`: `seg_{part}_unselected`, label `text.secondary`.
  * `hover`: `seg_{part}_hover`, label `text.primary`.
  * `selected`: `seg_{part}_selected` + `seg_{part}_selected_rim_mask` tinted with `lava.lavaOrange` (`text.primary` semi-bold).
  * `disabled`: `seg_{part}_disabled`, label `text.muted` at `0.42` opacity.
* **Interaction:** Mutually exclusive radio selection (single click) or keyboard `Left`/`Right` arrow navigation when focused.

### 5.4 Vertical Faders (`faders/`)
* **Components:**
  * Track: `fader_track_bg` (`16 × 180 px` base, 9-slice `6, 4, 6, 4`), stretches to any module height.
  * Fill Mask: `fader_fill_mask` (`16 × 180 px` base, 9-slice `6, 4, 6, 4`), tinted with `lava.lavaOrange` → `lava.amberHot` gradient and clipped vertically from the thumb center down to the bottom of the track (`0%` bottom to `100%` top; or from `0 dB` / center reference for bipolar trims).
  * Thumbs: `fader_thumb_{28,36,44}_{normal,hover,active,disabled}` (`28×16`, `36×20`, `44×24 px`) centered horizontally on the `16 px` track.
  * Thumb Indicator Mask: `fader_thumb_glow_mask_{28,36,44}`, tinted with `lava.coreHighlight` (`#FFDB75`) at `0.55` alpha in `normal`, `0.80` in `hover`, `1.0` in `active`, and hidden (`0.0`) in `disabled`.
* **Interaction UX:**
  * Absolute click-to-jump on track (optional/configurable) or relative vertical drag (`Shift` for `10×` fine trim), `double-click` resets to `0.0 dB` / default, mouse wheel nudges `±0.5 dB` (`±0.1 dB` with `Shift`).

### 5.5 Horizontal Position Strips (`strips/`)
* **Use Cases:** Stereo Pan (`L — C — R`), Balance, Crossfader, Bipolar Morph.
* **Assembly (Bottom to Top):**
  1. `strip_well_bg` (`160 × 16 px` base, 9-slice `4, 8, 4, 8`), stretched to column width.
  2. `strip_fill_mask` (`160 × 16 px` base, 9-slice `4, 8, 4, 8`), tinted with `lava.lavaOrange` and clipped horizontally from Center (`x = 50%`) to current marker `x` (so Center `0` shows no bar, Left fills left of Center, Right fills right of Center).
  3. `strip_marker_cap` (`12 × 16 px` fixed) centered at current marker `x` (or omit cap if using pure luminous bar mode).
  4. `strip_marker_glow_mask` (`24 × 16 px` fixed) centered at current marker `x`, tinted with `lava.amberHot` (`0.75` normal, `1.0` hover/active, `0.0` disabled).
* **States & Interaction:**
  * Horizontal drag with `Shift` fine precision; `double-click` snaps to Center (`0.0`).
  * `disabled`: Hide `strip_fill_mask` and `strip_marker_glow_mask`; render `strip_marker_cap` at `0.42` opacity.

### 5.6 Tab Bar (`tabs/`, `28 px` height)
* **Assembly:** Optional `tab_bar_bg` (`240 × 28 px`, 9-slice `6, 8, 6, 8`) behind a horizontal row of equal-width or content-sized `tab_item_*` buttons (`100 × 28 px` base, 9-slice `6, 8, 6, 8`).
* **States:**
  * `inactive`: `tab_item_inactive`, label `typography.tabLabel` in `text.muted`.
  * `hover`: `tab_item_hover`, label in `text.secondary`.
  * `active`: `tab_item_active` + `tab_underline_mask` (9-slice `6, 10, 6, 10`) tinted with `lava.lavaOrange`, label in `text.primary`.
  * `disabled`: `tab_item_disabled`, label in `text.muted` at `0.42` opacity.

### 5.7 Monochrome Vector Toolbar Icons (`icons/`, `20 px` & `24 px`)
* **Styling:** All 20 icons (`select`, `magnet`, `lasso`, `point_to_point`, `curve_linear`, `curve_smooth`, `curve_scurve`, `grid`, `dice`, `undo`, `redo`, `trash`, `power`, `ab`, `save`, `reset`, `prev`, `next`, `link`, `settings`) inherit `currentColor` with `1.5 px` rounded stroke:
  * `normal`: `text.secondary` (`#A5AAB4`)
  * `hover`: `text.primary` (`#ECEFF5`)
  * `active` / `latched` (e.g., `magnet`, `grid`, `link`, `power` ON, active curve/tool): `text.accent` (`#FF8C3A`) or `lava.lavaOrange` (`#FF5E14`)
  * `disabled`: `text.muted` (`#6F7480`) at `0.42` opacity
* **Sizing Guidance:** Use `20 × 20 px` inside `24–28 px` compact toolbars/headers (`tab_bar`, envelope editor toolbar, `push_btn_small` pairs) and `24 × 24 px` inside `32–44 px` main headers or `tap_pad` tool buttons.

### 5.8 Drum / Sample Pads (`pads/`)
* **Dimensions:** `64 × 64 px` base (`14 px` 9-slice insets keep corner radius and the top-right activity LED socket unstretched at any grid aspect ratio).
* **States & Compositing:**
  * `empty`: `pad_empty` (recessed slot; shows subtle `+` or drop-target prompt drawn dynamically by code on hover/drag-over).
  * `loaded`: `pad_loaded` (raised tactile graphite pad with unlit top-right LED socket).
  * `hover`: `pad_hover` (lifted highlight).
  * `selected`: `pad_selected` + `pad_selected_rim_mask` tinted with `lava.lavaOrange` (`#FF5E14`).
  * `pressed` (mouse down or MIDI trigger): `pad_pressed` (and optionally `pad_selected_rim_mask` if also selected).
  * **Activity LED (`pad_led_mask`):** Composite over any non-empty pad state (`loaded`, `hover`, `selected`, `pressed`) tinted with `lava.amberHot` (`#FFA32E`) or `lava.coreHighlight` (`#FFDB75`), driven by voice trigger / gate envelope (`~120 ms` fast decay on one-shot hit, sustained while gated).

### 5.9 Checkboxes (`checkbox/`)
* **Dimensions:** `18 × 18 px` fixed (`36 × 36 px` @2x), paired with `8 px` horizontal gap and `10 px` / `11 px` label.
* **States:**
  * `off`: `checkbox_off`, label `text.secondary`.
  * `hover`: `checkbox_hover` (if unchecked) or `checkbox_on` + `checkbox_check_mask` at `1.0` alpha (if checked), label `text.primary`.
  * `on`: `checkbox_on` + `checkbox_check_mask` tinted with `lava.lavaOrange` (or `lava.amberHot`), label `text.primary`.
  * `disabled`: `checkbox_disabled` (omit `checkbox_check_mask` or draw dimmed at `0.30` alpha if showing locked checked state), label `text.muted` at `0.42` opacity.

### 5.10 Horizontal Seek Sliders (`sliders/`)
* **Use Cases:** Audio sample/loop seek bars, timeline scrubbers, compact horizontal parameter sliders.
* **Assembly (Bottom to Top):**
  1. `slider_track_bg` (`160 × 10 px` base, 9-slice `3, 6, 3, 6`), stretched to full seek width.
  2. `slider_fill_mask` (`160 × 10 px` base, 9-slice `3, 6, 3, 6`), tinted with `lava.lavaOrange` and clipped horizontally from left edge (`x = 0`) to thumb center `x`.
  3. `slider_thumb_14_{normal,hover,active,disabled}` (`14 × 14 px` fixed) centered vertically on the `10 px` track and positioned at normalized progress `x`.
  4. `slider_thumb_glow_mask_14` (`14 × 14 px` fixed), tinted with `lava.amberHot` (`0.45` normal, `0.80` hover, `1.0` active/scrubbing, `0.0` disabled).
* **Interaction UX:** Click anywhere on track to jump/seek immediately; drag horizontally for smooth scrubbing (`Shift` for `10×` fine scrub).

---

## 6. CLI Implementation Acceptance Checklist

- [ ] All colors, radii, and font sizes are read from `design_tokens.json` (no ad-hoc hardcoded hex values).
- [ ] All `@1x` and `@2x` assets from `ASSET_MANIFEST.md` are bundled via CMake `BinaryData` and load cleanly at runtime.
- [ ] Knobs sweep accurately from `-135°` to `+135°`, support `Shift` fine-drag, `double-click` reset, and mouse-wheel input without clipping the outer lava glow.
- [ ] Module cards resize cleanly using 9-slice insets (`panel_card_9slice`) without stretching corner radii.
- [ ] Stereo meters display calibrated `0` to `-48 dB` levels with smooth falloff and clickable clip reset.
- [ ] UI renders crisply at `100%`, `150%`, and `200%` OS display scaling with no overlapping labels or clipped text.
- [ ] Extended v1.1 bodies render in neutral graphite with white-on-alpha mask layers (`*_mask*.png`) tinted dynamically from `design_tokens.json`.
- [ ] All 9-slice extended components (`lcd`, `buttons`, `faders`, `strips`, `tabs`) use exact insets from `ASSET_MANIFEST.md` without corner distortion.
- [ ] Monochrome `20 px` and `24 px` SVG icons (`icons/`) bind `currentColor` to `normal` / `hover` / `active` / `disabled` state tokens.
