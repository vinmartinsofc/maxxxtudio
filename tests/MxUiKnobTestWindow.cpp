#include "MxKnob.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxCheckBox.h"
#include "Fonts.h"
#include "MxGlassDisplay.h"
#include "MxPanel.h"
#include "MxMeter.h"
#include "MxSkinManager.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "MxMetalPlate.h"
#include "MxTheme.h"
#include "Theme.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cmath>
#include <memory>
#include <utility>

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
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID ("checkbox_led", 1), "LED Checkbox", true));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID ("mode", 1), "Mode",
            juce::StringArray { "Clean", "Warm", "Bright" }, 0));
        return layout;
    }

    const juce::String getName() const override { return "MxUi Dark Showcase"; }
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

class HardwareControlRow final : public juce::Component
{
public:
    HardwareControlRow (mx::MxToggle& enable, mx::MxToggle& signal,
                       mx::MxCheckBox& led, mx::MxButton& power,
                       mx::MxButton& bypass, mx::MxMeter& levelMeter,
                       mx::MxComboBox& modeBox, mx::MxValueField& valueField)
        : enableToggle (enable), signalToggle (signal), ledCheckBox (led),
          powerButton (power), bypassButton (bypass), meter (levelMeter),
          comboBox (modeBox), value (valueField), skin (mx::MxSkin::current())
    {
        enableToggle.setPairLeftAligned (true);
        signalToggle.setPairLeftAligned (true);
        for (auto* control : { static_cast<juce::Component*> (&enableToggle),
                               static_cast<juce::Component*> (&signalToggle),
                               static_cast<juce::Component*> (&ledCheckBox),
                               static_cast<juce::Component*> (&powerButton),
                               static_cast<juce::Component*> (&bypassButton),
                               static_cast<juce::Component*> (&meter),
                               static_cast<juce::Component*> (&comboBox),
                               static_cast<juce::Component*> (&value) })
            addAndMakeVisible (*control);
    }

    void setSkin (mx::MxSkin newSkin)
    {
        skin = std::move (newSkin);
        repaint();
    }

