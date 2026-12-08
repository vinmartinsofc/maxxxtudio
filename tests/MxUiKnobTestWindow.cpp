#include "MxKnob.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxCheckBox.h"
#include "Fonts.h"
#include "MxGlassDisplay.h"
#include "MxCard.h"
#include "MxPanel.h"
#include "MxMeter.h"
#include "MxValuePill.h"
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
#include <vector>

#ifndef MX_SHOW_SILVER_DEMO
#define MX_SHOW_SILVER_DEMO 0
#endif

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
        add ("hero_alpha", "Macro Alpha", 0.42f);
        add ("hero_beta", "Macro Beta", 0.68f);
        add ("detail_a", "Detail A", 0.30f);
        add ("detail_b", "Detail B", 0.54f);
        add ("detail_c", "Detail C", 0.72f);
        add ("detail_d", "Detail D", 0.24f);
        for (const auto percentage : std::array<int, 5> { 0, 25, 50, 75, 100 })
            add (juce::String ("arc_") + juce::String (percentage),
                 juce::String ("Arc ") + juce::String (percentage),
                 static_cast<float> (percentage) / 100.0f);
        for (const auto diameter : std::array<int, 3> { 72, 48, 36 })
            for (const auto percentage : std::array<int, 5> { 0, 25, 50, 75, 100 })
                add ("capture_" + juce::String (diameter) + "_"
                         + juce::String (percentage),
                     "Capture " + juce::String (diameter) + " "
                         + juce::String (percentage),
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
    if (! skin.isSilver)
        skin.isLava = true;
    skin.textureOpacity = skin.isLava ? 0.24f : 0.12f;
    return skin;
}

class DemoKnobCell final : public juce::Component,
                           private juce::Slider::Listener
{
public:
    DemoKnobCell (juce::AudioProcessorValueTreeState& parameters,
                  const juce::String& parameterId, const juce::String& label,
                  mx::MxLavaKnob::Role role, mx::MxValuePill::Unit unit,
                  double minimum, double maximum)
        : knob (parameters, parameterId, label, role),
          valuePill (unit),
          roleSize (role),
          minimumValue (minimum),
          maximumValue (maximum)
    {
        addAndMakeVisible (knob);
        addAndMakeVisible (valuePill);
        knob.getSlider().addListener (this);
        updatePill();
    }

    ~DemoKnobCell() override
    {
        knob.getSlider().removeListener (this);
    }

    void setSkin (mx::MxSkin skin)
    {
        knob.setSkin (skin);
        valuePill.setSkin (std::move (skin));
        repaint();
    }

    void resized() override
    {
        const auto knobHeight = knob.getPreferredHeight();
        knob.setBounds (0, 0, getWidth(), knobHeight);

        const auto capDiameter = static_cast<float> (
            mx::MxLavaKnob::diameterFor (roleSize))
            * mx::MxSkin::lavaKnobCapDiameterRatio;
        const auto pillWidth = mx::MxValuePill::preferredWidth (capDiameter);
        const auto pillHeight = mx::MxValuePill::preferredHeight (capDiameter);
        valuePill.setBounds ((getWidth() - pillWidth) / 2,
                             knobHeight + 3, pillWidth, pillHeight);
    }

    int getPreferredHeight() const noexcept
    {
        const auto capDiameter = static_cast<float> (
            mx::MxLavaKnob::diameterFor (roleSize))
            * mx::MxSkin::lavaKnobCapDiameterRatio;
        return knob.getPreferredHeight() + 3
             + mx::MxValuePill::preferredHeight (capDiameter);
    }

private:
    void sliderValueChanged (juce::Slider*) override
    {
        updatePill();
    }

    void updatePill()
    {
        const auto proportion = knob.getSlider().getValue();
        valuePill.setValue (minimumValue + proportion * (maximumValue - minimumValue));
    }

    mx::MxLavaKnob knob;
    mx::MxValuePill valuePill;
    mx::MxLavaKnob::Role roleSize;
    double minimumValue;
    double maximumValue;
};

