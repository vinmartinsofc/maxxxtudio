#include <catch2/catch_test_macros.hpp>
#include "AudioEngine.h"
#include "FilterMasterProcessor.h"
#include "DrumRackEditor.h"
#include "DrumRackProcessor.h"
#include "SampleMasterEditor.h"
#include "SampleMasterProcessor.h"
#include "MxComboBox.h"
#include "MxButton.h"
#include "MxEqBandButtonAccent.h"
#include "MxEqSpectrum.h"
#include "MxGlassDisplay.h"
#include "MxCompCurve.h"
#include "MxGrMeter.h"
#include "MxGrHistory.h"
#include "MxGrRing.h"
#include "MxLevelMeters.h"
#include "MxKnob.h"
#include "MxLavaKnobControl.h"
#include "MxMeterBar.h"
#include "MxVuMeter.h"
#include "StereoLevelMeter.h"
#include "MxPluginShell.h"
#include "MxToggle.h"
#include "MxValuePill.h"
#include "NativeEffectProcessors.h"
#include "MxReverbDecay.h"
#include "NativePluginUi.h"
#include "ReferenceMasterWindow.h"
#include "RemotePluginProcessor.h"
#include "ReverbMasterProcessor.h"
#include "Theme.h"
#include "ThemeKnobSlider.h"
#include "WaveformDisplay.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>

TEST_CASE ("Waveform pyramid preserves per-channel peak and RMS at every resolution",
           "[waveform]")
{
    juce::AudioBuffer<float> samples (2, 1024);
    for (int index = 0; index < samples.getNumSamples(); ++index)
    {
        samples.setSample (0, index, 0.5f * std::sin (
            2.0f * juce::MathConstants<float>::pi * static_cast<float> (index) / 16.0f));
        samples.setSample (1, index, -0.25f);
    }

    const auto base = buildWaveformLevel (samples, 64);
    REQUIRE (base.channelCount == 2);
    REQUIRE (base.channels[0].size() == 16);
    CHECK (std::abs (base.channels[0][0].minimum + 0.5f) < 1.0e-5f);
    CHECK (std::abs (base.channels[0][0].maximum - 0.5f) < 1.0e-5f);
    CHECK (std::abs (base.channels[0][0].rms - 0.353553f) < 1.0e-5f);
    CHECK (std::abs (base.channels[1][0].minimum + 0.25f) < 1.0e-5f);
    CHECK (std::abs (base.channels[1][0].maximum + 0.25f) < 1.0e-5f);
    CHECK (std::abs (base.channels[1][0].rms - 0.25f) < 1.0e-5f);

    const auto coarse = reduceWaveformLevel (base, 256);
    REQUIRE (coarse.channels[0].size() == 4);
    CHECK (coarse.channels[0][0].sampleCount == 256);
    CHECK (std::abs (coarse.channels[0][0].rms - 0.353553f) < 1.0e-5f);
    CHECK (coarse.channels[1][0].sampleCount == 256);
    CHECK (std::abs (coarse.channels[1][0].rms - 0.25f) < 1.0e-5f);

    const auto regularFileBlocks = waveformBlockSizesForDuration (3600.0);
    const auto longFileBlocks = waveformBlockSizesForDuration (3600.1);
    CHECK (regularFileBlocks[0] == 64);
    CHECK (longFileBlocks[0] == 256);
    CHECK (longFileBlocks[3] == 16384);
}

TEST_CASE ("Waveform display scaling makes quiet audio legible and applies clip gain",
           "[waveform]")
{
    constexpr float quietPeak = 0.0630957f;
    const auto perceptualPeak = waveformDisplayAmplitude (quietPeak);
    CHECK (perceptualPeak > quietPeak * 2.0f);
    CHECK (waveformDisplayAmplitude (-quietPeak) == -perceptualPeak);
    CHECK (waveformDisplayAmplitude (quietPeak, 1.0f, false) == quietPeak);
    CHECK (waveformDisplayAmplitude (1.0f) == 1.0f);
    CHECK (std::abs (waveformDisplayAmplitude (0.5f, 2.0f) - 1.0f) < 1.0e-6f);
    CHECK (waveformDisplayAmplitude (1.0f, 4.0f) == 1.0f);

    const juce::Colour darkInk (0xff0e1116);
    CHECK (waveformClipHeaderTextColour (juce::Colour (0xff85b5ff).darker (0.15f))
           == darkInk);
    CHECK (waveformClipHeaderTextColour (juce::Colours::black) == theme::text());
    CHECK (waveformClipHeaderTextColour (juce::Colours::white) == darkInk);

    const juce::Colour brightWaveform (0xffe6cfff);
    CHECK (waveformColourForBackground (brightWaveform, juce::Colours::white)
           != brightWaveform);
    CHECK (waveformColourForBackground (brightWaveform, juce::Colours::black)
           == brightWaveform);
}

namespace
{
class TestTransportPlayHead final : public juce::AudioPlayHead
{
public:
    void setSamplePosition (std::int64_t samplePositionIn) { samplePosition = samplePositionIn; }

    juce::Optional<PositionInfo> getPosition() const override
    {
        constexpr double sampleRate = 44100.0;
        constexpr double tempo = 120.0;
        const double seconds = static_cast<double> (samplePosition) / sampleRate;
        const double ppq = seconds * tempo / 60.0;
        PositionInfo position;
        position.setTimeInSamples (samplePosition);
        position.setTimeInSeconds (seconds);
        position.setBpm (tempo);
        position.setTimeSignature (TimeSignature {});
        position.setPpqPosition (ppq);
        position.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
        position.setBarCount (static_cast<std::int64_t> (std::floor (ppq / 4.0)));
        position.setIsPlaying (true);
        position.setIsLooping (true);
        LoopPoints loop;
        loop.ppqStart = 0.0;
        loop.ppqEnd = 4.0;
        position.setLoopPoints (loop);
        return position;
    }

private:
    std::int64_t samplePosition = 0;
};

struct TemporaryWavFile
{
    TemporaryWavFile()
        : file (juce::File::getSpecialLocation (juce::File::tempDirectory)
                    .getNonexistentChildFile ("maxxx_tudio_master_render", ".wav", false))
    {
    }

    ~TemporaryWavFile() { file.deleteFile(); }

    juce::File file;
};

struct TemporarySampleFile
{
    TemporarySampleFile()
        : file (juce::File::getSpecialLocation (juce::File::tempDirectory)
                    .getNonexistentChildFile ("maxxx_tudio_drum_rack_sample", ".wav", false))
    {
        std::ofstream output (file.getFullPathName().toStdString(), std::ios::binary);
        const auto write16 = [&output] (std::uint16_t value)
        {
            const char bytes[] { static_cast<char> (value & 0xff), static_cast<char> (value >> 8) };
            output.write (bytes, sizeof (bytes));
        };
        const auto write32 = [&output] (std::uint32_t value)
        {
            const char bytes[] { static_cast<char> (value & 0xff),
                                 static_cast<char> ((value >> 8) & 0xff),
                                 static_cast<char> ((value >> 16) & 0xff),
                                 static_cast<char> ((value >> 24) & 0xff) };
            output.write (bytes, sizeof (bytes));
        };
        constexpr std::uint32_t sampleCount = 1024;
        constexpr std::uint32_t dataSize = sampleCount * 2;
        output.write ("RIFF", 4);
        write32 (36 + dataSize);
        output.write ("WAVEfmt ", 8);
        write32 (16);
        write16 (1);
        write16 (1);
        write32 (44100);
        write32 (88200);
        write16 (2);
        write16 (16);
        output.write ("data", 4);
        write32 (dataSize);
        for (std::uint32_t index = 0; index < sampleCount; ++index)
            write16 (16384);
    }

    ~TemporarySampleFile() { file.deleteFile(); }

    juce::File file;
};

struct TemporaryReferenceFile
{
    explicit TemporaryReferenceFile (double mainFrequency = 440.0,
                                     double harmonicFrequency = 0.0,
                                     double harmonicAmplitude = 0.0)
        : file (juce::File::getSpecialLocation (juce::File::tempDirectory)
                    .getNonexistentChildFile ("maxxx_tudio_reference_analysis", ".wav", false))
    {
        std::ofstream output (file.getFullPathName().toStdString(), std::ios::binary);
        const auto write16 = [&output] (std::uint16_t value)
        {
            const char bytes[] { static_cast<char> (value & 0xff),
                                 static_cast<char> ((value >> 8) & 0xff) };
            output.write (bytes, sizeof (bytes));
        };
        const auto write32 = [&output] (std::uint32_t value)
        {
            const char bytes[] { static_cast<char> (value & 0xff),
                                 static_cast<char> ((value >> 8) & 0xff),
                                 static_cast<char> ((value >> 16) & 0xff),
                                 static_cast<char> ((value >> 24) & 0xff) };
            output.write (bytes, sizeof (bytes));
        };
        constexpr std::uint32_t sampleRate = 44100;
        constexpr std::uint32_t sampleCount = sampleRate;
        constexpr std::uint32_t dataSize = sampleCount * 2;
        output.write ("RIFF", 4);
        write32 (36 + dataSize);
        output.write ("WAVEfmt ", 8);
        write32 (16);
        write16 (1);
        write16 (1);
        write32 (sampleRate);
        write32 (sampleRate * 2);
        write16 (2);
        write16 (16);
        output.write ("data", 4);
        write32 (dataSize);
        for (std::uint32_t index = 0; index < sampleCount; ++index)
        {
            const double phase = 2.0 * juce::MathConstants<double>::pi * mainFrequency
                               * index / sampleRate;
            const double harmonicPhase = 2.0 * juce::MathConstants<double>::pi
                * harmonicFrequency * index / sampleRate;
            const auto value = static_cast<std::int16_t> (
                (std::sin (phase) + harmonicAmplitude * std::sin (harmonicPhase)) * 16000.0);
            write16 (static_cast<std::uint16_t> (value));
        }
    }

    ~TemporaryReferenceFile() { file.deleteFile(); }

    juce::File file;
};

class TestPadGainEffect final : public juce::AudioProcessor
{
public:
    explicit TestPadGainEffect (float g)
        : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                                   .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          gain (g)
    {
    }

    const juce::String getName() const override { return "Test Pad Gain"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        buffer.applyGain (gain);
    }
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    float gain = 1.0f;
};

class TestPadSidechainEffect final : public juce::AudioProcessor
{
public:
    TestPadSidechainEffect()
        : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                                   .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)
                                                   .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    {
    }

    const juce::String getName() const override { return "Test Pad Sidechain"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        buffer.applyGain (0.5f);
    }
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};

bool hasEditableKnobEntry (const juce::Component& component)
{
    if (const auto* slider = dynamic_cast<const juce::Slider*> (&component);
        slider != nullptr
        && slider->getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag
        && slider->getTextBoxPosition() != juce::Slider::NoTextBox
        && slider->isTextBoxEditable())
        return true;

    for (int index = 0; index < component.getNumChildComponents(); ++index)
        if (hasEditableKnobEntry (*component.getChildComponent (index)))
            return true;
    return false;
}

template <typename ComponentType, typename Predicate>
ComponentType* findDescendant (juce::Component& parent, Predicate predicate)
{
    for (int index = 0; index < parent.getNumChildComponents(); ++index)
    {
        auto* child = parent.getChildComponent (index);
        if (auto* typedChild = dynamic_cast<ComponentType*> (child);
            typedChild != nullptr && predicate (*typedChild))
            return typedChild;
        if (auto* nested = findDescendant<ComponentType> (*child, predicate))
            return nested;
    }
    return nullptr;
}

template <typename ComponentType>
void collectDescendants (juce::Component& parent, std::vector<ComponentType*>& found)
{
    for (int index = 0; index < parent.getNumChildComponents(); ++index)
    {
        auto* child = parent.getChildComponent (index);
        if (auto* typedChild = dynamic_cast<ComponentType*> (child))
            found.push_back (typedChild);
        collectDescendants<ComponentType> (*child, found);
    }
}
}

TEST_CASE ("MaXXXtudio exposes fixed Matte Studio Graphite palette")
{
    const auto& graphite = theme::ThemeColors::activePalette();
    CHECK (graphite.bg_canvas == juce::Colour (0xff0d0f13));
    CHECK (graphite.bg_panel == juce::Colour (0xff16181e));
    CHECK (graphite.pill_inactive_bg == juce::Colour (0xff1c1f27));
    CHECK (graphite.bg_surface_hover == juce::Colour (0xff2a2e38));
    CHECK (graphite.pill_inactive_border == juce::Colour (0xff282c36));
    CHECK (graphite.pill_inactive_fg == juce::Colour (0xffedf0f5));
    CHECK (graphite.pill_active_bg == juce::Colour (0xff2a2e38));
    CHECK (graphite.pill_active_border == juce::Colour (0xff3b4150));
    CHECK (graphite.pill_active_fg == juce::Colour (0xffffffff));
    CHECK (graphite.accent_neutral == juce::Colour (0xff8ec5f0));
    CHECK (graphite.text_secondary == juce::Colour (0xff8d95a5));

    CHECK (theme::background() == theme::ThemeColors::bg_canvas);
    CHECK (theme::panel() == theme::ThemeColors::bg_panel);
    CHECK (theme::panelLight() == theme::ThemeColors::bg_surface);
    CHECK (theme::work() == theme::ThemeColors::bg_panel);
    CHECK (theme::control() == theme::ThemeColors::bg_surface);
    CHECK (theme::hover() == theme::ThemeColors::bg_surface_hover);
    CHECK (theme::accent() == theme::ThemeColors::accent_neutral);
    CHECK (theme::midiTrack() == theme::ThemeColors::default_track_colors[0]);
    CHECK (theme::audioTrack() == theme::ThemeColors::default_track_colors[5]);
    CHECK (theme::pressed() == theme::hover());
    CHECK (theme::ThemeColors::buttonBackground (true) == graphite.pill_active_bg);
    CHECK (theme::ThemeColors::buttonBorder (false) == graphite.pill_inactive_border);
    CHECK (theme::ThemeColors::buttonForeground (true) == graphite.pill_active_fg);

    CHECK (theme::meterColour (0.0f) == theme::ThemeColors::transport_play);
    CHECK (theme::meterColour (0.5f)
           == theme::ThemeColors::transport_play.interpolatedWith (
               theme::ThemeColors::meter_yellow, 0.5f));
    CHECK (theme::meterColour (1.0f) == theme::ThemeColors::meter_yellow);
    CHECK (theme::meterColour (1.0f, true) == theme::ThemeColors::transport_record);
    CHECK (theme::meterAmount (1.0f) == 1.0f);
    CHECK (theme::meterAmount (juce::Decibels::decibelsToGain (1.0f)) > 1.0f);
}

TEST_CASE ("Popup menu highlight stays readable in Matte Studio Graphite")
{
    MaxxLookAndFeel lookAndFeel;
    lookAndFeel.refreshThemeColors();
    const auto& palette = theme::ThemeColors::activePalette();
    CHECK (lookAndFeel.findColour (juce::PopupMenu::highlightedBackgroundColourId)
           == palette.bg_surface_hover);
    CHECK (lookAndFeel.findColour (juce::PopupMenu::highlightedTextColourId)
           == palette.pill_inactive_fg);
}

TEST_CASE ("Track mixer keeps separate left and right peak levels")
{
    BlockShared shared;
    TrackMixer mixer (shared);
    mixer.set (1.0f, 0.0f, false, false);

    juce::AudioBuffer<float> buffer (2, 4);
    buffer.clear();
    buffer.setSample (0, 0, 0.25f);
    buffer.setSample (1, 0, 0.75f);
    juce::MidiBuffer midi;
    mixer.processBlock (buffer, midi);

    REQUIRE (std::abs (mixer.peakLeft() - 0.25f) < 0.001f);
    REQUIRE (std::abs (mixer.peakRight() - 0.75f) < 0.001f);
    REQUIRE (std::abs (mixer.rmsLeft() - 0.125f) < 0.001f);
    REQUIRE (std::abs (mixer.rmsRight() - 0.375f) < 0.001f);
}

TEST_CASE ("Track mixer levels fall to silence instead of latching clipping")
{
    BlockShared shared;
    TrackMixer mixer (shared);
    mixer.set (1.0f, 0.0f, false, false);

    juce::AudioBuffer<float> buffer (2, 4);
    buffer.clear();
    buffer.setSample (0, 0, 1.1f);
    buffer.setSample (1, 0, 0.998f);
    juce::MidiBuffer midi;
    mixer.processBlock (buffer, midi);

    REQUIRE (mixer.peakLeft() >= 0.999f);

    for (int i = 0; i < 3; ++i)
    {
        buffer.clear();
        mixer.processBlock (buffer, midi);
    }

    REQUIRE (mixer.peakLeft() < 0.999f);
    REQUIRE (mixer.peakRight() < 0.999f);
    mixer.resetPeak();
    REQUIRE (mixer.peakLeft() == 0.0f);
    REQUIRE (mixer.peakRight() == 0.0f);
}

