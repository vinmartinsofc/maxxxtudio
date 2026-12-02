#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace icons
{
enum class Icon
{
    Play,
    Pause,
    Stop,
    Record,
    Rewind,
    FastForward,
    Loop,
    Metronome,
    Pointer,
    Pencil,
    Eraser,
    Cut,
    Copy,
    Move,
    SelectRegion,
    Split,
    Mixer,
    Volume,
    Mute,
    Pan,
    LevelMeter,
    Automation,
    Keyboard,
    Waveform,
    FadeIn,
    FadeOut,
    Resize,
    ComputerKeyboard,
    PianoRoll,
    OpenWindow,
    Power,
    Close,
    Folder,
    Settings,
    AudioFile,
    Favorites,
    Plugins,
    Vst,
    Cpu,
    Follow,
    ZoomIn,
    ZoomOut,
    Spectrum,
    EqCurve
};

enum class IconId
{
    ProjectMenu,
    Settings,
    Follow,
    MidiKeyboard,
    PianoRoll,
    Favorites,
    FileBrowser,
    VstPlugins,
    Rewind,
    Forward,
    Play,
    Pause,
    Record,
    Stop,
    Loop,
    Metronome,
    Cpu,
    ChevronDown,
    ChevronLeft,
    ChevronRight,
    Plus
};

const juce::Drawable* get (Icon icon, juce::Colour colour, int size = 24);
juce::Image appIcon();
juce::Path getPath (IconId id);
void draw (juce::Graphics&, IconId id, juce::Rectangle<float> bounds,
           juce::Colour stroke, juce::Colour accent, bool active);
}
