# MaXXXtudio UI Guidelines (MxUi)

Single source of truth for building and migrating plugin UIs.
Stack: C++ / JUCE / CMake only. No external UI frameworks.

> **Note for the AI assistant:** keep the examples and component list aligned with
> the implemented API. Never leave this file out of date.

---

## 1. Principles

1. **One library, many plugins.** Every plugin UI is assembled from `MxUi`
   components. A plugin never draws its own knob, panel, LED, button or meter.
2. **No hardcoded colours in plugin UIs.** Colours come from `MxSkin` (material)
   and `ThemeColors` (accents). When the theme changes, refresh the component
   skins with `setSkin`.
3. **Depth is simulated in 2D.** Light always comes from the top. No 3D models.
4. **Cache everything expensive.** Shadows, glows, textures and static
   backgrounds are rendered once into a `juce::Image` and reused.
5. **UI never touches DSP.** Do not change processing code, parameter IDs,
   parameter ranges or saved state while working on the UI.
6. **One plugin at a time.** Compile, verify, commit, then move on.

---

## 2. Library layout

```
src/ui/MxUi/
  MxSkin.h/.cpp          Silver aluminum material and current accent tokens
  MxSkinManager.h/.cpp   Theme-change notifications and cache refresh
  MxLookAndFeel.h/.cpp   Shared skin-aware LookAndFeel base
  MxAssets.h/.cpp        BinaryData loading + size/scale-factor image cache
  MxKnob.h/.cpp          Rotary control (cap image + ring + indicator + ticks)
  MxPanel.h/.cpp         Titled card with textured background
  MxToggle.h/.cpp        LED-style toggle
  MxButton.h/.cpp        Bevelled push button
  MxMeter.h/.cpp         Segmented level meter
  MxComboBox.h/.cpp      Styled dropdown
  MxValueField.h/.cpp    Inset numeric/text readout
  MxGlassDisplay.h/.cpp  Glass window with pluggable content
```

CMake: `MxUi` is a static library target. Link it to the target that owns the
plugin editor:

```cmake
target_link_libraries(DelayMaster PRIVATE MxUi)
```

Assets are embedded with `juce_add_binary_data`. Fonts: **Inter** for text,
**JetBrains Mono** for numeric readouts, both embedded (identical on Windows
and Linux).

### Assets

Inventory read from `app/assets/ui/`, `app/CMakeLists.txt`,
`src/ui/MxUi/MxAssets.cpp` and `src/ui/MxUi/MxSkin.cpp`. Paths are relative to
the repository root. “Loader” names the code path that loads the file; the
consumer is included where applicable.