class DemoModePills final : public juce::Component
{
public:
    DemoModePills()
    {
        constexpr std::array<const char*, 3> labels {
            "STATE A", "STATE B", "STATE C"
        };
        for (std::size_t index = 0; index < buttons.size(); ++index)
        {
            buttons[index] = std::make_unique<mx::MxButton> (labels[index]);
            buttons[index]->setActionStyle (true);
            buttons[index]->setClickingTogglesState (true);
            buttons[index]->setToggleState (index == 0,
                                            juce::dontSendNotification);
            buttons[index]->onClick = [this, index] { select (index); };
            addAndMakeVisible (*buttons[index]);
        }
    }

    void setSkin (const mx::MxSkin& skin)
    {
        for (auto& button : buttons)
        {
            button->setSkin (skin);
            button->setLavaModePillStyle (skin.isLava);
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        constexpr int gap = 6;
        const auto buttonWidth = juce::jmax (
            1, (bounds.getWidth() - gap * static_cast<int> (buttons.size() - 1))
                   / static_cast<int> (buttons.size()));
        for (std::size_t index = 0; index < buttons.size(); ++index)
            buttons[index]->setBounds (
                static_cast<int> (index) * (buttonWidth + gap), 0,
                buttonWidth, bounds.getHeight());
    }

private:
    void select (std::size_t selected)
    {
        for (std::size_t index = 0; index < buttons.size(); ++index)
            buttons[index]->setToggleState (index == selected,
                                            juce::dontSendNotification);
    }

    std::array<std::unique_ptr<mx::MxButton>, 3> buttons;
};

class DemoDisplayStack final : public juce::Component
{
public:
    DemoDisplayStack()
        : skin (mx::MxSkin::current()),
          samples (makeSpectrumSamples())
    {
        display.setContentPainter ([this] (
            juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            mx::drawLavaSpectrum (graphics, bounds, samples, skin);
        });
        meter.setChannelLabelsVisible (false);
        meter.setStereoLevels (0.72f, 0.88f);
        addAndMakeVisible (display);
        addAndMakeVisible (meter);
        addAndMakeVisible (modes);
    }

    void setSkin (mx::MxSkin newSkin)
    {
        skin = std::move (newSkin);
        display.setSkin (skin);
        meter.setSkin (skin);
        modes.setSkin (skin);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto modeBounds = area.removeFromBottom (30);
        area.removeFromBottom (6);
        auto meterBounds = area.removeFromRight (50).reduced (0, 2);
        area.removeFromRight (8);
        display.setBounds (area);
        meter.setBounds (meterBounds);
        modes.setBounds (modeBounds);
    }

private:
    static std::vector<float> makeSpectrumSamples()
    {
        std::vector<float> result;
        result.reserve (128);
        for (int index = 0; index < 128; ++index)
        {
            const auto x = static_cast<float> (index) / 127.0f;
            const auto peakA = std::exp (-std::pow ((x - 0.28f) / 0.055f, 2.0f));
            const auto peakB = std::exp (-std::pow ((x - 0.57f) / 0.085f, 2.0f));
            const auto peakC = std::exp (-std::pow ((x - 0.82f) / 0.035f, 2.0f));
            const auto ripple = 0.08f * (std::sin (x * 52.0f) + 1.0f);
            result.push_back (juce::jlimit (
                0.04f, 0.96f, 0.09f + ripple + 0.56f * peakA
                           + 0.44f * peakB + 0.30f * peakC));
        }
        return result;
    }

    mx::MxSkin skin;
    std::vector<float> samples;
    mx::MxGlassDisplay display;
    mx::MxMeter meter { mx::MxMeter::Mode::stereo };
    DemoModePills modes;
};

class ArcPaletteSheet final : public juce::Component
{
public:
    ArcPaletteSheet (juce::AudioProcessorValueTreeState& parameters,
                     mx::MxSkin paletteSkin, const juce::String& paletteName)
        : state (parameters), skin (std::move (paletteSkin)),
          title ("MXUI  /  " + paletteName.toUpperCase() + " KNOB ARCS")
    {
        constexpr std::array<int, 3> diameters { 72, 48, 36 };
        constexpr std::array<int, 5> percentages { 0, 25, 50, 75, 100 };
        constexpr int columnStart = 100;
        constexpr int columnWidth = 200;
        constexpr int rowStart = 72;
        constexpr int rowHeight = 140;

        for (std::size_t row = 0; row < diameters.size(); ++row)
            for (std::size_t column = 0; column < percentages.size(); ++column)
            {
                const auto diameter = diameters[row];
                const auto percentage = percentages[column];
                auto knob = std::make_unique<mx::MxKnob> (
                    state, "capture_" + juce::String (diameter) + "_"
                               + juce::String (percentage),
                    juce::String(),
                    diameter, mx::ValueFormat::normalizedPercent);
                knob->setSkin (skin);
                knob->setBounds (
                    columnStart + static_cast<int> (column) * columnWidth + 10,
                    rowStart + static_cast<int> (row) * rowHeight, 180, 130);
                knob->getSlider().setValue (
                    static_cast<double> (percentage) / 100.0,
                    juce::sendNotificationSync);
                addAndMakeVisible (*knob);
                knobs.push_back (std::move (knob));
            }
    }