TEST_CASE ("Volume Master exposes unified stereo and modulation controls")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    UtilityProcessor utility;
    REQUIRE (utility.getName() == "Volume Master");
    REQUIRE (utility.getParameters().size() == 13);
    const std::vector<juce::String> expectedParameterIds {
        "gain", "width", "balance", "channel_mode", "mono", "invert_phase",
        "pan_amount", "pan_rate", "pan_phase", "pan_shape", "bass_mono", "mute", "dc"
    };
    const std::array<float, 13> expectedDefaults {
        5.0f / 7.0f, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f
    };
    std::vector<juce::String> actualParameterIds;
    for (int index = 0; index < utility.getParameters().size(); ++index)
    {
        auto* parameter = utility.getParameters()[index];
        const auto* identified =
            dynamic_cast<const juce::AudioProcessorParameterWithID*> (parameter);
        REQUIRE (identified != nullptr);
        actualParameterIds.push_back (identified->paramID);
        CHECK (parameter->getDefaultValue() == expectedDefaults[static_cast<std::size_t> (index)]);
    }
    CHECK (actualParameterIds == expectedParameterIds);
    REQUIRE (std::any_of (utility.getParameters().begin(), utility.getParameters().end(),
        [] (const auto* parameter)
        {
            auto* identified = dynamic_cast<const juce::AudioProcessorParameterWithID*> (parameter);
            return identified != nullptr && identified->paramID == "gain"
                && parameter->isAutomatable();
        }));

    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    REQUIRE (engine.addUtility (1) > 0);
    const auto utilityDevices = engine.devices (1);
    REQUIRE (utilityDevices.size() == 1);
    REQUIRE (utilityDevices.front().name == "Volume Master");
    REQUIRE (utilityDevices.front().automatableParameters.size() == 13);
    const auto findParameter = [&utility] (const juce::String& id)
    {
        for (auto* parameter : utility.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                return parameter;
        return static_cast<juce::AudioProcessorParameter*> (nullptr);
    };
    const auto* gain = findParameter ("gain");
    REQUIRE (gain != nullptr);
    REQUIRE (gain->getText (0.0f, 16) == "-60.0 dB");
    REQUIRE (gain->getText (5.0f / 7.0f, 16) == "0.0 dB");
    REQUIRE (gain->getText (std::nextafter (5.0f / 7.0f, 0.0f), 16) == "0.0 dB");
    REQUIRE (gain->getText (1.0f, 16) == "24.0 dB");
    REQUIRE (gain->getValueForText ("-60 dB") == 0.0f);
    REQUIRE (std::abs (gain->getValueForText ("0 dB") - 5.0f / 7.0f) < 0.00001f);
    REQUIRE (gain->getValueForText ("+24 dB") == 1.0f);
    auto* rate = findParameter ("pan_rate");
    REQUIRE (rate != nullptr);
    REQUIRE (rate->getText (0.0f, 16) == "0.01 Hz");
    REQUIRE (rate->getText (0.5f, 16) == "1.00 Hz");
    REQUIRE (rate->getText (1.0f, 16) == "100.0 Hz");
    REQUIRE (std::abs (rate->getValueForText ("90 Hz")
                       - UtilityProcessor::normalizedFromRate (90.0f)) < 0.00001f);
    REQUIRE (findParameter ("pan_phase")->getText (0.5f, 16) == "180\u00b0");
    auto* shape = findParameter ("pan_shape");
    REQUIRE (shape != nullptr);
    REQUIRE (shape->getText (0.57f, 16) == "57%");
    shape->setValue (shape->getValueForText ("57%"));
    REQUIRE (std::abs (shape->getValue() - 0.57f) < 0.00001f);
    shape->setValue (0.0f);
    REQUIRE (findParameter ("bass_mono_frequency") == nullptr);
    REQUIRE (findParameter ("bass_mono") != nullptr);
    std::unique_ptr<juce::AudioProcessorEditor> utilityEditor (utility.createEditor());
    REQUIRE (utilityEditor != nullptr);
    REQUIRE (utilityEditor->getWidth() == 640);
    REQUIRE (utilityEditor->getHeight() == 360);
    REQUIRE_FALSE (utilityEditor->isResizable());
    const mx::MxPluginShell* utilityShell = nullptr;
    for (int index = 0; index < utilityEditor->getNumChildComponents(); ++index)
        if (const auto* shell = dynamic_cast<const mx::MxPluginShell*> (
                utilityEditor->getChildComponent (index)))
            utilityShell = shell;
    REQUIRE (utilityShell != nullptr);
    CHECK (utilityShell->getSizeClass() == mx::MxSizeClass::M);
    CHECK (utilityShell->getDisplayBounds().getHeight() == 96);
    CHECK (utilityShell->getBodyBounds().getHeight() > 0);
    CHECK (utilityShell->arePresetControlsVisible());
    CHECK_FALSE (hasEditableKnobEntry (*utilityEditor));
    std::vector<mx::MxLavaKnobControl*> utilityKnobs;
    std::vector<mx::MxComboBox*> utilityCombos;
    std::vector<mx::MxToggle*> utilityToggles;
    std::vector<StereoLevelMeter*> utilityMeters;
    std::vector<mx::MxValuePill*> utilityPills;
    collectDescendants (*utilityEditor, utilityKnobs);
    collectDescendants (*utilityEditor, utilityCombos);
    collectDescendants (*utilityEditor, utilityToggles);
    collectDescendants (*utilityEditor, utilityMeters);
    collectDescendants (*utilityEditor, utilityPills);
    REQUIRE (utilityKnobs.size() == 7);
    std::vector<juce::String> visibleKnobIds;
    CHECK (std::count_if (utilityCombos.begin(), utilityCombos.end(),
        [] (const auto* combo) { return combo->isVisible(); }) == 2);
    CHECK (std::any_of (utilityCombos.begin(), utilityCombos.end(),
        [] (const auto* combo) { return combo->getName() == "channel_mode"; }));
    CHECK (std::any_of (utilityCombos.begin(), utilityCombos.end(),
        [] (const auto* combo) { return combo->getName() == "preset"; }));
    const auto volumePresetIterator = std::find_if (
        utilityCombos.begin(), utilityCombos.end(),
        [] (const auto* combo) { return combo->getName() == "preset"; });
    REQUIRE (volumePresetIterator != utilityCombos.end());
    auto* volumePreset = *volumePresetIterator;
    volumePreset->setSelectedId (2, juce::sendNotificationSync);
    CHECK (std::abs (findParameter ("width")->getValue() - 0.8f) < 0.00001f);
    CHECK (utilityToggles.size() == 2);
    for (auto* knob : utilityKnobs)
    {
        CHECK (knob->getKnob().getDiameter()
               == mx::MxLavaKnob::diameterFor (mx::MxPluginKnobSize::Main));
        const auto parameter = std::find_if (
            utility.getParameters().begin(), utility.getParameters().end(),
            [knob] (const auto* candidate)
            {
                const auto* identified =
                    dynamic_cast<const juce::AudioProcessorParameterWithID*> (candidate);
                return identified != nullptr
                    && identified->paramID == knob->getKnob().getName();
            });
        REQUIRE (parameter != utility.getParameters().end());
        CHECK (knob->getSlider().getMinimum() < knob->getSlider().getMaximum());
        if (knob->getKnob().getName() == "balance")
        {
            CHECK (knob->getKnob().isBipolarValueArcVisible());
            CHECK (knob->getSlider().getValue() == 0.0);
        }
        if (knob->getKnob().getName() == "pan_rate")
        {
            CHECK (knob->getSlider().getMinimum() == 0.0);
            CHECK (knob->getSlider().getMaximum() == 1.0);
            CHECK (knob->getSlider().getValue() == 0.5);
        }
        visibleKnobIds.push_back (knob->getKnob().getName());
    }
    auto sortedVisibleKnobIds = visibleKnobIds;
    std::sort (sortedVisibleKnobIds.begin(), sortedVisibleKnobIds.end());
    std::vector<juce::String> expectedVisibleKnobIds {
        "gain", "width", "balance", "pan_amount", "pan_rate", "pan_phase", "pan_shape"
    };
    std::sort (expectedVisibleKnobIds.begin(), expectedVisibleKnobIds.end());
    CHECK (sortedVisibleKnobIds == expectedVisibleKnobIds);
    const auto controlsAreCenteredAndEven = [&utilityKnobs]
    {
        std::vector<juce::Component*> groups;
        std::vector<juce::Component*> cells;
        for (auto* knob : utilityKnobs)
        {
            auto* cell = knob->getParentComponent();
            auto* group = cell->getParentComponent();
            cells.push_back (cell);
            if (std::find (groups.begin(), groups.end(), group) == groups.end())
                groups.push_back (group);
        }

        for (auto* cell : cells)
        {
            const auto* group = cell->getParentComponent();
            if (cell->getY() != (group->getHeight() - cell->getHeight()) / 2)
                return false;
        }

        for (auto* group : groups)
        {
            auto groupCells = cells;
            groupCells.erase (std::remove_if (groupCells.begin(), groupCells.end(),
                [group] (const auto* cell) { return cell->getParentComponent() != group; }),
                groupCells.end());
            const auto [leftCell, rightCell] = std::minmax_element (
                groupCells.begin(), groupCells.end(),
                [] (const auto* left, const auto* right)
                {
                    return left->getX() < right->getX();
                });
            const auto [smallest, largest] = std::minmax_element (
                groupCells.begin(), groupCells.end(),
                [] (const auto* left, const auto* right)
                {
                    return left->getWidth() < right->getWidth();
                });
            if ((*leftCell)->getX() != 2
                || group->getWidth() - (*rightCell)->getRight() != 2
                || (*largest)->getWidth() - (*smallest)->getWidth() > 1)
                return false;
        }
        return true;
    };
    CHECK (controlsAreCenteredAndEven());
    for (auto* pill : utilityPills)
    {
        const auto* parent = pill->getParentComponent();
        if (parent != nullptr && parent->getName() == "gain")
            CHECK (pill->getFormattedText() == "0.0 dB");
        if (parent != nullptr && parent->getName() == "pan_shape")
            CHECK (pill->getFormattedText() == "0 %");
        if (parent != nullptr && parent->getName() == "pan_rate")
            CHECK (pill->getFormattedText() == "1 Hz");
    }
    const auto rateKnob = std::find_if (utilityKnobs.begin(), utilityKnobs.end(),
        [] (auto* knob) { return knob->getKnob().getName() == "pan_rate"; });
    REQUIRE (rateKnob != utilityKnobs.end());
    (*rateKnob)->getSlider().setValue (0.75, juce::sendNotificationSync);
    CHECK (rate->getValue() == 0.75f);
    for (auto* pill : utilityPills)
        if (pill->getParentComponent() != nullptr
            && pill->getParentComponent()->getName() == "pan_rate")
            CHECK (pill->getFormattedText() == "10 Hz");
    (*rateKnob)->getSlider().setValue (0.5, juce::sendNotificationSync);
    CHECK (std::all_of (utilityKnobs.begin(), utilityKnobs.end(),
        [&utilityKnobs] (const auto* knob)
        {
            return knob->getY() == utilityKnobs.front()->getY();
        }));
    REQUIRE (utilityMeters.size() == 1);
    CHECK (utilityMeters.front()->getChannelCount() == 2);

    CHECK (utilityShell->getSizeClass() == mx::MxSizeClass::M);

    const auto captureDirectory = juce::SystemStats::getEnvironmentVariable (
        "MAXXXTUDIO_VOLUME_MASTER_SCREENSHOTS", {});
    if (captureDirectory.isNotEmpty())
    {
        const juce::File outputDirectory (captureDirectory);
        REQUIRE (outputDirectory.createDirectory());
        utilityEditor->addToDesktop (juce::ComponentPeer::windowIsTemporary);
        utilityEditor->setVisible (true);
        utility.prepareToPlay (48000.0, 128);
        juce::AudioBuffer<float> signal (2, 128);
        for (int sample = 0; sample < signal.getNumSamples(); ++sample)
        {
            signal.setSample (0, sample, 0.25f);
            signal.setSample (1, sample, 0.125f);
        }
        juce::MidiBuffer midi;
        utility.processBlock (signal, midi);
        utilityMeters.front()->setLevels (utility.outputPeak (0),
                                          utility.outputPeak (1));
        for (auto* knob : utilityKnobs)
        {
            if (knob->getKnob().getName() == "pan_amount")
                knob->getSlider().setValue (60.0, juce::sendNotificationSync);
            else if (knob->getKnob().getName() == "pan_phase")
                knob->getSlider().setValue (90.0, juce::sendNotificationSync);
            else if (knob->getKnob().getName() == "pan_shape")
                knob->getSlider().setValue (30.0, juce::sendNotificationSync);
        }
        for (auto* pill : utilityPills)
        {
            const auto* parent = pill->getParentComponent();
            if (parent != nullptr && parent->getName() == "pan_amount")
                CHECK (pill->getFormattedText() == "60 %");
            if (parent != nullptr && parent->getName() == "pan_phase")
                CHECK (pill->getFormattedText()
                       == juce::String ("90") + juce::String::charToString (0x00b0));
            if (parent != nullptr && parent->getName() == "pan_shape")
                CHECK (pill->getFormattedText() == "30 %");
        }
        CHECK (findParameter ("pan_amount")->getValue() == 0.6f);
        CHECK (findParameter ("pan_phase")->getValue() == 0.25f);
        CHECK (findParameter ("pan_shape")->getValue() == 0.3f);
        utilityEditor->repaint();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
        CHECK (findParameter ("pan_amount")->getValue() == 0.6f);
        CHECK (findParameter ("pan_phase")->getValue() == 0.25f);
        CHECK (findParameter ("pan_shape")->getValue() == 0.3f);
        juce::PNGImageFormat png;
        const auto capture = [&] (const juce::String& filename)
        {
            const auto image = utilityEditor->createComponentSnapshot (
                utilityEditor->getLocalBounds(), {}, true);
            REQUIRE (image.isValid());
            const auto screenshotFile = outputDirectory.getChildFile (filename);
            if (screenshotFile.existsAsFile())
                REQUIRE (screenshotFile.deleteFile());
            auto output = screenshotFile.createOutputStream();
            REQUIRE (output != nullptr);
            REQUIRE (png.writeImageToStream (image, *output));
        };
        capture ("Volume-Master-M.png");
    }

    UtilityProcessor meteredUtility;
    meteredUtility.prepareToPlay (44100.0, 16);
    juce::AudioBuffer<float> meteredBuffer (2, 16);
    meteredBuffer.clear();
    meteredBuffer.getWritePointer (0)[0] = 0.75f;
    meteredBuffer.getWritePointer (1)[0] = 0.5f;
    juce::MidiBuffer utilityMidi;
    meteredUtility.processBlock (meteredBuffer, utilityMidi);
    CHECK (std::abs (meteredUtility.outputPeak (0) - 0.75f) < 0.000001f);
    CHECK (std::abs (meteredUtility.outputPeak (1) - 0.5f) < 0.000001f);

    juce::AudioBuffer<float> buffer (2, 128);
    buffer.clear();
    buffer.getWritePointer (0)[0] = 1.0f;
    buffer.getWritePointer (1)[0] = 1.0f;
    juce::MidiBuffer midi;
    utility.processBlock (buffer, midi);
    REQUIRE (buffer.getNumChannels() == 2);

    juce::XmlElement oldPanState ("NativeEffect");
    auto* oldGain = oldPanState.createNewChildElement ("Parameter");
    oldGain->setAttribute ("id", "gain");
    oldGain->setAttribute ("value", 0.25);
    for (const auto& [id, value] : { std::pair<const char*, double> { "rate", 0.1 },
                                     { "depth", 0.75 }, { "phase", 0.4 } })
    {
        auto* parameter = oldPanState.createNewChildElement ("Parameter");
        parameter->setAttribute ("id", id);
        parameter->setAttribute ("value", value);
    }
    juce::MemoryOutputStream stateData;
    oldPanState.writeTo (stateData);
    utility.setStateInformation (stateData.getData(), static_cast<int> (stateData.getDataSize()));
    const auto findParameterValue = [] (UtilityProcessor& processor, const juce::String& id)
    {
        for (auto* parameter : processor.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                return parameter->getValue();
        return -1.0f;
    };
    REQUIRE (std::abs (findParameterValue (utility, "pan_rate")
                       - UtilityProcessor::migrateLegacyRate (0.1f)) < 0.00001f);
    REQUIRE (std::abs (findParameterValue (utility, "pan_amount") - 0.75f) < 0.00001f);
    REQUIRE (std::abs (findParameterValue (utility, "pan_phase") - 0.4f) < 0.00001f);
    REQUIRE (std::abs (findParameterValue (utility, "gain") - 9.0f / 14.0f) < 0.00001f);

    juce::MemoryBlock currentState;
    utility.getStateInformation (currentState);
    const auto currentStateXml = juce::XmlDocument::parse (
        juce::String::fromUTF8 (static_cast<const char*> (currentState.getData()),
                                static_cast<int> (currentState.getSize())));
    REQUIRE (currentStateXml != nullptr);
    REQUIRE (currentStateXml->getIntAttribute ("gainRangeVersion") == 3);
    REQUIRE (currentStateXml->getIntAttribute ("rateRangeVersion") == 1);
    UtilityProcessor restoredUtility;
    restoredUtility.setStateInformation (currentState.getData(), static_cast<int> (currentState.getSize()));
    REQUIRE (std::abs (findParameterValue (restoredUtility, "gain") - 9.0f / 14.0f) < 0.00001f);

    juce::XmlElement priorRangeState ("NativeEffect");
    priorRangeState.setAttribute ("gainRangeVersion", 2);
    auto* priorGain = priorRangeState.createNewChildElement ("Parameter");
    priorGain->setAttribute ("id", "gain");
    priorGain->setAttribute ("value", 0.25);
    juce::MemoryOutputStream priorRangeData;
    priorRangeState.writeTo (priorRangeData);
    UtilityProcessor priorRangeUtility;
    priorRangeUtility.setStateInformation (priorRangeData.getData(),
                                           static_cast<int> (priorRangeData.getDataSize()));
    REQUIRE (std::abs (findParameterValue (priorRangeUtility, "gain") - 3.0f / 14.0f) < 0.00001f);
}

TEST_CASE ("Slider value entry selects the current value for replacement")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    MaxxLookAndFeel lookAndFeel;
    juce::Slider slider;
    std::unique_ptr<juce::Label> textBox (lookAndFeel.createSliderTextBox (slider));
    textBox->setText ("12.5", juce::dontSendNotification);
    textBox->setEditable (false, true, false);
    textBox->showEditor();

    auto* editor = textBox->getCurrentTextEditor();
    REQUIRE (editor != nullptr);
    REQUIRE (editor->getHighlightedRegion() == juce::Range<int> (0, 4));
    editor->setCaretPosition (2);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
    REQUIRE (editor->getHighlightedRegion() == juce::Range<int> (0, 4));
}

TEST_CASE ("Volume Master Rate reaches the high-frequency range")
{
    UtilityProcessor processor;
    processor.prepareToPlay (1000.0, 10);
    for (auto* parameter : processor.getParameters())
    {
        auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
        if (identified != nullptr && identified->paramID == "pan_rate")
            parameter->setValue (UtilityProcessor::normalizedFromRate (90.0f));
        else if (identified != nullptr && identified->paramID == "pan_amount")
            parameter->setValue (1.0f);
    }

    juce::AudioBuffer<float> buffer (2, 10);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 1.0f);
        buffer.setSample (1, sample, 1.0f);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    REQUIRE (buffer.getSample (0, 1) > 0.7f);
    REQUIRE (std::abs (processor.modulationPhase()
                       - juce::MathConstants<double>::pi * 1.8) < 0.001);
}

TEST_CASE ("Comp Master compresses audio and publishes its live scope and meters")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    CompMasterProcessor processor;
    REQUIRE (processor.getName() == "Comp Master");
    REQUIRE (processor.getParameters().size() == 9);
    REQUIRE (std::abs (processor.getParameters()[0]->getValue() - 0.7f) < 0.00001f);
    REQUIRE (std::abs (processor.getParameters()[1]->getValue() - 3.0f / 19.0f) < 0.00001f);
    REQUIRE (std::abs (processor.getParameters()[7]->getValue() - 0.5f) < 0.00001f);
    REQUIRE (std::abs (processor.getParameters()[8]->getValue() - 0.5f) < 0.00001f);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    REQUIRE (editor->getWidth() == 640);
    REQUIRE (editor->getHeight() == 360);
    CHECK_FALSE (hasEditableKnobEntry (*editor));
    auto* shell = dynamic_cast<mx::MxPluginShell*> (editor->getChildComponent (0));
    REQUIRE (shell != nullptr);
    CHECK (shell->getSizeClass() == mx::MxSizeClass::M);
    CHECK (shell->arePresetControlsVisible());
    CHECK_FALSE (shell->isResetControlVisible());
    CHECK (shell->getBodyBounds().getHeight() > 0);
#if MAXXXTUDIO_COMP_STAGE2A_UI
    CHECK (shell->getDisplayBounds().getHeight() == 130);
    CHECK (shell->getDisplayBounds().getWidth() > 0);
    std::vector<mx::MxGrMeter*> grMeters;
    collectDescendants (*editor, grMeters);
    REQUIRE (grMeters.size() == 1);
    CHECK (grMeters.front()->isLinked());
    grMeters.front()->setGainReductionDb (6.2f);
    CHECK (grMeters.front()->getGainReductionDb() == 6.2f);
    std::vector<mx::MxGrRing*> grRings;
    collectDescendants (*editor, grRings);
    REQUIRE (grRings.size() == 1);
    grRings.front()->setGainReductionDb (30.0f);
    CHECK (grRings.front()->getGainReductionDb() == 24.0f);
#if MAXXXTUDIO_COMP_STAGE2B_CURVE_UI
    std::vector<mx::MxCompCurve*> compCurves;
    collectDescendants (*editor, compCurves);
    REQUIRE (compCurves.size() == 1);
    auto* curve = compCurves.front();
    curve->setCurveParameters (-24.0f, 4.0f, 0.0f);
    CHECK (std::abs (curve->getOutputDbForInputDb (-30.0f) - -30.0f) < 0.001f);
    CHECK (std::abs (curve->getOutputDbForInputDb (-12.0f) - -21.0f) < 0.001f);
    curve->setCurveParameters (-24.0f, 4.0f, 8.0f);
    CHECK (std::abs (curve->getOutputDbForInputDb (-20.0f) - -23.0f) < 0.001f);
    CHECK (std::abs (curve->getOutputDbForInputDb (-24.0f) - -24.75f) < 0.001f);
#endif
#if MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI
    std::vector<mx::MxGrHistory*> grHistories;
    collectDescendants (*editor, grHistories);
    REQUIRE (grHistories.size() == 1);
    for (int index = 0; index < mx::MxGrHistory::historyCapacity + 5; ++index)
        grHistories.front()->pushGainReductionDb (index % 2 == 0 ? 6.0f : 24.0f);
    CHECK (grHistories.front()->getSampleCount() == mx::MxGrHistory::historyCapacity);
    CHECK (grHistories.front()->getGainReductionDb (0) >= 0.0f);
    CHECK (grHistories.front()->getGainReductionDb (
               mx::MxGrHistory::historyCapacity - 1) <= 24.0f);
#endif
#else
    CHECK (shell->getDisplayBounds().getHeight()
           == mx::MxLayoutTokens::displayHeight (mx::MxSizeClass::M));
#endif

    std::vector<mx::MxLavaKnobControl*> compressorControls;
    collectDescendants (*editor, compressorControls);
    REQUIRE (compressorControls.size() == 8);

    constexpr std::array<const char*, 8> controlIds {
        "threshold", "ratio", "attack", "release",
        "knee", "makeup", "mix", "output_gain"
    };
    constexpr std::array<const char*, 8> controlLabels {
        "Threshold", "Ratio", "Attack", "Release",
        "Knee", "Makeup", "Mix", "Out Gain"
    };
    for (std::size_t index = 0; index < compressorControls.size(); ++index)
    {
        auto* control = compressorControls[index];
        CHECK (control->getName() == controlIds[index]);
        CHECK (control->getSlider().getName() == controlLabels[index]);
#if MAXXXTUDIO_COMP_STAGE2A_UI
        CHECK (control->getKnob().getDiameter() == (index == 0 ? 72 : 36));
#else
        CHECK (control->getKnob().getDiameter() == (index < 2 ? 72 : 48));
#endif
        CHECK (control->getSlider().getInterval() == 0.001);
        CHECK (control->getBounds().getCentreY()
               == compressorControls.front()->getBounds().getCentreY());
        if (index > 0)
            CHECK (compressorControls[index - 1]->getRight() <= control->getX());
    }

    juce::Image editorImage (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
    juce::Graphics editorGraphics (editorImage);
    editor->paintEntireComponent (editorGraphics, true);

    const auto captureDirectory = juce::SystemStats::getEnvironmentVariable (
        "MAXXXTUDIO_COMP_MASTER_SCREENSHOTS", {});
    if (captureDirectory.isNotEmpty())
    {
        const juce::File outputDirectory (captureDirectory);
        REQUIRE (outputDirectory.createDirectory());
        editor->addToDesktop (juce::ComponentPeer::windowIsTemporary);
        editor->setVisible (true);
        juce::PNGImageFormat png;
        const auto capture = [&] (const juce::String& filename)
        {
            juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
            editor->repaint();
            const auto image = editor->createComponentSnapshot (
                editor->getLocalBounds(), {}, true);
            REQUIRE (image.isValid());
            const auto screenshotFile = outputDirectory.getChildFile (filename);
            if (screenshotFile.existsAsFile())
                REQUIRE (screenshotFile.deleteFile());
            auto output = screenshotFile.createOutputStream();
            REQUIRE (output != nullptr);
            REQUIRE (png.writeImageToStream (image, *output));
        };

        editor->setSize (640, 360);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
        capture ("M-STAGE2A.png");
        editor->setVisible (false);
        editor->removeFromDesktop();
    }
    const auto setParameter = [&processor] (const juce::String& id, float value)
    {
        for (auto* parameter : processor.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                parameter->setValue (value);
    };
    const auto getParameter = [&processor] (const juce::String& id)
    {
        for (auto* parameter : processor.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                return parameter;
        return static_cast<juce::AudioProcessorParameter*> (nullptr);
    };

    setParameter ("threshold", 0.6f);
    setParameter ("ratio", 1.0f);
    setParameter ("attack", 0.0f);
    setParameter ("release", 0.0f);
    setParameter ("knee", 0.0f);
    setParameter ("mix", 1.0f);
    processor.prepareToPlay (48000.0, 512);

    juce::AudioBuffer<float> buffer (4, 512);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 0.8f);
        buffer.setSample (1, sample, 0.6f);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);

    REQUIRE (buffer.getSample (0, 511) < 0.2f);
    REQUIRE (processor.gainReductionDb() > 10.0f);
    REQUIRE (processor.outputPeak (0) > 0.0f);
    REQUIRE (processor.outputPeak (1) > 0.0f);
    REQUIRE (processor.inputRms (0) > 0.0f);
    REQUIRE (processor.inputRms (1) > 0.0f);
    REQUIRE (processor.outputRms (0) > 0.0f);
    REQUIRE (processor.outputRms (1) > 0.0f);
    REQUIRE (processor.outputPeakHold() >= processor.outputPeak (0));
    std::array<CompMasterProcessor::ScopeColumn, 8> scope {};
    REQUIRE (processor.copyScopeSnapshot (scope.data(), static_cast<int> (scope.size())) > 0);
    REQUIRE (std::any_of (scope.begin(), scope.end(),
        [] (const auto& column) { return std::abs (column.maximum) > 0.01f; }));
    REQUIRE (getParameter ("attack")->getText (0.0f, 16).contains ("ms"));
    processor.resetVisualization();
    REQUIRE (processor.outputPeakHold() == 0.0f);
    REQUIRE (processor.copyScopeSnapshot (scope.data(), static_cast<int> (scope.size())) == 0);

    setParameter ("bypass", 1.0f);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 1.2f);
        buffer.setSample (1, sample, -1.1f);
    }
    processor.processBlock (buffer, midi);
    REQUIRE (processor.outputPeakHold() >= 1.2f);
    processor.resetVisualization();
    REQUIRE (processor.outputPeakHold() == 0.0f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    CompMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (std::abs (getParameter ("ratio")->getValue()
                       - restored.getParameters()[1]->getValue()) < 0.00001f);
    REQUIRE (std::abs (getParameter ("mix")->getValue()
                       - restored.getParameters()[7]->getValue()) < 0.00001f);
    processor.selectABState (1);
    setParameter ("ratio", 0.0f);
    processor.getStateInformation (state);
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.activeABSlot() == 1);
    REQUIRE (restored.getParameters()[1]->getValue() == 0.0f);
    restored.selectABState (0);
    REQUIRE (std::abs (restored.getParameters()[1]->getValue() - 1.0f) < 0.00001f);
}

