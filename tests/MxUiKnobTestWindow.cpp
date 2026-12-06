#include "MxKnob.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxMeter.h"
#include "MxPanel.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "Theme.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cmath>
#include <memory>

namespace
{
class MxUiDemoProcessor final : public juce::AudioProcessor
{
public:
    MxUiDemoProcessor()
        : juce::AudioProcessor (BusesProperties().withInput (
              "Input", juce::AudioChannelSet::stereo(), true).withOutput (
              "Output", juce::AudioChannelSet::stereo(), true)),
          parameters (*this, nullptr, "MxUiDemo", createParameterLayout())
    {
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        const auto add = [&layout] (const juce::String& id, const juce::String& name,
                                    float initial)
        {
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID (id, 1), name,
                juce::NormalisableRange<float> (0.0f, 1.0f), initial));
        };
        add ("knob_s", "Small", 0.34f);
        add ("knob_m", "Medium", 0.62f);
        add ("knob_l", "Large", 0.81f);
        for (const auto percentage : std::array<int, 5> { 0, 25, 50, 75, 100 })
            add (juce::String ("arc_") + juce::String (percentage),
                 juce::String ("Arc ") + juce::String (percentage),
                 static_cast<float> (percentage) / 100.0f);
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID ("enabled", 1), "Enabled", false));
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID ("signal", 1), "Signal", true));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID ("mode", 1), "Mode",
            juce::StringArray { "Clean", "Warm", "Bright" }, 0));
        return layout;
    }

    const juce::String getName() const override { return "MxUi Silver Showcase"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        buffer.clear();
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

    juce::AudioProcessorValueTreeState parameters;
};

class FramedToggleCell final : public juce::Component
{
public:
    explicit FramedToggleCell (mx::MxToggle& control)
        : toggle (control)
    {
        addAndMakeVisible (toggle);
    }

    void paint (juce::Graphics& g) override
    {
        const auto size = juce::Point<float> (
            juce::jmin (118.0f, static_cast<float> (getWidth())),
            juce::jmin (42.0f, static_cast<float> (getHeight())));
        const auto bounds = getLocalBounds().toFloat().withSizeKeepingCentre (
            size.x, size.y).reduced (0.5f);
        g.setColour (mx::MxSkin::current().panelBorder.withAlpha (0.42f));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }

    void resized() override
    {
        const auto width = juce::jmin (118, getWidth());
        const auto height = juce::jmin (42, getHeight());
        toggle.setBounds (getLocalBounds().withSizeKeepingCentre (width, height).reduced (7, 5));
    }

private:
    mx::MxToggle& toggle;
};

class CompactActionCell final : public juce::Component
{
public:
    CompactActionCell()
        : button ("ACTION")
    {
        addAndMakeVisible (button);
    }

    void resized() override
    {
        const auto width = juce::jmin (104, getWidth());
        const auto height = juce::jmin (40, getHeight());
        button.setBounds (getLocalBounds().withSizeKeepingCentre (width, height));
    }

private:
    mx::MxButton button;
};

class ArcKnobRow final : public juce::Component
{
public:
    void addKnob (mx::MxKnob& knob)
    {
        jassert (knobCount < knobs.size());
        if (knobCount >= knobs.size())
            return;

        knobs[knobCount++] = &knob;
        addAndMakeVisible (knob);
    }

    void resized() override
    {
        const auto bounds = getLocalBounds();
        for (std::size_t index = 0; index < knobCount; ++index)
        {
            const auto left = bounds.getWidth() * static_cast<int> (index)
                            / static_cast<int> (knobs.size());
            const auto right = bounds.getWidth() * (static_cast<int> (index) + 1)
                             / static_cast<int> (knobs.size());
            knobs[index]->setBounds (left, 0, right - left, bounds.getHeight());
        }
    }

private:
    std::array<mx::MxKnob*, 5> knobs {};
    std::size_t knobCount = 0;
};

