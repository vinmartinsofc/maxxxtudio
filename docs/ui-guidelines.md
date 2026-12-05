# MaXXXtudio UI Guidelines (MxUi)

Single source of truth for building and migrating plugin UIs.
Stack: C++ / JUCE / CMake only. No external UI frameworks.

> **Note for the AI assistant:** the code examples below describe the *target* API.
> If the implemented API differs (names, signatures), update this document to
> match the real code before finishing the task. Never leave this file out of date.

---

## 1. Principles

1. **One library, many plugins.** Every plugin UI is assembled from `MxUi`
   components. A plugin never draws its own knob, panel, LED, button or meter.
2. **No hardcoded colours.** Colours come from the current `MxSkin` (material)
   and the current colour theme (accents). Switching skin or theme repaints
   everything live.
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
  MxSkin.h/.cpp          Skin struct + SILVER and DARK skins
  MxAssets.h/.cpp        BinaryData loading + size/scale-factor image cache
  MxLookAndFeel.h/.cpp   LookAndFeel_V4 using the current skin + theme
  MxKnob.h/.cpp          Rotary control (cap image + ring + arc + ticks)
  MxPanel.h/.cpp         Titled card with textured background
  MxToggle.h/.cpp        LED-style toggle
  MxButton.h/.cpp        Bevelled push button
  MxMeter.h/.cpp         Segmented level meter
  MxComboBox.h/.cpp      Styled dropdown
  MxValueField.h/.cpp    Inset numeric/text readout
  MxGlassDisplay.h/.cpp  Dark glass window with pluggable content
assets/ui/
  knob_cap_silver.png  knob_cap_dark.png
  panel_silver.png     panel_dark.png
```

CMake: `MxUi` is a static library target. Every plugin links it:

```cmake
target_link_libraries(DelayMaster PRIVATE MxUi)
```

Assets are embedded with `juce_add_binary_data`. Fonts: **Inter** for text,
**JetBrains Mono** for numeric readouts, both embedded (identical on Windows
and Linux).

---

## 3. Skins and tokens

A skin defines the *material*. The colour theme defines the *accents*.

```cpp
struct MxSkin
{
    // material (from the skin)
    juce::Image capImage, panelTexture;
    juce::Colour ringTop, ringBottom;      // dark ring around the knob cap
    juce::Colour rimDark, rimLight;        // 1px edge of the cap
    juce::Colour tickColour, indicatorColour, trackDim;
    juce::Colour panelTop, panelBottom, panelBorder;
    float        textureOpacity;           // SILVER ~0.10-0.15, DARK ~0.15-0.25

    // accents (filled from the current colour theme)
    juce::Colour accentStart, accentEnd, accentGlow;
};
```

Rules:

- Two skins exist: **SILVER** (light brushed aluminium) and **DARK**
  (charcoal brushed metal).
- Indicator: dark on SILVER, light on DARK. Ticks: dark grey on SILVER,
  light grey at low opacity on DARK.
- Metal texture is neutral. Theme colour appears only in accents: value arc,
  LEDs, selection ring, glass-display curves, selected buttons.
- Any new colour need means **adding a token to `MxSkin`**, never a literal in
  a plugin.

---

## 4. Components

| Component | Purpose | Sizes / notes |
|---|---|---|
| `MxKnob` | Rotary parameter control with label and value field | `KnobSize::S / M / L` (enum, never pixels) |
| `MxPanel` | Card with title, subtitle and content area | Owns the cached background |
| `MxToggle` | On/off parameter | LED halo when on |
| `MxButton` | Action button (TAP TEMPO, RESET...) | Bevel + glow dot |
| `MxMeter` | Segmented level meter | Amber -> red at the top, inset background |
| `MxComboBox` | Choice parameter | Styled popup |
| `MxValueField` | Inset readout | Mono font |
| `MxGlassDisplay` | Dark glass window (grid, top reflection, inset frame) | Content via callback |

If a plugin needs a component that does not exist, **stop and add it to MxUi
first**, then use it. Never create a plugin-specific control.

### 4.1 Knob anatomy

`R` = total knob radius. Draw in this order:

| # | Layer | Spec |
|---|---|---|
| 1 | Drop shadow | black 35%, offset `0.04R` down, blur `0.12R` (cached) |
| 2 | Dark ring | from `0.85R` to `1.0R`, vertical gradient `ringTop -> ringBottom`, 1px light line on top |
| 3 | Cap image | `capImage` clipped to an ellipse of radius `0.82R`. **Fixed, never rotated** |
| 4 | Cap rim | 1px `rimDark` + 1px `rimLight`, 1px lower |
| 5 | Indicator | 2px line from centre to `0.7R`. **The only rotating element** |
| 6 | Scale ticks | 11 ticks from `1.08R` to `1.22R`, 270 degree arc, 1.5px |
| 7 | Selected state | 2px ring at `1.08R` in `accentStart` + `0.1R` halo (cached) |

**Value arc:** full track in `trackDim`, active arc with gradient
`accentStart -> accentEnd`, glow cached and regenerated **only when the value
changes** (not on every repaint).

Small knobs (`S`): if the cap loses detail when scaled down, use a simplified
`capImageSmall` (less texture, more contrast) instead of shrinking the large one.

### 4.2 Panel

- Vertical gradient `panelTop -> panelBottom`.
- `panelTexture` tiled at `textureOpacity`.
- 1px light border on top, 1px dark border on bottom, inner shadow.
- The whole background is rendered into a `juce::Image` in `resized()`.

### 4.3 Toggle, button, meter

- Toggle off: flat grey, no halo. On: gradient + cached halo.
- Button: vertical gradient, bevel, small luminous dot when active.
- Meter: small segments, inset dark background, repaint only the meter region.

### 4.4 Glass display

Dark background with a faint grid, a subtle white gradient (about 5%) at the
top as glass reflection, an inset frame. Content is plugged in by callback:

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

- No blur, shadow or gradient *generation* inside `paint()`. Generate once,
  cache in `juce::Image`, draw with `drawImageAt` / `drawImage`.
- Cache images per final size **and display scale factor** (HiDPI) in `MxAssets`.
  Never resample a 1024px image every frame.
- Use `setBufferedToImage (true)` on panels with static content.
- Timers: meters and animated displays at 30 Hz, repaint only their own region.
- Glow caches are invalidated only on value, size, skin or theme change.

---

## 6. Building a new plugin

### 6.1 Checklist

1. List every parameter (ID, type, range) and group them into panels.
2. Pick a knob size per parameter (`S`, `M`, `L`).
3. Decide whether the plugin gets an `MxGlassDisplay` and what it shows.
4. Build the editor with MxUi components only.
5. Compile, run in the host, test both skins and at least two colour themes.
6. Test at 100% and 200% display scaling.
7. Commit on its own.

### 6.2 Example editor (target API)

```cpp
class DelayMasterEditor : public juce::AudioProcessorEditor
{
public:
    explicit DelayMasterEditor (DelayMasterProcessor& p)
        : juce::AudioProcessorEditor (p), processor (p)
    {
        setLookAndFeel (&laf);

        for (auto* c : { &timePanel, &repeatsPanel, &outputPanel })
            addAndMakeVisible (c);

        timePanel.add (leftTime);
        timePanel.add (rightTime);
        repeatsPanel.add (feedback);
        repeatsPanel.add (dualTime);
        outputPanel.add (wetDry);
        outputPanel.add (meter);

        setSize (1060, 640);
    }

