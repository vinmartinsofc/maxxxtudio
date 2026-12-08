#include "PanMasterEditor.h"

#include "Fonts.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxPanel.h"
#include "MxSkin.h"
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

class PanMasterEditor final : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit PanMasterEditor (PanMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          state (effect.getParameters()),
          title ("PAN MASTER"),
          subtitle ("RHYTHMIC STEREO MOTION"),
          motionPanel ("MOTION", "LFO, RHYTHM OR RANDOM"),
          fieldPanel ("STEREO FIELD", "OFFSET, WIDTH AND RESPONSE"),
          displayPanel ("PAN TRACE", "LIVE POSITION"),
          patternPanel ("PATTERN", "EDIT EACH STEP WITH THE KNOBS"),
          detectorPanel ("INPUT FOLLOW", "DYNAMICS AND TRIGGER FILTER"),
          presetLabel ("FACTORY"),
          preset ("pan_master_factory_presets"),
          manualTrigger ("MANUAL TRIGGER"),
          resetButton ("RESET")
    {
        setSize (1100, 680);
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

        for (auto* panel : { &motionPanel, &fieldPanel, &displayPanel, &patternPanel, &detectorPanel })
            addAndMakeVisible (*panel);

        addCombo ("mode", "MOVEMENT", {
            "LFO", "RHYTHM STEP", "RHYTHM SHAPE", "RANDOM", "RANDOM STEP", "PING PONG"
        });
        addCombo ("shape", "LFO SHAPE", {
            "SINE", "TRIANGLE", "SQUARE", "RAMP UP", "RAMP DOWN"
        });
        addCombo ("clock_mode", "CLOCK", { "FREE", "HOST" });
        addCombo ("division", "RHYTHM", {
            "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
            "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16",
            "1/16 triplet", "1/32"
        });
        addKnob ("rate_hz", "RATE", mx::KnobSize::S, mx::ValueFormat::hertz);
        addKnob ("tempo_bpm", "BPM / FALLBACK", mx::KnobSize::S, mx::ValueFormat::bpm);
        addKnob ("offset_deg", "OFFSET", mx::KnobSize::M, mx::ValueFormat::number);
        addKnob ("width_deg", "WIDTH", mx::KnobSize::M, mx::ValueFormat::number);
        addKnob ("smoothing_ms", "SMOOTH", mx::KnobSize::M, mx::ValueFormat::milliseconds);

        for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
            addKnob ("step_" + juce::String (step + 1),
                     juce::String ("STEP ") + juce::String (step + 1),
                     mx::KnobSize::S, mx::ValueFormat::normalizedPercent);

        addCombo ("dynamics_mode", "FOLLOW", { "OFF", "ENVELOPE", "GATE" });
        addCombo ("filter_type", "DETECTOR FILTER", { "OFF", "HIGH-PASS", "LOW-PASS" });
        addCombo ("trigger_divider", "TRIGGER DIVIDER", {
            "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"
        });
        addKnob ("threshold_db", "THRESHOLD", mx::KnobSize::S, mx::ValueFormat::decibels);
        addKnob ("attack_ms", "ATTACK", mx::KnobSize::S, mx::ValueFormat::milliseconds);
        addKnob ("release_ms", "RELEASE", mx::KnobSize::S, mx::ValueFormat::milliseconds);
        addKnob ("filter_cutoff_hz", "CUTOFF", mx::KnobSize::S, mx::ValueFormat::hertz);
        addKnob ("rate_mod_octaves", "RATE MOD", mx::KnobSize::S, mx::ValueFormat::number);
        addKnob ("width_mod_percent", "WIDTH MOD", mx::KnobSize::S, mx::ValueFormat::percent);
        addKnob ("offset_mod_deg", "OFFSET MOD", mx::KnobSize::S, mx::ValueFormat::number);

        preset.addItemList ({
            "INIT", "WIDE BOUNCE", "RHYTHM STEP", "SHAPED RHYTHM", "RANDOM DRIFT",
            "TRIGGERED"
        }, 1);
        preset.setSelectedId (1, juce::dontSendNotification);
        preset.getComboBox().onChange = [this] { loadFactoryPreset (preset.getSelectedId() - 1); };
        manualTrigger.onClick = [this] { processor.triggerManual(); };
        resetButton.onClick = [this] { loadFactoryPreset (0); };
        manualTrigger.setIndicatorVisible (true);
        resetButton.setIndicatorVisible (true);
        addAndMakeVisible (presetLabel);
        addAndMakeVisible (preset);
        addAndMakeVisible (manualTrigger);
        addAndMakeVisible (resetButton);

        for (auto* display : { &panDisplay, &patternDisplay })
        {
            display->setSkin (uiSkin);
            addAndMakeVisible (*display);
        }
        panDisplay.setContentPainter ([this] (juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            drawPanTrace (graphics, bounds);
        });
        patternDisplay.setContentPainter ([this] (juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            drawPattern (graphics, bounds);
        });

        status.setTransparentBackground (true);
        status.setTextRole (mx::MxValueField::TextRole::Secondary);
        status.setFont (Fonts::label (10.0f));
        status.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (status);

        applySkin();
        resized();
        startTimerHz (30);
    }

    ~PanMasterEditor() override
    {
        stopTimer();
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
        constexpr int margin = 14;
        constexpr int gap = 12;
        constexpr int topY = 78;
        constexpr int topHeight = 270;
        constexpr int bottomY = 360;
        constexpr int bottomHeight = 306;

        motionPanel.setBounds (margin, topY, 360, topHeight);
        fieldPanel.setBounds (margin + 372, topY, 300, topHeight);
        displayPanel.setBounds (margin + 684, topY, getWidth() - margin * 2 - 684, topHeight);
        patternPanel.setBounds (margin, bottomY, 660, bottomHeight);
        detectorPanel.setBounds (margin + 660 + gap, bottomY,
                                 getWidth() - margin * 2 - 660 - gap, bottomHeight);

        title.setBounds (18, 7, 360, 28);
        subtitle.setBounds (18, 35, 430, 16);
        presetLabel.setBounds (getWidth() - 364, 13, 60, 16);
        preset.setBounds (getWidth() - 304, 8, 190, 30);
        resetButton.setBounds (getWidth() - 104, 8, 88, 30);
        status.setBounds (460, 42, getWidth() - 476, 18);

        setComboBounds ("mode", { motionPanel.getX() + 12, motionPanel.getY() + 49, 158, 27 });
        setComboBounds ("shape", { motionPanel.getX() + 184, motionPanel.getY() + 49, 164, 27 });
        setComboBounds ("clock_mode", { motionPanel.getX() + 12, motionPanel.getY() + 98, 158, 27 });
        setComboBounds ("division", { motionPanel.getX() + 184, motionPanel.getY() + 98, 164, 27 });
        setKnobBounds ("rate_hz", { motionPanel.getX() + 34, motionPanel.getY() + 145, 128, 112 });
        setKnobBounds ("tempo_bpm", { motionPanel.getX() + 198, motionPanel.getY() + 145, 128, 112 });

        setKnobBounds ("offset_deg", { fieldPanel.getX() + 2, fieldPanel.getY() + 68, 96, 142 });
        setKnobBounds ("width_deg", { fieldPanel.getX() + 102, fieldPanel.getY() + 68, 96, 142 });
        setKnobBounds ("smoothing_ms", { fieldPanel.getX() + 202, fieldPanel.getY() + 68, 96, 142 });

        manualTrigger.setBounds (displayPanel.getRight() - 154, displayPanel.getY() + 32, 140, 27);
        panDisplay.setBounds (displayPanel.getX() + 12, displayPanel.getY() + 65,
                              displayPanel.getWidth() - 24, displayPanel.getHeight() - 78);

        const int patternKnobWidth = 78;
        for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
            setKnobBounds ("step_" + juce::String (step + 1),
                           { patternPanel.getX() + 8 + step * 80, patternPanel.getY() + 44,
                             patternKnobWidth, 112 });
        patternDisplay.setBounds (patternPanel.getX() + 12, patternPanel.getY() + 169,
                                  patternPanel.getWidth() - 24, 122);

        const int detectorX = detectorPanel.getX() + 10;
        const int comboWidth = (detectorPanel.getWidth() - 32) / 3;
        setComboBounds ("dynamics_mode", { detectorX, detectorPanel.getY() + 49, comboWidth, 25 });
        setComboBounds ("filter_type", { detectorX + comboWidth + 6, detectorPanel.getY() + 49,
                                         comboWidth, 25 });
        setComboBounds ("trigger_divider", { detectorX + (comboWidth + 6) * 2,
                                             detectorPanel.getY() + 49, comboWidth, 25 });

        constexpr int detectorKnobWidth = 94;
        const int detectorKnobY = detectorPanel.getY() + 83;
        setKnobBounds ("threshold_db", { detectorPanel.getX() + 2, detectorKnobY,
                                         detectorKnobWidth, 108 });
        setKnobBounds ("attack_ms", { detectorPanel.getX() + 98, detectorKnobY,
                                      detectorKnobWidth, 108 });
        setKnobBounds ("release_ms", { detectorPanel.getX() + 194, detectorKnobY,
                                       detectorKnobWidth, 108 });
        setKnobBounds ("filter_cutoff_hz", { detectorPanel.getX() + 290, detectorKnobY,
                                             detectorKnobWidth, 108 });
        const int modY = detectorPanel.getY() + 194;
        setKnobBounds ("rate_mod_octaves", { detectorPanel.getX() + 32, modY, 100, 108 });
        setKnobBounds ("width_mod_percent", { detectorPanel.getX() + 142, modY, 100, 108 });
        setKnobBounds ("offset_mod_deg", { detectorPanel.getX() + 252, modY, 100, 108 });
    }

private:
    struct ComboControl
    {
        juce::String id;
        std::unique_ptr<mx::MxValueField> label;
        std::unique_ptr<mx::MxComboBox> combo;
    };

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
        control->label->setFont (Fonts::label (Fonts::TextTokens::controlLabel));
        control->combo = std::make_unique<mx::MxComboBox> (id);
        control->combo->addItemList (items, 1);
        control->combo->attachTo (state, id);
        addAndMakeVisible (*control->label);
        addAndMakeVisible (*control->combo);
        combos.push_back (std::move (control));
    }

    void applySkin()
    {
        for (auto* panel : { &motionPanel, &fieldPanel, &displayPanel, &patternPanel, &detectorPanel })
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
        presetLabel.setSkin (uiSkin);
        preset.setSkin (uiSkin);
        manualTrigger.setSkin (uiSkin);
        resetButton.setSkin (uiSkin);
        title.setSkin (uiSkin);
        subtitle.setSkin (uiSkin);
        status.setSkin (uiSkin);
    }

    void setKnobBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        const auto found = std::find_if (knobs.begin(), knobs.end(), [&id] (const auto& item)
        {
            return item->getName() == id;
        });
        if (found != knobs.end())
            (*found)->setBounds (bounds);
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

    void loadFactoryPreset (int index)
    {
        if (index < 0 || index >= 6)
            return;
        processor.resetParametersToDefaults();
        using Setting = std::pair<const char*, float>;
        const std::array<std::vector<Setting>, 6> settings {{
            { { "mode", 0.0f }, { "clock_mode", 0.0f }, { "rate_hz", 0.35f },
              { "shape", 0.0f }, { "offset_deg", 0.0f }, { "width_deg", 150.0f },
              { "smoothing_ms", 35.0f } },
            { { "mode", 0.0f }, { "shape", 1.0f }, { "rate_hz", 0.25f },
              { "offset_deg", 0.0f }, { "width_deg", 200.0f }, { "smoothing_ms", 110.0f } },
            { { "mode", 1.0f }, { "clock_mode", 1.0f }, { "division", 7.0f },
              { "width_deg", 190.0f }, { "smoothing_ms", 0.0f } },
            { { "mode", 2.0f }, { "clock_mode", 1.0f }, { "division", 6.0f },
              { "width_deg", 190.0f }, { "smoothing_ms", 28.0f } },
            { { "mode", 3.0f }, { "clock_mode", 1.0f }, { "division", 7.0f },
              { "width_deg", 200.0f }, { "smoothing_ms", 100.0f } },
            { { "mode", 4.0f }, { "clock_mode", 1.0f }, { "division", 7.0f },
              { "trigger_divider", 1.0f }, { "filter_type", 1.0f }, { "filter_cutoff_hz", 160.0f },
              { "threshold_db", -18.0f }, { "width_deg", 200.0f }, { "smoothing_ms", 60.0f } }
        }};

        for (const auto& [id, value] : settings[static_cast<std::size_t> (index)])
            processor.setParameterValue (id, value);

        constexpr std::array<std::array<float, PanMasterProcessor::patternStepCount>, 6> patterns {{
            {{ -1.0f, -0.5f, 0.0f, 0.5f, 1.0f, 0.5f, 0.0f, -0.5f }},
            {{ -1.0f, -0.7f, -0.3f, 0.3f, 0.7f, 1.0f, 0.3f, -0.4f }},
            {{ -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f }},
            {{ -1.0f, -0.4f, 0.4f, 1.0f, 0.4f, -0.4f, -1.0f, -0.4f }},
            {{ -0.8f, 0.6f, -0.2f, 1.0f, -0.6f, 0.3f, -1.0f, 0.7f }},
            {{ -1.0f, 0.0f, 1.0f, 0.0f, -0.7f, 0.2f, 0.8f, -0.2f }}
        }};
        for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
            processor.setParameterValue ("step_" + juce::String (step + 1),
                                         patterns[static_cast<std::size_t> (index)]
                                                 [static_cast<std::size_t> (step)]);

        constexpr std::array<const char*, 6> presetNames {
            "Init", "Wide Bounce", "Rhythm Step", "Shaped Rhythm", "Random Drift", "Triggered"
        };
        preset.setSelectedId (index + 1, juce::dontSendNotification);
        status.setText (juce::String (presetNames[static_cast<std::size_t> (index)])
                        + " loaded", juce::dontSendNotification);
    }

    void drawPanTrace (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        bounds = bounds.reduced (12.0f, 10.0f);
        if (bounds.isEmpty())
            return;
        graphics.setColour (uiSkin.plateTopHighlight.withAlpha (0.18f));
        for (int line = 0; line <= 4; ++line)
        {
            const float y = bounds.getY() + bounds.getHeight() * static_cast<float> (line) / 4.0f;
            graphics.drawHorizontalLine (static_cast<int> (y), bounds.getX(), bounds.getRight());
        }
        graphics.setColour (uiSkin.textSecondary.withAlpha (0.55f));
        graphics.drawVerticalLine (static_cast<int> (bounds.getCentreX()), bounds.getY(), bounds.getBottom());
        juce::Path trace;
        for (std::size_t index = 0; index < panHistory.size(); ++index)
        {
            const float x = bounds.getX() + bounds.getWidth()
                * static_cast<float> (index) / static_cast<float> (panHistory.size() - 1);
            const float y = bounds.getCentreY() - panHistory[index] * bounds.getHeight() * 0.46f;
            if (index == 0)
                trace.startNewSubPath (x, y);
            else
                trace.lineTo (x, y);
        }
        graphics.setColour (uiSkin.accentStart.withAlpha (0.28f));
        graphics.strokePath (trace, juce::PathStrokeType (4.0f));
        graphics.setColour (uiSkin.accentEnd);
        graphics.strokePath (trace, juce::PathStrokeType (1.7f));
        const float currentY = bounds.getCentreY()
            - processor.getCurrentPan() * bounds.getHeight() * 0.46f;
        graphics.setColour (uiSkin.indicatorColour);
        graphics.fillEllipse (bounds.getRight() - 5.0f, currentY - 5.0f, 10.0f, 10.0f);
        graphics.setColour (uiSkin.textSecondary);
        graphics.setFont (Fonts::label (Fonts::TextTokens::secondaryText));
        graphics.drawText ("L", bounds.toNearestInt().removeFromLeft (18),
                           juce::Justification::centredLeft);
        graphics.drawText ("R", bounds.toNearestInt().removeFromRight (18),
                           juce::Justification::centredRight);
    }

    void drawPattern (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        bounds = bounds.reduced (4.0f, 5.0f);
        if (bounds.isEmpty())
            return;
        for (int line = 0; line <= 4; ++line)
        {
            const float y = bounds.getY() + bounds.getHeight() * static_cast<float> (line) / 4.0f;
            graphics.setColour (uiSkin.plateTopHighlight.withAlpha (line == 2 ? 0.30f : 0.13f));
            graphics.drawHorizontalLine (static_cast<int> (y), bounds.getX(), bounds.getRight());
        }

        juce::Path path;
        for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
        {
            const float value = state.getRawParameterValue (
                ("step_" + juce::String (step + 1)).toRawUTF8())->load();
            const float x = bounds.getX() + bounds.getWidth()
                * (static_cast<float> (step) + 0.5f) / PanMasterProcessor::patternStepCount;
            const float y = bounds.getCentreY() - value * bounds.getHeight() * 0.46f;
            if (step == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
            graphics.setColour (uiSkin.textSecondary.withAlpha (0.22f));
            graphics.drawVerticalLine (static_cast<int> (x), bounds.getY(), bounds.getBottom());
            graphics.setColour (uiSkin.textPrimary);
            graphics.drawText (juce::String (step + 1),
                               juce::Rectangle<int> (static_cast<int> (x - 12.0f),
                                                     static_cast<int> (bounds.getBottom() - 15.0f),
                                                     24, 14),
                               juce::Justification::centred);
        }
        graphics.setColour (uiSkin.accentEnd);
        graphics.strokePath (path, juce::PathStrokeType (1.6f));
        const int activeStep = selectedIndex (processor.getCurrentPhase()
                                               * PanMasterProcessor::patternStepCount,
                                               PanMasterProcessor::patternStepCount);
        const float activeX = bounds.getX() + bounds.getWidth()
            * (static_cast<float> (activeStep) + 0.5f) / PanMasterProcessor::patternStepCount;
        graphics.setColour (uiSkin.indicatorColour.withAlpha (0.38f));
        graphics.fillRect (juce::Rectangle<float> (activeX - bounds.getWidth() / 16.0f,
                                                    bounds.getY(), bounds.getWidth() / 8.0f,
                                                    bounds.getHeight()));
    }

    void timerCallback() override
    {
        const int mode = selectedIndex (state.getRawParameterValue ("mode")->load(), 6);
        const int clock = selectedIndex (state.getRawParameterValue ("clock_mode")->load(), 2);
        const int dynamics = selectedIndex (state.getRawParameterValue ("dynamics_mode")->load(), 3);
        const bool patternMode = mode == 1 || mode == 2;
        if (auto* shape = comboFor ("shape"))
            shape->getComboBox().setEnabled (mode == 0);
        if (auto* division = comboFor ("division"))
            division->getComboBox().setEnabled (clock == 1);
        if (auto* rate = knobFor ("rate_hz"))
            rate->setEnabled (clock == 0);
        if (auto* tempo = knobFor ("tempo_bpm"))
            tempo->setEnabled (clock == 1);
        if (auto* divider = comboFor ("trigger_divider"))
            divider->getComboBox().setEnabled (mode == 4 || mode == 5);
        if (auto* filter = comboFor ("filter_type"))
            filter->getComboBox().setEnabled (mode == 4 || mode == 5);
        if (auto* cutoff = knobFor ("filter_cutoff_hz"))
            cutoff->setEnabled (mode == 4 || mode == 5);
        for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
            if (auto* knob = knobFor ("step_" + juce::String (step + 1)))
                knob->setEnabled (patternMode);
        for (const auto* id : { "rate_mod_octaves", "width_mod_percent", "offset_mod_deg" })
            if (auto* knob = knobFor (id))
                knob->setEnabled (dynamics != 0);

        std::move (panHistory.begin() + 1, panHistory.end(), panHistory.begin());
        panHistory.back() = processor.getCurrentPan();
        panDisplay.repaint();
        patternDisplay.repaint();
    }

    PanMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxSkin uiSkin;
    mx::MxValueField title, subtitle, status, presetLabel;
    mx::MxPanel motionPanel, fieldPanel, displayPanel, patternPanel, detectorPanel;
    mx::MxComboBox preset;
    mx::MxButton manualTrigger, resetButton;
    mx::MxGlassDisplay panDisplay, patternDisplay;
    std::vector<std::unique_ptr<mx::MxKnob>> knobs;
    std::vector<std::unique_ptr<ComboControl>> combos;
    std::array<float, 96> panHistory {};
};
}

juce::AudioProcessorEditor* createPanMasterEditor (PanMasterProcessor& processor)
{
    return new PanMasterEditor (processor);
}
