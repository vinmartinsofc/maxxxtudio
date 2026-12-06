#include "DelayMasterEditor.h"

#include "Fonts.h"
#include "Theme.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include "MxPanel.h"
#include "MxToggle.h"
#include "MxValueField.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace
{
constexpr std::array<const char*, 13> divisions {
    "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
    "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16", "1/16 triplet", "1/32"
};

int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}

juce::StringArray divisionNames()
{
    juce::StringArray result;
    for (const auto* name : divisions)
        result.add (name);
    return result;
}

void styleCaption (mx::MxValueField& field)
{
    field.setTransparentBackground (true);
    field.setTextRole (mx::MxValueField::TextRole::Secondary);
    field.setBorderSize ({});
    field.setFont (Fonts::label (9.0f));
    field.setJustificationType (juce::Justification::centredLeft);
}

class DelayMasterMxUiEditor final : public juce::AudioProcessorEditor,
                                    private juce::Slider::Listener,
                                    private juce::Timer
{
public:
    explicit DelayMasterMxUiEditor (DelayMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          state (effect.getParameters()),
          timePanel ("TIME", "FREE, HOST OR TEMPO GRID"),
          repeatsPanel ("REPEATS", "FEEDBACK AND STEREO"),
          movementPanel ("MOVEMENT", "LFO MODULATION"),
          tonePanel ("TONE", "SHAPE THE ECHO RETURNS"),
          outputPanel ("OUTPUT", "LEVEL AND STEREO METER"),
          headerTitle ("DELAY MASTER"),
          headerSubtitle ("STEREO ECHO ENGINE"),
          status ("")
    {
        setSize (1000, 620);
        setResizable (false, false);
        setBufferedToImage (true);

        for (auto* panel : panels())
            addAndMakeVisible (*panel);

        styleHeaderField (headerTitle, Fonts::heading (16.0f),
                          mx::MxValueField::TextRole::Primary);
        styleHeaderField (headerSubtitle, Fonts::label (10.0f),
                          mx::MxValueField::TextRole::Secondary);
        styleHeaderField (status, Fonts::mono (10.0f),
                          mx::MxValueField::TextRole::Secondary);
        headerAccent.setAccentBackground (true);
        headerAccent.setText ({}, juce::dontSendNotification);
        headerAccent.setBorderSize ({});
        addAndMakeVisible (headerAccent);
        addAndMakeVisible (headerTitle);
        addAndMakeVisible (headerSubtitle);
        addAndMakeVisible (status);

        addKnob ("delay_ms", "LEFT TIME", mx::KnobSize::M, mx::ValueFormat::milliseconds);
        addKnob ("delay_right_ms", "RIGHT TIME", mx::KnobSize::M,
                 mx::ValueFormat::milliseconds);
        addKnob ("tempo_bpm", "TEMPO", mx::KnobSize::M, mx::ValueFormat::bpm);
        addKnob ("feedback", "FEEDBACK", mx::KnobSize::M, mx::ValueFormat::percent);
        addKnob ("mod_depth", "DEPTH", mx::KnobSize::M, mx::ValueFormat::milliseconds);
        addKnob ("mod_rate", "RATE", mx::KnobSize::M, mx::ValueFormat::hertz);
        addKnob ("hp_hz", "HIGH PASS", mx::KnobSize::M, mx::ValueFormat::hertz);
        addKnob ("lp_hz", "LOW PASS", mx::KnobSize::M, mx::ValueFormat::hertz);
        addKnob ("mix", "WET / DRY", mx::KnobSize::M, mx::ValueFormat::percent);
        addKnob ("output_db", "OUTPUT", mx::KnobSize::M, mx::ValueFormat::decibels);

        addChoice ("sync_mode", "TIME MODE",
                   { "HOST", "BPM", "MILLISECONDS" });
        addChoice ("division_left", "LEFT GRID", divisionNames());
        addChoice ("division_right", "RIGHT GRID", divisionNames());
        addChoice ("mod_shape", "LFO", { "SINE", "TRIANGLE", "SQUARE" });
        addChoice ("analog_mode", "COLOR", { "CLEAN", "WARM", "TAPE", "VALVE", "DUST" });

        addToggle ("dual", "DUAL TIME");
        addToggle ("ping_pong", "CROSS FEEDBACK");
        addToggle ("invert_left", "INVERT L");
        addToggle ("invert_right", "INVERT R");
        addToggle ("hp_enabled", "HP ACTIVE");
        addToggle ("lp_enabled", "LP ACTIVE");
        addToggle ("lofi", "LO-FI");
        addToggle ("filter_link", "LINK FILTERS");

        presetLabel.setText ("PRESET", juce::dontSendNotification);
        styleCaption (presetLabel);
        addAndMakeVisible (presetLabel);

        preset.addItemList (
            { "Init", "Short Room Slap", "Soft Tape", "Stereo Bounce",
              "Dark Dub", "Modulated Glass", "Long Bloom" }, 1);
        preset.setSelectedId (1, juce::dontSendNotification);
        preset.getComboBox().onChange = [this]
        {
            loadFactoryPreset (preset.getSelectedId() - 1);
        };
        addAndMakeVisible (preset);

        tapButton.onClick = [this] { tapTempo(); };
        addAndMakeVisible (tapButton);

        resetButton.onClick = [this] { loadFactoryPreset (0); };
        addAndMakeVisible (resetButton);

        leftMeterLabel.setText ("L", juce::dontSendNotification);
        rightMeterLabel.setText ("R", juce::dontSendNotification);
        styleCaption (leftMeterLabel);
        styleCaption (rightMeterLabel);
        leftMeterLabel.setJustificationType (juce::Justification::centred);
        rightMeterLabel.setJustificationType (juce::Justification::centred);
        leftOutputMeter.setName ("output_meter");
        rightOutputMeter.setName ("output_meter_right");
        addAndMakeVisible (leftMeterLabel);
        addAndMakeVisible (rightMeterLabel);
        addAndMakeVisible (leftOutputMeter);
        addAndMakeVisible (rightOutputMeter);

        lastHighPass = static_cast<float> (knobFor ("hp_hz")->getSlider().getValue());
        lastLowPass = static_cast<float> (knobFor ("lp_hz")->getSlider().getValue());
        lastDualState = state.getRawParameterValue ("dual")->load() >= 0.5f;
        updateStatusDisplay();

        choiceFor ("division_right")->combo->getComboBox().setTooltip (
            "Choosing a right grid turns on Dual Time automatically.");
        choiceFor ("division_right")->combo->getComboBox().onChange = [this]
        {
            processor.setParameterValue ("dual", 1.0f);
            lastDualState = true;
            setStatusMessage ("Dual Time enabled: right grid is now active");
        };
        toggleFor ("dual")->setTooltip (
            "Separately control the right delay time and grid.");

        resized();
        startTimerHz (30);
    }

    ~DelayMasterMxUiEditor() override
    {
        stopTimer();
    }

    void paint (juce::Graphics& graphics) override
    {
        graphics.fillAll (theme::background());
    }

    void resized() override
    {
        const auto panelBounds = getPanelBounds();
        timePanel.setBounds (panelBounds[0]);
        repeatsPanel.setBounds (panelBounds[1]);
        movementPanel.setBounds (panelBounds[2]);
        tonePanel.setBounds (panelBounds[3]);
        outputPanel.setBounds (panelBounds[4]);

        headerAccent.setBounds (20, 21, 3, 24);
        headerTitle.setBounds (34, 13, 230, 20);
        headerSubtitle.setBounds (34, 34, 230, 16);
        presetLabel.setBounds (getWidth() - 455, 8, 178, 14);
        preset.setBounds (getWidth() - 455, 22, 178, 28);
        tapButton.setBounds (getWidth() - 267, 22, 128, 28);
        resetButton.setBounds (getWidth() - 129, 22, 98, 28);
        status.setBounds (getWidth() - 455, 52, 420, 18);

        const auto time = panelBounds[0];
        const auto repeats = panelBounds[1];
        const auto movement = panelBounds[2];
        const auto tone = panelBounds[3];
        const auto output = panelBounds[4];

        setChoiceBounds ("sync_mode", { time.getX() + 14, time.getY() + 55, 172, 26 });
        setKnobBounds ("delay_ms", { time.getX() + 8, time.getY() + 84, 112, 132 });
        setKnobBounds ("delay_right_ms", { time.getX() + 124, time.getY() + 84, 112, 132 });
        setKnobBounds ("tempo_bpm", { time.getRight() - 120, time.getY() + 84, 112, 132 });
        setChoiceBounds ("division_left", {
            time.getX() + 14, time.getY() + 235, (time.getWidth() - 40) / 2, 26 });
        setChoiceBounds ("division_right", {
            time.getX() + 26 + (time.getWidth() - 40) / 2,
            time.getY() + 235, (time.getWidth() - 40) / 2, 26 });

        setKnobBounds ("feedback", { repeats.getX() + 8, repeats.getY() + 54, 136, 136 });
        setToggleBounds ("dual", { repeats.getX() + 12, repeats.getY() + 190, 112, 27 });
        setToggleBounds ("ping_pong", { repeats.getX() + 130, repeats.getY() + 190,
                                        repeats.getWidth() - 142, 27 });
        setToggleBounds ("invert_left", { repeats.getX() + 12, repeats.getY() + 222,
                                          (repeats.getWidth() - 32) / 2, 27 });
        setToggleBounds ("invert_right", {
            repeats.getX() + 20 + (repeats.getWidth() - 32) / 2,
            repeats.getY() + 222, (repeats.getWidth() - 32) / 2, 27 });

        setKnobBounds ("mod_depth", { movement.getX() + 8, movement.getY() + 60, 106, 132 });
        setKnobBounds ("mod_rate", { movement.getX() + 116, movement.getY() + 60, 106, 132 });
        setChoiceBounds ("mod_shape", {
            movement.getX() + 12, movement.getY() + 215, movement.getWidth() - 24, 26 });

        setKnobBounds ("hp_hz", { tone.getX() + 8, tone.getY() + 50, 112, 132 });
        setKnobBounds ("lp_hz", { tone.getX() + 122, tone.getY() + 50, 112, 132 });
        setToggleBounds ("hp_enabled", { tone.getX() + 10, tone.getY() + 186, 110, 27 });
        setToggleBounds ("lp_enabled", { tone.getX() + 128, tone.getY() + 186, 110, 27 });
        setChoiceBounds ("analog_mode", {
            tone.getX() + 258, tone.getY() + 70, tone.getWidth() - 274, 27 });
        setToggleBounds ("lofi", { tone.getX() + 258, tone.getY() + 122, 104, 27 });
        setToggleBounds ("filter_link", {
            tone.getX() + 258, tone.getY() + 155, tone.getWidth() - 274, 27 });

        setKnobBounds ("mix", { output.getX() + 8, output.getY() + 54, 112, 132 });
        setKnobBounds ("output_db", { output.getX() + 122, output.getY() + 54, 112, 132 });
        const auto meterX = output.getX() + 250;
        const auto meterY = output.getY() + 48;
        const auto meterWidth = output.getWidth() - 264;
        const auto channelWidth = (meterWidth - 8) / 2;
        const auto meterHeight = juce::jmax (150, output.getHeight() - 64);
        leftMeterLabel.setBounds (meterX, meterY - 14, channelWidth, 12);
        rightMeterLabel.setBounds (meterX + channelWidth + 8, meterY - 14,
                                   channelWidth, 12);
        leftOutputMeter.setBounds (meterX, meterY, channelWidth, meterHeight);
        rightOutputMeter.setBounds (meterX + channelWidth + 8, meterY,
                                    channelWidth, meterHeight);
    }

private:
    struct KnobControl
    {
        juce::String id;
        std::unique_ptr<mx::MxKnob> component;
    };

    struct ChoiceControl
    {
        juce::String id;
        std::unique_ptr<mx::MxValueField> caption;
        std::unique_ptr<mx::MxComboBox> combo;
    };

    struct ToggleControl
    {
        juce::String id;
        std::unique_ptr<mx::MxToggle> component;
    };

    static void styleHeaderField (mx::MxValueField& field, juce::Font font,
                                 mx::MxValueField::TextRole textRole)
    {
        field.setTransparentBackground (true);
        field.setTextRole (textRole);
        field.setBorderSize ({});
        field.setFont (font);
        field.setJustificationType (juce::Justification::centredLeft);
    }

    std::array<mx::MxPanel*, 5> panels()
    {
        return { &timePanel, &repeatsPanel, &movementPanel, &tonePanel, &outputPanel };
    }

    mx::MxKnob& addKnob (const juce::String& id, const juce::String& label,
                         mx::KnobSize size, mx::ValueFormat format)
    {
        auto component = std::make_unique<mx::MxKnob> (state, id, label, size, format);
        component->getSlider().addListener (this);
        addAndMakeVisible (*component);
        knobs.push_back ({ id, std::move (component) });
        return *knobs.back().component;
    }

    ChoiceControl& addChoice (const juce::String& id, const juce::String& captionText,
                              const juce::StringArray& items)
    {
        auto control = std::make_unique<ChoiceControl>();
        control->id = id;
        control->caption = std::make_unique<mx::MxValueField> (captionText);
        styleCaption (*control->caption);
        control->combo = std::make_unique<mx::MxComboBox> (id);
        control->combo->addItemList (items, 1);
        control->combo->attachTo (state, id);
        addAndMakeVisible (*control->caption);
        addAndMakeVisible (*control->combo);
        choices.push_back (std::move (control));
        return *choices.back();
    }

    ToggleControl& addToggle (const juce::String& id, const juce::String& label)
    {
        auto control = std::make_unique<ToggleControl>();
        control->id = id;
        control->component = std::make_unique<mx::MxToggle> (state, id, label);
        addAndMakeVisible (*control->component);
        toggles.push_back (std::move (control));
        return *toggles.back();
    }

    mx::MxKnob* knobFor (const juce::String& id) const
    {
        const auto found = std::find_if (knobs.begin(), knobs.end(), [&id] (const auto& item)
        {
            return item.id == id;
        });
        return found == knobs.end() ? nullptr : found->component.get();
    }

    ChoiceControl* choiceFor (const juce::String& id) const
    {
        const auto found = std::find_if (choices.begin(), choices.end(), [&id] (const auto& item)
        {
            return item->id == id;
        });
        return found == choices.end() ? nullptr : found->get();
    }

    mx::MxToggle* toggleFor (const juce::String& id) const
    {
        const auto found = std::find_if (toggles.begin(), toggles.end(), [&id] (const auto& item)
        {
            return item->id == id;
        });
        return found == toggles.end() ? nullptr : (*found)->component.get();
    }

    void setKnobBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        if (auto* control = knobFor (id))
            control->setBounds (bounds);
    }

    void setChoiceBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        if (auto* control = choiceFor (id))
        {
            control->caption->setBounds (bounds.getX(), bounds.getY() - 14,
                                         bounds.getWidth(), 13);
            control->combo->setBounds (bounds);
        }
    }

    void setToggleBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        if (auto* control = toggleFor (id))
            control->setBounds (bounds);
    }

    std::array<juce::Rectangle<int>, 5> getPanelBounds() const
    {
        constexpr int margin = 14;
        constexpr int gap = 12;
        const auto contentWidth = getWidth() - margin * 2 - gap * 2;
        const auto timeWidth = static_cast<int> (std::round (contentWidth * 0.44));
        const auto repeatsWidth = static_cast<int> (std::round (contentWidth * 0.30));
        const auto movementWidth = contentWidth - timeWidth - repeatsWidth;
        constexpr int topY = 76;
        constexpr int topHeight = 270;
        constexpr int bottomY = topY + topHeight + gap;
        const auto bottomWidth = getWidth() - margin * 2 - gap;
        const auto toneWidth = static_cast<int> (std::round (bottomWidth * 0.54));
        const auto outputWidth = bottomWidth - toneWidth;
        const auto bottomHeight = getHeight() - bottomY - margin;
        return {
            juce::Rectangle<int> (margin, topY, timeWidth, topHeight),
            juce::Rectangle<int> (margin + timeWidth + gap, topY, repeatsWidth, topHeight),
            juce::Rectangle<int> (margin + timeWidth + gap + repeatsWidth + gap, topY,
                                  movementWidth, topHeight),
            juce::Rectangle<int> (margin, bottomY, toneWidth, bottomHeight),
            juce::Rectangle<int> (margin + toneWidth + gap, bottomY, outputWidth, bottomHeight)
        };
    }

    void tapTempo()
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (lastTapTime > 0.0)
        {
            const auto interval = now - lastTapTime;
            if (interval >= 200.0 && interval <= 2000.0)
            {
                processor.applyTap (interval);
                setStatusMessage ("Tap tempo updated");
            }
        }
        lastTapTime = now;
    }

    void loadFactoryPreset (int index)
    {
        if (index < 0 || index >= 7)
            return;

        processor.resetParametersToDefaults();

        using Setting = std::pair<const char*, float>;
        const std::array<std::vector<Setting>, 7> presets {{
            { { "delay_ms", 375.0f }, { "delay_right_ms", 500.0f }, { "feedback", 35.0f },
              { "mod_depth", 0.0f }, { "mod_rate", 0.35f }, { "hp_hz", 80.0f },
              { "lp_hz", 16000.0f }, { "mix", 35.0f }, { "output_db", 0.0f } },
            { { "delay_ms", 95.0f }, { "delay_right_ms", 145.0f }, { "feedback", 18.0f },
              { "mod_depth", 0.4f }, { "mod_rate", 0.2f }, { "hp_hz", 120.0f },
              { "lp_hz", 12000.0f }, { "mix", 24.0f }, { "output_db", 0.0f } },
            { { "delay_ms", 430.0f }, { "delay_right_ms", 560.0f }, { "feedback", 52.0f },
              { "mod_depth", 1.8f }, { "mod_rate", 0.22f }, { "hp_hz", 90.0f },
              { "lp_hz", 8200.0f }, { "mix", 38.0f }, { "output_db", -1.0f } },
            { { "delay_ms", 375.0f }, { "delay_right_ms", 560.0f }, { "feedback", 46.0f },
              { "mod_depth", 0.0f }, { "mod_rate", 0.3f }, { "hp_hz", 100.0f },
              { "lp_hz", 14500.0f }, { "mix", 42.0f }, { "output_db", -1.5f },
              { "ping_pong", 1.0f }, { "dual", 1.0f } },
            { { "delay_ms", 480.0f }, { "delay_right_ms", 620.0f }, { "feedback", 48.0f },
              { "mod_depth", 2.0f }, { "mod_rate", 0.16f }, { "hp_hz", 220.0f },
              { "lp_hz", 4800.0f }, { "mix", 48.0f }, { "output_db", -2.0f },
              { "analog_mode", 2.0f } },
            { { "delay_ms", 250.0f }, { "delay_right_ms", 380.0f }, { "feedback", 30.0f },
              { "mod_depth", 7.0f }, { "mod_rate", 0.45f }, { "hp_hz", 160.0f },
              { "lp_hz", 11000.0f }, { "mix", 32.0f }, { "output_db", 0.0f },
              { "mod_shape", 1.0f }, { "lofi", 1.0f } },
            { { "delay_ms", 960.0f }, { "delay_right_ms", 1200.0f }, { "feedback", 87.0f },
              { "mod_depth", 3.0f }, { "mod_rate", 0.12f }, { "hp_hz", 100.0f },
              { "lp_hz", 6500.0f }, { "mix", 43.0f }, { "output_db", -2.5f },
              { "dual", 1.0f }, { "analog_mode", 3.0f } }
        }};

        for (const auto& [id, value] : presets[static_cast<std::size_t> (index)])
            processor.setParameterValue (id, value);

        const auto syncMode = index == 3 ? 1.0f : index == 6 ? 0.0f : 2.0f;
        processor.setParameterValue ("sync_mode", syncMode);
        processor.setParameterValue ("division_left", index == 3 ? 4.0f : index == 6 ? 0.0f : 7.0f);
        processor.setParameterValue ("division_right", index == 3 ? 7.0f : index == 6 ? 1.0f : 10.0f);
        processor.setParameterValue ("ping_pong", index == 3 ? 1.0f : 0.0f);
        processor.setParameterValue ("dual", index == 3 || index == 6 ? 1.0f : 0.0f);
        processor.setParameterValue ("lofi", index == 5 ? 1.0f : 0.0f);

        lastDualState = state.getRawParameterValue ("dual")->load() >= 0.5f;
        preset.setSelectedId (index + 1, juce::dontSendNotification);
        setStatusMessage (preset.getComboBox().getText() + " loaded");
    }

    void timerCallback() override
    {
        const auto mode = selectedIndex (state.getRawParameterValue ("sync_mode")->load(), 3);
        knobFor ("delay_ms")->setEnabled (mode == 2);
        knobFor ("delay_right_ms")->setEnabled (mode == 2);
        knobFor ("tempo_bpm")->setEnabled (mode == 1);
        choiceFor ("division_left")->combo->setEnabled (mode != 2);
        choiceFor ("division_right")->combo->setEnabled (mode != 2);

        const auto dualEnabled = state.getRawParameterValue ("dual")->load() >= 0.5f;
        if (dualEnabled != lastDualState)
        {
            setStatusMessage (dualEnabled
                ? "Dual Time enabled: right delay controls are independent"
                : "Enable Dual Time to edit the right grid");
            lastDualState = dualEnabled;
        }

        updateStatusDisplay();

        const std::array<float, 2> outputLevels {
            processor.getOutputPeakLeft(), processor.getOutputPeakRight()
        };
        const auto toMeterValue = [] (float level)
        {
            const auto decibels = level <= 0.000001f
                ? -60.0f : juce::Decibels::gainToDecibels (level);
            return juce::jlimit (0.0f, 1.0f, (decibels + 60.0f) / 60.0f);
        };
        leftOutputMeter.setValue (toMeterValue (outputLevels[0]));
        rightOutputMeter.setValue (toMeterValue (outputLevels[1]));
    }

    void sliderValueChanged (juce::Slider* changedSlider) override
    {
        if (changedSlider->getName() == "delay_right_ms"
            && state.getRawParameterValue ("dual")->load() < 0.5f)
        {
            processor.setParameterValue ("dual", 1.0f);
            lastDualState = true;
            setStatusMessage ("Dual Time enabled: right delay is now active");
        }

        if (linkingFilters || state.getRawParameterValue ("filter_link")->load() < 0.5f)
            return;

        const auto changedId = changedSlider->getName();
        if (changedId != "hp_hz" && changedId != "lp_hz")
            return;

        const auto value = static_cast<float> (changedSlider->getValue());
        const bool changedHighPass = changedId == "hp_hz";
        const auto otherId = changedHighPass ? "lp_hz" : "hp_hz";
        const auto otherKnob = knobFor (otherId);
        if (otherKnob == nullptr)
            return;

        const auto previous = changedHighPass ? lastHighPass : lastLowPass;
        const auto otherValue = static_cast<float> (otherKnob->getSlider().getValue());
        const auto ratio = changedHighPass ? otherValue / std::max (previous, 20.0f)
                                           : previous / std::max (otherValue, 20.0f);
        const auto linkedValue = changedHighPass ? value * ratio
                                                 : value / std::max (ratio, 0.01f);
        linkingFilters = true;
        otherKnob->getSlider().setValue (
            juce::jlimit (20.0, 20000.0, static_cast<double> (linkedValue)));
        processor.setParameterValue (otherId,
            static_cast<float> (otherKnob->getSlider().getValue()));
        linkingFilters = false;
        lastHighPass = static_cast<float> (knobFor ("hp_hz")->getSlider().getValue());
        lastLowPass = static_cast<float> (knobFor ("lp_hz")->getSlider().getValue());
    }

    void setStatusMessage (juce::String message)
    {
        statusMessage = std::move (message);
        updateStatusDisplay();
    }

    void updateStatusDisplay()
    {
        const auto warning = state.getRawParameterValue ("feedback")->load() > 100.0f;
        const auto displayText = warning ? juce::String ("HIGH FEEDBACK") : statusMessage;
        if (status.getText() != displayText)
            status.setText (displayText, juce::dontSendNotification);
        const auto desiredColour = warning
            ? theme::ThemeColors::meterColour (1.0f, true)
            : theme::ThemeColors::text_secondary;
        if (status.findColour (juce::Label::textColourId) != desiredColour)
            status.setColour (juce::Label::textColourId, desiredColour);
    }

    DelayMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxPanel timePanel;
    mx::MxPanel repeatsPanel;
    mx::MxPanel movementPanel;
    mx::MxPanel tonePanel;
    mx::MxPanel outputPanel;
    mx::MxValueField headerTitle;
    mx::MxValueField headerSubtitle;
    mx::MxValueField headerAccent;
    mx::MxValueField status;
    mx::MxValueField presetLabel;
    mx::MxComboBox preset { "factory_presets" };
    mx::MxButton tapButton { "TAP TEMPO" };
    mx::MxButton resetButton { "RESET" };
    mx::MxMeter leftOutputMeter;
    mx::MxMeter rightOutputMeter;
    mx::MxValueField leftMeterLabel;
    mx::MxValueField rightMeterLabel;
    std::vector<KnobControl> knobs;
    std::vector<std::unique_ptr<ChoiceControl>> choices;
    std::vector<std::unique_ptr<ToggleControl>> toggles;
    double lastTapTime = 0.0;
    juce::String statusMessage;
    float lastHighPass = 80.0f;
    float lastLowPass = 16000.0f;
    bool lastDualState = false;
    bool linkingFilters = false;
};
}

std::unique_ptr<juce::AudioProcessorEditor> createDelayMasterEditor (
    DelayMasterProcessor& processor)
{
    return std::make_unique<DelayMasterMxUiEditor> (processor);
}