| Papel | Caminho real | Formato | Dimensões | Loader / uso na MxUi |
|---|---|---|---|---|
| Face radial de aço do knob | `app/assets/ui/knobs/knob_face_silver.png` | PNG (alpha) | 506 × 506 px | `MxSkin::silver()` → `MxAssets::getImage(Asset::knobFaceSilver)`; renderizada por `MxKnob::drawKnob()` |
| Aro/bezel metálico recortado em anel | `app/assets/ui/knobs/knob_bezel.png` | PNG (alpha) | 1024 × 1024 px | `MxSkin::silver()` → `MxAssets::getImage(Asset::knobBezelSilver)`; desenhado sobre a face por `MxKnob::drawKnob()` |
| Textura principal de alumínio | `app/assets/ui/materials/panel_silver.jpg` | JPEG | 1024 × 1024 px | `MxSkin::silver()` → `MxAssets::getOriginalImage(Asset::panelSilver)`; usada por `MxPanel::drawBackground()` |
| Fundo de vidro fumê | `app/assets/ui/materials/display_glass.jpg` | JPEG | 1024 × 1024 px | `MxSkin::silver()` → `MxAssets::getImage(Asset::displayGlass)`; usado por `MxGlassDisplay::drawBackground()` |
| Referência visual de knob completo | `app/assets/ui/knobs/knob_reference_silver.jpg` | JPEG | 1024 × 1024 px | Não carregado pela MxUi; referência visual sem entrada no `BinaryData` |
| Face radial original (mantida, substituída) | `app/assets/ui/knobs/knob_face_silver.jpg` | JPEG | 1024 × 1024 px | Não carregada; fonte antiga mantida no repositório |
| Fonte da nova face | `app/assets/ui/knobs/knob_face_silver_2.jpg` | JPEG | 1024 × 1024 px | Não carregada; usada apenas pelo comando `MxUiAssetPrep clean-cap` |
| Bezel composto original (mantido, substituído) | `app/assets/ui/knobs/knob_bezel.jpg` | JPEG | 1024 × 1024 px | Não carregado; fonte antiga mantida no repositório |
| Fonte do bezel com quadriculado | `app/assets/ui/knobs/knob_bezel_transparent.jpg` | JPEG | 1024 × 1024 px | Não carregada; usada pelo comando `MxUiAssetPrep clean-bezel` |
| Arte composta nomeada como face de botão (controle grande e quatro ícones) | `app/assets/ui/buttons/button_face.jpg` | JPEG | 1024 × 1024 px | Não carregado pela MxUi; sem entrada no `BinaryData` |
| Prancha de toggle com fundo quadriculado opaco | `app/assets/ui/toggles/toggle_switch.jpg` | JPEG | 1024 × 1024 px | Não carregado pela MxUi; sem entrada no `BinaryData` |
| Prancha com três LEDs e fundo quadriculado opaco | `app/assets/ui/lights/led_elements.jpg` | JPEG | 1024 × 1024 px | Não carregado pela MxUi; sem entrada no `BinaryData` |
| Variante de textura de painel | `app/assets/ui/materials/panel_silver_2.jpg` | JPEG | 1344 × 768 px | Não carregada pela MxUi; sem entrada no `BinaryData` |
| Variante de textura de painel | `app/assets/ui/materials/panel_silver_3.jpg` | JPEG | 1344 × 768 px | Não carregada pela MxUi; sem entrada no `BinaryData` |

**Arquivos presentes em `assets/ui/`, mas não usados pelo código:**
`knobs/knob_reference_silver.jpg`, `knobs/knob_face_silver.jpg`,
`knobs/knob_face_silver_2.jpg`, `knobs/knob_bezel.jpg`,
`knobs/knob_bezel_transparent.jpg`, `buttons/button_face.jpg`,
`toggles/toggle_switch.jpg`, `lights/led_elements.jpg`,
`materials/panel_silver_2.jpg` e `materials/panel_silver_3.jpg`.

**Referências de código a caminhos inexistentes:** nenhuma encontrada. Os
quatro arquivos enumerados em `app/CMakeLists.txt` existem e correspondem aos
recursos mapeados em `MxAssets.cpp`.

---

## 3. Skins and tokens

The skin defines the *material* and MaXXXtudio cool teal-blue accents.

```cpp
struct MxSkin
{
    // material (from the skin)
    juce::Image capImage, bezelImage, panelTexture, glassTexture;
    juce::Colour ringTop, ringBottom;      // metal ring around the knob cap
    juce::Colour rimDark, rimLight;        // 1px edge of the cap
    juce::Colour tickColour, indicatorColour, trackDim;
    juce::Colour panelTop, panelBottom, panelBorder;
    juce::Colour textPrimary, textSecondary;
    juce::Colour panelTint, panelGradientTop, panelGradientBottom;
    juce::Colour windowTextureTint;
    float        textureOpacity;           // 1.0 for full-opacity panel texture

    // MaXXXtudio cool teal-blue accents
    juce::Colour accentStart, accentEnd, accentGlow;
};
```

Rules:

- **SILVER** (brushed aluminum) is the only MxUi material and its primary
  visual theme.
- Material colours are defined centrally by `MxSkin`; components use its
  surface, text and MaXXXtudio teal-blue accent tokens.
- The indicator and ticks use dark, high-contrast neutral colors on silver.
- Metal texture is neutral. Teal-blue accents are used by value arcs, LEDs,
  buttons and glass-display content.
- Any new colour need belongs in `MxSkin`, never as a literal in a plugin.

### 3.1 Primary MxUi theme

MxUi uses the silver material and MaXXXtudio teal-blue accents by default and
exclusively. Application accent palette preferences do not change this shared
plugin visual identity.

