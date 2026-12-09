# Drum Master UI parity inventory

Source audited: `app/DrumRackEditor.h` and the complete `app/DrumRackEditor.cpp`.
This inventory records the current editor behavior; processor/audio behavior is out of scope.

1. **PRESERVED — Identity and header actions.** Shell title/subtitle and `KEY <key> - MIDI <note>` are in `MxPluginShell` construction and `refreshPadInspectorText`; global `Clear`, `Undo`, and `Redo` retain their original handlers in `DrumRackEditor` construction.
2. **PRESERVED — Pad grid.** `Body::resized` / `resizedBody` retain the 14-pad processor display order and 4/4/3/3 layout; `PadButton` displays mapped key labels and refreshes from `refreshPadLabels`.
3. **PRESERVED — Pad visual states.** `PadButton::paintButton`/`setContent`, `refreshPadLabels`, and `timerCallback` render Empty/loaded/selected/hit/hover/drop-target/sharp states; the corner LED distinguishes loaded from empty. Cached pad textures are tinted from the active `MxSkin`.
4. **PRESERVED — Pad selection and triggering.** `PadButton::onClick`, `handleKeyPress`, `selectPad`, and `PadButton::mouseDrag` retain selection, triggering, 6 px drag start, and `pad:<index>` swap behavior.
5. **PRESERVED — Selected-pad identity.** `refreshPadInspectorText` sets the exact `Selected pad: <key> - MIDI <note> - <sample name|Empty>` text and tooltip; invalid-drop preview still shows `Cannot drop: <reason>`.
6. **PRESERVED — Load.** `chooseSample`, `dropFilesOnPad`, `dropDescriptionOnPad`, and `dropSampleAtScreenPosition` retain file chooser filters, validation/error dialog, refreshes, and sample drop behavior.
7. **PRESERVED — Clear selected pad.** `clearSelectedPad` still invokes `processor.clearPad`; `refreshPadControls` enables the button only for a loaded pad; Delete without modifiers still reaches the same handler.
8. **PRESERVED — Clear all pads.** Header `clearButton.onClick` still confirms before `processor.clearPads`; cancel and empty-state enabled behavior are unchanged.
9. **PRESERVED — Playback mode.** `modeBox` retains `One-Shot`/`Classic`, tooltip, selected state, and `applyPadSettings` handler.
10. **PRESERVED — Pad Effects selector.** `refreshPadEffects` and `effectBox.onChange` retain names, bypass suffix, and selection behavior.
11. **PRESERVED — Pad Effects actions.** The `Open`, `Remove`, `Bypass`, `Up`, and `Down` MxUi buttons keep their existing callbacks, disabled states, button text, and up/down tooltips.
12. **PRESERVED — Adding Pad Effects.** `dropDescriptionOnPad`, `dropPluginAtScreenPosition`, `previewPluginDropAtScreenPosition`, and `paintOverChildren` retain plugin drop callbacks, target preview, and cursor animation. `MainComponent` routes MaXXXtudio native effect IDs through `AudioEngine::addNativePadEffect`; their processor/state metadata uses the existing per-pad effect chain and save/restore path. Scanned third-party audio effects keep their remote-plugin path.
13. **PRESERVED — Volume.** The manual `gainSlider` retains 0–4/0.01, reset 1.0, dB formatting, and `applyPadSettings`; the value formatter is in the editor constructor.
14. **PRESERVED — Transpose.** The manual `pitchSlider` retains −48…48/1, reset 0, integer `st` formatting, and selected-pad handler.
15. **PRESERVED — Start.** The manual `startSlider` retains 0–1000/1, reset 0, percent formatting, and the original sample-length clamping in `applyPadSettings`.
16. **PRESERVED — End.** The manual `endSlider` retains 0–1000/1, reset 1000, percent formatting, and the original sample-length clamping in `applyPadSettings`.
17. **PRESERVED — Reverse.** `reverseButton` reflects the same setting and calls the existing selected-pad settings handler.
18. **PRESERVED — Loop.** `loopButton` reflects the stored setting, is enabled only in `Classic`, and remains disabled in `One-Shot`; `applyPadSettings` does not forcibly clear the stored loop value.
19. **PRESERVED — Undo/Redo enabled state.** `refreshHistoryButtons` still uses `processor.canUndo()`/`canRedo()`; timer and shortcut handlers remain in place.
20. **PRESERVED — Space and keyboard focus rules.** `handleKeyPress` preserves Space forwarding, editor focus exclusions, Ctrl/Cmd+Z/Y variants, Delete, and mapped 14-key trigger behavior.
21. **PRESERVED — Sample drag-and-drop acceptance.** `isAudioSampleFile`, `isInterestedInFileDrag`, `fileDrag*`, `filesDropped`, and preview/drop helpers retain accepted formats, first-file behavior, selected-pad fallback, errors, and cursor pulse.
22. **PRESERVED — Internal drag-and-drop.** `isInterestedInDragSource`, `itemDrag*`, `PadButton` drag methods, and `dropDescriptionOnPad` retain audio/plugin/pad payloads, swaps, and same-pad rejection.
23. **PRESERVED — Timers and transient visuals.** `timerCallback` retains 30 Hz retirement/trigger/history work, 260 ms hit fade, and drop-cursor repaint.
24. **PRESERVED — Window sizing.** The editor remains non-resizable. Intentional shell layout change: M class, 640×360 px (was 540×334 px), verified by the editor initialization test.
25. **PRESERVED — Absent features remain absent.** No pad context menu, pad double-click action, preset selector, or visible 15th processor pad was introduced.

## Migration verification

All 25 inventory items are marked `PRESERVED`; focused parity tests cover serialization/parameter IDs, Loop mode, undo/redo, and empty/loaded pad clearing.
