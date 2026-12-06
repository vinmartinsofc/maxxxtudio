#include "DelayMasterEditor.h"

#include "MxButton.h"
#include "MxCheckBox.h"
#include "MxComboBox.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include "MxPanel.h"
#include "MxSkin.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "Fonts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace
{
int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}

class DelayMasterEditor final : public juce::AudioProcessorEditor,
                                private juce::Slider::Listener,
                                private juce::Timer
{
public:
    explicit DelayMasterEditor (DelayMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          state (effect.getParameters()),
          title ("DELAY MASTER"),
          subtitle ("STEREO ECHO ENGINE"),
          timePanel ("TIME", "FREE, HOST OR TEMPO GRID"),
          repeatsPanel ("REPEATS", "FEEDBACK AND STEREO"),
          movementPanel ("MOVEMENT", "LFO MODULATION"),
          tonePanel ("TONE", "SHAPE THE ECHO RETURNS"),
          outputPanel ("OUTPUT", "LEVEL AND STEREO METER"),
          preset ("factory_presets"),
          tapButton ("TAP TEMPO"),
          resetButton ("RESET"),
          outputMeter (42, mx::MxMeter::Mode::stereo)
    {
        setSize (1000, 620);
        setResizable (false, false);
        setBufferedToImage (true);

        uiSkin = mx::MxSkin::current();
        uiSkin.textureOpacity = 0.12f;

        title.setTransparentBackground (true);
        title.setTextRole (mx::MxValueField::TextRole::Primary);
        title.setFont (Fonts::heading (20.0f));
        title.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (title);
        subtitle.setTransparentBackground (true);
        subtitle.setTextRole (mx::MxValueField::TextRole::Secondary);
        subtitle.setFont (Fonts::label (10.0f));
        subtitle.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (subtitle);

        for (auto* panel : { &timePanel, &repeatsPanel, &movementPanel, &tonePanel, &outputPanel })
            addAndMakeVisible (*panel);
        timePanel.setName ("time_panel");
        repeatsPanel.setName ("repeats_panel");
        movementPanel.setName ("movement_panel");
        tonePanel.setName ("tone_panel");
        outputPanel.setName ("output_panel");

        addKnob ("delay_ms", "LEFT TIME", mx::KnobSize::M, mx::ValueFormat::milliseconds);
        addKnob ("delay_right_ms", "RIGHT TIME", mx::KnobSize::M, mx::ValueFormat::milliseconds);
        addKnob ("tempo_bpm", "TEMPO", mx::KnobSize::M, mx::ValueFormat::bpm);
        addKnob ("feedback", "FEEDBACK", mx::KnobSize::M, mx::ValueFormat::percent);
        addKnob ("mod_depth", "DEPTH", mx::KnobSize::M, mx::ValueFormat::milliseconds);
        addKnob ("mod_rate", "RATE", mx::KnobSize::M, mx::ValueFormat::hertz);
        addKnob ("hp_hz", "HIGH PASS", mx::KnobSize::M, mx::ValueFormat::hertz);
        addKnob ("lp_hz", "LOW PASS", mx::KnobSize::M, mx::ValueFormat::hertz);
        addKnob ("mix", "WET / DRY", mx::KnobSize::M, mx::ValueFormat::percent);
        addKnob ("output_db", "OUTPUT", mx::KnobSize::M, mx::ValueFormat::decibels);

        addCombo ("sync_mode", "TIME MODE", { "HOST", "BPM", "MILLISECONDS" });
        addCombo ("division_left", "LEFT GRID", {
            "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
            "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16",
            "1/16 triplet", "1/32"
        });
        addCombo ("division_right", "RIGHT GRID", {
            "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
            "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16",
            "1/16 triplet", "1/32"
        });
        addCombo ("mod_shape", "LFO", { "SINE", "TRIANGLE", "SQUARE" });
        addCombo ("analog_mode", "COLOR", { "CLEAN", "WARM", "TAPE", "VALVE", "DUST" });

        addToggle ("dual", "DUAL TIME");
        addToggle ("ping_pong", "CROSS FEEDBACK");
        addCheckBox ("invert_left", "INVERT L");
        addCheckBox ("invert_right", "INVERT R");
        addCheckBox ("hp_enabled", "HP ACTIVE");
        addCheckBox ("lp_enabled", "LP ACTIVE");
        addCheckBox ("lofi", "LO-FI");
        addCheckBox ("filter_link", "LINK FILTERS");

        preset.addItemList ({
            "INIT", "SHORT ROOM SLAP", "SOFT TAPE", "STEREO BOUNCE",
            "DARK DUB", "MODULATED GLASS", "LONG BLOOM"
        }, 1);
        preset.setSelectedId (1, juce::dontSendNotification);
        preset.getComboBox().onChange = [this] { loadFactoryPreset (preset.getSelectedId() - 1); };
        addAndMakeVisible (preset);

        tapButton.onClick = [this] { tapTempo(); };
        resetButton.onClick = [this] { loadFactoryPreset (0); };
        tapButton.setIndicatorVisible (true);
        resetButton.setIndicatorVisible (true);
        addAndMakeVisible (tapButton);
        addAndMakeVisible (resetButton);

        status.setText ("Init loaded", juce::dontSendNotification);
        status.setTextRole (mx::MxValueField::TextRole::Secondary);
        status.setTransparentBackground (true);
        status.setFont (Fonts::label (10.0f));
        status.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (status);

        outputMeter.setName ("output_meter_left");
        outputMeter.setChannelLabelsVisible (false);
        leftLabel.setText ("L", juce::dontSendNotification);
        rightLabel.setText ("R", juce::dontSendNotification);
        leftLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        rightLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        leftLabel.setTransparentBackground (true);
        rightLabel.setTransparentBackground (true);
        leftLabel.setFont (Fonts::label (9.0f));
        rightLabel.setFont (Fonts::label (9.0f));
        addAndMakeVisible (leftLabel);
        addAndMakeVisible (rightLabel);
        addAndMakeVisible (outputMeter);

        if (auto* rightGrid = comboFor ("division_right"))
        {
            rightGrid->getComboBox().onChange = [this]
            {
                processor.setParameterValue ("dual", 1.0f);
                status.setText ("DUAL TIME ENABLED", juce::dontSendNotification);
            };
        }

        if (auto* rightTime = knobFor ("delay_right_ms"))
            rightTime->getSlider().addListener (this);
        if (auto* highPass = knobFor ("hp_hz"))
            highPass->getSlider().addListener (this);
        if (auto* lowPass = knobFor ("lp_hz"))
            lowPass->getSlider().addListener (this);

        applySkin();
        resized();
        startTimerHz (30);
    }

    ~DelayMasterEditor() override
    {
        stopTimer();
        for (auto& control : knobs)
            control->getSlider().removeListener (this);
    }

    void paint (juce::Graphics& graphics) override
    {
        graphics.fillAll (uiSkin.panelBottom);
        const juce::Rectangle<float> headerBounds (
            0.0f, 0.0f, static_cast<float> (getWidth()), 72.0f);
        graphics.setGradientFill (juce::ColourGradient (
            uiSkin.headerGradientTop, headerBounds.getX(), headerBounds.getY(),
            uiSkin.headerGradientBottom, headerBounds.getX(), headerBounds.getBottom(), false));
        graphics.fillRect (headerBounds);
        graphics.setColour (uiSkin.plateTopHighlight.withAlpha (0.18f));
        graphics.drawHorizontalLine (0, 0.0f, static_cast<float> (getWidth()));
        graphics.setColour (juce::Colours::black.withAlpha (0.40f));
        graphics.drawHorizontalLine (71, 0.0f, static_cast<float> (getWidth()));
    }

    void resized() override
    {
        const auto panels = getPanelBounds();
        const auto time = panels[0];
        const auto repeats = panels[1];
        const auto movement = panels[2];
        const auto tone = panels[3];
        const auto output = panels[4];

        timePanel.setBounds (time);
        repeatsPanel.setBounds (repeats);
        movementPanel.setBounds (movement);
        tonePanel.setBounds (tone);
        outputPanel.setBounds (output);

        title.setBounds (20, 7, 330, 29);
        subtitle.setBounds (20, 35, 330, 16);
        preset.setBounds (getWidth() - 540, 15, 178, 30);
        tapButton.setBounds (getWidth() - 352, 15, 128, 30);
        resetButton.setBounds (getWidth() - 214, 15, 98, 30);
        status.setBounds (getWidth() - 540, 46, 524, 20);

        setComboBounds ("sync_mode", { time.getX() + 14, time.getY() + 58, 172, 27 });
        setKnobBounds ("delay_ms", { time.getX() + 8, time.getY() + 86, 100, 140 });
        setKnobBounds ("delay_right_ms", { time.getX() + 110, time.getY() + 86, 100, 140 });
        setKnobBounds ("tempo_bpm", { time.getRight() - 108, time.getY() + 86, 100, 140 });
        setComboBounds ("division_left", { time.getX() + 14, time.getY() + 242,
                                           (time.getWidth() - 40) / 2, 28 });
        setComboBounds ("division_right", { time.getX() + 26 + (time.getWidth() - 40) / 2,
                                            time.getY() + 242, (time.getWidth() - 40) / 2, 28 });

        setKnobBounds ("feedback", { repeats.getX() + (repeats.getWidth() - 120) / 2,
                                     repeats.getY() + 42, 120, 140 });
        setToggleBounds ("dual", { repeats.getX() + 12, repeats.getY() + 184, 116, 28 });
        setToggleBounds ("ping_pong", { repeats.getX() + 132, repeats.getY() + 184,
                                        repeats.getWidth() - 144, 28 });
        setCheckBoxBounds ("invert_left", { repeats.getX() + 12, repeats.getY() + 220,
                                            (repeats.getWidth() - 32) / 2, 26 });
        setCheckBoxBounds ("invert_right", { repeats.getX() + 20 + (repeats.getWidth() - 32) / 2,
                                             repeats.getY() + 220, (repeats.getWidth() - 32) / 2, 26 });

        setKnobBounds ("mod_depth", { movement.getX() + 5, movement.getY() + 43, 104, 140 });
        setKnobBounds ("mod_rate", { movement.getRight() - 109, movement.getY() + 43, 104, 140 });
        setComboBounds ("mod_shape", { movement.getX() + 12, movement.getY() + 207,
                                       movement.getWidth() - 24, 27 });

        setKnobBounds ("hp_hz", { tone.getX() + 8, tone.getY() + 43, 112, 140 });
        setKnobBounds ("lp_hz", { tone.getX() + 126, tone.getY() + 43, 112, 140 });
        setCheckBoxBounds ("hp_enabled", { tone.getX() + 8, tone.getY() + 195, 112, 26 });
        setCheckBoxBounds ("lp_enabled", { tone.getX() + 126, tone.getY() + 195, 112, 26 });
        setComboBounds ("analog_mode", { tone.getX() + 254, tone.getY() + 58,
                                         tone.getWidth() - 268, 29 });
        setCheckBoxBounds ("lofi", { tone.getX() + 254, tone.getY() + 125, 100, 26 });
        setCheckBoxBounds ("filter_link", { tone.getX() + 356, tone.getY() + 125,
                                            tone.getWidth() - 370, 26 });

        setKnobBounds ("mix", { output.getX() + 8, output.getY() + 43, 112, 140 });
        setKnobBounds ("output_db", { output.getX() + 126, output.getY() + 43, 112, 140 });
        constexpr int meterX = 257;
        constexpr int meterWidth = 116;
        outputMeter.setBounds (output.getX() + meterX, output.getY() + 49,
                               meterWidth, output.getHeight() - 77);
        leftLabel.setBounds (output.getX() + meterX + 49,
                             output.getY() + output.getHeight() - 22, 8, 14);
        rightLabel.setBounds (output.getX() + meterX + 59,
                              output.getY() + output.getHeight() - 22, 8, 14);
    }

private:
    struct ComboControl
    {
        juce::String id;
        std::unique_ptr<mx::MxValueField> label;
        std::unique_ptr<mx::MxComboBox> combo;
    };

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

    void addKnob (const juce::String& id, const juce::String& label,
                  mx::KnobSize size, mx::ValueFormat format)
    {
        auto knob = std::make_unique<mx::MxKnob> (state, id, label, size, format);
        knob->setName (id);
        addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
    }

    void addCombo (const juce::String& id, const juce::String& label,
                   const juce::StringArray& items)
    {
        auto control = std::make_unique<ComboControl>();
        control->id = id;
        control->label = std::make_unique<mx::MxValueField> (label);
        control->label->setTransparentBackground (true);
        control->label->setTextRole (mx::MxValueField::TextRole::Secondary);
        control->label->setFont (Fonts::label (9.0f));
        control->combo = std::make_unique<mx::MxComboBox> (id);
        control->combo->addItemList (items, 1);
        control->combo->attachTo (state, id);
        if (id == "division_right")
            control->combo->getComboBox().setTooltip (
                "Choosing a right grid turns on Dual Time automatically.");
        addAndMakeVisible (*control->label);
        addAndMakeVisible (*control->combo);
        combos.push_back (std::move (control));
    }

    void addToggle (const juce::String& id, const juce::String& label)
    {
        auto toggle = std::make_unique<mx::MxToggle> (state, id, label);
        toggle->setName (id);
        if (id == "dual")
            toggle->setTooltip ("Separately control the right delay time and grid.");
        addAndMakeVisible (*toggle);
        toggles.push_back (std::move (toggle));
    }

    void addCheckBox (const juce::String& id, const juce::String& label)
    {
        auto checkBox = std::make_unique<mx::MxCheckBox> (state, id, label);
        checkBox->setName (id);
        addAndMakeVisible (*checkBox);
        checkBoxes.push_back (std::move (checkBox));
    }

    void applySkin()
    {
        for (auto* panel : { &timePanel, &repeatsPanel, &movementPanel, &tonePanel, &outputPanel })
            panel->setSkin (uiSkin);

        for (auto& knob : knobs)
        {
            knob->setSkin (uiSkin);
            knob->setLabelBelowKnob (true);
        }

        for (auto& control : combos)
        {
            control->label->setSkin (uiSkin);
            control->combo->setSkin (uiSkin);
        }

        for (auto& toggle : toggles)
            toggle->setSkin (uiSkin);
        for (auto& checkBox : checkBoxes)
            checkBox->setSkin (uiSkin);

        preset.setSkin (uiSkin);
        tapButton.setSkin (uiSkin);
        resetButton.setSkin (uiSkin);
        title.setSkin (uiSkin);
        subtitle.setSkin (uiSkin);
        status.setSkin (uiSkin);
        leftLabel.setSkin (uiSkin);
        rightLabel.setSkin (uiSkin);
        outputMeter.setSkin (uiSkin);
    }

    void setKnobBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        if (auto* knob = knobFor (id))
            knob->setBounds (bounds);
    }

    void setComboBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        const auto found = std::find_if (combos.begin(), combos.end(), [&id] (const auto& item)
        {
            return item->id == id;
        });
        if (found == combos.end())
            return;

        (*found)->label->setBounds (bounds.getX(), bounds.getY() - 14, bounds.getWidth(), 13);
        (*found)->combo->setBounds (bounds);
    }

    void setToggleBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        const auto found = std::find_if (toggles.begin(), toggles.end(), [&id] (const auto& item)
        {
            return item->getName() == id;
        });
        if (found != toggles.end())
            (*found)->setBounds (bounds);
    }

    void setCheckBoxBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        const auto found = std::find_if (checkBoxes.begin(), checkBoxes.end(),
            [&id] (const auto& item) { return item->getName() == id; });
        if (found != checkBoxes.end())
            (*found)->setBounds (bounds);
    }

    mx::MxKnob* knobFor (const juce::String& id)
    {
        const auto found = std::find_if (knobs.begin(), knobs.end(), [&id] (const auto& item)
        {
            return item->getName() == id;
        });
        return found == knobs.end() ? nullptr : found->get();
    }

    mx::MxComboBox* comboFor (const juce::String& id)
    {
        const auto found = std::find_if (combos.begin(), combos.end(), [&id] (const auto& item)
        {
            return item->id == id;
        });
        return found == combos.end() ? nullptr : (*found)->combo.get();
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
                status.setText ("TAP TEMPO UPDATED", juce::dontSendNotification);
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
        preset.setSelectedId (index + 1, juce::dontSendNotification);
        constexpr std::array<const char*, 7> presetNames {
            "Init", "Short Room Slap", "Soft Tape", "Stereo Bounce",
            "Dark Dub", "Modulated Glass", "Long Bloom"
        };
        status.setText (juce::String (presetNames[static_cast<std::size_t> (index)])
                        + " loaded", juce::dontSendNotification);
    }

    void timerCallback() override
    {
        const auto mode = selectedIndex (state.getRawParameterValue ("sync_mode")->load(), 3);
        if (auto* knob = knobFor ("delay_ms"))
            knob->setEnabled (mode == 2);
        if (auto* knob = knobFor ("delay_right_ms"))
            knob->setEnabled (mode == 2);
        if (auto* knob = knobFor ("tempo_bpm"))
            knob->setEnabled (mode == 1);
        if (auto* combo = comboFor ("division_left"))
            combo->getComboBox().setEnabled (mode != 2);
        if (auto* combo = comboFor ("division_right"))
            combo->getComboBox().setEnabled (mode != 2);
        lastHighPass = static_cast<float> (knobFor ("hp_hz")->getSlider().getValue());
        lastLowPass = static_cast<float> (knobFor ("lp_hz")->getSlider().getValue());

        const auto dualEnabled = state.getRawParameterValue ("dual")->load() >= 0.5f;
        if (dualEnabled != lastDualEnabled)
        {
            status.setText (dualEnabled ? "DUAL TIME ENABLED" : "ENABLE DUAL TIME FOR RIGHT GRID",
                            juce::dontSendNotification);
            lastDualEnabled = dualEnabled;
        }

        const auto feedbackAlert = state.getRawParameterValue ("feedback")->load() > 100.0f;
        if (feedbackAlert != lastFeedbackAlert)
        {
            if (feedbackAlert)
                status.setText ("FEEDBACK ABOVE 100%", juce::dontSendNotification);
            else
                status.setText ("READY", juce::dontSendNotification);
            lastFeedbackAlert = feedbackAlert;
        }

        updatePeakMeters();
    }

    void sliderValueChanged (juce::Slider* changedSlider) override
    {
        if (changedSlider->getName() == "delay_right_ms"
            && state.getRawParameterValue ("dual")->load() < 0.5f)
        {
            processor.setParameterValue ("dual", 1.0f);
            status.setText ("DUAL TIME ENABLED", juce::dontSendNotification);
        }

        if (linkingFilters || state.getRawParameterValue ("filter_link")->load() < 0.5f)
            return;

        const auto value = static_cast<float> (changedSlider->getValue());
        const bool changedHighPass = changedSlider->getName() == "hp_hz";
        const auto otherId = changedHighPass ? "lp_hz" : "hp_hz";
        auto* otherKnob = knobFor (otherId);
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

    void updatePeakMeters()
    {
        const std::array<float, 2> levels {
            processor.getOutputPeakLeft(), processor.getOutputPeakRight()
        };
        for (std::size_t channel = 0; channel < levels.size(); ++channel)
        {
            const auto levelDb = juce::jlimit (-60.0f, 0.0f,
                levels[channel] <= 0.000001f
                    ? -60.0f : juce::Decibels::gainToDecibels (levels[channel]));
            if (levelDb >= peakHoldDb[channel])
            {
                peakHoldDb[channel] = levelDb;
                peakHoldTicks[channel] = 24;
            }
            else if (peakHoldTicks[channel] > 0)
            {
                --peakHoldTicks[channel];
            }
            else
            {
                peakHoldDb[channel] = juce::jmax (-60.0f, peakHoldDb[channel] - 1.5f);
            }
        }
        outputMeter.setStereoLevels ((peakHoldDb[0] + 60.0f) / 60.0f,
                                     (peakHoldDb[1] + 60.0f) / 60.0f);
    }

    DelayMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxSkin uiSkin;
    mx::MxValueField title;
    mx::MxValueField subtitle;
    mx::MxPanel timePanel, repeatsPanel, movementPanel, tonePanel, outputPanel;
    std::vector<std::unique_ptr<mx::MxKnob>> knobs;
    std::vector<std::unique_ptr<ComboControl>> combos;
    std::vector<std::unique_ptr<mx::MxToggle>> toggles;
    std::vector<std::unique_ptr<mx::MxCheckBox>> checkBoxes;
    mx::MxComboBox preset;
    mx::MxButton tapButton, resetButton;
    mx::MxValueField status, leftLabel { "L" }, rightLabel { "R" };
    mx::MxMeter outputMeter;
    double lastTapTime = 0.0;
    float lastHighPass = 80.0f, lastLowPass = 16000.0f;
    std::array<float, 2> peakHoldDb { -60.0f, -60.0f };
    std::array<int, 2> peakHoldTicks {};
    bool lastDualEnabled = false;
    bool lastFeedbackAlert = false;
    bool linkingFilters = false;
};
}

juce::AudioProcessorEditor* createDelayMasterEditor (DelayMasterProcessor& processor)
{
    return new DelayMasterEditor (processor);
}