MxUi components read the current silver skin when constructed. Skin changes
notify components to refresh cached artwork. Do not assign per-component
skins in plugin editors:

```cpp
const auto skin = mx::MxSkin::current (256, 256, getDesktopScaleFactor());
```

`MxSkinManager::notifyThemeChanged()` refreshes cached MxUi artwork.

---

## 4. Components

| Component | Purpose | Sizes / notes |
|---|---|---|
| `MxKnob` | Rotary parameter control with label and value field | Layered fixed bezel/face, dynamic full-range accent arc and indicator; `S / M / L` |
| `MxPanel` | Card with title, subtitle and content area | Owns the cached background |
| `MxToggle` | On/off parameter | LED halo when on |
| `MxButton` | Action button (TAP TEMPO, RESET...) | Bevel + glow dot |
| `MxMeter` | Segmented level meter | Amber -> red at the top, inset background |
| `MxComboBox` | Choice parameter | Styled popup |
| `MxValueField` | Inset readout | Mono font |
| `MxGlassDisplay` | Dark glass window (grid, top reflection, inset frame) | Content via callback |

If a plugin needs a component that does not exist, **stop and add it to MxUi
first**, then use it. Never create a plugin-specific control.

`MxKnob` value formats include `number`, `percent` (parameter values already
expressed as 0-100), `normalizedPercent` (0-1), `decibels`, `milliseconds`,
`hertz` (Hz below 1 kHz, kHz above), and `bpm`.

### 4.1 Knob anatomy

`R` = outer bezel radius. The bezel and radial steel face stay fixed; the
indicator and value arc respond to the parameter. The layers are:

| # | Layer | Spec |
|---|---|---|
| 1 | Drop shadow | Cached; black 35%, offset `0.04R` down, blur `0.12R` |
| 2 | Machined bezel | `bezelImage`, cropped to its circular bounds. **Fixed, never rotated** |
| 3 | Radial steel face | `capImage` clipped inside the bezel. **Fixed, never rotated** |
| 4 | Value track | Full-circle dim track with a teal-blue active arc and cached glow |
| 5 | Indicator | JUCE-drawn line on the face, coloured by `indicatorColour` |
| 6 | Scale ticks | 11 JUCE-drawn ticks from `1.08R` to `1.22R` |

Dragging uses a 400-pixel full-range sensitivity with velocity acceleration
disabled for precise adjustment.
The indicator position must use `slider.valueToProportionOfLength()` rather
than the raw parameter value, because APVTS ranges are not necessarily 0-1.

The development gallery accepts `--knob-debug` to render one medium knob at
4x resolution and write `knob_debug.png` in the working directory.

### 4.2 Panel

- Silver panel surface with the original 1024px `panelTexture` tiled 1:1 at
  100% opacity, then a cool tint and white 8% -> black 5% gradient overlay.
- The showcase window uses the same tile darkened to 70%; cards remain brighter.
- JUCE-drawn borders and inner shadow.
- 1px highlight on top, shadowed border on bottom, inner shadow.
- The whole background is rendered into a `juce::Image` in `resized()`.

### 4.3 Toggle, button, meter

- Toggle and button are JUCE-drawn with the shared teal-blue accent and cached halo.
- The supplied toggle/button images are not used until corrected assets arrive.
- Meter: small segments, inset dark background, repaint only the meter region.

### 4.4 Glass display

Smoked-glass asset background with a faint teal-blue grid, a subtle white
reflection and a JUCE-drawn inset frame. Content is plugged in by callback:

```cpp
glass.setContentPainter ([this] (juce::Graphics& g, juce::Rectangle<float> area)
{
    // draw curves / bars here using skin accent tokens
});
```

Suggested content per plugin: delay -> L/R repeat timeline; EQ/filter ->
frequency response; modulation -> LFO shape; dynamics -> transfer curve.

---

## 5. Performance rules

- Shadows and glows are prepared in cached `juce::Image` objects, not blurred
  during each repaint. The glass display caches its static frame, grid and
  reflection; its client callback draws the changing content.