    void paint (juce::Graphics& graphics) override
    {
        const auto modeLabel = juce::Rectangle<float> (0.0f, 104.0f, 160.0f, 14.0f);
        const auto valueLabel = juce::Rectangle<float> (174.0f, 104.0f, 164.0f, 14.0f);
        if (skin.isSilver)
        {
            mx::drawEmbossedLabel (graphics, "MODE", modeLabel,
                                   juce::Font (Fonts::label (9.0f)),
                                   skin.labelText, skin.grooveLight,
                                   juce::Justification::centredLeft, 0.11f);
            mx::drawEmbossedLabel (graphics, "VALUE", valueLabel,
                                   juce::Font (Fonts::label (9.0f)),
                                   skin.labelText, skin.grooveLight,
                                   juce::Justification::centredLeft, 0.11f);
        }
        else
        {
            graphics.setColour (skin.textSecondary);
            graphics.setFont (Fonts::label (9.0f));
            graphics.drawText ("MODE", modeLabel.toNearestInt(),
                               juce::Justification::centredLeft);
            graphics.drawText ("VALUE", valueLabel.toNearestInt(),
                               juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto x = 0;
        const auto y = 30;
        constexpr int gap = 6;
        enableToggle.setBounds (x, y + 34, 96, 28);
        x += 96 + gap;
        signalToggle.setBounds (x, y + 34, 96, 28);
        x += 96 + gap;
        ledCheckBox.setBounds (x, y + 34, 80, 28);
        x += 80 + gap;
        powerButton.setBounds (x, y + 28, 90, 34);
        x += 90 + gap;
        bypassButton.setBounds (x, y + 28, 102, 34);
        x += 102 + gap;
        const auto meterWidth = juce::jmin (
            mx::MxLayoutTokens::outputMeterStripWidth, getWidth() - x);
        meter.setBounds (getWidth() - meterWidth, 0, meterWidth, 154);

        comboBox.setBounds (0, 116, 160, 36);
        value.setBounds (174, 116, 164, 30);
    }

private:
    mx::MxToggle& enableToggle;
    mx::MxToggle& signalToggle;
    mx::MxCheckBox& ledCheckBox;
    mx::MxButton& powerButton;
    mx::MxButton& bypassButton;
    mx::MxMeter& meter;
    mx::MxComboBox& comboBox;
    mx::MxValueField& value;
    mx::MxSkin skin;
};

mx::MxSkin makeTokenShowcaseSkin()
{
    auto skin = mx::MxSkin::current();
    skin.textureOpacity = 0.12f;
    return skin;
}

class KnobShowcase final : public juce::Component,
                           private juce::ChangeListener
{
public:
    KnobShowcase()
        : panel ("KNOB HARDWARE", "SILVER FACE / PRINTED SCALE / ROTATING MARKER"),
          arcPanel ("KNOB POSITIONS", "MEDIUM / 0%, 25%, 50%, 75%, 100%"),
          componentPanel ("HARDWARE CONTROLS", "BUTTONS / SWITCHES / LED / METER"),
          glassDisplay(),
          smallKnob (processor.parameters, "knob_s", "SMALL",
                     mx::KnobSize::S, mx::ValueFormat::normalizedPercent),
          mediumKnob (processor.parameters, "knob_m", "MEDIUM",
                      mx::KnobSize::M, mx::ValueFormat::normalizedPercent),
          largeKnob (processor.parameters, "knob_l", "LARGE",
                     mx::KnobSize::L, mx::ValueFormat::normalizedPercent),
          enableToggle (processor.parameters, "enabled", "ENABLE"),
          signalToggle (processor.parameters, "signal", "SIGNAL"),
          ledCheckBox (processor.parameters, "checkbox_led", "CHECK"),
          meter (mx::MxMeter::Mode::stereo),
          modeBox ("MODE"),
          valueField ("-12.0 dB")
    {
        refreshSkin();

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

            const auto stroke = [&] (float width, float alpha)
            {
                g.setColour (showcaseSkin.accentActive.withAlpha (alpha));
                g.strokePath (waveform, juce::PathStrokeType (
                    width, juce::PathStrokeType::curved,
                    juce::PathStrokeType::rounded));
            };
            stroke (6.0f, 0.12f);
            stroke (3.5f, 0.24f);
            stroke (2.0f, 0.92f);
        });
        modeBox.addItem ("Clean", 1);
        modeBox.addItem ("Warm", 2);
        modeBox.addItem ("Bright", 3);
        modeBox.attachTo (processor.parameters, "mode");
        meter.setStereoLevels (0.86f, 0.68f);

        actionButton.setButtonText ("POWER");
        actionButton.setActionStyle (true);
        actionButton.setClickingTogglesState (true);
        actionButton.setToggleState (true, juce::dontSendNotification);
        actionButton.setIndicatorVisible (true);
        bypassButton.setButtonText ("BYPASS");
        bypassButton.setActionStyle (true);
        bypassButton.setClickingTogglesState (true);
        bypassButton.setToggleState (true, juce::dontSendNotification);
        bypassButton.setIndicatorVisible (true);
        bypassButton.setIndicatorTone (mx::MxButton::IndicatorTone::warning);

        constexpr std::array<int, 5> arcPercentages { 0, 25, 50, 75, 100 };
        for (std::size_t index = 0; index < arcPercentages.size(); ++index)
        {
            const auto percentage = arcPercentages[index];
            const auto parameterId = juce::String ("arc_") + juce::String (percentage);
            arcKnobs[index] = std::make_unique<mx::MxKnob> (
                processor.parameters, parameterId,
                juce::String (percentage) + juce::String ("%"),
                mx::KnobSize::M, mx::ValueFormat::normalizedPercent);
            arcKnobs[index]->setSkin (showcaseSkin);
            arcKnobRow.addKnob (*arcKnobs[index]);
        }
        arcPanel.addAndMakeVisible (arcKnobRow);

        for (auto* knob : knobs())
            panel.addAndMakeVisible (*knob);
        componentPanel.addAndMakeVisible (controlsRow);
        addAndMakeVisible (panel);
        addAndMakeVisible (arcPanel);
        addAndMakeVisible (componentPanel);
        addAndMakeVisible (glassDisplay);
        mx::MxSkinManager::getInstance().addChangeListener (this);
    }

    ~KnobShowcase() override
    {
        mx::MxSkinManager::getInstance().removeChangeListener (this);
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
        rebuildBackground();
        if (backgroundCache.isValid())
            g.drawImage (backgroundCache, getLocalBounds().toFloat());

        auto headerBounds = getLocalBounds().reduced (28, 8)
                                .removeFromTop (28).toFloat();
        mx::drawEmbossedLabel (g, "MXUI  /  HARDWARE SHOWCASE",
                               headerBounds.removeFromLeft (360.0f),
                               juce::Font (Fonts::heading (16.0f)),
                               showcaseSkin.labelText, showcaseSkin.grooveLight,
                               juce::Justification::centredLeft, 0.18f);
        g.setColour (showcaseSkin.textSecondary);
        g.setFont (Fonts::label (10.0f));
        g.drawText (showcaseSkin.isSilver ? "SILVER / BRUSHED ALUMINUM"
                                          : "GRAPHITE / STUDIO",
                    headerBounds.toNearestInt(), juce::Justification::centredRight);
    }

