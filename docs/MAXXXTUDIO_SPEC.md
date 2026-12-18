# MaXXXtudio — Technical & Product Specification

> **Document status:** Project specification completed (`v0.2.0`). All core, audio engine, native plugin, and workflow milestones for this specification are complete. Future improvements and extensions will be defined through **new specifications**.

---

## 1. Vision & Scope

**MaXXXtudio** is a focused, free, open-source Digital Audio Workstation (DAW) built in C++20 and JUCE 8, combining a real-time multi-track arrangement timeline, piano roll, out-of-process VST3 plugin hosting, native DSP effects/instruments, sample warping, and automation workflows under its own unified **Matte Studio Graphite** visual identity.

### Key Architectural Pillars

- **Independent identity:** Custom UI kit (`src/ui/MxUi`), custom typography/iconography (`Inter`, `JetBrains Mono`, embedded SVG/PNG assets), and a unified Matte Studio Graphite color palette (`theme::ThemeColors` / `mx::MxTheme`).
- **Testable headless core (`core/`):** Pure C++20 musical model with zero JUCE dependency (`Note`, `Clip`, `Scale`, `History`, `Sequencer`, `TransportClock`, `Arrangement`, `Groove`, `PluginFolderGrouping`, `Recording`, `WindowPlacement`).
- **Real-time safe audio engine (`app/AudioEngine.*`):** Lock-free / allocation-free `SequencerGraph`, `TrackSource`, `TrackMixer`, native effect processors, audio clip playback with WSOLA time-stretching/warp, sidechain routing, and offline WAV export (`shine` MP3/encoding + WAV).
- **Isolated VST3 hosting (`MaXXXtudio Plugin Worker`):** Out-of-process VST3 scanning and remote plugin execution (`PluginScanRuntime`, `PluginWorkerRuntime`, `RemotePluginProcessor`) with shared crash protection.

---

## 2. Project & Roadmap Status (Completed)

The initial MaXXXtudio specification lifecycle is **complete**. Below is the summary of delivered subsystems verified in the codebase and automated test suites:

| Area | Status | Delivered Capabilities |
|---|---|---|
| **Musical Core (`core/`)** | **Completed** | Polyphonic `Note` / `Clip` editing, overlap resolution, scale modes & folding (`Scale`), clip/project undo history (`History`), sample-accurate `TransportClock` & loop-splitting `Sequencer`, non-overlapping `Arrangement`, `.agr` groove parser (`Groove`), folder grouping, recording capture, window state helpers. |
| **Arrangement & Timeline** | **Completed** | Multi-track MIDI, Audio, Group Bus, and fixed Master (`ID 0`) tracks; zoom-synced high-resolution waveform rendering; audio clip warping / BPM sync; fades & clip splitting/consolidation; adaptive/fixed grid; overview navigation bar; locators; multi-track/clip selection & duplication. |
| **Piano Roll** | **Completed** | Note creation/resize/move/duplicate/mute (`0`), velocity lane, scale highlight & fold, triplet/snap/adaptive grid, preview note audition, clip-local playhead and insertion marker. |
| **Automation System** | **Completed** | Breakpoint envelope lanes in Arrangement (`A` toggle) including on/off toggles, right-angle/step transitions, track mixer (volume/pan/mute) & plugin parameter automation, interactive mini-rack parameter capture, live parameter modulation & restoration on stop. |
| **Native Plugins & Presets** | **Completed** | Built-in native suite: **Chain Master** (ASDR envelope + Mix + Linkwitz-Riley LR4 band + selectable sidechain track trigger), **Filter Master** (single-stage resonant low-pass/high-pass/band-pass filter), **EQ Master**, **Echo Master**, **Delay Master**, **Reverb Master**, **Comp Master**, **Harmonic Master**, **Chorus Master**, **Drum Master** (`DrumRack`), **Volume Master**, **Meter Master**, **Reference Master**, and **Scope Master**, complete with bundled factory presets. |
| **VST3 Hosting & Browser** | **Completed** | Dedicated background/worker VST3 scanning (`MaXXXtudio Plugin Worker`), folder grouping, favorites, audio file preview browser, and MIDI groove browser (`.agr`). |
| **Device View & Mini-Rack** | **Completed** | Inline track device strip with expandable controls, pinned parameter slots, parameter search/banks picker, bypass/open/remove actions, and direct automation arming. |
| **Project Persistence & Export** | **Completed** | `.std` project save/load (`ProjectFile`), automatic 2-minute session autosave & crash recovery in `%APPDATA%\MaXXXtudio\autosave`, offline Master WAV export, and MIDI clip export. |
| **Visual Identity & Accessibility** | **Completed** | Unified **Matte Studio Graphite** UI (`MxUi` + `ThemeColors`), Preferences dialog (Audio, Plugins, Record/Warp/Launch, Appearance, Shortcuts), and full keyboard navigation (Tab/arrows/dialogs/modal close confirmation via Alt+F4). |

> **Future Improvements:** All upcoming enhancements, new instruments/effects, workflow refinements, and architectural upgrades will be scoped and delivered via **new specifications**. No open legacy backlog items remain from this specification.

---