TEST_CASE ("Comp Master editor omits the reset button")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    CompMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    auto* shell = dynamic_cast<mx::MxPluginShell*> (editor->getChildComponent (0));
    REQUIRE (shell != nullptr);
    CHECK_FALSE (shell->isResetControlVisible());
}

TEST_CASE ("Comp Master mix blends dry audio to preserve transient weight")
{
    CompMasterProcessor processor;
    processor.getParameters()[0]->setValue (0.6f);
    processor.getParameters()[1]->setValue (1.0f);
    processor.getParameters()[2]->setValue (0.0f);
    processor.getParameters()[3]->setValue (0.0f);
    processor.getParameters()[4]->setValue (0.0f);
    processor.getParameters()[7]->setValue (0.5f);
    processor.prepareToPlay (48000.0, 512);

    juce::AudioBuffer<float> buffer (4, 512);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 0.8f);
        buffer.setSample (1, sample, 0.8f);
    }

    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);

    REQUIRE (buffer.getSample (0, 511) > 0.4f);
    REQUIRE (buffer.getSample (0, 511) < 0.5f);
}

TEST_CASE ("Comp Master output gain scales audio and is stored in A/B states")
{
    CompMasterProcessor processor;
    processor.prepareToPlay (48000.0, 1);
    auto* outputGain = processor.getParameters()[8];
    outputGain->setValue (0.625f);

    juce::AudioBuffer<float> buffer (4, 1);
    buffer.clear();
    buffer.setSample (0, 0, 0.25f);
    buffer.setSample (1, 0, 0.25f);
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    const float expected = 0.25f * juce::Decibels::decibelsToGain (6.0f);
    REQUIRE (std::abs (buffer.getSample (0, 0) - expected) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - expected) < 0.0001f);

    processor.selectABState (1);
    outputGain->setValue (0.75f);
    juce::MemoryBlock state;
    processor.getStateInformation (state);

    CompMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (std::abs (restored.getParameters()[8]->getValue() - 0.75f) < 0.00001f);
    restored.selectABState (0);
    REQUIRE (std::abs (restored.getParameters()[8]->getValue() - 0.625f) < 0.00001f);
}

TEST_CASE ("Comp Master visualization keeps only the newest scope columns")
{
    CompMasterProcessor processor;
    processor.getParameters()[6]->setValue (1.0f);
    processor.prepareToPlay (120.0, 1);

    juce::AudioBuffer<float> buffer (4, 1);
    juce::MidiBuffer midi;
    for (int column = 0; column <= CompMasterProcessor::scopeBufferSize; ++column)
    {
        buffer.clear();
        const float input = column == 0 ? 0.9f : 0.1f;
        buffer.setSample (0, 0, input);
        buffer.setSample (1, 0, input);
        processor.processBlock (buffer, midi);
    }

    std::vector<CompMasterProcessor::ScopeColumn> scope (
        static_cast<std::size_t> (CompMasterProcessor::scopeBufferSize + 1));
    const int count = processor.copyScopeSnapshot (
        scope.data(), static_cast<int> (scope.size()));

    REQUIRE (count == CompMasterProcessor::scopeBufferSize);
    REQUIRE (std::none_of (scope.begin(), scope.begin() + count,
        [] (const auto& column) { return column.maximum > 0.2f; }));
}

TEST_CASE ("Comp Master reset discards partial waveform history")
{
    CompMasterProcessor processor;
    processor.prepareToPlay (240.0, 1);

    juce::AudioBuffer<float> buffer (4, 1);
    juce::MidiBuffer midi;
    const auto processInput = [&] (float sample)
    {
        buffer.clear();
        buffer.setSample (0, 0, sample);
        buffer.setSample (1, 0, sample);
        processor.processBlock (buffer, midi);
    };
    std::array<CompMasterProcessor::ScopeColumn, 4> scope {};

    processInput (0.9f);
    REQUIRE (processor.copyScopeSnapshot (scope.data(), static_cast<int> (scope.size())) == 0);
    processor.resetVisualization();
    REQUIRE (processor.copyScopeSnapshot (scope.data(), static_cast<int> (scope.size())) == 0);

    processInput (0.1f);
    REQUIRE (processor.copyScopeSnapshot (scope.data(), static_cast<int> (scope.size())) == 0);
    processInput (0.2f);
    REQUIRE (processor.copyScopeSnapshot (scope.data(), static_cast<int> (scope.size())) == 1);
    REQUIRE (scope[0].maximum < 0.3f);
}

TEST_CASE ("Reverb Master Stage 3 display reflects its decay and peak inputs")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    ReverbMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    REQUIRE (editor->getWidth() == 640);
    REQUIRE (editor->getHeight() == 320);

    auto* shell = dynamic_cast<mx::MxPluginShell*> (editor->getChildComponent (0));
    REQUIRE (shell != nullptr);
    CHECK (shell->arePresetControlsVisible());
    std::vector<mx::MxComboBox*> reverbCombos;
    collectDescendants (*editor, reverbCombos);
    const auto reverbPresetIt = std::find_if (reverbCombos.begin(), reverbCombos.end(),
        [] (auto* combo) { return combo->getComboBox().getName() == "preset"; });
    REQUIRE (reverbPresetIt != reverbCombos.end());
    CHECK ((*reverbPresetIt)->getComboBox().getNumItems() >= 16);
    for (int id = 1; id <= (*reverbPresetIt)->getComboBox().getNumItems(); ++id)
        (*reverbPresetIt)->setSelectedId (id, juce::sendNotificationSync);
    (*reverbPresetIt)->setSelectedId (1, juce::sendNotificationSync);
#if MAXXXTUDIO_REVERB_STAGE3_UI
    CHECK (shell->getDisplayBounds().getHeight() == 130);
    std::vector<mx::MxReverbDecay*> decayGraphs;
    std::vector<mx::MxLevelMeters*> levelMeters;
    collectDescendants (*editor, decayGraphs);
    collectDescendants (*editor, levelMeters);
    REQUIRE (decayGraphs.size() == 1);
    REQUIRE (levelMeters.size() == 1);
    CHECK (decayGraphs.front()->getWidth() > 300);
    CHECK (levelMeters.front()->getWidth() == 108);

    decayGraphs.front()->setParameters (200.0f, 4.0f, 50.0f, 100.0f);
    CHECK (std::abs (decayGraphs.front()->getTimeRangeSeconds() - 5.2f) < 0.001f);
    CHECK (std::abs (decayGraphs.front()->getMidDbAt (2.2f) - -30.0f) < 0.001f);
    CHECK (decayGraphs.front()->getHighDbAt (2.2f) == -60.0f);
    CHECK (std::abs (decayGraphs.front()->getLowDbAt (2.2f) - -30.0f) < 0.001f);

    levelMeters.front()->setLevels (1.0f, 0.5f);
    CHECK (levelMeters.front()->getInputLevelDb() > levelMeters.front()->getWetLevelDb());
    CHECK (levelMeters.front()->getInputLevelDb() <= 0.0f);
#else
    CHECK (shell->getDisplayBounds().isEmpty());
#endif
}

TEST_CASE ("EQ Master applies its eight parametric bands and restores their state")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    EqMasterProcessor processor;
    REQUIRE (processor.getName() == "EQ Master");
    REQUIRE (processor.getParameters().size() == EqMasterProcessor::bandCount * 6 + 4);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    REQUIRE (editor->getWidth() == 640);
    REQUIRE (editor->getHeight() == mx::MxPluginShell::sizeForClass (
        mx::MxSizeClass::M).y);
    auto* shell = dynamic_cast<mx::MxPluginShell*> (editor->getChildComponent (0));
    REQUIRE (shell != nullptr);
    CHECK (shell->arePresetControlsVisible());
    CHECK_FALSE (hasEditableKnobEntry (*editor));
    std::vector<mx::MxKnob*> equalizerKnobs;
    collectDescendants (*editor, equalizerKnobs);
    REQUIRE (equalizerKnobs.size() == 4);
    for (const auto* knob : equalizerKnobs)
        CHECK (knob->getDiameter() == mx::MxKnob::diameterFor (mx::KnobSize::S));
    bool hasBandActivationToggle = false;
    for (int index = 0; index < editor->getNumChildComponents(); ++index)
        if (dynamic_cast<const juce::ToggleButton*> (editor->getChildComponent (index)) != nullptr)
            hasBandActivationToggle = true;
    CHECK_FALSE (hasBandActivationToggle);
    juce::Image editorImage (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
    juce::Graphics editorGraphics (editorImage);
    editor->paintEntireComponent (editorGraphics, true);
    const auto getParameter = [&processor] (const juce::String& id)
    {
        for (auto* parameter : processor.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                return parameter;
        return static_cast<juce::AudioProcessorParameter*> (nullptr);
    };
    for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        REQUIRE (getParameter ("band" + juce::String (band + 1) + "_enabled")->getValue() == 1.0f);
    std::vector<mx::MxButton*> bandButtons;
    collectDescendants (*editor, bandButtons);
#if MAXXXTUDIO_EQ_STAGE4_UI
    std::vector<mx::MxEqBandButtonAccent*> bandAccents;
    collectDescendants (*editor, bandAccents);
    REQUIRE (bandAccents.size() == EqMasterProcessor::bandCount);
#endif
    std::vector<mx::MxComboBox*> comboBoxes;
    collectDescendants (*editor, comboBoxes);
    const auto analyzerCombo = std::find_if (comboBoxes.begin(), comboBoxes.end(),
        [] (auto* combo) { return combo->getComboBox().getName() == "eq_analyzer_mode"; });
    REQUIRE (analyzerCombo != comboBoxes.end());
    CHECK (getParameter ("analyzer_mode")->getValue() == 1.0f);
#if MAXXXTUDIO_EQ_STAGE4_UI
    CHECK ((*analyzerCombo)->getComboBox().getNumItems() == 3);
#else
    CHECK ((*analyzerCombo)->getComboBox().getNumItems() == 2);
#endif
#if MAXXXTUDIO_EQ_STAGE4_UI
    const auto analyzerModeBefore = getParameter ("analyzer_mode")->getValue();
    (*analyzerCombo)->setSelectedId (3);
    CHECK (getParameter ("analyzer_mode")->getValue() == analyzerModeBefore);
#endif
    const auto bandOne = std::find_if (bandButtons.begin(), bandButtons.end(),
        [] (const auto* button) { return button->getButtonText() == "1"; });
    mx::MxButton* bandOnePad = bandOne != bandButtons.end() ? *bandOne : nullptr;
    REQUIRE (bandOnePad != nullptr);
    REQUIRE (bandOnePad->onClick != nullptr);
    bandOnePad->onClick();
    CHECK (getParameter ("band1_enabled")->getValue() == 0.0f);
    bandOnePad->onClick();
    CHECK (getParameter ("band1_enabled")->getValue() == 1.0f);
    auto* frequency = getParameter ("band1_frequency");
    auto* gain = getParameter ("band1_gain");
    REQUIRE (frequency != nullptr);
    REQUIRE (gain != nullptr);
    frequency->setValue (frequency->getValueForText ("1000 Hz"));
    gain->setValue (gain->getValueForText ("18 dB"));
    processor.prepareToPlay (48000.0, 4096);

    juce::AudioBuffer<float> buffer (2, 4096);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const float value = 0.1f * std::sin (juce::MathConstants<float>::twoPi
                                             * 1000.0f * static_cast<float> (sample) / 48000.0f);
        buffer.setSample (0, sample, value);
        buffer.setSample (1, sample, value);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    CHECK (processor.analyzerSamplesWritten() == 4096);
    double outputRms = 0.0;
    for (int sample = 2048; sample < buffer.getNumSamples(); ++sample)
        outputRms += std::pow (buffer.getSample (0, sample), 2.0);
    outputRms = std::sqrt (outputRms / 2048.0);
    REQUIRE (outputRms > 0.3);
    std::array<float, EqMasterProcessor::analyzerBufferSize> preAnalyzer {}, postAnalyzer {};
    REQUIRE (processor.copyAnalyzerSnapshot (false, preAnalyzer.data(),
                static_cast<int> (preAnalyzer.size())) == EqMasterProcessor::analyzerBufferSize);
    REQUIRE (processor.copyAnalyzerSnapshot (true, postAnalyzer.data(),
                static_cast<int> (postAnalyzer.size())) == EqMasterProcessor::analyzerBufferSize);
    const auto analyzerRms = [] (const auto& samples)
    {
        double sum = 0.0;
        for (const auto sample : samples)
            sum += static_cast<double> (sample) * sample;
        return std::sqrt (sum / samples.size());
    };
    REQUIRE (analyzerRms (postAnalyzer) > analyzerRms (preAnalyzer) * 3.0);
    const auto analyzerResetGeneration = processor.analyzerResetGeneration();
    processor.resetAnalyzer();
    CHECK (processor.analyzerResetGeneration() == analyzerResetGeneration + 1);
    CHECK (processor.analyzerSamplesWritten() == 0);
    REQUIRE (processor.copyAnalyzerSnapshot (true, postAnalyzer.data(),
                static_cast<int> (postAnalyzer.size())) == EqMasterProcessor::analyzerBufferSize);
    REQUIRE (analyzerRms (postAnalyzer) == 0.0);
    gain->setValue (gain->getValueForText ("0 dB"));
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const float value = 0.1f * std::sin (juce::MathConstants<float>::twoPi
                                             * 1000.0f * static_cast<float> (sample) / 48000.0f);
        buffer.setSample (0, sample, value);
        buffer.setSample (1, sample, value);
    }
    processor.processBlock (buffer, midi);
    double flatRms = 0.0;
    for (int sample = 2048; sample < buffer.getNumSamples(); ++sample)
        flatRms += std::pow (buffer.getSample (0, sample), 2.0);
    flatRms = std::sqrt (flatRms / 2048.0);
    CHECK (std::abs (flatRms - 0.1 / std::sqrt (2.0)) < 0.002);
    gain->setValue (gain->getValueForText ("18 dB"));
#if MAXXXTUDIO_EQ_STAGE4_UI
    std::array<float, EqMasterProcessor::analyzerBufferSize / 2 + 1> preBins {}, postBins {};
    postBins[200] = 0.5f;
    mx::MxEqSpectrum spectrum;
    spectrum.setGraphSize (320, 130);
    spectrum.setAnalyzerData (preBins.data(), postBins.data(),
        static_cast<int> (preBins.size()), 48000.0f, 4096.0f / 48000.0f);
    spectrum.setDisplayMode (mx::MxEqSpectrum::DisplayMode::preAndPost);
    CHECK (spectrum.getMaximumDb() > -90.0f);
    mx::MxEqSpectrum batchedSpectrum;
    batchedSpectrum.setGraphSize (320, 130);
    batchedSpectrum.setDisplayMode (mx::MxEqSpectrum::DisplayMode::preAndPost);
    CHECK (batchedSpectrum.addAnalyzerData (preBins.data(), postBins.data(),
        static_cast<int> (preBins.size()), 48000.0f, 4096.0f / 48000.0f));
    postBins[200] = 0.8f;
    CHECK (batchedSpectrum.addAnalyzerData (preBins.data(), postBins.data(),
        static_cast<int> (preBins.size()), 48000.0f, 4096.0f / 48000.0f));
    CHECK (batchedSpectrum.getMaximumDb() <= -89.0f);
    CHECK (batchedSpectrum.publishAnalyzerData());
    CHECK (batchedSpectrum.getMaximumDb() > -90.0f);
    CHECK_FALSE (batchedSpectrum.publishAnalyzerData());
    juce::Image spectrumImage (juce::Image::ARGB, 320, 130, true);
    juce::Graphics spectrumGraphics (spectrumImage);
    spectrum.paint (spectrumGraphics);

    mx::MxEqSpectrum silentSpectrum;
    silentSpectrum.setGraphSize (320, 130);
    silentSpectrum.setAnalyzerData (preBins.data(), preBins.data(),
        static_cast<int> (preBins.size()), 48000.0f, 4096.0f / 48000.0f);
    CHECK (silentSpectrum.getMaximumDb() <= -89.0f);
#endif

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    EqMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (std::abs (getParameter ("band1_frequency")->getValue()
                       - restored.getParameters()[1]->getValue()) < 0.00001f);
    processor.selectABState (1);
    gain->setValue (0.5f);
    processor.getStateInformation (state);
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.activeABSlot() == 1);
    restored.selectABState (0);
    REQUIRE (restored.getParameters()[2]->getValue() > 0.99f);

    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    const int compId = engine.addNativeEffect (1, AudioEngine::compMasterPluginIdentifier);
    const int eqId = engine.addNativeEffect (1, AudioEngine::eqMasterPluginIdentifier);
    const int filterId = engine.addNativeEffect (1, AudioEngine::filterMasterPluginIdentifier);
    REQUIRE (compId > 0);
    REQUIRE (eqId > 0);
    REQUIRE (filterId > 0);
    const auto devices = engine.devices (1);
    REQUIRE (devices.size() == 3);
    REQUIRE (devices[0].name == "Comp Master");
    REQUIRE (devices[0].automatableParameters.size() == 9);
    REQUIRE (devices[1].name == "EQ Master");
    REQUIRE (devices[1].automatableParameters.size() == EqMasterProcessor::bandCount * 6 + 4);
    REQUIRE (devices[2].name == "Filter Master");
    REQUIRE (devices[2].automatableParameters.size() == 8);
    bool stateCaptureSucceeded = false;
    const auto states = engine.getPluginStates ({}, {}, &stateCaptureSucceeded);
    REQUIRE (stateCaptureSucceeded);
    REQUIRE (states.size() == 3);
    REQUIRE (states[0].identifier == AudioEngine::compMasterPluginIdentifier);
    REQUIRE (states[1].identifier == AudioEngine::eqMasterPluginIdentifier);
    REQUIRE (states[2].identifier == AudioEngine::filterMasterPluginIdentifier);
    REQUIRE (states[0].state.getSize() > 0);
    REQUIRE (states[1].state.getSize() > 0);
    REQUIRE (states[2].state.getSize() > 0);
}

TEST_CASE ("EQ analyzer FIFO handles variable blocks, silence, and sample-rate restarts")
{
    EqMasterProcessor processor;
    juce::MidiBuffer midi;
    processor.prepareToPlay (44100.0, 64);

    const auto processTone = [&] (int sampleCount, float frequency, double rate,
                                  bool addTransient = false)
    {
        juce::AudioBuffer<float> buffer (2, sampleCount);
        for (int sample = 0; sample < sampleCount; ++sample)
        {
            auto value = 0.2f * std::sin (juce::MathConstants<float>::twoPi
                * frequency * static_cast<float> (sample) / static_cast<float> (rate));
            if (addTransient && sample == sampleCount / 2)
                value += 0.75f;
            buffer.setSample (0, sample, value);
            buffer.setSample (1, sample, value);
        }
        processor.processBlock (buffer, midi);
    };

    int totalSamples = 0;
    constexpr std::array<int, 9> blockSizes { 64, 127, 256, 511, 1024, 31, 2048, 1536, 4096 };
    for (const auto blockSize : blockSizes)
    {
        processTone (blockSize, 82.4f, 44100.0, true);
        totalSamples += blockSize;
    }
    CHECK (processor.analyzerSamplesWritten() == static_cast<std::uint64_t> (totalSamples));

    std::array<float, EqMasterProcessor::analyzerBufferSize> snapshot {};
    REQUIRE (processor.copyAnalyzerSnapshot (false, snapshot.data(),
                static_cast<int> (snapshot.size())) == EqMasterProcessor::analyzerBufferSize);
    const auto rms = [] (const auto& samples)
    {
        double energy = 0.0;
        for (const auto sample : samples)
            energy += static_cast<double> (sample) * sample;
        return std::sqrt (energy / static_cast<double> (samples.size()));
    };
    CHECK (rms (snapshot) > 0.1);

    for (int block = 0; block < 8; ++block)
    {
        juce::AudioBuffer<float> silence (2, 1024);
        silence.clear();
        processor.processBlock (silence, midi);
    }
    REQUIRE (processor.copyAnalyzerSnapshot (false, snapshot.data(),
                static_cast<int> (snapshot.size())) == EqMasterProcessor::analyzerBufferSize);
    CHECK (rms (snapshot) == 0.0);

    const auto resetGeneration = processor.analyzerResetGeneration();
    processor.prepareToPlay (48000.0, 256);
    CHECK (processor.analyzerSamplesWritten() == 0);
    CHECK (processor.analyzerResetGeneration() == resetGeneration);
    for (int block = 0; block < 16; ++block)
        processTone (512, 8000.0f, 48000.0);
    REQUIRE (processor.copyAnalyzerSnapshot (false, snapshot.data(),
                static_cast<int> (snapshot.size())) == EqMasterProcessor::analyzerBufferSize);
    CHECK (rms (snapshot) > 0.1);
}

