# MXUI / Lava Asset Pack — SDD & CLI Asset Manifest

Complete visual asset kit for a dark anodized-metal & glowing-lava audio plugin UI (`CARBON` / `Delay Master` / `MXUI` style).  
All raster PNGs include **alpha transparency** (except seamless tileable surface textures) and are provided in **`@1x`** and **`@2x` (HiDPI)** resolutions, plus crisp **SVG** vector icons.

---

## Folder Structure

```text
lava-asset-pack/
├── ASSET_MANIFEST.md
├── design_tokens.json
├── preview_all_assets.png
├── knobs/
│   ├── lava_knob_matrix_preview.png
│   ├── modular/
│   │   ├── knob_backplate_{36,48,72}{,@2x}.png
│   │   ├── knob_cap_{36,48,72}{,@2x}.png
│   │   └── knob_cap_nopointer_{36,48,72}{,@2x}.png
│   └── filmstrips/
│       └── knob_lava_filmstrip_{36,48,72}_64f{,@2x}.png
├── toggles_and_buttons/
│   ├── pill_toggle_{off,on}{,@2x}.png
│   ├── led_dot_{off,on}{,@2x}.png
│   ├── button_metal_{normal,hover,active}{,@2x}.png
│   ├── mode_pill_{inactive,active}{,@2x}.png
│   └── icon_{prev,next,link,settings}.svg
├── dropdowns_and_icons/
│   ├── dropdown_bg_{normal,hover}{,@2x}.png
│   ├── dropdown_chevron.svg
│   ├── icon_lfo_{sine,triangle,saw,square}.svg
│   ├── icon_eq_{lowshelf,bell,highshelf}.svg
│   └── icon_stereo_width.svg
├── meters_and_displays/
│   ├── meter_well_bg{,@2x}.png
│   ├── meter_fill_lava{,@2x}.png
│   ├── meter_scale_db{,@2x}.png
│   └── display_screen_frame{,@2x}.png
├── surfaces_and_panels/
│   ├── bg_brushed_diagonal_512.png
│   ├── bg_carbon_weave_512.png
│   ├── panel_card_9slice{,@2x}.png
│   └── header_bar_bg{,@2x}.png
├── knobs_hero/
│   ├── knob_hero_bezel_{96,120}{,@2x}.png
│   ├── knob_hero_cap_{96,120}{,@2x}.png
│   └── knob_hero_glow_mask_{96,120}{,@2x}.png
├── lcd/
│   ├── lcd_small_bg{,@2x}.png
│   ├── lcd_small_glow_mask{,@2x}.png
│   ├── lcd_large_bg{,@2x}.png
│   └── lcd_large_glow_mask{,@2x}.png
├── buttons/
│   ├── tap_pad_{normal,hover,active,disabled}{,@2x}.png
│   ├── tap_pad_glow_mask{,@2x}.png
│   ├── push_btn_small_{normal,hover,active,disabled}{,@2x}.png
│   ├── push_btn_small_glow_mask{,@2x}.png
│   ├── seg_{left,mid,right}_{unselected,hover,selected,disabled}{,@2x}.png
│   └── seg_{left,mid,right}_selected_rim_mask{,@2x}.png
├── faders/
│   ├── fader_track_bg{,@2x}.png
│   ├── fader_fill_mask{,@2x}.png
│   ├── fader_thumb_{28,36,44}_{normal,hover,active,disabled}{,@2x}.png
│   └── fader_thumb_glow_mask_{28,36,44}{,@2x}.png
├── strips/
│   ├── strip_well_bg{,@2x}.png
│   ├── strip_fill_mask{,@2x}.png
│   ├── strip_marker_cap{,@2x}.png
│   └── strip_marker_glow_mask{,@2x}.png
├── tabs/
│   ├── tab_bar_bg{,@2x}.png
│   ├── tab_item_{inactive,hover,active,disabled}{,@2x}.png
│   └── tab_underline_mask{,@2x}.png
├── icons/
│   └── icon_{select,magnet,lasso,point_to_point,curve_linear,curve_smooth,curve_scurve,grid,dice,undo,redo,trash,power,ab,save,reset,prev,next,link,settings}_{20,24}.svg
├── pads/
│   ├── pad_{empty,loaded,hover,selected,pressed}{,@2x}.png
│   ├── pad_selected_rim_mask{,@2x}.png
│   └── pad_led_mask{,@2x}.png
├── checkbox/
│   ├── checkbox_{off,on,hover,disabled}{,@2x}.png
│   └── checkbox_check_mask{,@2x}.png
└── sliders/
    ├── slider_track_bg{,@2x}.png
    ├── slider_fill_mask{,@2x}.png
    ├── slider_thumb_14_{normal,hover,active,disabled}{,@2x}.png
    └── slider_thumb_glow_mask_14{,@2x}.png
```

