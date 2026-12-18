# MaXXXtudio UI Guidelines (MxUi)

MxUi is the shared C++/JUCE UI library for MaXXXtudio plugins. Use only JUCE,
C++ and CMake; plugin editors must not draw their own knobs, panels, LEDs,
buttons or meters.

## Principles

- Use `src/ui/MxUi` for shared controls and visual surfaces.
- MxUi uses the unified Matte Studio Graphite application palette alongside the
  dark lava plugin interface palette. Material colours come from `MxSkin`;
  accent colours come from `theme::ThemeColors` / `mx::MxTheme`.
- Select knob sizes with `KnobSize::S`, `KnobSize::M` or `KnobSize::L`.
- Cache shadows, glows, textures and static backgrounds in `juce::Image`;
  never blur in `paint()`.
- Never rotate knob or panel images. Only a knob's indicator rotates.
- UI changes must not alter DSP, parameter IDs, parameter ranges or saved state.
- Migrate one plugin at a time; compile and verify it before moving on.

## Library and assets

`MxUi` is a static CMake target in `app/CMakeLists.txt`. Link it to the target
that owns the editor. Its shared assets are embedded with
`juce_add_binary_data`:

| Asset | Path | Purpose |
|---|---|---|
| Dark knob cap | `app/assets/ui/knob_cap_dark.png` | Fixed cap image, transparent outside the cap |
| Button face | `app/assets/ui/button_face.png` | Nine-slice pill face with transparent background |
| LED off/on | `app/assets/ui/led_off_dark.png`, `app/assets/ui/led_on_dark.png` | Cropped sprites from the supplied dark LED references |
| Dark panel | `app/assets/ui/panel_dark_2.jpg` | Tiled panel surface |

Inter is used for text and JetBrains Mono for numeric values. Both fonts are
embedded by the application typography target.

`MxSkin::current(width, height, scaleFactor)` returns the only skin. Components
listen for `MxSkinManager::notifyThemeChanged()` and refresh their cached
artwork when the active application theme changes.

## Components

| Component | Use |
|---|---|
| `MxKnob` | APVTS rotary parameter with label, formatted value and `KnobSize` |
| `MxPanel` | Titled/subtitled card; lays out visible children |
| `MxToggle` | APVTS on/off control with LED treatment |
| `MxButton` | Shared action button |
| `MxMeter` | Segmented level meter |
| `MxComboBox` | Styled choice control with APVTS attachment support |
| `MxValueField` | Shared numeric/text readout |
| `MxGlassDisplay` | Dark display surface with grid/reflection and a content callback |

If a plugin needs a missing control, stop and add the shared component to MxUi
before continuing. Do not create plugin-specific controls.

`MxKnob` and `MxToggle` create their APVTS attachments. `MxPanel` accepts
children through `addAndMakeVisible()` and exposes `getContentBounds()`.
`MxGlassDisplay::setContentPainter()` supplies plugin-specific display content
without introducing a plugin-specific display component.

## Visual and performance rules

- The knob cap remains fixed; its outer ring, two rim strokes and short
  parameter indicator are drawn from `MxSkin` tokens. Apply the 35% black cap
  overlay before the rim and indicator. Do not draw tick marks.
- The value track is `#3a1d18`; the active 270-degree arc gradients from
  `#ffb36b` to `#e0482a`. Its cached glow uses three rounded strokes with
  decreasing alpha and rebuilds only when value, size, scale or accent changes.
- Panels draw `panel_dark_2.jpg` at 20% over `#15171a`, with a 1px `#2a2d33`
  border and 10px corners. Rebuild their background on resize or skin change.
- Toggles and buttons use shared theme accents and cached halos. Buttons use
  the nine-sliced pill face with +8% hover and -15% pressed brightness. Meters use
  segmented amber-to-red levels and repaint only their bounds.
- Cache scaled assets by requested size and display scale factor.
- Animated display content repaints only its own region; add a timer only when
  the display needs animation.

## Creating or migrating a plugin

1. List the current controls, features and messages before editing.
2. Record parameter IDs, types and ranges; group controls into panels.
3. Choose `S`, `M` or `L` for each knob and define any glass-display content.
4. Build the editor using MxUi components only; preserve all existing behavior.
5. Compile and verify automation, presets, state restore, and 100%/200% scaling.
6. Compare the result against the initial feature list. Remove nothing.
7. Work on one plugin per change and show the diff for review before committing.

Never migrate multiple plugins together. Do not continue to another plugin
until the current one has been reviewed and confirmed.

## Example

```cpp
timePanel.addAndMakeVisible (leftTime);
timePanel.addAndMakeVisible (dualTime);
addAndMakeVisible (timePanel);

display.setContentPainter ([] (
    juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (mx::MxSkin::current().accentStart);
    g.drawLine (area.getX(), area.getCentreY(), area.getRight(), area.getCentreY());
});
```

Construct parameter controls from the processor's APVTS, for example
`MxKnob (apvts, "leftTime", "LEFT TIME", KnobSize::M,
ValueFormat::milliseconds)` and
`MxToggle (apvts, "dualTime", "DUAL TIME")`.