TEST_CASE ("EQ Master factory presets load from categories and include output gain")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    EqMasterProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);
    std::vector<mx::MxComboBox*> comboBoxes;
    collectDescendants (*editor, comboBoxes);
    const auto category = std::find_if (comboBoxes.begin(), comboBoxes.end(),
        [] (auto* combo) { return combo->getComboBox().getName() == "eq_preset_category"; });
    REQUIRE (category != comboBoxes.end());
    CHECK ((*category)->getComboBox().getNumItems() >= 10);

    const auto bassCategory = [&] ()
    {
        for (int index = 0; index < (*category)->getComboBox().getNumItems(); ++index)
            if ((*category)->getComboBox().getItemText (index) == "Bass")
                return index + 1;
        return 0;
    }();
    REQUIRE (bassCategory > 0);
    (*category)->setSelectedId (bassCategory);

    mx::MxPluginShell* shell = nullptr;
    for (int index = 0; index < editor->getNumChildComponents(); ++index)
        if (auto* candidate = dynamic_cast<mx::MxPluginShell*> (
                editor->getChildComponent (index)))
            shell = candidate;
    REQUIRE (shell != nullptr);
    REQUIRE (shell->onNextPresetRequested);
    REQUIRE (shell->onPreviousPresetRequested);
    shell->onNextPresetRequested();
    CHECK (processor.getPresetName() == "Sub Clean");
    CHECK ((*category)->getSelectedId() == bassCategory);
    shell->onNextPresetRequested();
    CHECK (processor.getPresetName() == "Sub Clean");
    CHECK ((*category)->getSelectedId() == bassCategory);
    shell->onPreviousPresetRequested();
    CHECK (processor.getPresetName() == "Bass DI Tight");
    CHECK ((*category)->getSelectedId() == bassCategory);
    shell->onPreviousPresetRequested();
    CHECK (processor.getPresetName() == "Bass DI Tight");
    CHECK ((*category)->getSelectedId() == bassCategory);

    const auto parameter = [&processor] (const juce::String& id)
        -> juce::AudioProcessorParameter*
    {
        for (auto* candidate : processor.getParameters())
            if (auto* identified =
                    dynamic_cast<juce::AudioProcessorParameterWithID*> (candidate);
                identified != nullptr && identified->paramID == id)
                return candidate;
        return nullptr;
    };
    REQUIRE (parameter ("band1_type") != nullptr);
    CHECK (parameter ("band1_type")->getText (
        parameter ("band1_type")->getValue(), 24) == "HPF");
    CHECK (parameter ("output_gain")->getText (
        parameter ("output_gain")->getValue(), 24) == "-1.0 dB");
    CHECK (processor.getPresetName() == "Bass DI Tight");

    const auto midSideCategory = [&] ()
    {
        for (int index = 0; index < (*category)->getComboBox().getNumItems(); ++index)
            if ((*category)->getComboBox().getItemText (index) == "Mid/Side")
                return index + 1;
        return 0;
    }();
    REQUIRE (midSideCategory > 0);
    (*category)->setSelectedId (midSideCategory);
    CHECK (processor.getPresetName() == "Mid Pocket for Vocal");
}

TEST_CASE ("EQ Master output gain is processed, bypassed, and A/B-captured")
{
    EqMasterProcessor processor;
    auto* outputGain = processor.getParameters()[EqMasterProcessor::bandCount * 6 + 2];
    auto* bypass = processor.getParameters()[EqMasterProcessor::bandCount * 6 + 1];
    outputGain->setValue (outputGain->getValueForText ("6 dB"));
    processor.prepareToPlay (48000.0, 64);
    juce::AudioBuffer<float> buffer (2, 64);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 0.1f);
        buffer.setSample (1, sample, 0.1f);
    }
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    CHECK (std::abs (buffer.getSample (0, 32)
                     - 0.1f * juce::Decibels::decibelsToGain (6.0f)) < 0.0001f);

    processor.selectABState (1);
    outputGain->setValue (outputGain->getValueForText ("0 dB"));
    processor.selectABState (0);
    CHECK (std::abs (outputGain->getValue() - 0.625f) < 0.0001f);

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    EqMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (std::abs (restored.getParameters()[EqMasterProcessor::bandCount * 6 + 2]->getValue()
                     - 0.625f) < 0.0001f);

    bypass->setValue (1.0f);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 0.1f);
        buffer.setSample (1, sample, 0.1f);
    }
    processor.processBlock (buffer, midi);
    CHECK (std::abs (buffer.getSample (0, 32) - 0.1f) < 0.0001f);
}

TEST_CASE ("Native effects can be duplicated with their saved state")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    const int sourceId = engine.addNativeEffect (1, AudioEngine::compMasterPluginIdentifier);
    REQUIRE (sourceId > 0);

    const auto sourceStates = engine.getPluginStates ({ 1 });
    REQUIRE (sourceStates.size() == 1);
    const int copyId = engine.addNativeEffect (
        1, AudioEngine::compMasterPluginIdentifier, -1, true);
    REQUIRE (copyId > 0);
    REQUIRE (copyId != sourceId);
    REQUIRE (engine.restorePluginState (1, copyId, sourceStates.front().state));

    const auto devices = engine.devices (1);
    REQUIRE (devices.size() == 2);
    REQUIRE (devices[0].id == sourceId);
    REQUIRE (devices[1].id == copyId);
    REQUIRE (devices[0].automatableParameters.size()
             == devices[1].automatableParameters.size());
    for (std::size_t i = 0; i < devices[0].automatableParameters.size(); ++i)
        REQUIRE (devices[0].automatableParameters[i].value
                 == devices[1].automatableParameters[i].value);
}

TEST_CASE ("EQ Master supports filter slopes and global Mid/Side processing")
{
    EqMasterProcessor lowPass;
    const auto setParameter = [] (juce::AudioProcessor& processor, const juce::String& id,
                                  const juce::String& text)
    {
        for (auto* parameter : processor.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                parameter->setValue (parameter->getValueForText (text));
    };

    setParameter (lowPass, "band1_enabled", "On");
    setParameter (lowPass, "band1_type", "LPF");
    setParameter (lowPass, "band1_slope", "48 dB/oct");
    setParameter (lowPass, "band1_frequency", "1000 Hz");
    lowPass.prepareToPlay (48000.0, 4096);
    juce::AudioBuffer<float> highTone (2, 4096);
    for (int sample = 0; sample < highTone.getNumSamples(); ++sample)
    {
        const float value = 0.5f * std::sin (juce::MathConstants<float>::twoPi
                                             * 8000.0f * static_cast<float> (sample) / 48000.0f);
        highTone.setSample (0, sample, value);
        highTone.setSample (1, sample, value);
    }
    juce::MidiBuffer midi;
    lowPass.processBlock (highTone, midi);
    double filteredRms = 0.0;
    for (int sample = 2048; sample < highTone.getNumSamples(); ++sample)
        filteredRms += std::pow (highTone.getSample (0, sample), 2.0);
    filteredRms = std::sqrt (filteredRms / 2048.0);
    REQUIRE (filteredRms < 0.01);

    EqMasterProcessor sideEq;
    setParameter (sideEq, "band1_enabled", "On");
    setParameter (sideEq, "band1_frequency", "1000 Hz");
    setParameter (sideEq, "band1_gain", "18 dB");
    setParameter (sideEq, "mode", "Side");
    sideEq.prepareToPlay (48000.0, 4096);
    juce::AudioBuffer<float> sideTone (2, 4096);
    for (int sample = 0; sample < sideTone.getNumSamples(); ++sample)
    {
        const float value = 0.1f * std::sin (juce::MathConstants<float>::twoPi
                                              * 1000.0f * static_cast<float> (sample) / 48000.0f);
        sideTone.setSample (0, sample, value);
        sideTone.setSample (1, sample, -value);
    }
    sideEq.processBlock (sideTone, midi);
    double sideRms = 0.0;
    for (int sample = 2048; sample < sideTone.getNumSamples(); ++sample)
        sideRms += std::pow (sideTone.getSample (0, sample), 2.0);
    sideRms = std::sqrt (sideRms / 2048.0);
    REQUIRE (sideRms > 0.4);
    REQUIRE (std::abs (sideTone.getSample (0, 4095) + sideTone.getSample (1, 4095)) < 0.001f);
}

TEST_CASE ("EQ Master low and high shelves apply the selected gain")
{
    const auto measuredGain = [] (const juce::String& filter, float toneFrequency,
                                  float cornerFrequency)
    {
        EqMasterProcessor processor;
        const auto setText = [&processor] (const juce::String& id, const juce::String& text)
        {
            for (auto* parameter : processor.getParameters())
                if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                    identified != nullptr && identified->paramID == id)
                    parameter->setValue (parameter->getValueForText (text));
        };
        setText ("band1_enabled", "On");
        setText ("band1_type", filter);
        setText ("band1_frequency", juce::String (cornerFrequency, 0) + " Hz");
        setText ("band1_gain", "18 dB");
        processor.prepareToPlay (48000.0, 8192);
        juce::AudioBuffer<float> signal (2, 8192);
        for (int sample = 0; sample < signal.getNumSamples(); ++sample)
        {
            const float value = 0.1f * std::sin (juce::MathConstants<float>::twoPi
                * toneFrequency * static_cast<float> (sample) / 48000.0f);
            signal.setSample (0, sample, value);
            signal.setSample (1, sample, value);
        }
        juce::MidiBuffer midi;
        processor.processBlock (signal, midi);
        double energy = 0.0;
        for (int sample = 4096; sample < signal.getNumSamples(); ++sample)
            energy += std::pow (signal.getSample (0, sample), 2.0);
        return std::sqrt (energy / 4096.0) / (0.1 / std::sqrt (2.0));
    };

    REQUIRE (measuredGain ("Low Shelf", 100.0f, 1000.0f) > 2.0);
    REQUIRE (measuredGain ("High Shelf", 10000.0f, 1000.0f) > 2.0);
}

TEST_CASE ("Preview notes ignore tracks without a MIDI source")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.addTrack (2, roll::TrackType::Group);

    engine.previewNote (1, 60, true);
    engine.previewNote (2, 60, true);
    engine.previewNote (999, 60, true);
}

TEST_CASE ("Volume Master applies stereo width, shared phase inversion, and pan modulation")
{
    UtilityProcessor processor;
    processor.prepareToPlay (44100.0, 8);
    const auto setParameter = [&processor] (const juce::String& id, float value)
    {
        for (auto* parameter : processor.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                parameter->setValue (value);
    };

    juce::AudioBuffer<float> buffer (2, 8);
    juce::MidiBuffer midi;
    buffer.setSample (0, 0, 1.0f);
    buffer.setSample (1, 0, -1.0f);
    processor.processBlock (buffer, midi);
    REQUIRE (std::abs (buffer.getSample (0, 0) - 1.0f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) + 1.0f) < 0.0001f);

    setParameter ("invert_phase", 1.0f);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    buffer.setSample (1, 0, -1.0f);
    processor.processBlock (buffer, midi);
    REQUIRE (std::abs (buffer.getSample (0, 0) + 1.0f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - 1.0f) < 0.0001f);

    setParameter ("invert_phase", 0.0f);
    setParameter ("pan_amount", 1.0f);
    setParameter ("balance", 1.0f);
    setParameter ("pan_phase", 0.25f);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    buffer.setSample (1, 0, 1.0f);
    processor.processBlock (buffer, midi);
    REQUIRE (std::abs (buffer.getSample (0, 0)) < 0.0001f);
    REQUIRE (buffer.getSample (1, 0) > 1.4f);

    setParameter ("pan_amount", 0.0f);
    setParameter ("balance", 0.5f);
    setParameter ("gain", 0.0f);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    buffer.setSample (1, 0, 1.0f);
    processor.processBlock (buffer, midi);
    REQUIRE (std::abs (buffer.getSample (0, 0) - 0.001f) < 0.00001f);
    REQUIRE (std::abs (buffer.getSample (1, 0) - 0.001f) < 0.00001f);

    processor.prepareToPlay (4.0, 4);
    setParameter ("gain", 5.0f / 7.0f);
    setParameter ("pan_amount", 1.0f);
    setParameter ("pan_phase", 0.0f);
    setParameter ("pan_shape", 0.0f);
    setParameter ("balance", 0.5f);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 1.0f);
        buffer.setSample (1, sample, 1.0f);
    }
    processor.processBlock (buffer, midi);
    REQUIRE (std::abs (buffer.getSample (0, 1) - 1.0f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 1) - 1.0f) < 0.0001f);

    processor.prepareToPlay (4.0, 4);
    setParameter ("pan_phase", 0.5f);
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        buffer.setSample (0, sample, 1.0f);
        buffer.setSample (1, sample, 1.0f);
    }
    processor.processBlock (buffer, midi);
    REQUIRE (std::abs (buffer.getSample (0, 1) - 1.0f) < 0.0001f);
    REQUIRE (std::abs (buffer.getSample (1, 1)) < 0.0001f);
}

TEST_CASE ("Drum Master exposes stable automatable parameters for every pad")
{
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    REQUIRE (processor.getName() == "Drum Master");
    REQUIRE (processor.getParameters().size()
             == DrumRackProcessor::numPads * DrumRackProcessor::automatablePadParameterCount);

    juce::AudioProcessorParameter* volume = nullptr;
    for (auto* parameter : processor.getParameters())
        if (parameter != nullptr && parameter->getName (64) == "Pad 1 Volume")
            volume = parameter;
    REQUIRE (volume != nullptr);
    REQUIRE (volume->isAutomatable());
    const auto* identifiedVolume = dynamic_cast<const juce::AudioProcessorParameterWithID*> (volume);
    REQUIRE (identifiedVolume != nullptr);
    REQUIRE (identifiedVolume->paramID == "pad_1_volume");
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    volume->setValue (0.5f);
    processor.prepareToPlay (44100.0, 128);

    juce::AudioBuffer<float> output (2, 128);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, DrumRackProcessor::firstMidiNote, 1.0f), 0);
    processor.processBlock (output, midi);
    REQUIRE (output.getSample (0, 0) > 0.9f);

    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Midi);
    REQUIRE (engine.addDrumRack (1) > 0);
    const auto devices = engine.devices (1);
    REQUIRE (devices.size() == 1);
    REQUIRE (std::any_of (devices.front().automatableParameters.begin(),
                          devices.front().automatableParameters.end(),
        [] (const auto& parameter)
        {
            return parameter.id == "pad_1_volume" && parameter.name == "Pad 1 Volume";
        }));
}

TEST_CASE ("Drum Master migration preserves parameter IDs and serialized state")
{
        TemporarySampleFile sample;
        DrumRackProcessor original;
        juce::String error;
        REQUIRE (original.loadPadFromFile (0, sample.file, error));

        auto settings = original.padSettings (0);
        settings.gain = 2.25f;
        settings.pitchSemitones = -7;
        settings.startSample = 10;
        settings.endSample = 100;
        settings.reverse = true;
        settings.loop = true;
        settings.mode = DrumRackProcessor::PlaybackMode::Classic;
        original.setPadSettings (0, settings);

        juce::MemoryBlock originalState;
        original.getStateInformation (originalState);
        DrumRackProcessor restored;
        restored.setStateInformation (originalState.getData(),
                                      static_cast<int> (originalState.getSize()));
        REQUIRE (restored.stateRestoreSucceeded());

        juce::MemoryBlock roundTripState;
        restored.getStateInformation (roundTripState);
        CHECK (juce::String::fromUTF8 (static_cast<const char*> (originalState.getData()),
                                       static_cast<int> (originalState.getSize()))
               == juce::String::fromUTF8 (static_cast<const char*> (roundTripState.getData()),
                                          static_cast<int> (roundTripState.getSize())));

        std::vector<juce::String> actualIds;
        for (auto* parameter : restored.getParameters())
        {
            const auto* identified = dynamic_cast<const juce::AudioProcessorParameterWithID*> (
                parameter);
            REQUIRE (identified != nullptr);
            actualIds.push_back (identified->paramID);
        }

        std::vector<juce::String> expectedIds;
        constexpr std::array<const char*, DrumRackProcessor::automatablePadParameterCount> suffixes {{
            "volume", "transpose", "start", "end", "reverse", "loop", "classic"
        }};
        for (int pad = 1; pad <= DrumRackProcessor::numPads; ++pad)
            for (const auto* suffix : suffixes)
                expectedIds.push_back ("pad_" + juce::String (pad) + "_" + suffix);
        std::sort (actualIds.begin(), actualIds.end());
        std::sort (expectedIds.begin(), expectedIds.end());
        CHECK (actualIds == expectedIds);
}

TEST_CASE ("Drum Master keeps Loop disabled in One-Shot without clearing its state")
{
        juce::ScopedJuceInitialiser_GUI juceInitialiser;
        DrumRackProcessor processor;
        auto settings = processor.padSettings (0);
        settings.loop = true;
        settings.mode = DrumRackProcessor::PlaybackMode::Classic;
        processor.setPadSettings (0, settings);
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        REQUIRE (editor != nullptr);

        auto* loop = findDescendant<mx::MxToggle> (*editor, [] (const auto& toggle)
        {
            return toggle.getName() == "loop";
        });
        auto* mode = findDescendant<mx::MxComboBox> (*editor, [] (const auto& combo)
        {
            return combo.getName() == "playback_mode";
        });
        REQUIRE (loop != nullptr);
        REQUIRE (mode != nullptr);
        CHECK (loop->isEnabled());
        CHECK (loop->getToggleState());

        loop->setToggleState (false, juce::sendNotificationSync);
        CHECK_FALSE (processor.padSettings (0).loop);
        loop->setToggleState (true, juce::sendNotificationSync);
        CHECK (processor.padSettings (0).loop);

        mode->setSelectedId (1, juce::sendNotificationSync);
        CHECK_FALSE (loop->isEnabled());
        CHECK (loop->getToggleState());
        CHECK (processor.padSettings (0).loop);
        CHECK (processor.padSettings (0).mode == DrumRackProcessor::PlaybackMode::OneShot);
}

TEST_CASE ("Drum Master clear, undo, and redo preserve loaded and empty pad states")
{
        TemporarySampleFile sample;
        DrumRackProcessor processor;
        processor.clearPads();
        CHECK_FALSE (processor.canUndo());
        CHECK_FALSE (processor.canRedo());

        juce::String error;
        REQUIRE (processor.loadPadFromFile (0, sample.file, error));
        CHECK (processor.padSampleLength (0) > 0);
        CHECK (processor.undo());
        CHECK (processor.padSampleLength (0) == 0);
        CHECK (processor.redo());
        CHECK (processor.padSampleLength (0) > 0);

        processor.clearPads();
        CHECK (processor.padSampleLength (0) == 0);
        CHECK (processor.undo());
        CHECK (processor.padSampleLength (0) > 0);
        CHECK (processor.redo());
        CHECK (processor.padSampleLength (0) == 0);
}

TEST_CASE ("Drum Rack triggers loaded samples from its MIDI pad notes")
{
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    processor.prepareToPlay (44100.0, 128);

    juce::AudioBuffer<float> output (2, 128);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, DrumRackProcessor::firstMidiNote, 1.0f), 5);
    processor.processBlock (output, midi);

    REQUIRE (processor.consumeTriggeredPads() == 1u);
    REQUIRE (std::abs (output.getSample (0, 4)) < 0.0001f);
    REQUIRE (output.getSample (0, 5) > 0.4f);
    REQUIRE (output.getSample (1, 5) > 0.4f);
    REQUIRE (midi.isEmpty());
    REQUIRE (processor.padName (0).contains ("maxxx_tudio_drum_rack_sample"));
}

TEST_CASE ("Drum Rack editor initializes its pad controls before resizing")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    DrumRackProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    REQUIRE (editor != nullptr);
    REQUIRE (DrumRackProcessor::visiblePadCount == 14);
    REQUIRE (editor->getWidth() == 640);
    REQUIRE (editor->getHeight() == 360);
    std::vector<juce::TextButton*> pads;
    collectDescendants (*editor, pads);
    pads.erase (std::remove_if (pads.begin(), pads.end(), [] (const auto* button)
    {
        return ! button->getName().startsWith ("Drum pad ");
    }), pads.end());
    REQUIRE (pads.size() == DrumRackProcessor::visiblePadCount);
    for (const auto* pad : pads)
    {
        CHECK (pad->getWidth() == pads.front()->getWidth());
        CHECK (pad->getHeight() == pads.front()->getHeight());
    }
    CHECK_FALSE (hasEditableKnobEntry (*editor));
}

TEST_CASE ("Drum Master knob double-click restores each pad default")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);

    std::vector<juce::Slider*> foundKnobs;
    collectDescendants (*editor, foundKnobs);
    std::array<juce::Slider*, 4> knobs {};
    int knobCount = 0;
    for (auto* slider : foundKnobs)
        if (slider->getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag)
        {
            REQUIRE (knobCount < static_cast<int> (knobs.size()));
            knobs[static_cast<std::size_t> (knobCount++)] = slider;
        }
    REQUIRE (knobCount == static_cast<int> (knobs.size()));
    REQUIRE (knobs[0]->isDoubleClickReturnEnabled());
    REQUIRE (knobs[1]->isDoubleClickReturnEnabled());
    REQUIRE (knobs[2]->isDoubleClickReturnEnabled());
    REQUIRE (knobs[3]->isDoubleClickReturnEnabled());

    knobs[0]->setValue (2.0, juce::sendNotificationSync);
    knobs[1]->setValue (12.0, juce::sendNotificationSync);
    knobs[2]->setValue (200.0, juce::sendNotificationSync);
    knobs[3]->setValue (800.0, juce::sendNotificationSync);
    const auto now = juce::Time::getCurrentTime();
    for (auto* slider : knobs)
    {
        const auto point = slider->getLocalBounds().getCentre().toFloat();
        const juce::MouseEvent doubleClick (
            juce::Desktop::getInstance().getMainMouseSource(), point,
            juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
            slider, slider, now, point, now, 2, false);
        slider->mouseDoubleClick (doubleClick);
        CHECK (slider->getValue() == slider->getDoubleClickReturnValue());
    }

    const auto settings = processor.padSettings (0);
    CHECK (settings.gain == 1.0f);
    CHECK (settings.pitchSemitones == 0);
    CHECK (settings.startSample == 0);
    CHECK (settings.endSample == processor.padSampleLength (0));
}

