<h1 align="center">MaXXXtudio</h1>

<p align="center">
  A digital audio workstation for creating, arranging, editing, and mixing music.
</p>

MaXXXtudio is a free, open-source DAW built with C++20 and JUCE 8.0.15.

## Interface

The updated interface brings a unified dark workstation layout with redesigned `CHANNELS` headers, live stereo peak/RMS meters, a dedicated **Mixer Console**, and a collapsible **Native Tools & VST3** browser.

<table>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/interface/arrangement-and-piano-roll.png" alt="MaXXXtudio arrangement with CHANNELS header and Piano Roll" width="460"><br>
      <strong>Arrangement &amp; Piano Roll</strong><br>
      Timeline with redesigned <code>CHANNELS</code> headers, scale controls, and Piano Roll editor.
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/interface/arrangement-workspace.png" alt="Arrangement timeline with collapsed track headers" width="460"><br>
      <strong>Arrangement Workspace</strong><br>
      Markers &amp; automation bar, loop overview, and collapsible channel headers.
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/interface/mixer-console.png" alt="Mixer Console with channel strips and master bus" width="460"><br>
      <strong>Mixer Console</strong><br>
      Channel strips with pan knobs, faders, dB scales, and segmented stereo meters.
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/interface/native-browser-and-mixer.png" alt="MaXXXtudio Tools browser alongside the Mixer Console" width="460"><br>
      <strong>MaXXXtudio Tools Browser</strong><br>
      Quick switching between VST3 plugins and the 14 native instruments and effects.
    </td>
  </tr>
</table>

### Walkthrough

<p align="center">
  <img src="app/assets/readme/interface-gifs/demo.gif" alt="MaXXXtudio interface walkthrough" width="960">
</p>



## Essential shortcuts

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

The **MaXXXtudio** browser tab contains 14 native instruments and effects. The latest interfaces are shown below.

<table>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/drum-master.png" alt="Latest Drum Master interface" width="400"><br>
      <strong>Drum Master</strong>
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/volume-master.png" alt="Latest Volume Master interface" width="400"><br>
      <strong>Volume Master</strong>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/harmonic-master.png" alt="Latest Harmonic Master interface" width="400"><br>
      <strong>Harmonic Master</strong>
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/comp-master.png" alt="Latest Comp Master interface" width="400"><br>
      <strong>Comp Master</strong>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/chain-master.png" alt="Latest Chain Master interface" width="400"><br>
      <strong>Chain Master</strong>
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/chorus-master.png" alt="Latest Chorus Master interface" width="400"><br>
      <strong>Chorus Master</strong>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/eq-master.png" alt="Latest EQ Master interface" width="400"><br>
      <strong>EQ Master</strong>
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/delay-master.png" alt="Latest Delay Master interface" width="400"><br>
      <strong>Delay Master</strong>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/echo-master.png" alt="Latest Echo Master interface" width="400"><br>
      <strong>Echo Master</strong>
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/reverb-master.png" alt="Latest Reverb Master interface" width="400"><br>
      <strong>Reverb Master</strong>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/scope-master.png" alt="Latest Scope Master interface" width="400"><br>
      <strong>Scope Master</strong>
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/filter-master.png" alt="Latest Filter Master interface" width="400"><br>
      <strong>Filter Master</strong>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/meter-master.png" alt="Latest Meter Master interface" width="400"><br>
      <strong>Meter Master</strong>
    </td>
    <td align="center" width="50%">
      <img src="app/assets/readme/native-plugins/reference-master.png" alt="Latest Reference Master interface" width="400"><br>
      <strong>Reference Master</strong>
    </td>
  </tr>
</table>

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

In the plugin browser, use **Folders** to add or remove VST3 search paths. These paths are saved in the user configuration.

## Project structure

```text
core/    Sequencer and platform-independent music logic
tests/   Automated tests
app/     JUCE application, interface, audio, plugins, and production tools
docs/    Detailed project specification
```