    void resized() override
    {
        rebuildBackground();
        auto area = getLocalBounds().reduced (18);
        area.removeFromTop (42);
        area.removeFromTop (6);
        auto topRow = area.removeFromTop (264);
        const auto topPanelWidth = juce::roundToInt (
            static_cast<float> (topRow.getWidth()) * 0.45f);
        panel.setBounds (topRow.removeFromLeft (topPanelWidth));
        topRow.removeFromLeft (6);
        arcPanel.setBounds (topRow);
        area.removeFromTop (6);
        const auto controlsWidth = juce::roundToInt (
            static_cast<float> (area.getWidth()) * 0.66f);
        componentPanel.setBounds (area.removeFromLeft (controlsWidth));
        area.removeFromLeft (6);
        glassDisplay.setBounds (area);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        refreshSkin();
        rebuildBackground();
        repaint();
    }

    void refreshSkin()
    {
        showcaseSkin = makeTokenShowcaseSkin();
        backgroundCache = {};
        panel.setSkin (showcaseSkin);
        arcPanel.setSkin (showcaseSkin);
        componentPanel.setSkin (showcaseSkin);
        glassDisplay.setSkin (showcaseSkin);
        for (auto* knob : knobs())
            knob->setSkin (showcaseSkin);
        for (auto& knob : arcKnobs)
            if (knob != nullptr)
                knob->setSkin (showcaseSkin);
        enableToggle.setSkin (showcaseSkin);
        signalToggle.setSkin (showcaseSkin);
        ledCheckBox.setSkin (showcaseSkin);
        actionButton.setSkin (showcaseSkin);
        bypassButton.setSkin (showcaseSkin);
        modeBox.setSkin (showcaseSkin);
        valueField.setSkin (showcaseSkin);
        controlsRow.setSkin (showcaseSkin);
    }

    void rebuildBackground()
    {
        const auto bounds = getLocalBounds();
        if (bounds.isEmpty())
        {
            backgroundCache = {};
            return;
        }

        const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
        const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
        const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
        if (backgroundCache.isValid()
            && backgroundCache.getWidth() == pixelWidth
            && backgroundCache.getHeight() == pixelHeight
            && cachedBackgroundSilver == showcaseSkin.isSilver)
            return;

        backgroundCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
        juce::Graphics graphics (backgroundCache);
        graphics.addTransform (juce::AffineTransform::scale (scale));
        graphics.fillAll (showcaseSkin.windowBackground);
        mx::drawMetalPlate (graphics, bounds.toFloat(), showcaseSkin,
                            showcaseSkin.panelTexture, {}, false, true);
        cachedBackgroundSilver = showcaseSkin.isSilver;
    }

    std::array<mx::MxKnob*, 3> knobs()
    {
        return { &smallKnob, &mediumKnob, &largeKnob };
    }

    MxUiDemoProcessor processor;
    mx::MxSkin showcaseSkin;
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
    mx::MxCheckBox ledCheckBox;
    mx::MxButton actionButton { "POWER" };
    mx::MxButton bypassButton { "BYPASS" };
    mx::MxMeter meter;
    mx::MxComboBox modeBox;
    mx::MxValueField valueField;
    HardwareControlRow controlsRow {
        enableToggle, signalToggle, ledCheckBox, actionButton,
        bypassButton, meter, modeBox, valueField
    };
    std::array<std::unique_ptr<mx::MxKnob>, 5> arcKnobs;
    juce::Image backgroundCache;
    bool cachedBackgroundSilver = false;
};

class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow()
        : juce::DocumentWindow ("MxUi Hardware Showcase", theme::panel(),
                                juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setResizable (false, false);
        setColour (juce::ResizableWindow::backgroundColourId,
                   mx::MxSkin::current().windowBackground);
        setContentOwned (new KnobShowcase(), true);
        centreWithSize (1040, 640);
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
    const juce::String getApplicationName() override { return "MxUi Hardware Showcase"; }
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

        if (commandLine.contains ("--silver"))
        {
            theme::ThemeColors::setVariant (theme::ThemeColors::Variant::silver);
            mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::silver);
        }
        else if (commandLine.contains ("--dark"))
        {
            theme::ThemeColors::setVariant (
                theme::ThemeColors::Variant::neutralStudioGraphite);
            mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
        }

        mainWindow = std::make_unique<MainWindow>();
    }

    void shutdown() override { mainWindow.reset(); }

private:
    std::unique_ptr<MainWindow> mainWindow;
};
}

START_JUCE_APPLICATION (MxUiKnobTestApplication)