TEST_CASE ("Drum Rack effects process only their assigned pad")
{
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    REQUIRE (processor.loadPadFromFile (1, sample.file, error));

    juce::PluginDescription description;
    description.name = "Test Pad Gain";
    description.fileOrIdentifier = "Test Pad Gain";
    REQUIRE (processor.addPadEffect (0, description,
                                     std::make_unique<TestPadGainEffect> (0.25f), error));
    REQUIRE (processor.padEffects (0).size() == 1);
    REQUIRE (processor.padEffects (1).empty());
    processor.prepareToPlay (44100.0, 128);

    juce::AudioBuffer<float> output (2, 128);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, DrumRackProcessor::firstMidiNote, 1.0f), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, DrumRackProcessor::firstMidiNote + 1, 1.0f), 0);
    processor.processBlock (output, midi);

    REQUIRE (output.getSample (0, 0) == 0.625f);
    REQUIRE (output.getSample (1, 0) == 0.625f);

    auto state = juce::XmlDocument::parse (processor.stateXml());
    REQUIRE (state != nullptr);
    auto* padState = state->getChildByName ("Pad");
    REQUIRE (padState != nullptr);
    REQUIRE (padState->getNumChildElements() == 1);

    REQUIRE (processor.setPadEffectBypassed (0, 0, true));
    REQUIRE (processor.padEffects (0).front().bypassed);
    midi.clear();
    for (int block = 0; block < 7; ++block)
        processor.processBlock (output, midi);
    midi.addEvent (juce::MidiMessage::noteOn (1, DrumRackProcessor::firstMidiNote, 1.0f), 0);
    processor.processBlock (output, midi);
    REQUIRE (output.getSample (0, 0) == 0.5f);
    REQUIRE (output.getSample (1, 0) == 0.5f);
    REQUIRE (processor.removePadEffect (0, 0));
    REQUIRE (processor.padEffects (0).empty());
}

TEST_CASE ("Drum Rack accepts and restores native MaXXXtudio effects per pad")
{
    DrumRackProcessor processor;
    auto effect = createNativeAudioEffectProcessor (AudioEngine::eqMasterPluginIdentifier);
    REQUIRE (effect != nullptr);
    REQUIRE (effect->getParameters().size() > 0);
    effect->getParameters()[0]->setValue (0.25f);
    const auto expectedParameterValue = effect->getParameters()[0]->getValue();
    const auto description = createNativeAudioEffectDescription (
        AudioEngine::eqMasterPluginIdentifier, *effect);
    juce::String error;
    REQUIRE (processor.addPadEffect (0, description, std::move (effect), error));
    REQUIRE (processor.padEffects (0).size() == 1);
    CHECK (processor.padEffects (0).front().name == "EQ Master");
    CHECK (processor.padEffects (1).empty());

    auto state = juce::XmlDocument::parse (processor.stateXml());
    REQUIRE (state != nullptr);
    DrumRackProcessor restored;
    REQUIRE (restored.restoreStateXml (*state));
    REQUIRE (restored.padEffects (0).size() == 1);
    CHECK (restored.padEffects (0).front().name == "EQ Master");
    CHECK (restored.padEffects (1).empty());
    auto restoredEffect = restored.padEffectProcessor (0, 0);
    auto* restoredEq = dynamic_cast<EqMasterProcessor*> (restoredEffect.get());
    REQUIRE (restoredEq != nullptr);
    CHECK (restoredEq->getParameters()[0]->getValue() == expectedParameterValue);
}

TEST_CASE ("AudioEngine adds a native effect to the requested Drum Master pad")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Midi);
    const auto rackDeviceId = engine.addDrumRack (1);
    REQUIRE (rackDeviceId > 0);

    bool completed = false;
    juce::String error;
    engine.addNativePadEffect (1, rackDeviceId, 0, AudioEngine::eqMasterPluginIdentifier,
                               [&] (const juce::String& result)
                               {
                                   error = result;
                                   completed = true;
                               });

    auto* messageManager = juce::MessageManager::getInstance();
    const auto startTime = juce::Time::getMillisecondCounter();
    while (! completed
           && juce::Time::getMillisecondCounter() - startTime < 5000)
        messageManager->runDispatchLoopUntil (10);
    REQUIRE (completed);
    CHECK (error.isEmpty());

    auto editor = engine.createDeviceEditor (1, rackDeviceId);
    REQUIRE (editor != nullptr);
    auto* effects = findDescendant<mx::MxComboBox> (*editor, [] (const auto& combo)
    {
        return combo.getName() == "pad_effects";
    });
    REQUIRE (effects != nullptr);
    REQUIRE (effects->getComboBox().getNumItems() == 1);
    CHECK (effects->getComboBox().getItemText (0).contains ("EQ Master"));
}

TEST_CASE ("Drum Rack pad effects can be reordered without removing them")
{
    DrumRackProcessor processor;
    juce::String error;
    juce::PluginDescription firstDescription;
    firstDescription.name = "First effect";
    firstDescription.fileOrIdentifier = "First effect";
    juce::PluginDescription secondDescription;
    secondDescription.name = "Second effect";
    secondDescription.fileOrIdentifier = "Second effect";

    REQUIRE (processor.addPadEffect (0, firstDescription,
                                     std::make_unique<TestPadGainEffect> (0.25f), error));
    REQUIRE (processor.addPadEffect (0, secondDescription,
                                     std::make_unique<TestPadGainEffect> (0.5f), error));
    REQUIRE_FALSE (processor.movePadEffect (0, 0, -1));
    REQUIRE (processor.movePadEffect (0, 1, -1));
    const auto effects = processor.padEffects (0);
    REQUIRE (effects.size() == 2);
    REQUIRE (effects[0].name == "Second effect");
    REQUIRE (effects[1].name == "First effect");
    REQUIRE_FALSE (processor.movePadEffect (0, 2, -1));
}

TEST_CASE ("Drum Rack effects with a stereo sidechain process on their pad")
{
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));

    juce::PluginDescription description;
    description.name = "Test Pad Sidechain";
    description.fileOrIdentifier = "Test Pad Sidechain";
    REQUIRE (processor.addPadEffect (0, description,
                                     std::make_unique<TestPadSidechainEffect>(), error));
    processor.prepareToPlay (44100.0, 128);

    juce::AudioBuffer<float> output (2, 128);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, DrumRackProcessor::firstMidiNote, 1.0f), 0);
    processor.processBlock (output, midi);
    REQUIRE (output.getSample (0, 0) == 0.25f);
    REQUIRE (output.getSample (1, 0) == 0.25f);
}

TEST_CASE ("Drum Rack pads accept samples dragged from the audio browser")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* target = dynamic_cast<juce::DragAndDropTarget*> (editor.get());
    REQUIRE (target != nullptr);

    juce::DragAndDropTarget::SourceDetails details (
        "audio:" + sample.file.getFullPathName(), nullptr, { 30, 80 });
    REQUIRE (target->isInterestedInDragSource (details));
    target->itemDropped (details);

    REQUIRE (processor.padName (0) == sample.file.getFileName());

    auto* rackEditor = dynamic_cast<DrumRackEditor*> (editor.get());
    REQUIRE (rackEditor != nullptr);
    int requestedPad = -1;
    juce::String requestedPlugin;
    rackEditor->onPadEffectRequested = [&] (int pad, const juce::String& identifier)
    {
        requestedPad = pad;
        requestedPlugin = identifier;
    };
    juce::DragAndDropTarget::SourceDetails effectDetails ("plugin:test.effect", nullptr, { 300, 200 });
    REQUIRE (target->isInterestedInDragSource (effectDetails));
    target->itemDropped (effectDetails);
    REQUIRE (requestedPad == 0);
    REQUIRE (requestedPlugin == "test.effect");
}

TEST_CASE ("Drum Rack pads accept samples dropped from the file system")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* target = dynamic_cast<juce::FileDragAndDropTarget*> (editor.get());
    REQUIRE (target != nullptr);

    juce::StringArray files { sample.file.getFullPathName() };
    REQUIRE (target->isInterestedInFileDrag (files));
    target->filesDropped (files, 300, 200);

    REQUIRE (processor.padName (0) == sample.file.getFileName());
}

TEST_CASE ("Drum Rack pad targets accept browser drops, pad swaps, and plugin drops")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);

    const auto findPad = [&] (const juce::String& key)
    {
        return findDescendant<juce::TextButton> (*editor, [&] (const auto& button)
        {
            return button.getName() == "Drum pad " + key;
        });
    };

    auto* padA = findPad ("A");
    auto* padW = findPad ("W");
    REQUIRE (padA != nullptr);
    REQUIRE (padW != nullptr);

    auto* fileTarget = dynamic_cast<juce::FileDragAndDropTarget*> (padA);
    REQUIRE (fileTarget != nullptr);
    juce::StringArray files { sample.file.getFullPathName() };
    REQUIRE (fileTarget->isInterestedInFileDrag (files));
    fileTarget->filesDropped (files, 0, 0);
    REQUIRE (processor.padName (0) == sample.file.getFileName());

    auto* padTarget = dynamic_cast<juce::DragAndDropTarget*> (padA);
    auto* otherPadTarget = dynamic_cast<juce::DragAndDropTarget*> (padW);
    REQUIRE (padTarget != nullptr);
    REQUIRE (otherPadTarget != nullptr);
    const juce::DragAndDropTarget::SourceDetails browserSample (
        "audio:" + sample.file.getFullPathName(), nullptr, {});
    REQUIRE (padTarget->isInterestedInDragSource (browserSample));
    padTarget->itemDropped (browserSample);

    const juce::DragAndDropTarget::SourceDetails padDrag ("pad:0", nullptr, {});
    REQUIRE (otherPadTarget->isInterestedInDragSource (padDrag));
    otherPadTarget->itemDropped (padDrag);
    CHECK (processor.padSampleLength (0) == 0);
    CHECK (processor.padSampleLength (1) > 0);
    REQUIRE (processor.undo());
    CHECK (processor.padSampleLength (0) > 0);
    CHECK (processor.padSampleLength (1) == 0);

    auto* rackEditor = dynamic_cast<DrumRackEditor*> (editor.get());
    REQUIRE (rackEditor != nullptr);
    int requestedPad = -1;
    rackEditor->onPadEffectRequested = [&] (int pad, const juce::String&)
    {
        requestedPad = pad;
    };
    const juce::DragAndDropTarget::SourceDetails pluginDrag ("plugin:test.effect", nullptr, {});
    REQUIRE (otherPadTarget->isInterestedInDragSource (pluginDrag));
    otherPadTarget->itemDropped (pluginDrag);
    CHECK (requestedPad == 1);
}

TEST_CASE ("Drum Rack maps the computer keyboard's fourteen requested notes")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    constexpr std::array<std::pair<int, int>, DrumRackProcessor::visiblePadCount> expectedMap {{
        { 'A', 0 }, { 'W', 1 }, { 'S', 2 }, { 'E', 3 }, { 'D', 4 },
        { 'F', 5 }, { 'T', 6 }, { 'G', 7 }, { 'Y', 8 }, { 'H', 9 },
        { 'U', 10 }, { 'K', 12 }, { 'O', 13 }, { 'L', 14 }
    }};
    REQUIRE (DrumRackProcessor::numPads == 15);
    REQUIRE (DrumRackProcessor::computerMidiKeyboardMap.size() == 14);
    REQUIRE (DrumRackProcessor::computerMidiKeyboardMap == expectedMap);
    REQUIRE (processor.loadPadFromFile (14, sample.file, error));
    processor.prepareToPlay (44100.0, 128);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);

    juce::AudioBuffer<float> output (2, 128);
    juce::MidiBuffer midi;
    REQUIRE (editor->keyPressed (juce::KeyPress ('L')));
    processor.processBlock (output, midi);

    REQUIRE (output.getSample (0, 0) > 0.4f);
    REQUIRE (processor.consumeTriggeredPads() == (std::uint32_t { 1 } << 14));
    REQUIRE (processor.padName (14).contains ("maxxx_tudio_drum_rack_sample"));
}

TEST_CASE ("Drum Rack has no sample prompt above its pads")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    DrumRackProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);

    auto* prompt = findDescendant<mx::MxValueField> (*editor, [] (const auto& field)
    {
        return field.getName() == "drum_sample_prompt";
    });
    auto* padE = findDescendant<juce::TextButton> (*editor, [] (const auto& button)
    {
        return button.getName() == "Drum pad E";
    });
    CHECK (prompt == nullptr);
    REQUIRE (padE != nullptr);
}

TEST_CASE ("Drum Rack pad clicks trigger samples without a selected-pad title")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    processor.prepareToPlay (44100.0, 128);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);

    auto* padA = findDescendant<juce::TextButton> (*editor, [] (const auto& button)
    {
        return button.getName() == "Drum pad A";
    });
    REQUIRE (padA != nullptr);
    REQUIRE (padA->onClick != nullptr);
    padA->onClick();

    CHECK (findDescendant<juce::Label> (*editor, [] (const auto& label)
    {
        return label.getText().startsWith ("Selected pad:");
    }) == nullptr);

    juce::AudioBuffer<float> output (2, 128);
    juce::MidiBuffer midi;
    processor.processBlock (output, midi);
    REQUIRE (output.getSample (0, 0) > 0.4f);
    REQUIRE (processor.consumeTriggeredPads() == 1u);
}

TEST_CASE ("Drum Rack applies per-pad gain and sample trim")
{
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    auto settings = processor.padSettings (0);
    settings.gain = 0.5f;
    settings.startSample = 4;
    settings.endSample = 8;
    processor.setPadSettings (0, settings);
    processor.prepareToPlay (44100.0, 128);

    juce::AudioBuffer<float> output (2, 128);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, DrumRackProcessor::firstMidiNote, 1.0f), 0);
    processor.processBlock (output, midi);

    REQUIRE (output.getSample (0, 0) == 0.25f);
    REQUIRE (output.getSample (0, 3) == 0.25f);
    REQUIRE (std::abs (output.getSample (0, 4)) < 0.0001f);
}

TEST_CASE ("Drum Rack persists per-pad sample playback settings")
{
    TemporarySampleFile sample;
    DrumRackProcessor source;
    juce::String error;
    REQUIRE (source.loadPadFromFile (0, sample.file, error));

    auto settings = source.padSettings (0);
    settings.gain = 0.5f;
    settings.pitchSemitones = -7;
    settings.startSample = 16;
    settings.endSample = 512;
    settings.reverse = true;
    settings.loop = true;
    settings.mode = DrumRackProcessor::PlaybackMode::Classic;
    source.setPadSettings (0, settings);

    const auto xml = juce::XmlDocument::parse (source.stateXml());
    REQUIRE (xml != nullptr);
    DrumRackProcessor restored;
    REQUIRE (restored.restoreStateXml (*xml));
    const auto restoredSettings = restored.padSettings (0);
    REQUIRE (std::abs (restoredSettings.gain - 0.5f) < 0.0001f);
    REQUIRE (restoredSettings.pitchSemitones == -7);
    REQUIRE (restoredSettings.startSample == 16);
    REQUIRE (restoredSettings.endSample == 512);
    REQUIRE (restoredSettings.reverse);
    REQUIRE (restoredSettings.loop);
    REQUIRE (restoredSettings.mode == DrumRackProcessor::PlaybackMode::Classic);
}

TEST_CASE ("Drum Rack undo restores cleared pads and the full rack")
{
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    REQUIRE (processor.loadPadFromFile (1, sample.file, error));

    processor.clearPad (0);
    REQUIRE (processor.padSampleLength (0) == 0);
    REQUIRE (processor.undo());
    REQUIRE (processor.padSampleLength (0) == 1024);
    REQUIRE (processor.padSampleLength (1) == 1024);

    processor.clearPads();
    REQUIRE (processor.padSampleLength (0) == 0);
    REQUIRE (processor.padSampleLength (1) == 0);
    REQUIRE (processor.undo());
    REQUIRE (processor.padSampleLength (0) == 1024);
    REQUIRE (processor.padSampleLength (1) == 1024);
    REQUIRE (processor.redo());
    REQUIRE (processor.padSampleLength (0) == 0);
    REQUIRE (processor.padSampleLength (1) == 0);
}

TEST_CASE ("Drum Rack Delete key clears only the selected pad and can be undone")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    REQUIRE (processor.loadPadFromFile (1, sample.file, error));
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    REQUIRE (editor != nullptr);

    REQUIRE (editor->keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
    REQUIRE (processor.padSampleLength (0) == 0);
    REQUIRE (processor.padSampleLength (1) == 1024);
    REQUIRE (editor->keyPressed (juce::KeyPress (
        'Z', juce::ModifierKeys::ctrlModifier, 'Z')));
    REQUIRE (processor.padSampleLength (0) == 1024);
}

TEST_CASE ("Drum Rack migrates legacy sixteen-pad state to its MIDI note bank")
{
    TemporarySampleFile sample;
    juce::XmlElement legacy ("DrumRack");
    legacy.setAttribute ("version", 2);
    auto* pad = legacy.createNewChildElement ("Pad");
    pad->setAttribute ("index", 0);
    pad->setAttribute ("file", sample.file.getFullPathName());
    pad->setAttribute ("startSample", 0);
    pad->setAttribute ("endSample", 1023);
    pad->setAttribute ("loop", true);

    DrumRackProcessor processor;
    REQUIRE (processor.restoreStateXml (legacy));
    REQUIRE (processor.padSampleLength (0) == 1024);
    REQUIRE (processor.padName (0).contains ("maxxx_tudio_drum_rack_sample"));
    REQUIRE (processor.padName (1).contains ("Empty"));
    REQUIRE (processor.padSettings (0).endSample == 1024);
    REQUIRE (processor.padSettings (0).mode == DrumRackProcessor::PlaybackMode::Classic);
}

TEST_CASE ("Drum Rack maps the previous default MIDI bank into its keyboard slots")
{
    TemporarySampleFile sample;
    juce::XmlElement legacy ("DrumRack");
    legacy.setAttribute ("version", 3);
    auto* pad = legacy.createNewChildElement ("Pad");
    pad->setAttribute ("index", 36);
    pad->setAttribute ("file", sample.file.getFullPathName());
    pad->setAttribute ("endSample", 1024);

    DrumRackProcessor processor;
    REQUIRE (processor.restoreStateXml (legacy));
    REQUIRE (processor.padSampleLength (0) == 1024);
    REQUIRE (processor.padName (0).contains ("maxxx_tudio_drum_rack_sample"));
}

TEST_CASE ("Classic Drum Rack pads stop looping after MIDI note-off")
{
    TemporarySampleFile sample;
    DrumRackProcessor processor;
    juce::String error;
    REQUIRE (processor.loadPadFromFile (0, sample.file, error));
    auto settings = processor.padSettings (0);
    settings.mode = DrumRackProcessor::PlaybackMode::Classic;
    settings.loop = true;
    settings.endSample = 256;
    processor.setPadSettings (0, settings);
    processor.prepareToPlay (44100.0, 512);

    juce::AudioBuffer<float> output (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, DrumRackProcessor::firstMidiNote, 1.0f), 0);
    processor.processBlock (output, midi);
    REQUIRE (output.getSample (0, 500) > 0.4f);

    midi.addEvent (juce::MidiMessage::noteOff (1, DrumRackProcessor::firstMidiNote), 0);
    processor.processBlock (output, midi);
    REQUIRE (output.getSample (0, 0) > 0.4f);
    REQUIRE (std::abs (output.getSample (0, 300)) < 0.0001f);
}

TEST_CASE ("Offline WAV export renders the master bus")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineRender (error));

    TemporaryWavFile output;
    const auto result = engine.renderMasterToWav (output.file, 1.1, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    REQUIRE (output.file.existsAsFile());

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (output.file));
    REQUIRE (reader != nullptr);
    REQUIRE (reader->numChannels == 2);
    REQUIRE (reader->bitsPerSample == 24);
    REQUIRE (reader->lengthInSamples > reader->sampleRate);

    juce::AudioBuffer<float> firstFrames (2, 1024);
    REQUIRE (reader->read (&firstFrames, 0, firstFrames.getNumSamples(), 0, true, true));
    REQUIRE (firstFrames.getMagnitude (0, firstFrames.getNumSamples()) > 0.1f);
    reader.reset();
}

TEST_CASE ("Audio engine registers only VST3")
{
    AudioEngine engine;
    bool hasVst2 = false;
    bool hasVst3 = false;

    for (int index = 0; index < engine.formats().getNumFormats(); ++index)
    {
        const auto name = engine.formats().getFormat (index)->getName();
        hasVst2 = hasVst2 || name == "VST";
        hasVst3 = hasVst3 || name == "VST3";
    }

    REQUIRE (hasVst3);
    REQUIRE_FALSE (hasVst2);
}