---

## Asset Specifications for CLI Implementation

### 1. Knobs (`knobs/`)
* **Sweep Geometry:** `-135°` (7:30) to `+135°` (4:30) relative to 12 o'clock (`270°` total sweep).
* **Sizes (`@1x` / `@2x`):**
  * Small: `36 × 36 px` (`72 × 72 px` @2x)
  * Medium: `48 × 48 px` (`96 × 96 px` @2x)
  * Large: `72 × 72 px` (`144 × 144 px` @2x)
* **Option A — Filmstrips (`knobs/filmstrips/`):**
  * Vertical spritesheets with **64 frames** stacked top-to-bottom (`0%` to `100%`).
  * Frame dimensions: `36 × 2304`, `48 × 3072`, `72 × 4608` (double for `@2x`).
* **Option B — Modular Layers (`knobs/modular/`):**
  * `knob_backplate_*`: Static recessed bezel, tick ring, and inactive ember track.
  * `knob_cap_*`: Brushed metallic cap with pointer pointing straight up (`0°` / 12 o'clock). Rotate around center by `lerp(-135°, +135°, normalizedValue)` and draw the glowing lava arc using `design_tokens.json` colors (`lava.emberDeep` → `lava.lavaOrange` → `lava.coreHighlight`).
  * `knob_cap_nopointer_*`: Same brushed cap without pointer if drawing pointer procedurally.

### 2. Toggles, LEDs & Buttons (`toggles_and_buttons/`)
| Asset | `@1x` Size | `@2x` Size | Usage / 9-Slice Insets |
|---|---|---|---|
| `pill_toggle_{off,on}` | `38 × 22` | `76 × 44` | Fixed-size pill switch |
| `led_dot_{off,on}` | `16 × 16` | `32 × 32` | Status LED next to buttons/modes |
| `button_metal_{normal,hover,active}` | `116 × 32` | `232 × 64` | 9-slice insets: `10px` (`20px` @2x) all sides |
| `mode_pill_{inactive,active}` | `112 × 32` | `224 × 64` | 9-slice insets: `16px` horizontal, `10px` vertical |
| `icon_{prev,next,link,settings}.svg` | vector | vector | Header action icons (`16×16` / `18×18` viewBox) |

### 3. Dropdowns & Audio Icons (`dropdowns_and_icons/`)
| Asset | `@1x` Size | `@2x` Size | Usage / Notes |
|---|---|---|---|
| `dropdown_bg_{normal,hover}` | `164 × 30` | `328 × 60` | 9-slice insets: `8px` (`16px` @2x) all sides |
| `dropdown_chevron.svg` | `16 × 16` | vector | Place `10px` from right edge of dropdown |
| `icon_lfo_*.svg` | `32 × 16` | vector | LFO shape selector icons |
| `icon_eq_*.svg`, `icon_stereo_width.svg` | `24 × 16` | vector | EQ / Width mini curve icons above knobs |

### 4. Meters & Displays (`meters_and_displays/`)
| Asset | `@1x` Size | `@2x` Size | Usage / Notes |
|---|---|---|---|
| `meter_well_bg` | `12 × 180` | `24 × 360` | Recessed meter channel (9-slice vertical `4px`) |
| `meter_fill_lava` | `8 × 174` | `16 × 348` | Clip/draw from bottom up based on dB level |
| `meter_scale_db` | `36 × 180` | `72 × 360` | Transparent dB labels (`0` down to `-48`) |
| `display_screen_frame` | `340 × 180` | `680 × 360` | 9-slice insets: `12px` (`24px` @2x) all sides |

### 5. Surfaces & Panels (`surfaces_and_panels/`)
| Asset | `@1x` Size | `@2x` Size | Usage / Notes |
|---|---|---|---|
| `bg_brushed_diagonal_512.png` | `512 × 512` | — | Seamless tileable diagonal brushed metal |
| `bg_carbon_weave_512.png` | `512 × 512` | — | Seamless tileable carbon-fiber weave |
| `panel_card_9slice` | `240 × 160` | `480 × 320` | Module card container (9-slice `14px` / `28px` @2x) |
| `header_bar_bg` | `600 × 44` | `1200 × 88` | Top bar background (9-slice `14px` / `28px` @2x) |

---

### Mask Tinting Convention (Sections 6–11)
All extended component bodies use **neutral anodized graphite** (`RGBA` PNG, transparent background). All illumination layers (`*_mask*.png`) are authored as **pure white (`#FFFFFF`) on alpha** so host code can tint them at draw time with any token from `design_tokens.json` (e.g., `lava.lavaOrange`, `lava.amberHot`, `lcd.backlightTint`).

---

### 6. Hero Knobs (`knobs_hero/`)
No baked arc, pointer, or tick marks. Code draws procedural arcs/pointers over the bezel and below/on the cap.

| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets | Role / Notes |
|---|---|---|---|---|
| `knob_hero_bezel_96.png` / `knob_hero_bezel_96@2x.png` | `96 × 96` | `192 × 192` | Fixed (none) | Recessed graphite channel & outer bezel |
| `knob_hero_bezel_120.png` / `knob_hero_bezel_120@2x.png` | `120 × 120` | `240 × 240` | Fixed (none) | Large recessed graphite channel & outer bezel |
| `knob_hero_cap_96.png` / `knob_hero_cap_96@2x.png` | `96 × 96` | `192 × 192` | Fixed (none) | Radial-brushed graphite hero cap (no pointer) |
| `knob_hero_cap_120.png` / `knob_hero_cap_120@2x.png` | `120 × 120` | `240 × 240` | Fixed (none) | Large radial-brushed graphite hero cap (no pointer) |
| `knob_hero_glow_mask_96.png` / `knob_hero_glow_mask_96@2x.png` | `96 × 96` | `192 × 192` | Fixed (none) | White-on-alpha channel ambient glow mask |
| `knob_hero_glow_mask_120.png` / `knob_hero_glow_mask_120@2x.png` | `120 × 120` | `240 × 240` | Fixed (none) | White-on-alpha channel ambient glow mask |

---

### 7. LCD Glass Windows (`lcd/`)
Recessed smoked-glass wells with subtle inner vignette and thin metallic bevel.

| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | Role / Notes |
|---|---|---|---|---|
| `lcd_small_bg.png` / `lcd_small_bg@2x.png` | `120 × 24` | `240 × 48` | `6, 8, 6, 8` (`12, 16, 12, 16` @2x) | Compact 24 px high LCD readout well |
| `lcd_small_glow_mask.png` / `lcd_small_glow_mask@2x.png` | `120 × 24` | `240 × 48` | `6, 8, 6, 8` (`12, 16, 12, 16` @2x) | White-on-alpha inner edge backlight mask |
| `lcd_large_bg.png` / `lcd_large_bg@2x.png` | `220 × 64` | `440 × 128` | `12, 12, 12, 12` (`24, 24, 24, 24` @2x) | Large 64 px high LCD readout / mini-scope well |
| `lcd_large_glow_mask.png` / `lcd_large_glow_mask@2x.png` | `220 × 64` | `440 × 128` | `12, 12, 12, 12` (`24, 24, 24, 24` @2x) | White-on-alpha inner edge backlight mask |

---

### 8. Buttons & Segmented Controls (`buttons/`)

#### 8.1 Large Square TAP Pad (`64 × 64`)
| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | State / Role |
|---|---|---|---|---|
| `tap_pad_normal.png` / `tap_pad_normal@2x.png` | `64 × 64` | `128 × 128` | `10, 10, 10, 10` (`20, 20, 20, 20` @2x) | Neutral graphite resting pad |
| `tap_pad_hover.png` / `tap_pad_hover@2x.png` | `64 × 64` | `128 × 128` | `10, 10, 10, 10` (`20, 20, 20, 20` @2x) | Pointer hover highlight |
| `tap_pad_active.png` / `tap_pad_active@2x.png` | `64 × 64` | `128 × 128` | `10, 10, 10, 10` (`20, 20, 20, 20` @2x) | Depressed / latched graphite pad |
| `tap_pad_disabled.png` / `tap_pad_disabled@2x.png` | `64 × 64` | `128 × 128` | `10, 10, 10, 10` (`20, 20, 20, 20` @2x) | Disabled low-contrast pad |
| `tap_pad_glow_mask.png` / `tap_pad_glow_mask@2x.png` | `64 × 64` | `128 × 128` | `10, 10, 10, 10` (`20, 20, 20, 20` @2x) | White-on-alpha molten rim + halo mask |

#### 8.2 Small Push Button (`56 × 22`)
| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | State / Role |
|---|---|---|---|---|
| `push_btn_small_normal.png` / `push_btn_small_normal@2x.png` | `56 × 22` | `112 × 44` | `6, 7, 6, 7` (`12, 14, 12, 14` @2x) | Neutral graphite resting button |
| `push_btn_small_hover.png` / `push_btn_small_hover@2x.png` | `56 × 22` | `112 × 44` | `6, 7, 6, 7` (`12, 14, 12, 14` @2x) | Pointer hover highlight |
| `push_btn_small_active.png` / `push_btn_small_active@2x.png` | `56 × 22` | `112 × 44` | `6, 7, 6, 7` (`12, 14, 12, 14` @2x) | Pressed / latched graphite button |
| `push_btn_small_disabled.png` / `push_btn_small_disabled@2x.png` | `56 × 22` | `112 × 44` | `6, 7, 6, 7` (`12, 14, 12, 14` @2x) | Disabled low-contrast button |
| `push_btn_small_glow_mask.png` / `push_btn_small_glow_mask@2x.png` | `56 × 22` | `112 × 44` | `6, 7, 6, 7` (`12, 14, 12, 14` @2x) | White-on-alpha molten rim + halo mask |

#### 8.3 Segmented Control (`48 × 28` per segment, 9-slice)
| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | Part / State |
|---|---|---|---|---|
| `seg_left_unselected.png` / `seg_left_unselected@2x.png` | `48 × 28` | `96 × 56` | `6, 4, 6, 8` (`12, 8, 12, 16` @2x) | Left cap, unselected |
| `seg_left_hover.png` / `seg_left_hover@2x.png` | `48 × 28` | `96 × 56` | `6, 4, 6, 8` (`12, 8, 12, 16` @2x) | Left cap, hover |
| `seg_left_selected.png` / `seg_left_selected@2x.png` | `48 × 28` | `96 × 56` | `6, 4, 6, 8` (`12, 8, 12, 16` @2x) | Left cap, selected base |
| `seg_left_disabled.png` / `seg_left_disabled@2x.png` | `48 × 28` | `96 × 56` | `6, 4, 6, 8` (`12, 8, 12, 16` @2x) | Left cap, disabled |
| `seg_left_selected_rim_mask.png` / `seg_left_selected_rim_mask@2x.png` | `48 × 28` | `96 × 56` | `6, 4, 6, 8` (`12, 8, 12, 16` @2x) | Left cap molten rim mask |
| `seg_mid_unselected.png` / `seg_mid_unselected@2x.png` | `48 × 28` | `96 × 56` | `6, 6, 6, 6` (`12, 12, 12, 12` @2x) | Middle segment, unselected |
| `seg_mid_hover.png` / `seg_mid_hover@2x.png` | `48 × 28` | `96 × 56` | `6, 6, 6, 6` (`12, 12, 12, 12` @2x) | Middle segment, hover |
| `seg_mid_selected.png` / `seg_mid_selected@2x.png` | `48 × 28` | `96 × 56` | `6, 6, 6, 6` (`12, 12, 12, 12` @2x) | Middle segment, selected base |
| `seg_mid_disabled.png` / `seg_mid_disabled@2x.png` | `48 × 28` | `96 × 56` | `6, 6, 6, 6` (`12, 12, 12, 12` @2x) | Middle segment, disabled |
| `seg_mid_selected_rim_mask.png` / `seg_mid_selected_rim_mask@2x.png` | `48 × 28` | `96 × 56` | `6, 6, 6, 6` (`12, 12, 12, 12` @2x) | Middle segment molten rim mask |
| `seg_right_unselected.png` / `seg_right_unselected@2x.png` | `48 × 28` | `96 × 56` | `6, 8, 6, 4` (`12, 16, 12, 8` @2x) | Right cap, unselected |
| `seg_right_hover.png` / `seg_right_hover@2x.png` | `48 × 28` | `96 × 56` | `6, 8, 6, 4` (`12, 16, 12, 8` @2x) | Right cap, hover |
| `seg_right_selected.png` / `seg_right_selected@2x.png` | `48 × 28` | `96 × 56` | `6, 8, 6, 4` (`12, 16, 12, 8` @2x) | Right cap, selected base |
| `seg_right_disabled.png` / `seg_right_disabled@2x.png` | `48 × 28` | `96 × 56` | `6, 8, 6, 4` (`12, 16, 12, 8` @2x) | Right cap, disabled |
| `seg_right_selected_rim_mask.png` / `seg_right_selected_rim_mask@2x.png` | `48 × 28` | `96 × 56` | `6, 8, 6, 4` (`12, 16, 12, 8` @2x) | Right cap molten rim mask |

---

### 9. Vertical Faders (`faders/`)

| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | Role / State |
|---|---|---|---|---|
| `fader_track_bg.png` / `fader_track_bg@2x.png` | `16 × 180` | `32 × 360` | `6, 4, 6, 4` (`12, 8, 12, 8` @2x) | Recessed fader channel well |
| `fader_fill_mask.png` / `fader_fill_mask@2x.png` | `16 × 180` | `32 × 360` | `6, 4, 6, 4` (`12, 8, 12, 8` @2x) | White-on-alpha lava fill mask (clip below thumb) |
| `fader_thumb_28_normal.png` / `fader_thumb_28_normal@2x.png` | `28 × 16` | `56 × 32` | Fixed (none) | Compact 28 px fader thumb, normal |
| `fader_thumb_28_hover.png` / `fader_thumb_28_hover@2x.png` | `28 × 16` | `56 × 32` | Fixed (none) | Compact 28 px fader thumb, hover |
| `fader_thumb_28_active.png` / `fader_thumb_28_active@2x.png` | `28 × 16` | `56 × 32` | Fixed (none) | Compact 28 px fader thumb, active/dragging |
| `fader_thumb_28_disabled.png` / `fader_thumb_28_disabled@2x.png` | `28 × 16` | `56 × 32` | Fixed (none) | Compact 28 px fader thumb, disabled |
| `fader_thumb_glow_mask_28.png` / `fader_thumb_glow_mask_28@2x.png` | `28 × 16` | `56 × 32` | Fixed (none) | 28 px thumb indicator line glow mask |
| `fader_thumb_36_normal.png` / `fader_thumb_36_normal@2x.png` | `36 × 20` | `72 × 40` | Fixed (none) | Standard 36 px fader thumb, normal |
| `fader_thumb_36_hover.png` / `fader_thumb_36_hover@2x.png` | `36 × 20` | `72 × 40` | Fixed (none) | Standard 36 px fader thumb, hover |
| `fader_thumb_36_active.png` / `fader_thumb_36_active@2x.png` | `36 × 20` | `72 × 40` | Fixed (none) | Standard 36 px fader thumb, active/dragging |
| `fader_thumb_36_disabled.png` / `fader_thumb_36_disabled@2x.png` | `36 × 20` | `72 × 40` | Fixed (none) | Standard 36 px fader thumb, disabled |
| `fader_thumb_glow_mask_36.png` / `fader_thumb_glow_mask_36@2x.png` | `36 × 20` | `72 × 40` | Fixed (none) | 36 px thumb indicator line glow mask |
| `fader_thumb_44_normal.png` / `fader_thumb_44_normal@2x.png` | `44 × 24` | `88 × 48` | Fixed (none) | Master 44 px fader thumb, normal |
| `fader_thumb_44_hover.png` / `fader_thumb_44_hover@2x.png` | `44 × 24` | `88 × 48` | Fixed (none) | Master 44 px fader thumb, hover |
| `fader_thumb_44_active.png` / `fader_thumb_44_active@2x.png` | `44 × 24` | `88 × 48` | Fixed (none) | Master 44 px fader thumb, active/dragging |
| `fader_thumb_44_disabled.png` / `fader_thumb_44_disabled@2x.png` | `44 × 24` | `88 × 48` | Fixed (none) | Master 44 px fader thumb, disabled |
| `fader_thumb_glow_mask_44.png` / `fader_thumb_glow_mask_44@2x.png` | `44 × 24` | `88 × 48` | Fixed (none) | 44 px thumb indicator line glow mask |

---

### 10. Horizontal Position Strips (`strips/`)

| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | Role / Notes |
|---|---|---|---|---|
| `strip_well_bg.png` / `strip_well_bg@2x.png` | `160 × 16` | `320 × 32` | `4, 8, 4, 8` (`8, 16, 8, 16` @2x) | Recessed horizontal strip well (Pan L-C-R) |
| `strip_fill_mask.png` / `strip_fill_mask@2x.png` | `160 × 16` | `320 × 32` | `4, 8, 4, 8` (`8, 16, 8, 16` @2x) | White-on-alpha fill mask (clip from Center to value) |
| `strip_marker_cap.png` / `strip_marker_cap@2x.png` | `12 × 16` | `24 × 32` | Fixed (none) | Neutral graphite position marker puck |
| `strip_marker_glow_mask.png` / `strip_marker_glow_mask@2x.png` | `24 × 16` | `48 × 32` | Fixed (none) | White-on-alpha vertical marker + halo glow mask |

---

### 11. Tab Bar (`tabs/`)
All tab bar assets are `28 px` high (`56 px` @2x).

| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | Role / State |
|---|---|---|---|---|
| `tab_bar_bg.png` / `tab_bar_bg@2x.png` | `240 × 28` | `480 × 56` | `6, 8, 6, 8` (`12, 16, 12, 16` @2x) | Recessed tab bar container strip |
| `tab_item_inactive.png` / `tab_item_inactive@2x.png` | `100 × 28` | `200 × 56` | `6, 8, 6, 8` (`12, 16, 12, 16` @2x) | Unselected tab, neutral graphite |
| `tab_item_hover.png` / `tab_item_hover@2x.png` | `100 × 28` | `200 × 56` | `6, 8, 6, 8` (`12, 16, 12, 16` @2x) | Hovered tab, elevated graphite |
| `tab_item_active.png` / `tab_item_active@2x.png` | `100 × 28` | `200 × 56` | `6, 8, 6, 8` (`12, 16, 12, 16` @2x) | Selected tab base with bottom underline groove |
| `tab_item_disabled.png` / `tab_item_disabled@2x.png` | `100 × 28` | `200 × 56` | `6, 8, 6, 8` (`12, 16, 12, 16` @2x) | Disabled low-contrast tab |
| `tab_underline_mask.png` / `tab_underline_mask@2x.png` | `100 × 28` | `200 × 56` | `6, 10, 6, 10` (`12, 20, 12, 20` @2x) | White-on-alpha glowing bottom underline mask |

---

### 12. Monochrome Vector Toolbar Icons (`icons/`)
All icons are provided in both **`20 × 20`** (`*_20.svg`) and **`24 × 24`** (`*_24.svg`) viewBoxes using `fill="none"`, `stroke="currentColor"`, `stroke-width="1.5"`, `stroke-linecap="round"`, `stroke-linejoin="round"`.

| Base Name | `20 px` File (`20×20` viewBox) | `24 px` File (`24×24` viewBox) | 9-Slice | Description |
|---|---|---|---|---|
| `select` | `icon_select_20.svg` | `icon_select_24.svg` | Vector | Pointer / selection arrow |
| `magnet` | `icon_magnet_20.svg` | `icon_magnet_24.svg` | Vector | Horseshoe snap / magnet toggle |
| `lasso` | `icon_lasso_20.svg` | `icon_lasso_24.svg` | Vector | Dashed marquee / lasso selection |
| `point_to_point` | `icon_point_to_point_20.svg` | `icon_point_to_point_24.svg` | Vector | Breakpoint / point-to-point envelope tool |
| `curve_linear` | `icon_curve_linear_20.svg` | `icon_curve_linear_24.svg` | Vector | Linear curve segment |
| `curve_smooth` | `icon_curve_smooth_20.svg` | `icon_curve_smooth_24.svg` | Vector | Smooth / exponential curve segment |
| `curve_scurve` | `icon_curve_scurve_20.svg` | `icon_curve_scurve_24.svg` | Vector | S-curve / sigmoid segment |
| `grid` | `icon_grid_20.svg` | `icon_grid_24.svg` | Vector | Snap grid overlay toggle |
| `dice` | `icon_dice_20.svg` | `icon_dice_24.svg` | Vector | Randomize / dice action |
| `undo` | `icon_undo_20.svg` | `icon_undo_24.svg` | Vector | Undo last edit |
| `redo` | `icon_redo_20.svg` | `icon_redo_24.svg` | Vector | Redo edit |
| `trash` | `icon_trash_20.svg` | `icon_trash_24.svg` | Vector | Delete / clear selection |
| `power` | `icon_power_20.svg` | `icon_power_24.svg` | Vector | Module bypass / power |
| `ab` | `icon_ab_20.svg` | `icon_ab_24.svg` | Vector | A/B state comparator (vector paths) |
| `save` | `icon_save_20.svg` | `icon_save_24.svg` | Vector | Save preset / state |
| `reset` | `icon_reset_20.svg` | `icon_reset_24.svg` | Vector | Reset to default |
| `prev` | `icon_prev_20.svg` | `icon_prev_24.svg` | Vector | Previous preset / step |
| `next` | `icon_next_20.svg` | `icon_next_24.svg` | Vector | Next preset / step |
| `link` | `icon_link_20.svg` | `icon_link_24.svg` | Vector | Link / lock stereo or parameter group |
| `settings` | `icon_settings_20.svg` | `icon_settings_24.svg` | Vector | Preferences / settings gear |

---

### 13. Drum Pads (`pads/`)
`64 × 64` 9-slice drum pads (`14 px` insets keep the corner radius and top-right corner LED socket unstretched when resized).

| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | State / Role |
|---|---|---|---|---|
| `pad_empty.png` / `pad_empty@2x.png` | `64 × 64` | `128 × 128` | `14, 14, 14, 14` (`28, 28, 28, 28` @2x) | Recessed empty pad slot (no sample loaded) |
| `pad_loaded.png` / `pad_loaded@2x.png` | `64 × 64` | `128 × 128` | `14, 14, 14, 14` (`28, 28, 28, 28` @2x) | Raised tactile graphite pad with unlit LED socket |
| `pad_hover.png` / `pad_hover@2x.png` | `64 × 64` | `128 × 128` | `14, 14, 14, 14` (`28, 28, 28, 28` @2x) | Pointer hover highlight |
| `pad_selected.png` / `pad_selected@2x.png` | `64 × 64` | `128 × 128` | `14, 14, 14, 14` (`28, 28, 28, 28` @2x) | Selected neutral graphite pad base |
| `pad_pressed.png` / `pad_pressed@2x.png` | `64 × 64` | `128 × 128` | `14, 14, 14, 14` (`28, 28, 28, 28` @2x) | Depressed hit/trigger pad state |
| `pad_selected_rim_mask.png` / `pad_selected_rim_mask@2x.png` | `64 × 64` | `128 × 128` | `14, 14, 14, 14` (`28, 28, 28, 28` @2x) | White-on-alpha molten rim + halo mask |
| `pad_led_mask.png` / `pad_led_mask@2x.png` | `64 × 64` | `128 × 128` | `14, 14, 14, 14` (`28, 28, 28, 28` @2x) | White-on-alpha top-right corner activity LED mask |

---

### 14. Checkboxes (`checkbox/`)

| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets | State / Role |
|---|---|---|---|---|
| `checkbox_off.png` / `checkbox_off@2x.png` | `18 × 18` | `36 × 36` | Fixed (none) | Unchecked recessed graphite box |
| `checkbox_on.png` / `checkbox_on@2x.png` | `18 × 18` | `36 × 36` | Fixed (none) | Checked neutral graphite base |
| `checkbox_hover.png` / `checkbox_hover@2x.png` | `18 × 18` | `36 × 36` | Fixed (none) | Pointer hover highlight |
| `checkbox_disabled.png` / `checkbox_disabled@2x.png` | `18 × 18` | `36 × 36` | Fixed (none) | Disabled low-contrast box |
| `checkbox_check_mask.png` / `checkbox_check_mask@2x.png` | `18 × 18` | `36 × 36` | Fixed (none) | White-on-alpha checkmark + inner rim light mask |

---

### 15. Seek / Horizontal Sliders (`sliders/`)

| File (`@1x` / `@2x`) | `@1x` Size | `@2x` Size | 9-Slice Insets (`T, R, B, L`) | State / Role |
|---|---|---|---|---|
| `slider_track_bg.png` / `slider_track_bg@2x.png` | `160 × 10` | `320 × 20` | `3, 6, 3, 6` (`6, 12, 6, 12` @2x) | Recessed horizontal seek groove |
| `slider_fill_mask.png` / `slider_fill_mask@2x.png` | `160 × 10` | `320 × 20` | `3, 6, 3, 6` (`6, 12, 6, 12` @2x) | White-on-alpha horizontal fill mask (clip left-to-thumb) |
| `slider_thumb_14_normal.png` / `slider_thumb_14_normal@2x.png` | `14 × 14` | `28 × 28` | Fixed (none) | 14 px circular graphite thumb, normal |
| `slider_thumb_14_hover.png` / `slider_thumb_14_hover@2x.png` | `14 × 14` | `28 × 28` | Fixed (none) | 14 px circular graphite thumb, hover |
| `slider_thumb_14_active.png` / `slider_thumb_14_active@2x.png` | `14 × 14` | `28 × 28` | Fixed (none) | 14 px circular graphite thumb, scrubbing/active |
| `slider_thumb_14_disabled.png` / `slider_thumb_14_disabled@2x.png` | `14 × 14` | `28 × 28` | Fixed (none) | 14 px circular graphite thumb, disabled |
| `slider_thumb_glow_mask_14.png` / `slider_thumb_glow_mask_14@2x.png` | `14 × 14` | `28 × 28` | Fixed (none) | White-on-alpha thumb rim & center dot glow mask |