    void paint (juce::Graphics& graphics) override
    {
        graphics.fillAll (skin.windowBackground);
        mx::drawMetalPlate (graphics, getLocalBounds().toFloat(), skin,
                            skin.panelTexture, {}, false, true);
        graphics.setColour (skin.textPrimary);
        graphics.setFont (Fonts::heading (18.0f));
        graphics.drawText (title, 20, 12, getWidth() - 40, 26,
                           juce::Justification::centredLeft);

        constexpr std::array<int, 3> diameters { 72, 48, 36 };
        constexpr int rowStart = 72;
        constexpr int rowHeight = 140;
        for (std::size_t row = 0; row < diameters.size(); ++row)
        {
            graphics.setColour (skin.textSecondary);
            graphics.setFont (Fonts::label (11.0f));
            graphics.drawText (juce::String (diameters[row]) + " PX",
                               18, rowStart + static_cast<int> (row) * rowHeight + 50,
                               72, 18, juce::Justification::centredLeft);
        }
    }

private:
    juce::AudioProcessorValueTreeState& state;
    mx::MxSkin skin;
    juce::String title;
    std::vector<std::unique_ptr<mx::MxKnob>> knobs;
};

class KnobShowcase final : public juce::Component,
                           private juce::ChangeListener
{
public:
    KnobShowcase()
        : showcaseSkin (makeTokenShowcaseSkin()),
          heroAlpha (processor.parameters, "hero_alpha", "MACRO ONE",
                     mx::MxLavaKnob::Role::Hero, mx::MxValuePill::Unit::percent,
                     0.0, 100.0),
          heroBeta (processor.parameters, "hero_beta", "MACRO TWO",
                    mx::MxLavaKnob::Role::Hero, mx::MxValuePill::Unit::decibels,
                    -18.0, 18.0),
          displayStack()
    {
        heroAlpha.setSkin (showcaseSkin);
        heroBeta.setSkin (showcaseSkin);
        displayStack.setSkin (showcaseSkin);
        addAndMakeVisible (heroAlpha);
        addAndMakeVisible (heroBeta);
        addAndMakeVisible (displayStack);

        constexpr std::array<const char*, 4> cardTitles {
            "DETAIL A", "DETAIL B", "DETAIL C", "DETAIL D"
        };
        constexpr std::array<const char*, 4> knobLabels {
            "CONTROL A", "CONTROL B", "CONTROL C", "CONTROL D"
        };
        constexpr std::array<mx::MxValuePill::Unit, 4> units {
            mx::MxValuePill::Unit::percent,
            mx::MxValuePill::Unit::milliseconds,
            mx::MxValuePill::Unit::hertz,
            mx::MxValuePill::Unit::decibels
        };
        constexpr std::array<double, 4> minima { 0.0, 0.0, 20.0, -18.0 };
        constexpr std::array<double, 4> maxima { 100.0, 500.0, 18000.0, 18.0 };
        constexpr std::array<const char*, 4> parameterIds {
            "detail_a", "detail_b", "detail_c", "detail_d"
        };
        for (std::size_t index = 0; index < bottomCards.size(); ++index)
        {
            bottomCards[index] = std::make_unique<mx::MxCard> (cardTitles[index]);
            bottomCards[index]->setSkin (showcaseSkin);
            bottomKnobs[index] = std::make_unique<DemoKnobCell> (
                processor.parameters, parameterIds[index], knobLabels[index],
                mx::MxLavaKnob::Role::Standard, units[index],
                minima[index], maxima[index]);
            bottomKnobs[index]->setSkin (showcaseSkin);
            bottomCards[index]->addAndMakeVisible (*bottomKnobs[index]);
            addAndMakeVisible (*bottomCards[index]);
        }

#if MX_SHOW_SILVER_DEMO
        silverToggle.setActionStyle (true);
        silverToggle.setButtonText ("SILVER PREVIEW");
        silverToggle.onClick = [this]
        {
            const auto nextVariant = showcaseSkin.isSilver
                ? mx::MxTheme::PluginVariant::dark
                : mx::MxTheme::PluginVariant::silver;
            mx::MxTheme::setPluginVariant (nextVariant);
            mx::MxSkinManager::getInstance().notifyThemeChanged();
        };
        addAndMakeVisible (silverToggle);
#endif

        refreshSkin();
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

    bool writeArcPaletteScreenshots (const juce::File& outputDirectory)
    {
        if (! outputDirectory.isDirectory() && ! outputDirectory.createDirectory())
            return false;

        constexpr std::array<mx::MxTheme::PluginVariant, 2> variants {
            mx::MxTheme::PluginVariant::dark,
            mx::MxTheme::PluginVariant::silver
        };
        constexpr std::array<const char*, 2> names { "lava", "silver" };
        constexpr int imageWidth = 1120;
        constexpr int imageHeight = 500;

        juce::PNGImageFormat png;
        const auto originalVariant = mx::MxTheme::activePluginVariant;
        for (std::size_t themeIndex = 0; themeIndex < variants.size(); ++themeIndex)
        {
            mx::MxTheme::setPluginVariant (variants[themeIndex]);
            mx::MxSkinManager::getInstance().notifyThemeChanged();
            const auto skin = mx::MxSkin::current();
            ArcPaletteSheet sheet (
                processor.parameters, skin, names[themeIndex]);
            sheet.setSize (imageWidth, imageHeight);
            juce::Image image (juce::Image::ARGB, imageWidth, imageHeight, true);
            {
                juce::Graphics graphics (image);
                sheet.paintEntireComponent (graphics, false);
            }

            const auto destination = outputDirectory.getChildFile (
                juce::String ("mxui-") + names[themeIndex] + "-knob-matrix.png");
            auto output = destination.createOutputStream();
            if (output == nullptr)
            {
                mx::MxTheme::setPluginVariant (originalVariant);
                mx::MxSkinManager::getInstance().notifyThemeChanged();
                return false;
            }
            output->setPosition (0);
            if (! output->truncate() || ! png.writeImageToStream (image, *output))
            {
                mx::MxTheme::setPluginVariant (originalVariant);
                mx::MxSkinManager::getInstance().notifyThemeChanged();
                return false;
            }
            output->flush();
        }

        mx::MxTheme::setPluginVariant (originalVariant);
        mx::MxSkinManager::getInstance().notifyThemeChanged();
        return true;
    }

    bool writeShowcaseScreenshot (const juce::File& destination)
    {
        setSize (mx::MxLayoutTokens::sizeClassWidth (mx::MxSizeClass::L),
                 mx::MxLayoutTokens::sizeClassHeight (mx::MxSizeClass::L));
        resized();
        juce::Image image (juce::Image::ARGB, getWidth(), getHeight(), true);
        {
            juce::Graphics graphics (image);
            paintEntireComponent (graphics, false);
        }

        auto output = destination.createOutputStream();
        if (output == nullptr)
            return false;
        juce::PNGImageFormat png;
        const auto written = png.writeImageToStream (image, *output);
        output->flush();
        return written;
    }

    void paint (juce::Graphics& g) override
    {
        rebuildBackground();
        if (backgroundCache.isValid())
            g.drawImage (backgroundCache, getLocalBounds().toFloat());

        auto headerBounds = getLocalBounds().reduced (16, 5)
                                .removeFromTop (30).toFloat();
        g.setColour (showcaseSkin.textPrimary);
        g.setFont (Fonts::heading (16.0f));
        g.drawText ("MXUI  /  LAVA COMPONENT LAB",
                    headerBounds.removeFromLeft (360.0f).toNearestInt(),
                    juce::Justification::centredLeft, true);
        g.setColour (showcaseSkin.textSecondary);
        g.setFont (Fonts::label (10.0f));
        g.drawText (showcaseSkin.isSilver ? "SILVER PREVIEW"
                                          : "DARK  /  CARBON WEAVE",
                    headerBounds.toNearestInt(), juce::Justification::centredRight);
    }

    void resized() override
    {
        rebuildBackground();
        auto area = getLocalBounds().reduced (12);
        area.removeFromTop (30);
        area.removeFromTop (8);
        auto heroRow = area.removeFromTop (198);
        area.removeFromTop (8);

        constexpr int heroColumnWidth = 122;
        constexpr int heroGap = 12;
        heroAlpha.setBounds (heroRow.removeFromLeft (heroColumnWidth));
        heroRow.removeFromLeft (heroGap);
        heroBeta.setBounds (heroRow.removeFromRight (heroColumnWidth));
        heroRow.removeFromRight (heroGap);
        displayStack.setBounds (heroRow);

        constexpr int cardGap = 8;
        const auto cardWidth = (area.getWidth()
                                - cardGap * static_cast<int> (bottomCards.size() - 1))
                             / static_cast<int> (bottomCards.size());
        for (std::size_t index = 0; index < bottomCards.size(); ++index)
        {
            const auto x = area.getX()
                         + static_cast<int> (index) * (cardWidth + cardGap);
            bottomCards[index]->setBounds (
                x, area.getY(), cardWidth, area.getHeight());
            bottomKnobs[index]->setBounds (
                bottomCards[index]->getContentBounds());
        }

#if MX_SHOW_SILVER_DEMO
        silverToggle.setBounds (getWidth() - 140, 8, 120, 26);
#endif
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
        heroAlpha.setSkin (showcaseSkin);
        heroBeta.setSkin (showcaseSkin);
        displayStack.setSkin (showcaseSkin);
        for (std::size_t index = 0; index < bottomCards.size(); ++index)
        {
            bottomCards[index]->setSkin (showcaseSkin);
            bottomKnobs[index]->setSkin (showcaseSkin);
        }
#if MX_SHOW_SILVER_DEMO
        silverToggle.setSkin (showcaseSkin);
        silverToggle.setToggleState (showcaseSkin.isSilver,
                                     juce::dontSendNotification);
#endif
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

    MxUiDemoProcessor processor;
    mx::MxSkin showcaseSkin;
    DemoKnobCell heroAlpha;
    DemoKnobCell heroBeta;
    DemoDisplayStack displayStack;
    std::array<std::unique_ptr<mx::MxCard>, 4> bottomCards;
    std::array<std::unique_ptr<DemoKnobCell>, 4> bottomKnobs;
#if MX_SHOW_SILVER_DEMO
    mx::MxButton silverToggle { "SILVER PREVIEW" };
#endif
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
        centreWithSize (mx::MxLayoutTokens::sizeClassWidth (mx::MxSizeClass::L),
                        mx::MxLayoutTokens::sizeClassHeight (mx::MxSizeClass::L));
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

        if (commandLine.contains ("--palette-screenshots"))
        {
            KnobShowcase showcase;
            const auto outputDirectory = juce::File::getCurrentWorkingDirectory()
                                             .getChildFile ("build");
            if (! showcase.writeArcPaletteScreenshots (outputDirectory))
                juce::Logger::writeToLog ("MxUi: failed to write palette knob screenshots");
            quit();
            return;
        }

        theme::ThemeColors::setVariant (
            theme::ThemeColors::Variant::neutralStudioGraphite);
        mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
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
        else if (commandLine.contains ("--lava"))
        {
            mx::MxTheme::setPluginVariant (mx::MxTheme::PluginVariant::dark);
        }

        if (commandLine.contains ("--carbon-screenshot"))
        {
            KnobShowcase showcase;
            const auto destination = juce::File::getCurrentWorkingDirectory()
                                         .getChildFile ("build")
                                         .getChildFile ("mxui-carbon-showcase.png");
            if (! showcase.writeShowcaseScreenshot (destination))
                juce::Logger::writeToLog ("MxUi: failed to write Carbon showcase screenshot");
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