TEST_CASE ("Audio loop tempo analysis resists off-beat transients")
{
    constexpr double sampleRate = 44100.0;
    constexpr double durationSeconds = 15.24;
    const int sampleCount = static_cast<int> (std::lround (sampleRate * durationSeconds));
    juce::AudioBuffer<float> samples (1, sampleCount);
    samples.clear();

    const int kickPeriod = static_cast<int> (std::lround (sampleRate * 60.0 / 126.0));
    for (int start = 0; start < sampleCount; start += kickPeriod)
        for (int i = 0; i < 2500 && start + i < sampleCount; ++i)
        {
            const double seconds = static_cast<double> (i) / sampleRate;
            samples.addSample (0, start + i,
                static_cast<float> (0.8 * std::exp (-seconds * 45.0)
                    * std::sin (2.0 * juce::MathConstants<double>::pi * 60.0 * seconds)));
        }

    const int transientPeriod = static_cast<int> (std::lround (sampleRate * 60.0 / 170.0));
    for (int start = 1000; start < sampleCount; start += transientPeriod)
        for (int i = 0; i < 256 && start + i < sampleCount; ++i)
        {
            const double seconds = static_cast<double> (i) / sampleRate;
            samples.addSample (0, start + i,
                static_cast<float> (0.35 * std::exp (-seconds * 900.0)
                    * std::sin (2.0 * juce::MathConstants<double>::pi * 8000.0 * seconds)));
        }

    const double bpm = AudioEngine::estimateAudioBpm (samples, sampleRate);
    CHECK (std::abs (bpm - 126.0) < 1.0);
}

TEST_CASE ("Reference analysis is isolated from previews and produces a spectrum")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    TemporaryReferenceFile audioFile;
    AudioEngine engine;
    auto* messageManager = juce::MessageManager::getInstance();
    REQUIRE (messageManager != nullptr);

    struct AsyncResult
    {
        bool complete = false;
        juce::String error;
        std::shared_ptr<const AudioFileData> data;
    };

    const auto load = [&] (const juce::File& file, bool analyzeReference,
                           bool analyzeWaveform = false)
    {
        auto result = std::make_shared<AsyncResult>();
        const auto callback = [result] (const juce::String& error,
                                        std::shared_ptr<const AudioFileData> data)
        {
            result->error = error;
            result->data = std::move (data);
            result->complete = true;
        };
        if (analyzeReference)
            engine.analyzeAudioFileAsync (file, callback);
        else
            engine.loadAudioFileAsync (file, callback, analyzeWaveform);

        const auto startTime = juce::Time::getMillisecondCounter();
        while (! result->complete
               && juce::Time::getMillisecondCounter() - startTime < 10000)
            messageManager->runDispatchLoopUntil (10);

        if (! result->complete)
            FAIL ("Audio analysis callback timed out");
        if (result->error.isNotEmpty())
            FAIL (result->error.toStdString());
        if (result->data == nullptr)
            FAIL ("Audio analysis returned no data");
        return result->data;
    };

    const auto preview = load (audioFile.file, false);
    CHECK (preview->estimatedKey.isEmpty());
    CHECK (preview->spectrum.empty());
    CHECK (preview->waveformColumns.empty());

    const auto arrangementAudio = load (audioFile.file, false, true);
    CHECK (arrangementAudio->estimatedKey.isEmpty());
    CHECK (arrangementAudio->spectrum.empty());
    CHECK_FALSE (arrangementAudio->waveformColumns.empty());

    const auto analysis = load (audioFile.file, true);
    CHECK (analysis->estimatedKey.isNotEmpty());
    CHECK (analysis->spectrumColumns == 4096);
    CHECK (analysis->spectrumRows == 72);
    CHECK (analysis->spectrum.size() == 4096u * 72u);
    REQUIRE (analysis->waveformColumns.size() == 345u);
    CHECK (analysis->waveformColumns.front().peak > 0.45f);
    CHECK (analysis->waveformColumns.front().centroid > 400.0f);
    CHECK (analysis->waveformColumns.front().centroid < 480.0f);
    CHECK (analysis->waveformColumns.front().flatness < 0.2f);
    CHECK (analysis->waveformRms.size() == analysis->waveform.size());

    TemporaryReferenceFile bassWithHarmonics (60.0, 5000.0, 0.25);
    const auto bassAnalysis = load (bassWithHarmonics.file, true);
    REQUIRE_FALSE (bassAnalysis->waveformColumns.empty());
    CHECK (bassAnalysis->waveformColumns.front().centroid < 250.0f);
}

TEST_CASE ("Audio preview deck preserves playback position across pause and seek")
{
    AudioPreviewSource preview;
    preview.setRateAndBufferSizeDetails (44100.0, 10);
    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (1, 44100);
    for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
        source->samples->setSample (0, sample,
                                    static_cast<float> (sample) / source->samples->getNumSamples());
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;
    preview.play (source);

    juce::AudioBuffer<float> output (2, 10);
    juce::MidiBuffer midi;
    preview.processBlock (output, midi);
    CHECK (std::abs (preview.getPositionSeconds() - 10.0 / 44100.0) < 1.0e-8);

    preview.seek (0.5);
    preview.processBlock (output, midi);
    CHECK (preview.isPlaying());
    CHECK (std::abs (preview.getPositionSeconds() - (0.5 + 10.0 / 44100.0)) < 1.0e-8);
    CHECK (std::abs (output.getSample (0, 0) - 0.25f) < 0.001f);

    preview.seek (0.8);
    preview.seek (0.6);
    preview.processBlock (output, midi);
    CHECK (preview.isPlaying());
    CHECK (std::abs (preview.getPositionSeconds() - (0.6 + 10.0 / 44100.0)) < 1.0e-8);
    CHECK (std::abs (output.getSample (0, 0) - 0.3f) < 0.001f);

    preview.play (source, 0.4);
    preview.processBlock (output, midi);
    CHECK (preview.isPlaying());
    CHECK (std::abs (preview.getPositionSeconds() - (0.4 + 10.0 / 44100.0)) < 1.0e-8);
    CHECK (std::abs (output.getSample (0, 0) - 0.2f) < 0.001f);

    preview.pause();
    const double pausedPosition = preview.getPositionSeconds();
    preview.processBlock (output, midi);
    CHECK (std::abs (preview.getPositionSeconds() - pausedPosition) < 1.0e-8);
    CHECK (output.getMagnitude (0, output.getNumSamples()) == 0.0f);

    preview.seek (0.25);
    preview.processBlock (output, midi);
    CHECK (std::abs (preview.getPositionSeconds() - 0.25) < 1.0e-8);
    preview.resume();
    preview.processBlock (output, midi);
    CHECK (std::abs (preview.getPositionSeconds() - (0.25 + 10.0 / 44100.0)) < 1.0e-8);
    CHECK (output.getMagnitude (0, output.getNumSamples()) > 0.1f);

    preview.stop();
    CHECK (preview.getPositionSeconds() == 0.0);
    CHECK_FALSE (preview.isPlaying());

    preview.play (source, 0.75);
    preview.processBlock (output, midi);
    CHECK (preview.isPlaying());
    CHECK (std::abs (preview.getPositionSeconds() - (0.75 + 10.0 / 44100.0)) < 1.0e-8);
    CHECK (std::abs (output.getSample (0, 0) - 0.375f) < 0.001f);
}

TEST_CASE ("Reference Master keeps playback active after a waveform click")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    ReferenceMasterWindow window;
    auto analysis = std::make_shared<AudioFileData>();
    analysis->samples = std::make_shared<juce::AudioBuffer<float>> (1, 44100);
    for (int sample = 0; sample < analysis->samples->getNumSamples(); ++sample)
        analysis->samples->setSample (0, sample,
            static_cast<float> (sample) / analysis->samples->getNumSamples());
    analysis->sampleRate = 44100.0;
    analysis->durationSeconds = 1.0;
    analysis->waveform.resize (128, { -0.5f, 0.5f });

    AudioPreviewSource preview;
    preview.setRateAndBufferSizeDetails (44100.0, 10);
    preview.play (analysis);
    juce::AudioBuffer<float> output (2, 10);
    juce::MidiBuffer midi;
    preview.processBlock (output, midi);

    int playRequests = 0, resumeRequests = 0, seekRequests = 0;
    double requestedPosition = 0.0;
    window.onIsPlayingRequested = [&] { return preview.isPlaying(); };
    window.onPlayheadPositionRequested = [&] { return preview.getPositionSeconds(); };
    window.onSeekRequested = [&] (double seconds)
    {
        ++seekRequests;
        requestedPosition = seconds;
        preview.seek (seconds);
    };
    window.onResumeRequested = [&] { ++resumeRequests; preview.resume(); };
    window.onPlayRequested = [&] (std::shared_ptr<const AudioFileData>, double seconds)
    {
        ++playRequests;
        requestedPosition = seconds;
        preview.play (analysis, seconds);
    };
    window.setAnalysis (juce::File ("reference.wav"), analysis);

    auto* content = window.getContentComponent();
    REQUIRE (content != nullptr);
    REQUIRE (content->getNumChildComponents() > 0);
    auto* deck = content->getChildComponent (content->getNumChildComponents() - 1);
    REQUIRE (deck != nullptr);
    REQUIRE (deck->getNumChildComponents() == 2);
    REQUIRE (deck->getHeight() > 0);
    juce::Component* seekOverlay = nullptr;
    juce::Component* visualizerShield = nullptr;
    for (int i = 0; i < deck->getNumChildComponents(); ++i)
    {
        auto* child = deck->getChildComponent (i);
        if (child->getY() < deck->getHeight() / 2)
            seekOverlay = child;
        else
            visualizerShield = child;
    }

    REQUIRE (seekOverlay != nullptr);
    REQUIRE (seekOverlay->getWidth() > 0);
    REQUIRE (visualizerShield != nullptr);
    REQUIRE (visualizerShield->getHeight() > 0);

    const auto point = juce::Point<float> (seekOverlay->getWidth() * 0.6f,
                                           seekOverlay->getHeight() * 0.5f);
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent click (
        juce::Desktop::getInstance().getMainMouseSource(), point,
        juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        seekOverlay, seekOverlay, now, point, now, 1, false);
    seekOverlay->mouseDown (click);
    seekOverlay->mouseUp (click);

    CHECK (seekRequests >= 1);
    CHECK (resumeRequests == 1);
    CHECK (playRequests == 0);
    CHECK (preview.isPlaying());
    CHECK (requestedPosition > 0.55);
    CHECK (requestedPosition < 0.7);

    const auto visualizerPoint = juce::Point<float> (
        visualizerShield->getWidth() * 0.5f, visualizerShield->getHeight() * 0.5f);
    CHECK (deck->getComponentAt (juce::roundToInt (visualizerShield->getX()
                                                  + visualizerPoint.x),
                                 juce::roundToInt (visualizerShield->getY()
                                                  + visualizerPoint.y))
           == visualizerShield);
    const int seeksBeforeVisualizerClick = seekRequests;
    const juce::MouseEvent visualizerClick (
        juce::Desktop::getInstance().getMainMouseSource(), visualizerPoint,
        juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        visualizerShield, visualizerShield, now, visualizerPoint, now, 1, false);
    visualizerShield->mouseDown (visualizerClick);
    visualizerShield->mouseUp (visualizerClick);
    CHECK (seekRequests == seeksBeforeVisualizerClick);
    CHECK (preview.isPlaying());

    preview.processBlock (output, midi);
    CHECK (preview.isPlaying());
    CHECK (std::abs (preview.getPositionSeconds()
                     - (requestedPosition + 10.0 / 44100.0)) < 1.0e-8);
    CHECK (std::abs (output.getSample (0, 0) - 0.3f) < 0.01f);
}

TEST_CASE ("Offline track rendering captures audio before the master bus")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (1, error));

    juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
    const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    REQUIRE (rendered.getMagnitude (0, rendered.getNumSamples()) > 0.1f);
    REQUIRE (rendered.getMagnitude (1, rendered.getNumSamples()) > 0.1f);
}

TEST_CASE ("Frozen MIDI track audio is routed directly to its track output")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Midi);
    engine.setTrackFrozen (1, true);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
    juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
    const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    CHECK (rendered.getMagnitude (0, rendered.getNumSamples()) > 0.1f);
    CHECK (rendered.getMagnitude (1, rendered.getNumSamples()) > 0.1f);

    engine.setTrackType (1, roll::TrackType::Audio);
    engine.setTrackFrozen (1, false);
    engine.publishAudioClips (1, { clip });
    REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
    rendered.clear();
    const auto flattenedResult = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();
    REQUIRE (flattenedResult.wasOk());
    CHECK (rendered.getMagnitude (0, rendered.getNumSamples()) > 0.1f);
    CHECK (rendered.getMagnitude (1, rendered.getNumSamples()) > 0.1f);
}

TEST_CASE ("Offline rendering rejects MIDI tracks without an instrument")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Midi);

    juce::String error;
    CHECK_FALSE (engine.beginOfflineTrackRender (1, error));
    CHECK (error.contains ("no instrument"));
}

TEST_CASE ("Frozen tracks reject plugin insertion until unfrozen")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Midi);
    juce::PluginDescription instrument;
    instrument.isInstrument = true;

    CHECK (engine.canAcceptPlugin (1, instrument));
    engine.setTrackFrozen (1, true);
    CHECK_FALSE (engine.canAcceptPlugin (1, instrument));
    engine.setTrackFrozen (1, false);
    CHECK (engine.canAcceptPlugin (1, instrument));
}

TEST_CASE ("Audio clips receive a short safety fade at their start")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.5f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (1, error));

    const int sampleRate = juce::roundToInt (engine.offlineRenderSampleRate());
    juce::AudioBuffer<float> rendered (2, juce::roundToInt (0.1 * sampleRate));
    const auto result = engine.renderTrackRange (0.0, 0.2, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    REQUIRE (std::abs (rendered.getSample (0, 0)) < 0.0001f);
    const int earlySample = juce::roundToInt (80.0 * sampleRate / 44100.0);
    const int settledSample = juce::roundToInt (400.0 * sampleRate / 44100.0);
    REQUIRE (rendered.getSample (0, earlySample) > 0.05f);
    REQUIRE (rendered.getSample (0, earlySample) < 0.5f);
    REQUIRE (rendered.getSample (0, settledSample) > 0.49f);
}

TEST_CASE ("Audio clip reverse reads the selected source region backwards")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample,
                0.1f + 0.4f * static_cast<float> (sample) / source->samples->getNumSamples());
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    clip.reverse = true;
    clip.durationSeconds = 1.0;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (1, error));
    const int sampleRate = juce::roundToInt (engine.offlineRenderSampleRate());
    juce::AudioBuffer<float> rendered (2, sampleRate);
    const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    REQUIRE (rendered.getSample (0, juce::roundToInt (1000.0 * sampleRate / 44100.0))
             > rendered.getSample (0, juce::roundToInt (30000.0 * sampleRate / 44100.0)));
}

TEST_CASE ("Overlapping audio clips are summed during track playback")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.2f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback first;
    first.startBeat = 0.0;
    first.lengthBeats = 2.0;
    first.sourceBpm = 120.0;
    first.source = source;
    first.warpEnabled = false;
    auto second = first;
    second.startBeat = 0.5;
    engine.publishAudioClips (1, { first, second });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (1, error));
    const int sampleRate = juce::roundToInt (engine.offlineRenderSampleRate());
    juce::AudioBuffer<float> rendered (2, juce::roundToInt (0.5 * sampleRate));
    const auto result = engine.renderTrackRange (0.0, 1.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    const int overlapSample = juce::roundToInt (0.4 * sampleRate);
    CHECK (std::abs (rendered.getSample (0, overlapSample) - 0.4f) < 0.01f);
}

TEST_CASE ("Extending an audio clip to the left repeats the source loop")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample,
                static_cast<float> (sample) / source->samples->getNumSamples());
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 3.0;
    clip.sourceOffsetSeconds = 0.5;
    clip.durationSeconds = 1.5;
    clip.sourceLoopStartSeconds = 0.0;
    clip.sourceLoopEndSeconds = 1.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (1, error));
    const int sampleRate = juce::roundToInt (engine.offlineRenderSampleRate());
    juce::AudioBuffer<float> rendered (2, juce::roundToInt (1.5 * sampleRate));
    const auto result = engine.renderTrackRange (0.0, 3.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    const int beforeOriginalStart = juce::roundToInt (0.1 * sampleRate);
    const int afterLoopWrap = juce::roundToInt (0.6 * sampleRate);
    CHECK (rendered.getSample (0, beforeOriginalStart) > 0.5f);
    CHECK (rendered.getSample (0, afterLoopWrap) < 0.2f);
}

TEST_CASE ("Manual warp markers control audio source timing")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 88200);
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample,
                static_cast<float> (sample) / source->samples->getNumSamples());
    source->sampleRate = 44100.0;
    source->durationSeconds = 2.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 4.0;
    clip.sourceBpm = 120.0;
    clip.durationSeconds = 2.0;
    clip.source = std::move (source);
    clip.warpMarkers = { { 0.0, 0.0 }, { 1.5, 2.0 }, { 2.0, 4.0 } };
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (1, error));
    const int sampleRate = juce::roundToInt (engine.offlineRenderSampleRate());
    juce::AudioBuffer<float> rendered (2, 2 * sampleRate);
    const auto result = engine.renderTrackRange (0.0, 4.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    CHECK (std::abs (rendered.getSample (0, sampleRate) - 0.75f) < 0.02f);
}

TEST_CASE ("Audio clips repeat their preserved source loop when extended")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample,
                static_cast<float> (sample) / source->samples->getNumSamples());
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 4.0;
    clip.sourceBpm = 120.0;
    clip.sourceOffsetSeconds = 0.25;
    clip.durationSeconds = 0.25;
    clip.sourceLoopStartSeconds = 0.25;
    clip.sourceLoopEndSeconds = 0.5;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (1, error));
    const int sampleRate = juce::roundToInt (engine.offlineRenderSampleRate());
    juce::AudioBuffer<float> rendered (2, 2 * sampleRate);
    const auto result = engine.renderTrackRange (0.0, 4.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    const int first = juce::roundToInt (0.1 * sampleRate);
    const int repeated = juce::roundToInt (0.35 * sampleRate);
    CHECK (std::abs (rendered.getSample (0, first) - rendered.getSample (0, repeated)) < 0.02f);
}

TEST_CASE ("Audio clip gain automation affects playback and applies base gain once")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.1f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    clip.durationSeconds = 1.0;
    clip.automation.push_back ({
        { roll::AutomationParameterType::AudioClipGain, {}, {}, {}, -1, -1, 0.0, 1 },
        { { 0.0, 0.0 }, { 2.0, 6.0 } }
    });
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (1, error));
    const int sampleRate = juce::roundToInt (engine.offlineRenderSampleRate());
    juce::AudioBuffer<float> rendered (2, sampleRate);
    const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    const float lowerGain = rendered.getSample (0, juce::roundToInt (10000.0 * sampleRate / 44100.0));
    const float higherGain = rendered.getSample (0, juce::roundToInt (40000.0 * sampleRate / 44100.0));
    REQUIRE (higherGain > lowerGain * 1.4f);
    REQUIRE (higherGain < lowerGain * 1.8f);
}

TEST_CASE ("Audio from a track passes through its group bus before the master")
{
    AudioEngine engine;
    engine.addTrack (10, roll::TrackType::Group);
    engine.addTrack (1, roll::TrackType::Audio);
    engine.setTrackRouting (1, roll::TrackOutputRouting::Master, 10);
    engine.setMixer (10, 0.5f, 0.0f, false);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
    juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
    const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    const auto settledLevel = std::abs (rendered.getSample (0, rendered.getNumSamples() - 1));
    REQUIRE (settledLevel > 0.12f);
    REQUIRE (settledLevel < 0.13f);
}

TEST_CASE ("Audio sends feed a return channel and its fader")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.addTrack (2, roll::TrackType::Return);
    engine.setTrackSends (1, { { 2, 0.5, true } }, false);
    engine.setMixer (2, 0.5f, 0.0f, false);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
    juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
    const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    const float settledLevel = std::abs (rendered.getSample (0, rendered.getNumSamples() - 1));
    CHECK (settledLevel > 0.30f);
    CHECK (settledLevel < 0.33f);
}

TEST_CASE ("Send level automation opens a silent send during playback")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.addTrack (2, roll::TrackType::Return);
    engine.setTrackSends (1, { { 2, 0.0, true } }, false);

    roll::AutomationEnvelope sendEnvelope;
    sendEnvelope.target.type = roll::AutomationParameterType::SendLevel;
    sendEnvelope.target.sendTargetTrackId = 2;
    sendEnvelope.target.currentValue = 0.0;
    sendEnvelope.points = { { 0.0, 0.0 }, { 1.0, 1.0 } };
    engine.setTrackAutomation (1, { sendEnvelope });

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineRender (error));
    TemporaryWavFile output;
    const auto result = engine.renderMasterToWav (output.file, 0.9, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (output.file));
    REQUIRE (reader != nullptr);
    juce::AudioBuffer<float> rendered (2, 39690);
    REQUIRE (reader->read (&rendered, 0, rendered.getNumSamples(), 0, true, true));

    const float initialLevel = rendered.getMagnitude (0, 2048);
    const float automatedLevel = rendered.getMagnitude (30000, 2048);
    CHECK (initialLevel > 0.20f);
    CHECK (initialLevel < 0.30f);
    CHECK (automatedLevel > 0.45f);
    CHECK (automatedLevel < 0.55f);
}

TEST_CASE ("Native effect Mix controls default to wet-only on Return tracks")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.addTrack (2, roll::TrackType::Return);

    REQUIRE (engine.addNativeEffect (1, AudioEngine::reverbMasterPluginIdentifier) > 0);
    REQUIRE (engine.addNativeEffect (2, AudioEngine::reverbMasterPluginIdentifier) > 0);
    REQUIRE (engine.addNativeEffect (2, AudioEngine::echoMasterPluginIdentifier) > 0);

    const auto sourceDevices = engine.devices (1);
    const auto returnDevices = engine.devices (2);
    REQUIRE (sourceDevices.size() == 1);
    REQUIRE (returnDevices.size() == 2);

    const auto mixValue = [] (const DeviceInfo& device)
    {
        const auto mix = std::find_if (device.automatableParameters.begin(),
            device.automatableParameters.end(),
            [] (const DeviceInfo::Parameter& parameter) { return parameter.id == "mix"; });
        return mix != device.automatableParameters.end() ? mix->value : -1.0f;
    };

    CHECK (std::abs (mixValue (sourceDevices.front()) - 0.25f) < 0.0001f);
    CHECK (std::abs (mixValue (returnDevices[0]) - 1.0f) < 0.0001f);
    CHECK (std::abs (mixValue (returnDevices[1]) - 1.0f) < 0.0001f);
}