## 3. Repository Layout

```text
maxxxtudio/
├─ CMakeLists.txt                (Project v0.2.0: JUCE 8.0.15, Catch2 v3.16.1, shine)
├─ README.md
├─ core/                         (Pure C++20 domain model, no JUCE dependency)
│   ├─ Arrangement.h/.cpp        (Placement, Track, flatten, time-range operations)
│   ├─ Clip.h/.cpp               (Clip notes, overlap resolution, quantization/snap)
│   ├─ Groove.h                  (.agr groove parsing and application)
│   ├─ History.h/.cpp            (Undo/redo state snapshots)
│   ├─ Note.h                    (Note model in beat units)
│   ├─ PluginFolderGrouping.h/.cpp
│   ├─ Recording.h
│   ├─ Scale.h/.cpp              (Scale roots, modes, note membership)
│   ├─ Sequencer.h/.cpp          (TransportClock, BlockPlan, Sequencer)
│   └─ WindowPlacement.h/.cpp
├─ src/ui/MxUi/                  (Tactile & Matte Studio Graphite UI library + assets)
├─ app/                          (JUCE application, audio engine, native DSP, views)
│   ├─ assets/                   (Embedded fonts, SVG/PNG icons, UI sprites, presets)
│   ├─ Main.cpp  MainComponent.* Theme.*  OptionsWindow.*
│   ├─ AudioEngine.*             (SequencerGraph, TrackSource, TrackMixer, WSOLA, buses)
│   ├─ ProjectModel.*            RollModel.*  ProjectFile.*
│   ├─ ArrangementView.*         PianoRollEditor.*  AudioClipEditor.*  DeviceView.*
│   ├─ BrowserPanel.*            AudioFileBrowser.*  GrooveBrowser.*  TransportBar.*
│   ├─ PluginScanner.*           PluginScanRuntime.*  PluginWorkerMain.cpp  RemotePluginProcessor.*
│   └─ Native DSP/Editors:       ChainMaster, ChorusMaster, CompStage2a, DelayMaster,
│                                DrumRack, EchoMaster, FilterMaster, HarmonicMaster,
│                                MeterMaster, ReferenceMaster, ReverbMaster, ScopeMaster,
│                                NativeEffectProcessors
├─ tools/AssetPrep/              (Offline UI texture/sprite preparation utility)
├─ tests/                        (Catch2 unit & integration test suites)
└─ docs/
    ├─ copilot-instructions.md
    ├─ ui-guidelines.md
    ├─ ui-theme-tokens.md
    ├─ MAXXXTUDIO_SPEC.md        (This document)
    └─ migration/drum-master-parity.md
```

---

## 4. Architecture & Real-Time Rules

### 4.1 Threading Model

| Thread | Responsibilities | Constraints |
|---|---|---|
| **Message Thread (UI)** | All UI components, `TaskRegistry` listeners, `ProjectModel`, `RollModel`, `AudioEngine` control API, graph topology rewiring | May allocate and handle user interaction |
| **Audio Thread** | `SequencerGraph::processBlock` -> track sources -> instrument/effects -> `TrackMixer::processBlock` -> master output | **Strictly real-time safe** (§4.2) |
| **Scan / Worker Processes** | `PluginScanner` & `MaXXXtudio Plugin Worker` | Communicates asynchronously with UI/audio without blocking startup |
| **File & Export Workers** | `.std` serialization/deserialization, sample copying, offline rendering | Uses `TaskRegistry` progress/cancellation; closes safely before shutdown |

### 4.2 Real-Time Audio Checklist

Inside any function executed on the audio thread (`processBlock`, `Sequencer::process`, `TransportClock::plan`):

- Zero heap allocations (`new`, `malloc`, growing containers without prior `reserve`).
- Zero blocking locks; only lock-free atomics or `SpinLock::ScopedTryLock` with safe fallback to prior snapshot.
- Zero file I/O, heavy logging, or direct UI calls.
- UI -> Audio updates via `std::atomic` or double-buffered snapshots under try-lock.
- Audio -> UI telemetry via atomic counters/peaks/playhead read by UI timers.
- MIDI event sample offsets strictly clamped within `[0, numSamples - 1]`.
- `juce::ScopedNoDenormals` active across DSP processing blocks.

---

## 5. Technical Reference Notes

- **Time units:** Musical time is represented in **beats** (`double`, quarter-note units; 4 beats per bar in 4/4). Conversion between beats and samples happens inside `TransportClock` / audio rendering.
- **Pitch convention:** MIDI notes `0..127` (`C3 = 60`), velocity `1..127`.
- **Keyboard focus discipline:** Transport and toolbar buttons set `setMouseClickGrabsKeyboardFocus(false)` so global shortcuts (`Space` play/pause, `Shift+Space` resume, etc.) remain responsive while editing. Modal confirmation dialogs and menus support keyboard navigation (`Tab`, arrow keys, `Enter`, `Escape`).
- **Build toolchain (Windows):** CMake (`Visual Studio 18 2026` generator), MSVC C++20, JUCE `8.0.15`, Catch2 `v3.16.1`. Tests compile without warnings using JUCE recommended warning flags.