- Cache images per final size **and display scale factor** (HiDPI) in `MxAssets`.
  Never resample a 1024px image every frame.
- `MxPanel` and `MxGlassDisplay` rebuild static background images on resize or
  skin change. Knob repaints update the indicator and value field.
- Animated display content should repaint only its own region; add a timer only
  when the plugin's display actually needs animation.

---

## 6. Building a new plugin

### 6.1 Checklist

1. List every parameter (ID, type, range) and group them into panels.
2. Pick a knob size per parameter (`S`, `M`, `L`).
3. Decide whether the plugin gets an `MxGlassDisplay` and what it shows.
4. Give native plugin editors a fixed size and disable resizing with
   `setResizable (false, false)`.
5. Build the editor with MxUi components only.
6. Compile, run in the host, and verify the silver material with active theme tokens.
7. Test at 100% and 200% display scaling.
8. Commit on its own.

### 6.2 Example editor setup

```cpp
// Construct controls from the processor's APVTS; MxUi uses silver aluminum.
timePanel.addAndMakeVisible (leftTime);
timePanel.addAndMakeVisible (dualTime);
timePanel.addAndMakeVisible (mode);
addAndMakeVisible (timePanel);

mode.addItem ("Milliseconds", 1);
mode.attachTo (apvts, "timeMode");
addAndMakeVisible (display);

display.setContentPainter ([] (
    juce::Graphics& g, juce::Rectangle<float> area)
{
    // Resolve accents at paint time so the visualization follows theme changes.
    g.setColour (mx::MxSkin::current().accentStart);
    g.drawLine (area.getX(), area.getCentreY(), area.getRight(), area.getCentreY());
});
```

Construct parameter controls with the processor's APVTS, for example:
`MxKnob (apvts, "leftTime", "LEFT TIME", KnobSize::M, ValueFormat::milliseconds)`,
`MxToggle (apvts, "dualTime", "DUAL TIME")`, and
`MxComboBox ("TIME MODE")`.

`MxKnob` and `MxToggle` create their own APVTS attachments. `MxComboBox::attachTo`
creates a choice attachment. `MxPanel` lays out children added with
`addAndMakeVisible`; `getContentBounds()` returns the area below its header.
`MxKnob` owns its label and value field.

### 6.3 Layout conventions

- Arrange panels with `juce::Grid` or `juce::FlexBox`; `MxPanel` lays out its
  own children with `juce::FlexBox`.
- Panel title and subtitle are uppercase. Control labels uppercase, values in
  the mono font.
- Keep related controls inside one panel. Typical order: input/time ->
  character -> output.

---

## 7. Migrating an existing plugin

1. **Before touching code**, list every feature visible in the current UI
   (controls, toggles, dropdowns, readouts, messages). Save the list in the
   commit message or PR description.
2. Replace the old controls with MxUi components, keeping the same parameter IDs.
3. Remove old custom drawing code only after the new UI compiles.
4. **After**, compare against the list. Nothing may be missing.
5. Verify automation, preset load and state restore still behave the same.
6. Commit per plugin: `ui: migrate <Plugin> Master to MxUi`.

Never migrate several plugins in one commit.

---

## 8. Verification

For every plugin or component change:

- [ ] Compiles on Windows and Linux presets
- [ ] Silver MxUi material uses the active theme tokens correctly
- [ ] Skin changes refresh cached artwork and use the active theme tokens
- [ ] Knobs readable at `S`, `M` and `L`
- [ ] 100% and 200% display scale
- [ ] Layout and scale changes do not stutter (no blur in `paint()`)
- [ ] Every previous feature still present and working
- [ ] DSP, parameter IDs and saved state untouched

---

## 9. Do / Don't

| Do | Don't |
|---|---|
| Add missing components to MxUi | Create plugin-specific controls |
| Use skin and theme tokens | Write colour literals in plugin code |
| Cache shadows, glows and textures | Generate blur inside `paint()` |
| Rotate only the knob indicator and arc | Rotate the cap image |
| Use `KnobSize` enum | Use pixel sizes for knobs |
| Migrate one plugin per commit | Apply a new look to all plugins at once |
| Keep this document in sync with the code | Leave the examples outdated |