TEST_CASE ("Return-to-return feedback is delayed and remains bounded")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.addTrack (2, roll::TrackType::Return);
    engine.addTrack (3, roll::TrackType::Return);
    engine.setTrackSends (1, { { 2, 0.25, true } }, false);
    engine.setTrackSends (2, { { 3, 0.5, true } }, false);
    engine.setTrackSends (3, { { 2, 0.5, true } }, false);

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
    juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
    const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    const float settledLevel = rendered.getSample (0, rendered.getNumSamples() - 1);
    CHECK (std::isfinite (settledLevel));
    CHECK (std::abs (settledLevel) < 4.0f);
}

TEST_CASE ("MIDI instrument audio reaches the Master output")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Midi);

    const auto rackDeviceId = engine.addDrumRack (1);
    REQUIRE (rackDeviceId > 0);
    auto editor = engine.createDeviceEditor (1, rackDeviceId);
    REQUIRE (editor != nullptr);
    auto* rack = dynamic_cast<DrumRackProcessor*> (editor->getAudioProcessor());
    REQUIRE (rack != nullptr);

    TemporarySampleFile sample;
    juce::String error;
    REQUIRE (rack->loadPadFromFile (0, sample.file, error));
    engine.publishNotes (1, { { DrumRackProcessor::firstMidiNote, 0.0, 1.0, 100, false, 1 } });
    engine.setTrackRouting (1, roll::TrackOutputRouting::ExtOut);
    engine.setTrackRouting (1, roll::TrackOutputRouting::Master);

    REQUIRE (engine.beginOfflineRender (error));
    TemporaryWavFile output;
    const auto result = engine.renderMasterToWav (output.file, 0.1, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (output.file));
    REQUIRE (reader != nullptr);
    juce::AudioBuffer<float> rendered (2, 1024);
    REQUIRE (reader->read (&rendered, 0, rendered.getNumSamples(), 0, true, true));
    CHECK (rendered.getMagnitude (0, rendered.getNumSamples()) > 0.1f);
}

TEST_CASE ("Mixer automation changes the live audio level during playback")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.setTrackAutomation (1, {
        { { roll::AutomationParameterType::Volume }, { { 0.0, 0.25 }, { 1.0, 1.0 } } },
        { { roll::AutomationParameterType::Pan }, { { 0.0, -0.5 }, { 1.0, 0.5 } } },
        { { roll::AutomationParameterType::Mute }, { { 0.0, 0.0 }, { 1.69, 0.0 }, { 1.7, 1.0 } } }
    });

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    source->samples->clear();
    for (int channel = 0; channel < source->samples->getNumChannels(); ++channel)
        for (int sample = 0; sample < source->samples->getNumSamples(); ++sample)
            source->samples->setSample (channel, sample, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineRender (error));
    TemporaryWavFile output;
    const auto result = engine.renderMasterToWav (output.file, 0.9, {}, {});
    const float liveAutomatedGain = engine.mixerGain (1);
    const float liveAutomatedPan = engine.mixerPan (1);
    const bool liveAutomatedMute = engine.mixerMuted (1);
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (output.file));
    REQUIRE (reader != nullptr);
    juce::AudioBuffer<float> rendered (2, 39690);
    REQUIRE (reader->read (&rendered, 0, rendered.getNumSamples(), 0, true, true));

    const float initialLevel = rendered.getMagnitude (0, 2048);
    const float automatedLevel = rendered.getMagnitude (30000, 2048);
    REQUIRE (initialLevel > 0.02f);
    REQUIRE (automatedLevel > initialLevel * 2.0f);
    REQUIRE (liveAutomatedGain > 0.9f);
    REQUIRE (liveAutomatedPan > 0.4f);
    REQUIRE (liveAutomatedMute);
}

TEST_CASE ("Cancelling an offline WAV export removes the partial file")
{
    AudioEngine engine;
    juce::String error;
    REQUIRE (engine.beginOfflineRender (error));

    TemporaryWavFile output;
    const auto result = engine.renderMasterToWav (output.file, 0.1, {}, [] { return true; });
    engine.finishOfflineRender();

    REQUIRE (result.failed());
    REQUIRE_FALSE (output.file.existsAsFile());
}

TEST_CASE ("Offline master export writes valid FLAC and MP3 files")
{
    struct TempExportFile
    {
        explicit TempExportFile (const juce::String& ext)
            : file (juce::File::getSpecialLocation (juce::File::tempDirectory)
                        .getNonexistentChildFile ("maxxx_tudio_export_test", ext, false))
        {
        }
        ~TempExportFile() { file.deleteFile(); }
        juce::File file;
    };

    auto makeEngineWithTone = [] (AudioEngine& engine)
    {
        engine.addTrack (1, roll::TrackType::Audio);
        auto source = std::make_shared<AudioFileData>();
        source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
        for (int channel = 0; channel < 2; ++channel)
            for (int sample = 0; sample < 44100; ++sample)
                source->samples->setSample (channel, sample,
                    0.25f * std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f
                                      * static_cast<float> (sample) / 44100.0f));
        source->sampleRate = 44100.0;
        source->durationSeconds = 1.0;

        AudioClipPlayback clip;
        clip.lengthBeats = 2.0;
        clip.sourceBpm = 120.0;
        clip.source = std::move (source);
        clip.warpEnabled = false;
        engine.publishAudioClips (1, { clip });
    };

    SECTION ("FLAC 24-bit export")
    {
        AudioEngine engine;
        makeEngineWithTone (engine);

        juce::String error;
        REQUIRE (engine.beginOfflineRender (error, 48000.0));
        TempExportFile output (".flac");
        AudioExportOptions opts;
        opts.format = AudioExportFormat::Flac;
        opts.bitsPerSample = 24;
        const auto result = engine.renderMaster (output.file, 0.8, opts, {}, {});
        engine.finishOfflineRender();

        REQUIRE (result.wasOk());
        REQUIRE (output.file.existsAsFile());

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (output.file));
        REQUIRE (reader != nullptr);
        CHECK (reader->sampleRate == 48000.0);
        CHECK (reader->numChannels == 2);
        CHECK (reader->bitsPerSample == 24);
        CHECK (reader->lengthInSamples >= 38000);

        juce::AudioBuffer<float> rendered (2, 2048);
        REQUIRE (reader->read (&rendered, 0, rendered.getNumSamples(), 0, true, true));
        CHECK (rendered.getMagnitude (0, rendered.getNumSamples()) > 0.1f);
    }

    SECTION ("MP3 320 kbps export and resampling fallback")
    {
        AudioEngine engine;
        makeEngineWithTone (engine);

        juce::String error;
        REQUIRE (engine.beginOfflineRender (error, 96000.0));
        TempExportFile output (".mp3");
        AudioExportOptions opts;
        opts.format = AudioExportFormat::Mp3;
        opts.mp3BitrateKbps = 320;
        const auto result = engine.renderMaster (output.file, 0.8, opts, {}, {});
        engine.finishOfflineRender();

        REQUIRE (result.wasOk());
        REQUIRE (output.file.existsAsFile());
        REQUIRE (output.file.getSize() > 4096);

        juce::MemoryBlock bytes;
        REQUIRE (output.file.loadFileAsData (bytes));
        const auto* raw = static_cast<const std::uint8_t*> (bytes.getData());
        REQUIRE (bytes.getSize() >= 4);
        CHECK (raw[0] == 0xff);
        CHECK ((raw[1] & 0xe0) == 0xe0);

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (output.file));
        if (reader != nullptr)
        {
            CHECK (reader->numChannels == 2);
            CHECK (reader->lengthInSamples > 10000);
            juce::AudioBuffer<float> rendered (2, 4096);
            REQUIRE (reader->read (&rendered, 0, rendered.getNumSamples(), 0, true, true));
            CHECK (rendered.getMagnitude (0, rendered.getNumSamples()) > 0.05f);
        }
    }

    SECTION ("Normalized 32-bit float WAV export")
    {
        AudioEngine engine;
        makeEngineWithTone (engine);

        juce::String error;
        REQUIRE (engine.beginOfflineRender (error, 44100.0));
        TempExportFile output (".wav");
        AudioExportOptions opts;
        opts.format = AudioExportFormat::Wav;
        opts.bitsPerSample = 32;
        opts.normalize = true;
        const auto result = engine.renderMaster (output.file, 0.5, opts, {}, {});
        engine.finishOfflineRender();

        REQUIRE (result.wasOk());
        REQUIRE (output.file.existsAsFile());

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (output.file));
        REQUIRE (reader != nullptr);
        CHECK (reader->bitsPerSample == 32);
        CHECK (reader->usesFloatingPointData);
        juce::AudioBuffer<float> rendered (2, static_cast<int> (reader->lengthInSamples));
        REQUIRE (reader->read (&rendered, 0, rendered.getNumSamples(), 0, true, true));
        const float peak = rendered.getMagnitude (0, rendered.getNumSamples());
        const float expectedPeak = std::pow (10.0f, -0.1f / 20.0f);
        CHECK (std::abs (peak - expectedPeak) < 0.01f);
    }

    SECTION ("Cancelling MP3 export cleans up partial file")
    {
        AudioEngine engine;
        juce::String error;
        REQUIRE (engine.beginOfflineRender (error, 44100.0));
        TempExportFile output (".mp3");
        AudioExportOptions opts;
        opts.format = AudioExportFormat::Mp3;
        opts.mp3BitrateKbps = 192;
        const auto result = engine.renderMaster (output.file, 0.2, opts, {}, [] { return true; });
        engine.finishOfflineRender();

        REQUIRE (result.failed());
        REQUIRE_FALSE (output.file.existsAsFile());
    }
}

TEST_CASE ("Sequencer graph publishes transport timing to its plugin nodes")
{
    SequencerGraph graph;
    graph.setBpm (120.0);
    graph.setLoop (false);
    graph.setPlaying (true);
    graph.prepareToPlay (44100.0, 512);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    graph.processBlock (buffer, midi);

    auto position = graph.getPlayHead()->getPosition();
    REQUIRE (position.hasValue());
    REQUIRE (position->getBpm().hasValue());
    CHECK (*position->getBpm() == 120.0);
    CHECK (position->getIsPlaying());
    REQUIRE (position->getPpqPosition().hasValue());
    CHECK (*position->getPpqPosition() == 0.0);

    graph.processBlock (buffer, midi);
    position = graph.getPlayHead()->getPosition();
    REQUIRE (position.hasValue());
    REQUIRE (position->getPpqPosition().hasValue());
    CHECK (*position->getPpqPosition() > 0.0);
    graph.releaseResources();
}

#if defined(_WIN32)
TEST_CASE ("Remote VST3 processing runs outside the host process", "[integration][plugin-worker]")
{
    const auto pluginName = juce::SystemStats::getEnvironmentVariable ("MAXXXTUDIO_TEST_PLUGIN", {});
    if (pluginName.isEmpty())
    {
        SUCCEED ("Set MAXXXTUDIO_TEST_PLUGIN to a cached VST3 name to run this integration test.");
        return;
    }

    const auto pluginListFile = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                    .getChildFile ("MaXXXtudio").getChildFile ("plugins.xml");
    const auto pluginListXml = juce::XmlDocument::parse (pluginListFile);
    REQUIRE (pluginListXml != nullptr);

    juce::KnownPluginList knownPlugins;
    knownPlugins.recreateFromXml (*pluginListXml);
    const auto descriptions = knownPlugins.getTypes();
    const auto description = std::find_if (descriptions.begin(), descriptions.end(),
        [&pluginName] (const auto& candidate) { return candidate.name.equalsIgnoreCase (pluginName); });
    REQUIRE (description != descriptions.end());
    REQUIRE (description->pluginFormatName == "VST3");

    juce::String error;
    auto processor = RemotePluginProcessor::create (*description, 44100.0, 256, error);
    INFO ("Plugin creation failed: " << error);
    REQUIRE (processor != nullptr);

    juce::AudioBuffer<float> buffer (2, 256);
    buffer.clear();
    juce::MidiBuffer midi;
    processor->prepareToPlay (44100.0, 256);
    CHECK (processor->getLatencySamples() == 256);
    processor->processBlock (buffer, midi);
    REQUIRE_FALSE (processor->hasFailed());
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            REQUIRE (std::isfinite (buffer.getSample (channel, sample)));

    juce::MemoryBlock state;
    processor->getStateInformation (state);
    REQUIRE_FALSE (processor->hasFailed());
}

TEST_CASE ("A saved VST3 preset can be restored by a plugin worker",
           "[integration][plugin-worker][plugin-state]")
{
    const auto projectPath = juce::SystemStats::getEnvironmentVariable (
        "MAXXXTUDIO_TEST_PROJECT", {});
    const auto pluginName = juce::SystemStats::getEnvironmentVariable (
        "MAXXXTUDIO_TEST_PLUGIN", {});
    if (projectPath.isEmpty() || pluginName.isEmpty())
    {
        SUCCEED ("Set MAXXXTUDIO_TEST_PROJECT and MAXXXTUDIO_TEST_PLUGIN to test a saved plugin state.");
        return;
    }

    const auto projectXml = juce::XmlDocument::parse (juce::File (projectPath));
    REQUIRE (projectXml != nullptr);
    auto* pluginsNode = projectXml->getChildByName ("Plugins");
    REQUIRE (pluginsNode != nullptr);

    juce::MemoryBlock savedState;
    for (auto* node = pluginsNode->getFirstChildElement(); node != nullptr; node = node->getNextElement())
        if (node->hasTagName ("Plugin")
            && node->getStringAttribute ("identifier").containsIgnoreCase (pluginName))
        {
            REQUIRE (savedState.fromBase64Encoding (node->getStringAttribute ("state")));
            break;
        }
    REQUIRE (savedState.getSize() > 0);

    const auto pluginListFile = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                    .getChildFile ("MaXXXtudio").getChildFile ("plugins.xml");
    const auto pluginListXml = juce::XmlDocument::parse (pluginListFile);
    REQUIRE (pluginListXml != nullptr);

    juce::KnownPluginList knownPlugins;
    knownPlugins.recreateFromXml (*pluginListXml);
    const auto descriptions = knownPlugins.getTypes();
    const auto description = std::find_if (descriptions.begin(), descriptions.end(),
        [&pluginName] (const auto& candidate) { return candidate.name.equalsIgnoreCase (pluginName); });
    REQUIRE (description != descriptions.end());

    juce::String error;
    auto defaultProcessor = RemotePluginProcessor::create (*description, 44100.0, 512, error);
    INFO ("Plugin creation failed: " << error);
    REQUIRE (defaultProcessor != nullptr);
    std::vector<float> defaultParameters;
    for (auto* parameter : defaultProcessor->getParameters())
        defaultParameters.push_back (parameter != nullptr ? parameter->getValue() : 0.0f);

    auto processor = RemotePluginProcessor::create (*description, 44100.0, 512, error);
    INFO ("Plugin creation failed: " << error);
    REQUIRE (processor != nullptr);
    processor->setStateInformation (savedState.getData(), static_cast<int> (savedState.getSize()));
    REQUIRE_FALSE (processor->hasFailed());
    std::size_t changedParameterCount = 0;
    for (int i = 0; i < std::min (processor->getParameters().size(),
                                  static_cast<int> (defaultParameters.size())); ++i)
        if (std::abs (processor->getParameters().getUnchecked (i)->getValue()
                      - defaultParameters[static_cast<std::size_t> (i)]) > 1.0e-5f)
            ++changedParameterCount;
    INFO ("Parameters changed from plugin defaults: " << changedParameterCount);
    if (pluginName.containsIgnoreCase ("Nexus"))
        CHECK (changedParameterCount > 0);

    juce::MemoryBlock restoredState;
    processor->getStateInformation (restoredState);
    REQUIRE_FALSE (processor->hasFailed());
    REQUIRE (restoredState.getSize() > 0);

    auto repeatedState = restoredState;
    for (int iteration = 0; iteration < 2; ++iteration)
    {
        auto repeatedProcessor = RemotePluginProcessor::create (*description, 44100.0, 512, error);
        INFO ("Plugin creation failed: " << error);
        REQUIRE (repeatedProcessor != nullptr);
        repeatedProcessor->setStateInformation (
            repeatedState.getData(), static_cast<int> (repeatedState.getSize()));
        REQUIRE_FALSE (repeatedProcessor->hasFailed());
        juce::MemoryBlock nextState;
        repeatedProcessor->getStateInformation (nextState);
        REQUIRE_FALSE (repeatedProcessor->hasFailed());
        REQUIRE (nextState.getSize() > 0);
        repeatedState = std::move (nextState);
    }
    INFO ("Saved / first restore / repeated restore bytes: "
          << savedState.getSize() << " / " << restoredState.getSize()
          << " / " << repeatedState.getSize());
    CHECK (repeatedState.getSize() > 0);

    if (pluginName.containsIgnoreCase ("Effectrix") || pluginName.containsIgnoreCase ("Glitch"))
    {
        auto effectProcessor = RemotePluginProcessor::create (*description, 44100.0, 512, error);
        INFO ("Plugin creation failed: " << error);
        REQUIRE (effectProcessor != nullptr);
        TestTransportPlayHead transport;
        effectProcessor->setPlayHead (&transport);
        effectProcessor->setStateInformation (
            savedState.getData(), static_cast<int> (savedState.getSize()));
        REQUIRE_FALSE (effectProcessor->hasFailed());

        constexpr int blockSize = 512;
        constexpr int blocksToProcess = 400;
        constexpr double twoPi = 6.283185307179586;
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        std::array<float, blockSize> previousInputSamples {};
        double maximumDifference = 0.0;
        CHECK (effectProcessor->getLatencySamples() == blockSize);
        for (int block = 0; block < blocksToProcess; ++block)
        {
            transport.setSamplePosition (static_cast<std::int64_t> (block) * blockSize);
            std::array<float, blockSize> inputSamples {};
            for (int sample = 0; sample < blockSize; ++sample)
            {
                const double position = static_cast<double> (block * blockSize + sample);
                const float input = static_cast<float> (0.5 * std::sin (twoPi * 440.0 * position / 44100.0));
                inputSamples[static_cast<std::size_t> (sample)] = input;
                buffer.setSample (0, sample, input);
                buffer.setSample (1, sample, input);
            }
            effectProcessor->processBlock (buffer, midi);
            REQUIRE_FALSE (effectProcessor->hasFailed());
            if (block > 0)
                for (int sample = 0; sample < blockSize; ++sample)
                    maximumDifference = std::max (maximumDifference, std::abs (
                        static_cast<double> (buffer.getSample (0, sample)
                                             - previousInputSamples[static_cast<std::size_t> (sample)])));
            previousInputSamples = inputSamples;
        }
        INFO ("Maximum processed-signal difference: " << maximumDifference);
        CHECK (maximumDifference > 1.0e-5);
    }
}

TEST_CASE ("Plugin scanning runs in the isolated worker", "[integration][plugin-worker]")
{
    const auto sessionId = juce::Uuid().toString().removeCharacters ("{}");
    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory);
    const auto prefix = "maxxx-tudio-scan-" + sessionId + "-";
    const auto configFile = temp.getChildFile (prefix + "input.xml");
    const auto outputFile = temp.getChildFile (prefix + "output.xml");
    const auto progressFile = temp.getChildFile (prefix + "progress.txt");
    const auto emptyPath = temp.getChildFile ("maxxx-tudio-empty-plugin-scan-" + sessionId);
    struct Cleanup
    {
        juce::File config, output, progress, directory;
        ~Cleanup()
        {
            config.deleteFile();
            output.deleteFile();
            progress.deleteFile();
            directory.deleteRecursively();
        }
    } cleanup { configFile, outputFile, progressFile, emptyPath };
    REQUIRE (emptyPath.createDirectory().wasOk());

    juce::XmlElement config ("PLUGIN_SCAN");
    juce::KnownPluginList knownPlugins;
    config.addChildElement (knownPlugins.createXml().release());
    auto* path = config.createNewChildElement ("PATH");
    path->setAttribute ("format", "VST3");
    path->setAttribute ("directory", emptyPath.getFullPathName());
    REQUIRE (config.writeTo (configFile));

    juce::ChildProcess child;
    juce::StringArray arguments;
    arguments.add (MAXXXTUDIO_PLUGIN_WORKER_PATH);
    arguments.add ("--plugin-scan-worker");
    arguments.add (sessionId);
    arguments.add (juce::String (GetCurrentProcessId()));
    REQUIRE (child.start (arguments, 0));
    const bool finished = child.waitForProcessToFinish (30000);
    if (! finished)
        child.kill();
    REQUIRE (finished);
    REQUIRE (child.getExitCode() == 0);
    const auto outputXml = juce::XmlDocument::parse (outputFile);
    REQUIRE (outputXml != nullptr);
    REQUIRE (outputXml->hasTagName ("KNOWNPLUGINS"));

}

#endif

TEST_CASE ("AudioEngine reports native device parameter tweaks for automation discovery",
           "[automation]")
{
    AudioEngine engine;
    engine.addTrack (1);
    const int eqId = engine.addNativeEffect (1, AudioEngine::eqMasterPluginIdentifier);
    REQUIRE (eqId > 0);
    auto bridge = engine.deviceParameterBridge (1, eqId);
    REQUIRE (bridge.hasParameter ("band1_gain"));
    REQUIRE (bridge.hasParameter ("band1_quality"));

    // Gesture-wrapped edit (knob/band drag)
    bridge.beginGesture ("band1_gain");
    bridge.setNormalized ("band1_gain", 0.75f);
    bridge.endGesture ("band1_gain");

    // Value-only edit (e.g. mouse wheel Q adjustment without beginGesture)
    bridge.setNormalized ("band1_quality", 0.65f);

    const auto gestures = engine.consumePluginParameterGestures();
    REQUIRE_FALSE (gestures.empty());
    bool sawStarted = false, sawEnded = false, sawTouched = false;
    for (const auto& g : gestures)
    {
        CHECK (g.trackId == 1);
        CHECK (g.deviceId == eqId);
        if (g.kind == PluginParameterGesture::Kind::Started) sawStarted = true;
        if (g.kind == PluginParameterGesture::Kind::Ended) sawEnded = true;
        if (g.kind == PluginParameterGesture::Kind::Touched) sawTouched = true;
    }
    CHECK (sawStarted);
    CHECK (sawEnded);
    CHECK (sawTouched);
}