class KnobShowcase final : public juce::Component
{
public:
    KnobShowcase()
        : panel ("SILVER KNOBS", "Fixed steel face / machined bezel / full-range arc"),
          arcPanel ("VALUE ARC", "MEDIUM / 0%, 25%, 50%, 75%, 100%"),
          componentPanel ("SHARED CONTROLS", "Button / toggle / meter"),
          glassDisplay(),
          smallKnob (processor.parameters, "knob_s", "SMALL",
                     mx::KnobSize::S, mx::ValueFormat::normalizedPercent),
          mediumKnob (processor.parameters, "knob_m", "MEDIUM",
                      mx::KnobSize::M, mx::ValueFormat::normalizedPercent),
          largeKnob (processor.parameters, "knob_l", "LARGE",
                     mx::KnobSize::L, mx::ValueFormat::normalizedPercent),
          enableToggle (processor.parameters, "enabled", "ENABLE"),
          signalToggle (processor.parameters, "signal", "SIGNAL"),
          enableCell (enableToggle),
          signalCell (signalToggle),
          meter (12),
          modeBox ("MODE"),
          valueField ("-12.0 dB")
    {
        glassDisplay.setContentPainter ([this] (
            juce::Graphics& g, juce::Rectangle<float> bounds)
        {
            juce::Path waveform;
            constexpr int samples = 100;
            for (int sample = 0; sample <= samples; ++sample)
            {
                const auto proportion = static_cast<float> (sample) / samples;
                const auto phase = proportion * juce::MathConstants<float>::twoPi * 2.0f;
                const auto x = bounds.getX() + proportion * bounds.getWidth();
                const auto y = bounds.getCentreY()
                             + std::sin (phase) * bounds.getHeight() * 0.32f;
                if (sample == 0)
                    waveform.startNewSubPath (x, y);
                else
                    waveform.lineTo (x, y);
            }

            g.setColour (mx::MxSkin::current().accentStart);
            g.strokePath (waveform, juce::PathStrokeType (
                2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        });
        modeBox.addItem ("Clean", 1);
        modeBox.addItem ("Warm", 2);
        modeBox.addItem ("Bright", 3);
        modeBox.attachTo (processor.parameters, "mode");
        meter.setValue (1.0f);

        constexpr std::array<int, 5> arcPercentages { 0, 25, 50, 75, 100 };
        for (std::size_t index = 0; index < arcPercentages.size(); ++index)
        {
            const auto percentage = arcPercentages[index];
            const auto parameterId = juce::String ("arc_") + juce::String (percentage);
            arcKnobs[index] = std::make_unique<mx::MxKnob> (
                processor.parameters, parameterId,
                juce::String (percentage) + juce::String ("%"),
                mx::KnobSize::M, mx::ValueFormat::normalizedPercent);
            arcKnobRow.addKnob (*arcKnobs[index]);
        }
        arcPanel.addAndMakeVisible (arcKnobRow);

        for (auto* knob : knobs())
            panel.addAndMakeVisible (*knob);
        componentPanel.addAndMakeVisible (enableCell);
        componentPanel.addAndMakeVisible (signalCell);
        componentPanel.addAndMakeVisible (actionButton);
        componentPanel.addAndMakeVisible (meter);
        componentPanel.addAndMakeVisible (modeBox);
        componentPanel.addAndMakeVisible (valueField);
        addAndMakeVisible (panel);
        addAndMakeVisible (arcPanel);
        addAndMakeVisible (componentPanel);
        addAndMakeVisible (glassDisplay);
    }

    bool writeDebugKnobImage (const juce::File& destination)
    {
        mx::MxKnob debugKnob (processor.parameters, "knob_m", "DEBUG",
                              mx::KnobSize::M, mx::ValueFormat::normalizedPercent);
        addAndMakeVisible (debugKnob);
        debugKnob.setBounds (0, 0, 112, 116);
        debugKnob.resized();
        debugKnob.getSlider().setValue (1.0, juce::sendNotificationSync);

        juce::Image logical (juce::Image::ARGB, 112, 116, true);
        {
            juce::Graphics graphics (logical);
            graphics.fillAll (juce::Colours::white);
            debugKnob.paintEntireComponent (graphics, false);
        }
        const auto scaled = logical.rescaled (
            448, 464, juce::Graphics::ResamplingQuality::highResamplingQuality);

        const auto centre = debugKnob.getSlider().getBounds().getCentre();
        const auto image = scaled.getClippedImage ({
            juce::roundToInt (centre.x * 4.0f - 160.0f),
            juce::roundToInt (centre.y * 4.0f - 160.0f),
            320, 320 });
        auto output = destination.createOutputStream();
        if (output == nullptr)
            return false;
        output->setPosition (0);
        if (! output->truncate())
            return false;

        juce::PNGImageFormat png;
        const auto written = png.writeImageToStream (image, *output);
        output->flush();
        return written;
    }

    bool writeCapDebugImages (const juce::File& isolatedDestination,
                              const juce::File& overlaysDestination)
    {
        const auto skin = mx::MxSkin::current (320, 320, 1.0f);
        const auto face = skin.capImage;
        if (face.isNull())
            return false;

        juce::Image isolated (juce::Image::ARGB, 320, 320, true);
        {
            juce::Graphics g (isolated);
            g.fillAll (juce::Colours::transparentBlack);
            const juce::Rectangle<float> faceBounds (
                (320.0f - 232.0f) * 0.5f,
                (320.0f - 232.0f) * 0.5f,
                232.0f, 232.0f);
            juce::Path clip;
            clip.addEllipse (faceBounds);
            juce::Graphics::ScopedSaveState saveState (g);
            g.reduceClipRegion (clip);
            g.drawImage (face, faceBounds);
        }

        juce::Image overlays (juce::Image::ARGB, 320, 320, true);
        {
            juce::Graphics g (overlays);
            g.fillAll (juce::Colours::transparentBlack);

            const juce::Point<float> centre (160.0f, 160.0f);
            const float radius = 160.0f;
            juce::Path ring;
            ring.addEllipse (centre.x - radius, centre.y - radius,
                             radius * 2.0f, radius * 2.0f);
            ring.setUsingNonZeroWinding (false);
            g.setGradientFill (juce::ColourGradient (
                skin.ringOuterTop, centre.x, 0.0f,
                skin.ringOuterBottom, centre.x, 320.0f, false));
            g.fillPath (ring);

            juce::Path upperWire;
            upperWire.addCentredArc (
                centre.x, centre.y, radius - 0.5f, radius - 0.5f,
                0.0f, -juce::MathConstants<float>::pi * 0.75f,
                -juce::MathConstants<float>::pi * 0.25f, true);
            g.setColour (juce::Colours::white.withAlpha (0.15f));
            g.strokePath (upperWire, juce::PathStrokeType (
                1.0f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));

            juce::Rectangle<float> faceBounds (
                centre.x - radius * 0.58f, centre.y - radius * 0.58f,
                radius * 1.16f, radius * 1.16f);
            juce::Path clip;
            clip.addEllipse (faceBounds);
            juce::Graphics::ScopedSaveState saveState (g);
            g.reduceClipRegion (clip);
            g.drawImage (face, faceBounds);
        }

        juce::PNGImageFormat png;
        for (const auto& pair : std::array<std::pair<juce::Image, juce::File>, 2> {
                 std::pair { isolated, isolatedDestination },
                 std::pair { overlays, overlaysDestination } })
        {
            auto output = pair.second.createOutputStream();
            if (output == nullptr)
                return false;
            if (! png.writeImageToStream (pair.first, *output))
                return false;
            output->flush();
        }
        return true;
    }

    void paint (juce::Graphics& g) override
    {
        const auto skin = mx::MxSkin::current();
        g.setTiledImageFill (skin.panelTexture, 0, 0, 1.0f);
        g.fillAll();
        g.setColour (skin.windowTextureTint);
        g.fillAll();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16);
        panel.setBounds (area.removeFromTop (270));
        area.removeFromTop (12);
        arcPanel.setBounds (area.removeFromTop (210));
        area.removeFromTop (12);
        componentPanel.setBounds (area.removeFromTop (145));
        area.removeFromTop (12);
        glassDisplay.setBounds (area);
    }

private:
    std::array<mx::MxKnob*, 3> knobs()
    {
        return { &smallKnob, &mediumKnob, &largeKnob };
    }

    MxUiDemoProcessor processor;
    mx::MxPanel panel;
    mx::MxPanel arcPanel;
    ArcKnobRow arcKnobRow;
    mx::MxPanel componentPanel;
    mx::MxGlassDisplay glassDisplay;
    mx::MxKnob smallKnob;
    mx::MxKnob mediumKnob;
    mx::MxKnob largeKnob;
    mx::MxToggle enableToggle;
    mx::MxToggle signalToggle;
    FramedToggleCell enableCell;
    FramedToggleCell signalCell;
    CompactActionCell actionButton;
    mx::MxMeter meter;
    mx::MxComboBox modeBox;
    mx::MxValueField valueField;
    std::array<std::unique_ptr<mx::MxKnob>, 5> arcKnobs;
};

class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow()
        : juce::DocumentWindow ("MxUi Silver Showcase", theme::panel(),
                                juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setResizable (false, false);
        setColour (juce::ResizableWindow::backgroundColourId,
                   mx::MxSkin::current().panelBottom);
        setContentOwned (new KnobShowcase(), true);
        centreWithSize (920, 880);
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }
};

class MxUiKnobTestApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "MxUi Silver Showcase"; }
    const juce::String getApplicationVersion() override { return "1.0"; }

    void initialise (const juce::String& commandLine) override
    {
        if (commandLine.contains ("--knob-debug"))
        {
            KnobShowcase showcase;
            const auto outputFile = juce::File::getCurrentWorkingDirectory()
                                        .getChildFile ("knob_debug.png");
            if (! showcase.writeDebugKnobImage (outputFile))
                juce::Logger::writeToLog ("MxUi: failed to write knob_debug.png");
            quit();
            return;
        }

        if (commandLine.contains ("--cap-debug"))
        {
            KnobShowcase showcase;
            const auto workingDirectory = juce::File::getCurrentWorkingDirectory();
            if (! showcase.writeCapDebugImages (
                    workingDirectory.getChildFile ("cap_debug.png"),
                    workingDirectory.getChildFile ("cap_overlays_debug.png")))
                juce::Logger::writeToLog ("MxUi: failed to write cap debug images");
            quit();
            return;
        }

        mainWindow = std::make_unique<MainWindow>();
    }

    void shutdown() override { mainWindow.reset(); }

private:
    std::unique_ptr<MainWindow> mainWindow;
};
}

START_JUCE_APPLICATION (MxUiKnobTestApplication)