    ~DelayMasterEditor() override { setLookAndFeel (nullptr); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (mx::Layout::margin);

        juce::Grid grid;
        using Track = juce::Grid::TrackInfo;
        using Fr    = juce::Grid::Fr;
        grid.templateColumns = { Track (Fr (3)), Track (Fr (2)), Track (Fr (2)) };
        grid.templateRows    = { Track (Fr (1)) };
        grid.columnGap = juce::Grid::Px (mx::Layout::gap);
        grid.items = { juce::GridItem (timePanel),
                       juce::GridItem (repeatsPanel),
                       juce::GridItem (outputPanel) };
        grid.performLayout (area);

        // Inside a panel, controls are laid out in panel.contentArea()
        timePanel.layoutKnobsInRow();   // or manual layout with contentArea()
    }

private:
    DelayMasterProcessor& processor;
    mx::LookAndFeel laf;

    mx::Panel timePanel    { "TIME",    "FREE, HOST OR TEMPO GRID" };
    mx::Panel repeatsPanel { "REPEATS", "FEEDBACK AND STEREO" };
    mx::Panel outputPanel  { "OUTPUT",  "LEVEL AND STEREO METER" };

    mx::Knob   leftTime  { processor.apvts, "leftTime",  "LEFT TIME",  mx::KnobSize::M, mx::Format::milliseconds };
    mx::Knob   rightTime { processor.apvts, "rightTime", "RIGHT TIME", mx::KnobSize::M, mx::Format::milliseconds };
    mx::Knob   feedback  { processor.apvts, "feedback",  "FEEDBACK",   mx::KnobSize::L, mx::Format::percent };
    mx::Toggle dualTime  { processor.apvts, "dualTime",  "DUAL TIME" };
    mx::Knob   wetDry    { processor.apvts, "wetDry",    "WET / DRY",  mx::KnobSize::M, mx::Format::percent };
    mx::Meter  meter     { processor.getLevelSource() };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DelayMasterEditor)
};
```

`MxKnob`, `MxToggle` and `MxComboBox` create their own
`AudioProcessorValueTreeState` attachments, labels and value fields. Do not
create attachments manually in the editor.

### 6.3 Layout conventions

- Spacing comes from `mx::Layout` constants (margin, gap, panel padding). No
  magic numbers in plugin code.
- Panels are arranged with `juce::Grid` or `juce::FlexBox`, never with absolute
  pixel positions.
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
- [ ] SILVER and DARK skins both look correct
- [ ] At least two colour themes switch live without restart
- [ ] Knobs readable at `S`, `M` and `L`
- [ ] 100% and 200% display scale
- [ ] Window resize does not stutter (no blur in `paint()`)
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
