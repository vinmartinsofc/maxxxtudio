<h1 align="center">MaXXXtudio</h1>

<p align="center">
  A digital audio workstation for creating, arranging, editing, and mixing music.
</p>

MaXXXtudio is a free, open-source DAW built with C++20 and JUCE 8.0.15.

## Interface

The unified dark workstation features redesigned `CHANNELS` headers with rotary volume/pan controls, live stereo IN/OUT meters, an inline **Devices** rack with compact plugin miniatures, a dedicated **Mixer Console**, a unified **Audio / Fav. / VST / Native** browser, and a **Master Audio** exporter (WAV, FLAC, MP3).

<table>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/interface/native-browser-and-mixer.png" alt="MaXXXtudio Native browser, arrangement loop, CHANNELS headers, and Mixer Console" width="460"><br>
      <strong>Native Browser &amp; Mixer Console</strong><br>
      Native tools browser, arrangement timeline, redesigned <code>CHANNELS</code> headers, and compact Mixer Console.
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/interface/devices-and-chorus-master.png" alt="Audio browser, Devices rack miniature, and floating Chorus Master editor" width="460"><br>
      <strong>Devices Rack &amp; Native Plugins</strong><br>
      Audio file browser, inline device miniature controls in the rack, and floating native plugin editor.
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/interface/arrangement-workspace.png" alt="Expanded arrangement timeline with collapsed panels" width="460"><br>
      <strong>Arrangement Workspace</strong><br>
      Full-width timeline with markers &amp; automation bar, loop overview, and collapsible side panels.
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/interface/export-master-audio.png" alt="Export Master Audio dialog with WAV, FLAC, and MP3 options" width="460"><br>
      <strong>Export Master Audio</strong><br>
      Export to WAV, FLAC, or MP3 with configurable quality, sample rate, range, tail, and peak normalization.
    </td>
  </tr>
</table>

### Walkthrough

<p align="center">
  <img src="app/assets/readme/interface-gifs/demo.gif" alt="MaXXXtudio arrangement, Native browser, EQ Master, and Mixer Console walkthrough" width="960"><br>
  <em>Arrangement playback, Native browser, EQ Master plugin &amp; miniature rack controls, and Mixer Console.</em>
</p>

<p align="center">
  <img src="app/assets/readme/interface-gifs/effects-and-browser.gif" alt="MaXXXtudio Mixer Console, Devices rack, browser tabs, and Echo Master walkthrough" width="960"><br>
  <em>Mixer Console, Devices &amp; Clip tabs, Audio/VST/Native browsers, and Echo Master preset workflow.</em>
</p>

## Essential shortcuts

Press `F1` at any time in MaXXXtudio to open the shortcuts reference in **Preferences**.

<p align="center">
  <img src="app/assets/readme/interface/preferences-shortcuts.png" alt="Preferences window showing Essential Shortcuts" width="720">
</p>

| Key | Action |
|---|---|
| `Tab` | Toggle the focused browser |
| `Ctrl+B` | Focused browser alias |
| `F6` | Cycle through browser, Arrangement, and Piano Roll |
| `Shift+Tab` or `F12` | Toggle between Clip and Devices |
| `F1` | Open this shortcuts list in Preferences |
| `Space` | Play/Pause |
| `Shift+Space` | Resume from the paused position |
| `Home` | Return to the beginning |
| `Ctrl+L` | Toggle selection loop |
| `Ctrl+Shift+F` | Toggle Arrangement Follow |
| `Ctrl+A` | Select all |
| `Ctrl+C` | Copy |
| `Ctrl+X` | Cut |
| `Ctrl+V` | Paste |
| `Ctrl+D` | Duplicate selection |
| `Delete` or `Backspace` | Delete selection |
| `Ctrl+Z` / `Ctrl+Y` | Undo / Redo |
| `Ctrl+'` or `Ctrl+`` | Show or hide the Piano Roll |
| `B` | Enable draw mode in the Piano Roll |
| `K` | Highlight scale notes in the Piano Roll |
| `0` | Toggle selected notes in the Piano Roll |
| Arrow keys | Move or transpose selected notes in the Piano Roll |

## Native tools

The **Native** browser tab includes 15 built-in instruments, effects, and metering tools:

| Tool | Description |
|---|---|
| **Drum Master** | Multi-pad drum rack for MIDI channels |
| **Sample Master** | Sampler with pitch, scale lock, and ADSR envelope |
| **Volume Master** | Gain, stereo width, mono, and phase controls |
| **Harmonic Master** | Warmth, curve shaping, and band split |
| **Comp Master** | Compressor with gain reduction meter |
| **Chain Master** | Sidechain and editable envelope shaping |
| **Chorus Master** | Ensemble modulation and vibrato |
| **EQ Master** | 8-band parametric EQ with spectrum analyzer |
| **Delay Master** | Tempo-synced and stereo delay |
| **Echo Master** | Ping-pong rhythm echo |
| **Reverb Master** | Room, plate, and hall space |
| **Scope Master** | Real-time waveform display |
| **Filter Master** | Multi-mode filter and spectrum analyzer |
| **Meter Master** | Peak, RMS, DR, and phase correlation metering |
| **Reference Master** | Reference A/B comparison and spectrum overlay |

## Build on Windows

Requirements: Windows 10 or 11, CMake 3.22 or later, and Visual Studio with the **Desktop development with C++** workload.

```powershell
cmake -S . -B build
cmake --build build --config Release
```

The executable is created at:

```text
build\app\MaXXXtudio_artefacts\Release\MaXXXtudio.exe
```

Run the tests with:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

In the **Plugins** preferences or VST browser, configure VST3 search paths (saved in the user configuration).

## Project structure

```text
core/    Sequencer and platform-independent music logic
tests/   Automated tests
app/     JUCE application, interface, audio, plugins, and production tools
docs/    Detailed project specification
```