TEST_CASE ("DeviceOn automation enables and bypasses plugins at exact arrangement beats",
           "[automation]")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    const int utilId = engine.addNativeEffect (1, AudioEngine::utilityPluginIdentifier);
    REQUIRE (utilId > 0);
    auto bridge = engine.deviceParameterBridge (1, utilId);
    REQUIRE (bridge.hasParameter ("gain"));
    bridge.setNormalized ("gain", 0.0f); // Mute when active, passes 0.25f dry when bypassed

    roll::AutomationEnvelope deviceOn;
    deviceOn.target.type = roll::AutomationParameterType::DeviceOn;
    deviceOn.target.pluginIdentifier = AudioEngine::utilityPluginIdentifier;
    deviceOn.target.deviceIndex = 0;
    deviceOn.target.currentValue = 1.0;
    deviceOn.points = { { 0.0, 0.0 }, { 1.0, 1.0 } };
    engine.setTrackAutomation (1, { deviceOn });

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    for (int ch = 0; ch < 2; ++ch)
        for (int s = 0; s < 44100; ++s)
            source->samples->setSample (ch, s, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineRender (error));
    TemporaryWavFile output;
    const auto result = engine.renderMasterToWav (output.file, 0.9, {}, {});
    const bool bypassedAtEnd = engine.deviceTelemetry (1, utilId).bypassed;
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    CHECK_FALSE (bypassedAtEnd);

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (output.file));
    REQUIRE (reader != nullptr);
    juce::AudioBuffer<float> rendered (2, 39690);
    REQUIRE (reader->read (&rendered, 0, rendered.getNumSamples(), 0, true, true));

    // First half (beat < 1.0): DeviceOn == 0.0 => Utility bypassed => audio passes (~0.25)
    CHECK (rendered.getMagnitude (4096, 2048) > 0.15f);
    // Second half (beat >= 1.0): DeviceOn == 1.0 => Utility active with gain=0 => silenced
    CHECK (rendered.getMagnitude (32000, 2048) < 0.01f);
}

TEST_CASE ("Plugin automation override pauses and resumes cleanly across parameter moves",
           "[automation]")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    const int utilId = engine.addNativeEffect (1, AudioEngine::utilityPluginIdentifier);
    REQUIRE (utilId > 0);
    auto bridge = engine.deviceParameterBridge (1, utilId);
    REQUIRE (bridge.hasParameter ("gain"));

    const auto devices = engine.devices (1);
    REQUIRE (devices.size() == 1);
    const auto gainParam = std::find_if (devices[0].automatableParameters.begin(),
                                         devices[0].automatableParameters.end(),
        [] (const auto& candidate) { return candidate.id == "gain"; });
    REQUIRE (gainParam != devices[0].automatableParameters.end());

    roll::AutomationEnvelope env;
    env.target.type = roll::AutomationParameterType::PluginParameter;
    env.target.pluginIdentifier = AudioEngine::utilityPluginIdentifier;
    env.target.parameterId = gainParam->id.toStdString();
    env.target.parameterName = gainParam->name.toStdString();
    env.target.parameterIndex = gainParam->index;
    env.target.deviceIndex = 0;
    env.target.currentValue = 0.0;
    env.points = { { 0.0, 0.0 }, { 2.0, 0.0 } };
    engine.setTrackAutomation (1, { env });

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    for (int ch = 0; ch < 2; ++ch)
        for (int s = 0; s < 44100; ++s)
            source->samples->setSample (ch, s, 0.25f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = std::move (source);
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    const auto measureOutputMagnitude = [&] (const juce::File& file)
    {
        auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (file));
        REQUIRE (reader != nullptr);
        juce::AudioBuffer<float> buffer (2, 16384);
        REQUIRE (reader->read (&buffer, 0, buffer.getNumSamples(), 0, true, true));
        return buffer.getMagnitude (4096, 4096);
    };

    // 1. Active manual override pauses automation so user's parameter move is heard
    bridge.setNormalized ("gain", 0.75f);
    engine.setPluginAutomationOverride (1, utilId, gainParam->index, true);
    {
        juce::String error;
        REQUIRE (engine.beginOfflineRender (error));
        TemporaryWavFile output;
        const auto result = engine.renderMasterToWav (output.file, 0.5, {}, {});
        engine.finishOfflineRender();
        REQUIRE (result.wasOk());
        CHECK (measureOutputMagnitude (output.file) > 0.10f);
    }

    // 2. Clearing override resumes automation immediately (mutes via envelope gain=0.0)
    engine.setPluginAutomationOverride (1, utilId, gainParam->index, false);
    {
        juce::String error;
        REQUIRE (engine.beginOfflineRender (error));
        TemporaryWavFile output;
        const auto result = engine.renderMasterToWav (output.file, 0.5, {}, {});
        engine.finishOfflineRender();
        REQUIRE (result.wasOk());
        CHECK (measureOutputMagnitude (output.file) < 0.01f);
    }
}

TEST_CASE ("DeviceParameterBridge exposes secondary native and canonical parameters",
           "[automation]")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    const int compId = engine.addNativeEffect (1, AudioEngine::compMasterPluginIdentifier);
    const int revId = engine.addNativeEffect (1, AudioEngine::reverbMasterPluginIdentifier);
    const int filtId = engine.addNativeEffect (1, AudioEngine::filterMasterPluginIdentifier);
    const int utilId = engine.addNativeEffect (1, AudioEngine::utilityPluginIdentifier);
    REQUIRE (compId > 0);
    REQUIRE (revId > 0);
    REQUIRE (filtId > 0);
    REQUIRE (utilId > 0);

    const auto devices = engine.devices (1);
    REQUIRE (devices.size() == 4);
    for (const auto& device : devices)
        for (const auto& param : device.automatableParameters)
            CHECK (param.id.isNotEmpty());

    auto compBridge = engine.deviceParameterBridge (1, compId);
    CHECK (compBridge.hasParameter ("knee"));
    CHECK (compBridge.hasParameter ("mix"));
    CHECK (compBridge.hasParameter ("makeup"));

    auto revBridge = engine.deviceParameterBridge (1, revId);
    CHECK (revBridge.hasParameter ("predelay_ms"));
    CHECK (revBridge.hasParameter ("damping"));
    CHECK (revBridge.hasParameter ("width"));

    auto filtBridge = engine.deviceParameterBridge (1, filtId);
    CHECK (filtBridge.hasParameter ("cutoff"));
    CHECK (filtBridge.hasParameter ("q"));
    CHECK (filtBridge.hasParameter ("gain"));
    CHECK (filtBridge.hasParameter ("output_gain_db"));
    CHECK (! filtBridge.hasParameter ("lfo_rate_hz"));
    CHECK (! filtBridge.hasParameter ("filter_2_cutoff"));

    auto utilBridge = engine.deviceParameterBridge (1, utilId);
    CHECK (utilBridge.hasParameter ("pan_amount"));
    CHECK (utilBridge.hasParameter ("mono"));
    CHECK (utilBridge.hasParameter ("bass_mono"));
}

TEST_CASE ("AudioEngine extracts BPM tags cleanly and rejects short one-shots", "[warp]")
{
    CHECK (std::abs (AudioEngine::extractBpmFromFileName ("TOP_SONICS_120_bass_chord_bass_Cmin")
                     - 120.0) < 0.01);
    CHECK (std::abs (AudioEngine::extractBpmFromFileName ("synth_loop_128bpm_Fm")
                     - 128.0) < 0.01);
    CHECK (std::abs (AudioEngine::extractBpmFromFileName ("Pad 92.5 BPM Wide")
                     - 92.5) < 0.01);
    CHECK (AudioEngine::extractBpmFromFileName ("kick_01_24bit_808") == 0.0);

    juce::AudioBuffer<float> shortOneShot (1, 18000);
    shortOneShot.clear();
    for (int i = 0; i < 4000; ++i)
        shortOneShot.setSample (0, i, std::sin (0.05f * static_cast<float> (i))
                                      * std::exp (-0.001f * static_cast<float> (i)));
    CHECK (AudioEngine::estimateAudioBpm (shortOneShot, 44100.0) == 0.0);
}

TEST_CASE ("Warped audio clips sync to project BPM without shifting pitch except Re-Pitch", "[warp]")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio);
    engine.graph().setBpm (120.0);

    constexpr double sampleRate = 44100.0;
    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, static_cast<int> (sampleRate * 2.0));
    for (int s = 0; s < source->samples->getNumSamples(); ++s)
    {
        const float sample = 0.5f * static_cast<float> (
            std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * s / sampleRate));
        source->samples->setSample (0, s, sample);
        source->samples->setSample (1, s, sample);
    }
    source->sampleRate = sampleRate;
    source->durationSeconds = 2.0;

    const auto measureDominantHz = [&] (const juce::File& file)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (file));
        REQUIRE (reader != nullptr);
        const double renderRate = reader->sampleRate > 0.0 ? reader->sampleRate : sampleRate;
        const int numSamples = static_cast<int> (renderRate * 0.5);
        juce::AudioBuffer<float> rendered (2, static_cast<int> (renderRate * 0.8));
        REQUIRE (reader->read (&rendered, 0, rendered.getNumSamples(), 0, true, true));

        const int start = static_cast<int> (renderRate * 0.15);
        int zeroCrossings = 0;
        const float* ch = rendered.getReadPointer (0);
        for (int i = start + 1; i < start + numSamples; ++i)
            if (ch[i - 1] <= 0.0f && ch[i] > 0.0f)
                ++zeroCrossings;
        return static_cast<double> (zeroCrossings) / (static_cast<double> (numSamples) / renderRate);
    };

    AudioClipPlayback clip;
    clip.startBeat = 0.0;
    clip.lengthBeats = 4.0;
    clip.sourceBpm = 140.0; // Stretches 140 BPM -> 120 BPM (~0.857x speed)
    clip.source = source;
    clip.warpEnabled = true;

    // 1. Beats mode (warpMode = 0): preserves 440 Hz pitch despite 140 -> 120 BPM stretch
    clip.warpMode = 0;
    engine.publishAudioClips (1, { clip });
    {
        juce::String error;
        REQUIRE (engine.beginOfflineRender (error));
        TemporaryWavFile output;
        const auto result = engine.renderMasterToWav (output.file, 1.0, {}, {});
        engine.finishOfflineRender();
        REQUIRE (result.wasOk());
        CHECK (std::abs (measureDominantHz (output.file) - 440.0) < 12.0);
    }

    // 2. Re-Pitch mode (warpMode = 3): shifts pitch proportionally (440 * 120/140 ~= 377.1 Hz)
    clip.warpMode = 3;
    engine.publishAudioClips (1, { clip });
    {
        juce::String error;
        REQUIRE (engine.beginOfflineRender (error));
        TemporaryWavFile output;
        const auto result = engine.renderMasterToWav (output.file, 1.0, {}, {});
        engine.finishOfflineRender();
        REQUIRE (result.wasOk());
        CHECK (std::abs (measureDominantHz (output.file) - 440.0 * (120.0 / 140.0)) < 12.0);
    }

    // 3. Complex mode + +12 semitones transpose: shifts pitch to 880 Hz while synced to 120 BPM
    clip.warpMode = 4;
    clip.pitchSemitones = 12.0;
    engine.publishAudioClips (1, { clip });
    {
        juce::String error;
        REQUIRE (engine.beginOfflineRender (error));
        TemporaryWavFile output;
        const auto result = engine.renderMasterToWav (output.file, 1.0, {}, {});
        engine.finishOfflineRender();
        REQUIRE (result.wasOk());
        CHECK (std::abs (measureDominantHz (output.file) - 880.0) < 20.0);
    }
}

TEST_CASE ("Group tracks run native effects such as Chain Master on summed child audio")
{
    AudioEngine engine;
    engine.addTrack (10, roll::TrackType::Group);
    engine.addTrack (1, roll::TrackType::Audio);
    engine.setTrackRouting (1, roll::TrackOutputRouting::Master, 10);

    const int chainId = engine.addNativeEffect (10, AudioEngine::chainMasterPluginIdentifier, -1, true);
    REQUIRE (chainId > 0);
    auto* chain = dynamic_cast<ChainMasterProcessor*> (engine.deviceProcessor (10, chainId));
    REQUIRE (chain != nullptr);
    // Set Mix = 100%, Trim = -6 dB on Group bus effect.
    if (auto* param = chain->parameters.getParameter ("mix"))
        param->setValueNotifyingHost (1.0f);
    if (auto* param = chain->parameters.getParameter ("trim_db"))
        param->setValueNotifyingHost (param->convertTo0to1 (-6.0f));

    auto source = std::make_shared<AudioFileData>();
    source->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 44100; ++i)
            source->samples->setSample (ch, i, 0.5f);
    source->sampleRate = 44100.0;
    source->durationSeconds = 1.0;

    AudioClipPlayback clip;
    clip.lengthBeats = 2.0;
    clip.sourceBpm = 120.0;
    clip.source = source;
    clip.warpEnabled = false;
    engine.publishAudioClips (1, { clip });

    juce::String error;
    REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
    juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
    const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
    engine.finishOfflineRender();

    REQUIRE (result.wasOk());
    const float level = std::abs (rendered.getSample (0, rendered.getNumSamples() - 1));
    CHECK (level > 0.20f);
    CHECK (level < 0.30f);
}

TEST_CASE ("SendsOnly track bypasses Master while feeding Return sends and Chain Master sidechain")
{
    AudioEngine engine;
    engine.addTrack (1, roll::TrackType::Audio); // Silent/SendsOnly trigger track
    engine.addTrack (2, roll::TrackType::Audio); // Target track with Chain Master
    engine.addTrack (3, roll::TrackType::Return);

    engine.setTrackRouting (1, roll::TrackOutputRouting::SendsOnly, 0);

    // 1. SendsOnly track alone with no sends does NOT reach Master.
    auto triggerSource = std::make_shared<AudioFileData>();
    triggerSource->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 44100; ++i)
            triggerSource->samples->setSample (ch, i, 0.5f);
    triggerSource->sampleRate = 44100.0;
    triggerSource->durationSeconds = 1.0;

    AudioClipPlayback triggerClip;
    triggerClip.lengthBeats = 2.0;
    triggerClip.sourceBpm = 120.0;
    triggerClip.source = triggerSource;
    triggerClip.warpEnabled = false;
    engine.publishAudioClips (1, { triggerClip });

    {
        juce::String error;
        REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
        juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
        const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
        engine.finishOfflineRender();
        REQUIRE (result.wasOk());
        CHECK (rendered.getMagnitude (0, rendered.getNumSamples()) < 1.0e-5f);
    }

    // 2. SendsOnly track feeds Return sends cleanly.
    engine.setTrackSends (1, { { 3, 0.5, true } }, false);
    {
        juce::String error;
        REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
        juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
        const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
        engine.finishOfflineRender();
        REQUIRE (result.wasOk());
        const float level = std::abs (rendered.getSample (0, rendered.getNumSamples() - 1));
        CHECK (level > 0.22f);
        CHECK (level < 0.28f);
    }

    // 3. SendsOnly track triggers Chain Master sidechain without summing into Master.
    engine.setTrackSends (1, {}, false);
    const int chainId = engine.addNativeEffect (2, AudioEngine::chainMasterPluginIdentifier, -1, true);
    REQUIRE (chainId > 0);
    REQUIRE (engine.setChainMasterSidechainTrack (2, chainId, 1));
    CHECK (engine.activeSidechainSourcesForTrack (2) == std::vector<int> { 1 });
    auto* chain = dynamic_cast<ChainMasterProcessor*> (engine.deviceProcessor (2, chainId));
    REQUIRE (chain != nullptr);
    if (auto* param = chain->parameters.getParameter ("trigger_mode"))
        param->setValueNotifyingHost (param->convertTo0to1 (2.0f)); // Audio trigger

    // Track 2 carries a 0.4 constant signal; track 1 is 0.5 -> triggers Chain Master audio ducking.
    auto bassSource = std::make_shared<AudioFileData>();
    bassSource->samples = std::make_shared<juce::AudioBuffer<float>> (2, 44100);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 44100; ++i)
            bassSource->samples->setSample (ch, i, 0.4f);
    bassSource->sampleRate = 44100.0;
    bassSource->durationSeconds = 1.0;
    AudioClipPlayback bassClip;
    bassClip.lengthBeats = 2.0;
    bassClip.sourceBpm = 120.0;
    bassClip.source = bassSource;
    bassClip.warpEnabled = false;
    engine.publishAudioClips (2, { bassClip });

    {
        juce::String error;
        REQUIRE (engine.beginOfflineTrackRender (AudioEngine::masterTrackId, error));
        juce::AudioBuffer<float> rendered (2, juce::roundToInt (engine.offlineRenderSampleRate()));
        const auto result = engine.renderTrackRange (0.0, 2.0, rendered, {}, {});
        engine.finishOfflineRender();
        REQUIRE (result.wasOk());
        // Track 1 is SendsOnly (never added to 0.4f), yet triggers Chain Master's external sidechain input.
        CHECK (rendered.getMagnitude (0, rendered.getNumSamples()) <= 0.41f);
        CHECK (chain->sidechainLevel() > 0.1f);
    }
}

TEST_CASE ("SampleMaster detects pitch, aligns to project scale, and applies Scale Lock", "[sample_master]")
{
    constexpr double sampleRate = 44100.0;
    constexpr int numSamples = 44100;
    juce::AudioBuffer<float> buffer (1, numSamples);
    // 185.0 Hz is F#3 (MIDI note 54), outside C Minor.
    const double twoPiFreq = juce::MathConstants<double>::twoPi * 185.0 / sampleRate;
    for (int i = 0; i < numSamples; ++i)
        buffer.setSample (0, i, static_cast<float> (0.7 * std::sin (twoPiFreq * i)));

    const auto pitch = SampleMasterProcessor::detectPitch (buffer, sampleRate);
    REQUIRE (pitch.valid);
    CHECK (pitch.midiNote == 54);
    CHECK (std::abs (pitch.frequencyHz - 185.0f) < 3.0f);

    SampleMasterProcessor proc;
    REQUIRE (proc.loadSampleFromBuffer (buffer, sampleRate, "FSharpBass"));
    proc.setProjectScale (roll::Scale (0, roll::Mode::NaturalMinor)); // C Minor
    CHECK_FALSE (proc.isDetectedPitchInProjectScale());

    REQUIRE (proc.fitToProjectScale (false));
    CHECK (proc.isDetectedPitchInProjectScale());

    REQUIRE (proc.autoTuneRootToDetectedPitch());
    CHECK (std::lround (proc.getParameters().getRawParameterValue ("root_note")->load()) == 54);
    CHECK (std::lround (proc.getParameters().getRawParameterValue ("transpose")->load()) == 0);
    CHECK (proc.isDetectedPitchInProjectScale());

    // Scale Lock snaps out-of-scale MIDI E3 (52) and cleanly handles NoteOff for original note 52.
    if (auto* param = proc.getParameters().getParameter ("scale_lock"))
        param->setValueNotifyingHost (1.0f);
    if (auto* param = proc.getParameters().getParameter ("release_ms"))
        param->setValueNotifyingHost (param->convertTo0to1 (5.0f));

    proc.prepareToPlay (sampleRate, 512);
    juce::AudioBuffer<float> out (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 52, 0.9f), 0);
    out.clear();
    proc.processBlock (out, midi);
    CHECK (out.getMagnitude (0, 512) > 0.05f);

    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOff (1, 52), 0);
    for (int block = 0; block < 4; ++block)
    {
        out.clear();
        proc.processBlock (out, midi);
        midi.clear();
    }
    CHECK (out.getMagnitude (0, 512) < 1.0e-4f);
}

TEST_CASE ("SampleMaster state round-trip preserves parameters", "[sample_master]")
{
    SampleMasterProcessor proc;
    auto& params = proc.getParameters();
    auto setPlain = [&params] (const juce::String& id, float v)
    {
        if (auto* p = params.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    };

    setPlain ("gain_db", -6.0f);
    setPlain ("root_note", 54.0f);
    setPlain ("transpose", -3.0f);
    setPlain ("scale_lock", 1.0f);
    setPlain ("reverse", 1.0f);
    setPlain ("loop_enabled", 1.0f);

    juce::MemoryBlock state;
    proc.getStateInformation (state);
    REQUIRE (state.getSize() > 0);

    SampleMasterProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.stateRestoreSucceeded());

    const auto& rParams = restored.getParameters();
    CHECK (std::abs (rParams.getRawParameterValue ("gain_db")->load() - (-6.0f)) < 0.05f);
    CHECK (std::lround (rParams.getRawParameterValue ("root_note")->load()) == 54);
    CHECK (std::lround (rParams.getRawParameterValue ("transpose")->load()) == -3);
    CHECK (rParams.getRawParameterValue ("scale_lock")->load() > 0.5f);
    CHECK (rParams.getRawParameterValue ("reverse")->load() > 0.5f);
    CHECK (rParams.getRawParameterValue ("loop_enabled")->load() > 0.5f);
}

TEST_CASE ("AudioEngine creates SampleMaster and propagates project scale", "[sample_master]")
{
    AudioEngine engine;
    constexpr int trackId = 1;
    engine.addTrack (trackId, roll::TrackType::Midi);

    const int devId = engine.addSampleMaster (trackId);
    REQUIRE (devId > 0);

    auto* proc = dynamic_cast<SampleMasterProcessor*> (engine.deviceProcessor (trackId, devId));
    REQUIRE (proc != nullptr);

    const roll::Scale dMinor (2, roll::Mode::NaturalMinor);
    engine.setProjectScale (dMinor);
    CHECK (proc->projectScale().root() == dMinor.root());
    CHECK (proc->projectScale().mode() == dMinor.mode());
}
