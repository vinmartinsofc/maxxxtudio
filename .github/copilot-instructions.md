# MaXXXtudio UI Rules

- Every plugin UI uses `src/ui/MxUi`; never draw a knob, panel, LED, button or
  meter directly in a plugin.
- Use only `MxSkin` and current theme tokens for colours.
- Select knob sizes with the `S`, `M` or `L` enum.
- Cache glows, shadows and textures in `juce::Image`.
- Never rotate knob or panel images; only the indicator rotates.
- Never change DSP, parameter IDs or saved state while changing UI.
- Work on one plugin at a time and compile before moving to the next.
- Follow `docs/ui-guidelines.md` when creating a plugin.
