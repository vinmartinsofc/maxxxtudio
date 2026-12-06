#include "DelayMasterEditor.h"

#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxMeter.h"
#include "MxPanel.h"
#include "MxSkin.h"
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
          title ("DELAY MASTER  /  STEREO ECHO ENGINE"),
          timePanel ("TIME", "FREE, HOST OR TEMPO GRID"),
          repeatsPanel ("REPEATS", "FEEDBACK AND STEREO"),
          movementPanel ("MOVEMENT", "LFO MODULATION"),
          tonePanel ("TONE", "SHAPE THE ECHO RETURNS"),
          outputPanel ("OUTPUT", "LEVEL AND STEREO METER"),
          preset ("factory_presets"),
          tapButton ("TAP TEMPO"),
          resetButton ("RESET"),
          leftMeter (20),
          rightMeter (20)
    {
        setSize (1000, 620);
        setResizable (false, false);
        setBufferedToImage (true);

        title.setTransparentBackground (true);
        title.setTextRole (mx::MxValueField::TextRole::Primary);
        addAndMakeVisible (title);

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
        addToggle ("invert_left", "INVERT L");
        addToggle ("invert_right", "INVERT R");
        addToggle ("hp_enabled", "HP ACTIVE");
        addToggle ("lp_enabled", "LP ACTIVE");
        addToggle ("lofi", "LO-FI");
        addToggle ("filter_link", "LINK FILTERS");

        preset.addItemList ({
            "INIT", "SHORT ROOM SLAP", "SOFT TAPE", "STEREO BOUNCE",
            "DARK DUB", "MODULATED GLASS", "LONG BLOOM"
        }, 1);
        preset.setSelectedId (1, juce::dontSendNotification);
        preset.getComboBox().onChange = [this] { loadFactoryPreset (preset.getSelectedId() - 1); };
        addAndMakeVisible (preset);

        tapButton.onClick = [this] { tapTempo(); };
        resetButton.onClick = [this] { loadFactoryPreset (0); };
        addAndMakeVisible (tapButton);
        addAndMakeVisible (resetButton);

        status.setText ("READY", juce::dontSendNotification);
        status.setTextRole (mx::MxValueField::TextRole::Secondary);
        addAndMakeVisible (status);

        leftMeter.setName ("output_meter_left");
        rightMeter.setName ("output_meter_right");
        leftLabel.setText ("L", juce::dontSendNotification);
        rightLabel.setText ("R", juce::dontSendNotification);
        leftLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        rightLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        addAndMakeVisible (leftLabel);
        addAndMakeVisible (rightLabel);
        addAndMakeVisible (leftMeter);
        addAndMakeVisible (rightMeter);

        echoDisplay.setContentPainter ([this] (juce::Graphics& graphics, juce::Rectangle<float> area)
        {
            drawEchoTimeline (graphics, area);
        });
        addAndMakeVisible (echoDisplay);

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
        graphics.fillAll (mx::MxSkin::current().panelBottom);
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

        title.setBounds (20, 15, 420, 30);
        preset.setBounds (getWidth() - 455, 16, 178, 30);
        tapButton.setBounds (getWidth() - 267, 16, 128, 30);
        resetButton.setBounds (getWidth() - 129, 16, 98, 30);
        status.setBounds (getWidth() - 455, 47, 420, 22);

        setKnobBounds ("delay_ms", { time.getX() + 8, time.getY() + 67, 100, 140 });
        setKnobBounds ("delay_right_ms", { time.getX() + 110, time.getY() + 67, 100, 140 });
        setKnobBounds ("tempo_bpm", { time.getRight() - 108, time.getY() + 67, 100, 140 });
        setComboBounds ("sync_mode", { time.getX() + 14, time.getY() + 42, 172, 28 });
        setComboBounds ("division_left", { time.getX() + 14, time.getY() + 215,
                                           (time.getWidth() - 40) / 2, 28 });
        setComboBounds ("division_right", { time.getX() + 26 + (time.getWidth() - 40) / 2,
                                            time.getY() + 215, (time.getWidth() - 40) / 2, 28 });

        setKnobBounds ("feedback", { repeats.getX() + (repeats.getWidth() - 120) / 2,
                                     repeats.getY() + 49, 120, 156 });
        setToggleBounds ("dual", { repeats.getX() + 12, repeats.getY() + 184, 116, 28 });
        setToggleBounds ("ping_pong", { repeats.getX() + 132, repeats.getY() + 184,
                                        repeats.getWidth() - 144, 28 });
        setToggleBounds ("invert_left", { repeats.getX() + 12, repeats.getY() + 218,
                                          (repeats.getWidth() - 32) / 2, 28 });
        setToggleBounds ("invert_right", { repeats.getX() + 20 + (repeats.getWidth() - 32) / 2,
                                           repeats.getY() + 218, (repeats.getWidth() - 32) / 2, 28 });

        setKnobBounds ("mod_depth", { movement.getX() + 5, movement.getY() + 49, 104, 139 });
        setKnobBounds ("mod_rate", { movement.getRight() - 109, movement.getY() + 49, 104, 139 });
        setComboBounds ("mod_shape", { movement.getX() + 12, movement.getY() + 188,
                                       movement.getWidth() - 24, 27 });
        echoDisplay.setBounds (movement.getX() + 12, movement.getY() + 219,
                               movement.getWidth() - 24, 42);

        setKnobBounds ("hp_hz", { tone.getX() + 8, tone.getY() + 49, 112, 137 });
        setKnobBounds ("lp_hz", { tone.getX() + 126, tone.getY() + 49, 112, 137 });
        setToggleBounds ("hp_enabled", { tone.getX() + 8, tone.getY() + 186, 112, 28 });
        setToggleBounds ("lp_enabled", { tone.getX() + 126, tone.getY() + 186, 112, 28 });
        setComboBounds ("analog_mode", { tone.getX() + 254, tone.getY() + 58,
                                         tone.getWidth() - 268, 29 });
        setToggleBounds ("lofi", { tone.getX() + 254, tone.getY() + 112, 100, 28 });
        setToggleBounds ("filter_link", { tone.getX() + 254, tone.getY() + 148,
                                          tone.getWidth() - 268, 28 });

        setKnobBounds ("mix", { output.getX() + 8, output.getY() + 48, 112, 140 });
        setKnobBounds ("output_db", { output.getX() + 126, output.getY() + 48, 112, 140 });
        leftLabel.setBounds (output.getX() + 259, output.getY() + 44, 44, 20);
        rightLabel.setBounds (output.getX() + 317, output.getY() + 44, 44, 20);
        leftMeter.setBounds (output.getX() + 259, output.getY() + 64, 44, output.getHeight() - 76);
        rightMeter.setBounds (output.getX() + 317, output.getY() + 64, 44, output.getHeight() - 76);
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
        control->label->setVisible (id != "sync_mode");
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
        status.setText (preset.getComboBox().getText() + " LOADED", juce::dontSendNotification);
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
        echoDisplay.repaint();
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
        leftMeter.setValue ((peakHoldDb[0] + 60.0f) / 60.0f);
        rightMeter.setValue ((peakHoldDb[1] + 60.0f) / 60.0f);
    }

    void drawEchoTimeline (juce::Graphics& graphics, juce::Rectangle<float> area)
    {
        const auto skin = mx::MxSkin::current();
        graphics.setColour (skin.trackDim.withAlpha (0.7f));
        graphics.drawHorizontalLine (juce::roundToInt (area.getY() + area.getHeight() * 0.35f),
                                     area.getX() + 4.0f, area.getRight() - 4.0f);
        graphics.drawHorizontalLine (juce::roundToInt (area.getY() + area.getHeight() * 0.72f),
                                     area.getX() + 4.0f, area.getRight() - 4.0f);

        const auto feedback = state.getRawParameterValue ("feedback")->load() / 100.0f;
        const auto dual = state.getRawParameterValue ("dual")->load() >= 0.5f;
        const auto leftDelay = state.getRawParameterValue ("delay_ms")->load();
        const auto rightDelay = state.getRawParameterValue ("delay_right_ms")->load();
        const auto drawChannel = [&] (float delay, float y, juce::Colour colour)
        {
            const auto interval = juce::jlimit (0.0f, 1.0f, delay / 3500.0f);
            for (int repeat = 1; repeat <= 5; ++repeat)
            {
                const auto x = area.getX() + 5.0f
                             + juce::jlimit (0.0f, 1.0f, interval * repeat)
                                   * (area.getWidth() - 10.0f);
                const auto brightness = std::pow (juce::jlimit (0.0f, 1.0f, feedback),
                                                   static_cast<float> (repeat - 1));
                graphics.setColour (colour.withAlpha (juce::jmax (0.18f, brightness)));
                graphics.fillEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f);
            }
        };
        drawChannel (leftDelay, area.getY() + area.getHeight() * 0.35f, skin.accentStart);
        drawChannel (dual ? rightDelay : leftDelay,
                     area.getY() + area.getHeight() * 0.72f, skin.accentEnd);
    }

    DelayMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxValueField title;
    mx::MxPanel timePanel, repeatsPanel, movementPanel, tonePanel, outputPanel;
    std::vector<std::unique_ptr<mx::MxKnob>> knobs;
    std::vector<std::unique_ptr<ComboControl>> combos;
    std::vector<std::unique_ptr<mx::MxToggle>> toggles;
    mx::MxComboBox preset;
    mx::MxButton tapButton, resetButton;
    mx::MxValueField status, leftLabel { "L" }, rightLabel { "R" };
    mx::MxMeter leftMeter, rightMeter;
    mx::MxGlassDisplay echoDisplay;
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
