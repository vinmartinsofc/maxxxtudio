#include "NativeEffectProcessors.h"

#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxLayoutTokens.h"
#include "MxMeterBar.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "Fonts.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
const juce::StringArray& divisionNames()
{
    static const juce::StringArray names {
        "1/32", "1/32 dotted", "1/32 triplet",
        "1/16", "1/16 dotted", "1/16 triplet",
        "1/8", "1/8 dotted", "1/8 triplet",
        "1/4", "1/4 dotted", "1/4 triplet",
        "1/2", "1/2 dotted", "1/2 triplet",
        "1 bar", "1 bar dotted", "1 bar triplet",
        "2 bars", "4 bars"
    };
    return names;
}

const juce::StringArray& rateUnitNames()
{
    static const juce::StringArray names { "Hz", "ms" };
    return names;
}

constexpr std::array<double, 20> divisionBeats {
    0.125, 0.1875, 1.0 / 12.0,
    0.25, 0.375, 1.0 / 6.0,
    0.5, 0.75, 1.0 / 3.0,
    1.0, 1.5, 2.0 / 3.0,
    2.0, 3.0, 4.0 / 3.0,
    4.0, 6.0, 8.0 / 3.0,
    8.0, 16.0
};

const juce::StringArray& loopNames()
{
    static const juce::StringArray names { "1x", "2x", "4x" };
    return names;
}

const juce::StringArray& triggerNames()
{
    static const juce::StringArray names { "Free", "MIDI", "Audio", "Follower" };
    return names;
}

const juce::StringArray& timingNames()
{
    static const juce::StringArray names { "Sync", "Free" };
    return names;
}

const char* factoryPresetJson = R"json([
 {"name":"Kick Gap 1/16","division":3,"points":[[0,0.12,0],[0.06,0.08,-0.2],[0.30,0.96,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/8","division":6,"points":[[0,0.10,0],[0.05,0.08,-0.2],[0.38,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/4","division":9,"points":[[0,0.10,0],[0.04,0.08,-0.2],[0.44,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/2","division":12,"points":[[0,0.10,0],[0.03,0.08,-0.2],[0.48,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1 Bar","division":15,"points":[[0,0.10,0],[0.02,0.08,-0.2],[0.52,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/16 Dotted","division":4,"points":[[0,0.12,0],[0.06,0.08,-0.2],[0.30,0.96,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/16 Triplet","division":5,"points":[[0,0.12,0],[0.06,0.08,-0.2],[0.30,0.96,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/8 Dotted","division":7,"points":[[0,0.10,0],[0.05,0.08,-0.2],[0.38,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/8 Triplet","division":8,"points":[[0,0.10,0],[0.05,0.08,-0.2],[0.38,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/4 Dotted","division":10,"points":[[0,0.10,0],[0.04,0.08,-0.2],[0.44,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/4 Triplet","division":11,"points":[[0,0.10,0],[0.04,0.08,-0.2],[0.44,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/2 Dotted","division":13,"points":[[0,0.10,0],[0.03,0.08,-0.2],[0.48,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1/2 Triplet","division":14,"points":[[0,0.10,0],[0.03,0.08,-0.2],[0.48,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1 Bar Dotted","division":16,"points":[[0,0.10,0],[0.02,0.08,-0.2],[0.52,0.98,0.55],[1,1,0]]},
 {"name":"Kick Gap 1 Bar Triplet","division":17,"points":[[0,0.10,0],[0.02,0.08,-0.2],[0.52,0.98,0.55],[1,1,0]]},
 {"name":"Gate / Trance","division":6,"points":[[0,1,0],[0.46,1,0],[0.47,0.08,0],[0.72,0.08,0],[0.73,1,0],[1,1,0]]},
 {"name":"Half Time","division":12,"points":[[0,0.12,0],[0.08,0.12,0],[0.10,1,0.4],[0.5,1,0],[0.52,0.12,0],[1,0.12,0]]},
 {"name":"Stutter","division":6,"points":[[0,1,0],[0.20,1,0],[0.21,0.06,0],[0.32,0.06,0],[0.33,1,0],[0.53,1,0],[0.54,0.06,0],[0.65,0.06,0],[0.66,1,0],[1,1,0]]},
 {"name":"Sidechain Bounce","division":9,"points":[[0,0.06,0],[0.04,0.03,-0.4],[0.22,0.42,0.2],[0.52,0.86,0.55],[1,1,0]]},
 {"name":"Sine","division":15,"points":[[0,0.5,0],[0.125,0.85,0],[0.25,1,0],[0.375,0.85,0],[0.5,0.5,0],[0.625,0.15,0],[0.75,0,0],[0.875,0.15,0],[1,0.5,0]]},
 {"name":"Triangle","division":15,"points":[[0,0,0],[0.5,1,0],[1,0,0]]},
 {"name":"Rising Saw","division":15,"points":[[0,0,0],[1,1,0]]},
 {"name":"Falling Saw","division":15,"points":[[0,1,0],[1,0,0]]},
 {"name":"Square","division":15,"points":[[0,1,0],[0.499,1,0],[0.5,0,0],[1,0,0]]}
])json";

juce::String parameterString (juce::AudioProcessorValueTreeState& state,
                              const juce::String& id, const juce::String& fallback = {})
{
    if (auto* value = state.getRawParameterValue (id))
        return juce::String (value->load (std::memory_order_relaxed), 3);
    return fallback;
}

class ChainShapeEditorController final
{
public:
    ChainShapeEditorController (ChainMasterProcessor& source, mx::MxGlassDisplay& target)
        : processor (source), display (target)
    {
        display.setMouseCursor (juce::MouseCursor::CrosshairCursor);
        display.setSkin (mx::MxSkin::currentAppTheme());
        display.setContentPainter ([this] (juce::Graphics& g, juce::Rectangle<float> area)
        {
            paintContent (g, area);
        });
        display.onMouseDown = [this] (const juce::MouseEvent& event) { handleMouseDown (event); };
        display.onMouseDrag = [this] (const juce::MouseEvent& event) { handleMouseDrag (event); };
        display.onMouseWheelMove = [this] (
            const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
        {
            handleMouseWheel (event, wheel);
        };
    }

    ~ChainShapeEditorController()
    {
        display.setContentPainter ({});
        display.onMouseDown = {};
        display.onMouseDrag = {};
        display.onMouseWheelMove = {};
    }

    void setSnapEnabled (bool enabled) { snapEnabled = enabled; }
    void setClipboard (std::vector<ChainMasterProcessor::ShapeNode> nodes)
    {
        clipboard = std::move (nodes);
    }
    const std::vector<ChainMasterProcessor::ShapeNode>& getClipboard() const { return clipboard; }
    void invert()
    {
        auto nodes = processor.getShape();
        for (auto& node : nodes)
            node.y = 1.0f - node.y;
        processor.setShape (nodes);
        display.repaint();
    }
    void flip()
    {
        auto nodes = processor.getShape();
        std::reverse (nodes.begin(), nodes.end());
        for (auto& node : nodes)
            node.x = 1.0f - node.x;
        std::sort (nodes.begin(), nodes.end(), [] (const auto& a, const auto& b) { return a.x < b.x; });
        processor.setShape (nodes);
        display.repaint();
    }
    void shift()
    {
        auto nodes = processor.getShape();
        constexpr float offset = 1.0f / 16.0f;
        std::vector<ChainMasterProcessor::ShapeNode> shifted;
        shifted.reserve (nodes.size());
        for (const auto& node : nodes)
        {
            auto x = std::fmod (node.x + offset, 1.0f);
            if (x < 0.0f)
                x += 1.0f;
            shifted.push_back ({ x, node.y, node.tension });
        }
        std::sort (shifted.begin(), shifted.end(), [] (const auto& a, const auto& b) { return a.x < b.x; });
        processor.setShape (shifted);
        display.repaint();
    }
    void paste()
    {
        if (! clipboard.empty())
            processor.setShape (clipboard);
        display.repaint();
    }

private:
    void paintContent (juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        const auto& skin = display.getSkin();
        auto plot = bounds.reduced (6.0f, 5.0f);
        for (int step = 0; step <= 8; ++step)
        {
            const float x = plot.getX() + plot.getWidth() * step / 8.0f;
            const float y = plot.getY() + plot.getHeight() * step / 4.0f;
            g.setColour (skin.textSecondary.withAlpha (step % 2 == 0 ? 0.17f : 0.09f));
            g.drawVerticalLine (static_cast<int> (x), plot.getY(), plot.getBottom());
            if (step <= 4)
                g.drawHorizontalLine (static_cast<int> (y), plot.getX(), plot.getRight());
        }

        const auto nodes = processor.getShape();
        juce::Path envelope;
        envelope.startNewSubPath (plot.getX(), plot.getBottom());
        for (int sample = 0; sample <= 256; ++sample)
        {
            const float phaseValue = static_cast<float> (sample) / 256.0f;
            const float value = processor.shapeValueAt (phaseValue);
            envelope.lineTo (plot.getX() + phaseValue * plot.getWidth(),
                             plot.getBottom() - value * plot.getHeight());
        }
        envelope.lineTo (plot.getRight(), plot.getBottom());
        envelope.closeSubPath();
        g.setColour (skin.accent.withAlpha (0.18f));
        g.fillPath (envelope);
        g.setColour (skin.accent);
        juce::Path line;
        for (int sample = 0; sample <= 256; ++sample)
        {
            const float phaseValue = static_cast<float> (sample) / 256.0f;
            const auto point = juce::Point<float> (
                plot.getX() + phaseValue * plot.getWidth(),
                plot.getBottom() - processor.shapeValueAt (phaseValue) * plot.getHeight());
            sample == 0 ? line.startNewSubPath (point) : line.lineTo (point);
        }
        g.strokePath (line, juce::PathStrokeType (2.0f));

        const float playhead = processor.phase();
        const float playheadX = plot.getX() + playhead * plot.getWidth();
        g.setColour (mx::MxSkin::lavaAmber.withAlpha (0.92f));
        g.drawVerticalLine (juce::roundToInt (playheadX), plot.getY(), plot.getBottom());
        for (std::size_t index = 0; index < nodes.size(); ++index)
        {
            const auto& node = nodes[index];
            const auto centre = juce::Point<float> (
                plot.getX() + node.x * plot.getWidth(),
                plot.getBottom() - node.y * plot.getHeight());
            g.setColour (index == selectedNode ? mx::MxSkin::lavaAmber : skin.textPrimary);
            g.fillEllipse (centre.x - 4.0f, centre.y - 4.0f, 8.0f, 8.0f);
            g.setColour (skin.meterWell);
            g.drawEllipse (centre.x - 4.0f, centre.y - 4.0f, 8.0f, 8.0f, 1.0f);
        }

    }

    void handleMouseDown (const juce::MouseEvent& event)
    {
        auto nodes = processor.getShape();
        const auto plot = display.getContentBounds().reduced (6.0f, 5.0f);
        const float x = juce::jlimit (0.0f, 1.0f, (event.position.x - plot.getX()) / plot.getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, 1.0f - (event.position.y - plot.getY()) / plot.getHeight());
        auto nearest = nodes.size();
        float distance = 12.0f;
        for (std::size_t index = 0; index < nodes.size(); ++index)
        {
            const float dx = (nodes[index].x - x) * plot.getWidth();
            const float dy = (nodes[index].y - y) * plot.getHeight();
            const float candidate = std::sqrt (dx * dx + dy * dy);
            if (candidate < distance)
            {
                nearest = index;
                distance = candidate;
            }
        }

        if (event.mods.isRightButtonDown())
        {
            if (nearest > 0 && nearest + 1 < nodes.size())
            {
                nodes.erase (nodes.begin() + static_cast<std::ptrdiff_t> (nearest));
                processor.setShape (nodes);
            }
            display.repaint();
            return;
        }

        if (nearest == nodes.size())
        {
            if (nodes.size() >= static_cast<std::size_t> (ChainMasterProcessor::maximumShapeNodes))
                return;
            nodes.push_back ({ snap (x), y, 0.0f });
            std::sort (nodes.begin(), nodes.end(), [] (const auto& a, const auto& b) { return a.x < b.x; });
            processor.setShape (nodes);
            nodes = processor.getShape();
            nearest = static_cast<std::size_t> (std::min_element (
                nodes.begin(), nodes.end(), [x] (const auto& a, const auto& b)
                { return std::abs (a.x - x) < std::abs (b.x - x); }) - nodes.begin());
        }
        selectedNode = nearest;
        dragNode (x, y);
    }

    void handleMouseDrag (const juce::MouseEvent& event)
    {
        const auto plot = display.getContentBounds().reduced (6.0f, 5.0f);
        const float x = juce::jlimit (0.0f, 1.0f, (event.position.x - plot.getX()) / plot.getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, 1.0f - (event.position.y - plot.getY()) / plot.getHeight());
        dragNode (x, y);
    }

    void handleMouseWheel (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        auto nodes = processor.getShape();
        if (selectedNode + 1 >= nodes.size())
            return;
        nodes[selectedNode].tension = juce::jlimit (-1.0f, 1.0f,
            nodes[selectedNode].tension + wheel.deltaY * 0.15f);
        processor.setShape (nodes);
        display.repaint();
    }

    float snap (float x) const
    {
        return snapEnabled ? std::round (x * 16.0f) / 16.0f : x;
    }

    void dragNode (float x, float y)
    {
        auto nodes = processor.getShape();
        if (selectedNode >= nodes.size())
            return;
        if (selectedNode != 0 && selectedNode + 1 != nodes.size())
        {
            nodes[selectedNode].x = snap (x);
            nodes[selectedNode].y = y;
        }
        else
        {
            nodes[selectedNode].y = y;
        }
        processor.setShape (nodes);
        display.repaint();
    }

    ChainMasterProcessor& processor;
    mx::MxGlassDisplay& display;
    std::vector<ChainMasterProcessor::ShapeNode> clipboard;
    std::size_t selectedNode = 1;
    bool snapEnabled = true;
};

class ChainControlPanel final : public juce::Component
{
public:
    explicit ChainControlPanel (ChainMasterProcessor& processor)
        : processor (processor),
          depth (processor.parameters, "depth", "DEPTH", mx::KnobSize::M,
                 mx::ValueFormat::percent),
          mix (processor.parameters, "mix", "MIX", mx::KnobSize::M,
               mx::ValueFormat::percent),
          smoothing (processor.parameters, "smoothing", "SMOOTH", mx::KnobSize::M,
                     mx::ValueFormat::milliseconds),
          swing (processor.parameters, "swing", "SWING", mx::KnobSize::M),
          phaseOffset (processor.parameters, "phase", "PHASE", mx::KnobSize::M),
          threshold (processor.parameters, "threshold", "THRESH", mx::KnobSize::M,
                     mx::ValueFormat::decibels),
          freeRate (processor.parameters, "free_rate", "RATE", mx::KnobSize::M,
                    mx::ValueFormat::hertz),
          freePeriod (processor.parameters, "free_period_ms", "PERIOD", mx::KnobSize::M,
                      mx::ValueFormat::milliseconds),
          timing ("timing_mode"), division ("division"), loop ("loop_length"),
          trigger ("trigger"), rateUnit ("free_rate_unit"),
          bypass (processor.parameters, "bypass", "BYPASS"),
          snap (processor.parameters, "snap", "SNAP"),
          modeLabel ("TIME"), divisionLabel ("DIVISION"), loopLabel ("LOOP"),
          triggerLabel ("TRIGGER"), inputLabel ("IN"), outputLabel ("OUT"),
          sidechainLabel ("SC"),
          copy ("COPY"), paste ("PASTE"), invert ("INVERT"), flip ("FLIP"),
          shift ("SHIFT"), shapeEditor (processor, display)
    {
        setName ("chain_master_controls");
        const auto skin = mx::MxSkin::currentAppTheme();
        for (auto* knob : { &depth, &mix, &smoothing, &swing, &phaseOffset, &threshold, &freeRate })
        {
            knob->setSkin (skin);
            addAndMakeVisible (*knob);
        }
        freePeriod.setSkin (skin);
        addAndMakeVisible (freePeriod);
        timing.addItemList (timingNames(), 1);
        division.addItemList (divisionNames(), 1);
        loop.addItemList (loopNames(), 1);
        trigger.addItemList (triggerNames(), 1);
        rateUnit.addItemList (rateUnitNames(), 1);
        timing.attachTo (processor.parameters, "time_mode");
        division.attachTo (processor.parameters, "division");
        loop.attachTo (processor.parameters, "loop_length");
        trigger.attachTo (processor.parameters, "trigger");
        rateUnit.attachTo (processor.parameters, "free_rate_unit");
        for (auto* combo : { &timing, &division, &loop, &trigger, &rateUnit })
        {
            combo->setSkin (skin);
            addAndMakeVisible (*combo);
        }
        bypass.setSkin (skin);
        snap.setSkin (skin);
        addAndMakeVisible (bypass);
        addAndMakeVisible (snap);
        for (auto* label : { &modeLabel, &divisionLabel, &loopLabel, &triggerLabel, &rateUnitLabel })
        {
            label->setSkin (skin);
            label->setTransparentBackground (true);
            label->setTextRole (mx::MxValueField::TextRole::Secondary);
            label->setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
            label->setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (*label);
        }
        for (auto* label : { &inputLabel, &outputLabel, &sidechainLabel })
        {
            label->setSkin (skin);
            label->setTransparentBackground (true);
            label->setTextRole (mx::MxValueField::TextRole::Secondary);
            label->setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
            label->setJustificationType (juce::Justification::centred);
            addAndMakeVisible (*label);
        }
        inputMeter.setSkin (skin);
        outputMeter.setSkin (skin);
        sidechainMeter.setSkin (skin);
        addAndMakeVisible (inputMeter);
        addAndMakeVisible (outputMeter);
        addAndMakeVisible (sidechainMeter);
        rateUnit.getComboBox().onChange = [this] { updateRateUnitVisibility(); };
        updateRateUnitVisibility();

        for (auto* button : { &copy, &paste, &invert, &flip, &shift })
        {
            button->setSkin (skin);
            button->setPluginStandardStyle (true);
            addAndMakeVisible (*button);
        }
        copy.onClick = [this] { shapeEditor.setClipboard (this->processor.getShape()); };
        paste.onClick = [this] { shapeEditor.paste(); };
        invert.onClick = [this] { shapeEditor.invert(); };
        flip.onClick = [this] { shapeEditor.flip(); };
        shift.onClick = [this] { shapeEditor.shift(); };
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (mx::MxLayoutTokens::outerMargin);
        auto top = area.removeFromTop (96);
        const int knobWidth = std::max (72, top.getWidth() / 8);
        mx::MxKnob* knobs[] {
            &depth, &mix, &smoothing, &swing, &phaseOffset, &threshold, &freeRate, &freePeriod
        };
        for (int index = 0; index < 8; ++index)
            knobs[index]->setBounds (top.removeFromLeft (knobWidth));

        auto choices = area.removeFromTop (52);
        const int toggleWidth = 82;
        const int choiceWidth = (choices.getWidth() - 6 * mx::MxLayoutTokens::gap
                                 - 2 * toggleWidth) / 5;
        placeChoice (modeLabel, timing, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        placeChoice (divisionLabel, division, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        placeChoice (loopLabel, loop, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        placeChoice (triggerLabel, trigger, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        placeChoice (rateUnitLabel, rateUnit, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        bypass.setBounds (choices.removeFromLeft (toggleWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        snap.setBounds (choices.removeFromLeft (toggleWidth));

        auto actions = area.removeFromTop (mx::MxLayoutTokens::controlHeight + 4);
        const int width = actions.getWidth() / 5;
        for (auto* button : { &copy, &paste, &invert, &flip, &shift })
            button->setBounds (actions.removeFromLeft (width));

        const auto meterColumnWidth = area.getWidth() / 3;
        mx::MxValueField* captions[] { &inputLabel, &outputLabel, &sidechainLabel };
        mx::MxMeterBar* meters[] { &inputMeter, &outputMeter, &sidechainMeter };
        for (int index = 0; index < 3; ++index)
        {
            const auto x = area.getX() + index * meterColumnWidth;
            captions[index]->setBounds (x, area.getY(), meterColumnWidth,
                                        mx::MxLayoutTokens::groupLabelHeight);
            meters[index]->setBounds (x + (meterColumnWidth - mx::MxMeterBar::preferredWidth()) / 2,
                                      area.getY() + mx::MxLayoutTokens::groupLabelHeight,
                                      mx::MxMeterBar::preferredWidth(),
                                      std::max (0, area.getHeight() - mx::MxLayoutTokens::groupLabelHeight));
        }
    }

    mx::MxGlassDisplay& shapeDisplay() noexcept { return display; }
    void setSnapEnabled (bool enabled) { shapeEditor.setSnapEnabled (enabled); }
    void setLevels (float input, float output, float sidechain)
    {
        inputMeter.setValue (input);
        outputMeter.setValue (output);
        sidechainMeter.setValue (sidechain);
    }

private:
    void updateRateUnitVisibility()
    {
        const bool period = rateUnit.getSelectedId() == 2;
        freePeriod.setVisible (period);
        freeRate.setVisible (! period);
    }

    static void placeChoice (mx::MxValueField& label, mx::MxComboBox& combo,
                             juce::Rectangle<int> bounds)
    {
        label.setBounds (bounds.removeFromTop (14));
        combo.setBounds (bounds.removeFromTop (mx::MxLayoutTokens::controlHeight));
    }

    ChainMasterProcessor& processor;
    mx::MxKnob depth, mix, smoothing, swing, phaseOffset, threshold, freeRate, freePeriod;
    mx::MxComboBox timing, division, loop, trigger, rateUnit;
    mx::MxToggle bypass, snap;
    mx::MxValueField modeLabel, divisionLabel, loopLabel, triggerLabel, rateUnitLabel { "RATE UNIT" };
    mx::MxValueField inputLabel { "IN" }, outputLabel { "OUT" }, sidechainLabel { "SC" };
    mx::MxButton copy, paste, invert, flip, shift;
    mx::MxMeterBar inputMeter, outputMeter, sidechainMeter;
    mx::MxGlassDisplay display;
    ChainShapeEditorController shapeEditor;
};

class ChainMasterEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer
{
public:
    explicit ChainMasterEditor (ChainMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor), chainProcessor (processor),
          controls (processor)
    {
        shell.setTitle ("CHAIN MASTER");
        shell.setSubtitle ("VOLUME / ENVELOPE SHAPER");
        shell.setSizeClass (mx::MxSizeClass::L);
        shell.setDisplay (&controls.shapeDisplay());
        shell.setBody (controls);
        shell.setSkin (mx::MxSkin::currentAppTheme());
        shell.setDisplayHeightOverride (210);
        shell.setPresetNames (ChainMasterProcessor::factoryPresetNames());
        shell.setSelectedPresetId (1, juce::dontSendNotification);
        shell.onPresetChanged = [this] (int index)
        {
            chainProcessor.loadFactoryPreset (index);
            controls.shapeDisplay().repaint();
        };
        addAndMakeVisible (shell);
        setResizable (true, true);
        setResizeLimits (900, 590, 1500, 1000);
        setSize (900, 590);
        startTimerHz (30);
    }

    ~ChainMasterEditor() override { stopTimer(); }

    void resized() override { shell.setBounds (getLocalBounds()); }

private:
    void timerCallback() override
    {
        controls.setSnapEnabled (
            chainProcessor.parameters.getRawParameterValue ("snap")->load (std::memory_order_relaxed) >= 0.5f);
        controls.shapeDisplay().repaint();
        controls.setLevels (chainProcessor.inputLevel(), chainProcessor.outputLevel(),
                            chainProcessor.sidechainLevel());
    }

    ChainMasterProcessor& chainProcessor;
    ChainControlPanel controls;
    mx::MxPluginShell shell { "CHAIN MASTER", "VOLUME / ENVELOPE SHAPER", mx::MxSizeClass::L };
};
}

juce::AudioProcessorValueTreeState::ParameterLayout
ChainMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "depth", 1 }, "Depth", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "smoothing", 1 }, "Smoothing",
        juce::NormalisableRange<float> (0.05f, 50.0f, 0.0f, 0.35f), 2.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 }, "Bypass", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "time_mode", 1 }, "Time Mode", timingNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "division", 1 }, "Division", divisionNames(), 9));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "free_rate", 1 }, "Free Rate",
        juce::NormalisableRange<float> (0.01f, 20.0f, 0.0f, 0.35f), 2.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "free_period_ms", 1 }, "Free Period",
        juce::NormalisableRange<float> (0.1f, 60000.0f, 0.0f, 0.35f), 500.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "free_rate_unit", 1 }, "Free Rate Unit", rateUnitNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "loop_length", 1 }, "Loop Length", loopNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "swing", 1 }, "Swing",
        juce::NormalisableRange<float> (-0.5f, 0.5f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "phase", 1 }, "Phase",
        juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "trigger", 1 }, "Trigger", triggerNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "threshold", 1 }, "Threshold",
        juce::NormalisableRange<float> (-60.0f, 0.0f), -24.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "snap", 1 }, "Grid Snap", true));
    return layout;
}

ChainMasterProcessor::ChainMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "CHAIN_MASTER", createParameterLayout())
{
    shapeNodes[0] = { 0.0f, 1.0f, 0.0f };
    shapeNodes[1] = { 1.0f, 1.0f, 0.0f };
    audioShapeNodes = shapeNodes;
    loadFactoryPreset (0);
}

void ChainMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    localPhase = triggeredPhase = sidechainEnvelope = 0.0f;
    currentGain = 1.0f;
    wasAboveThreshold = false;
    displayPhase.store (0.0f, std::memory_order_relaxed);
}

float ChainMasterProcessor::evaluateShape (const ShapeNode* nodes, int count,
                                           float phaseValue) noexcept
{
    if (count < 2)
        return 1.0f;
    const float x = std::clamp (phaseValue, 0.0f, 1.0f);
    int segment = 0;
    while (segment + 1 < count - 1 && x > nodes[segment + 1].x)
        ++segment;
    const auto& first = nodes[segment];
    const auto& second = nodes[segment + 1];
    const float width = std::max (second.x - first.x, 1.0e-6f);
    float t = std::clamp ((x - first.x) / width, 0.0f, 1.0f);
    t = first.tension < 0.0f
        ? std::pow (t, 1.0f + -first.tension * 3.0f)
        : 1.0f - std::pow (1.0f - t, 1.0f + first.tension * 3.0f);
    return std::clamp (first.y + (second.y - first.y) * t, 0.0f, 1.0f);
}

std::vector<ChainMasterProcessor::ShapeNode> ChainMasterProcessor::getShape() const
{
    juce::SpinLock::ScopedLockType lock (shapeLock);
    return std::vector<ShapeNode> (shapeNodes.begin(), shapeNodes.begin() + shapeNodeCount);
}

void ChainMasterProcessor::setShape (const std::vector<ShapeNode>& newNodes)
{
    std::vector<ShapeNode> cleaned;
    cleaned.reserve (maximumShapeNodes);
    for (auto node : newNodes)
    {
        if (! std::isfinite (node.x) || ! std::isfinite (node.y) || ! std::isfinite (node.tension))
            continue;
        node.x = std::clamp (node.x, 0.0f, 1.0f);
        node.y = std::clamp (node.y, 0.0f, 1.0f);
        node.tension = std::clamp (node.tension, -1.0f, 1.0f);
        if (cleaned.size() < static_cast<std::size_t> (maximumShapeNodes))
            cleaned.push_back (node);
    }
    std::sort (cleaned.begin(), cleaned.end(),
               [] (const auto& a, const auto& b) { return a.x < b.x; });
    cleaned.erase (std::unique (cleaned.begin(), cleaned.end(),
        [] (const auto& a, const auto& b) { return std::abs (a.x - b.x) < 0.00001f; }), cleaned.end());
    if (cleaned.empty() || cleaned.front().x > 0.0001f)
    {
        if (cleaned.size() >= static_cast<std::size_t> (maximumShapeNodes))
            cleaned.pop_back();
        cleaned.insert (cleaned.begin(), { 0.0f, cleaned.empty() ? 1.0f : cleaned.front().y, 0.0f });
    }
    else
        cleaned.front().x = 0.0f;
    if (cleaned.back().x < 0.9999f)
    {
        if (cleaned.size() >= static_cast<std::size_t> (maximumShapeNodes))
            cleaned.pop_back();
        cleaned.push_back ({ 1.0f, cleaned.back().y, 0.0f });
    }
    else
        cleaned.back().x = 1.0f;
    if (cleaned.size() > static_cast<std::size_t> (maximumShapeNodes))
        cleaned.resize (maximumShapeNodes);
    juce::SpinLock::ScopedLockType lock (shapeLock);
    shapeNodeCount = static_cast<int> (cleaned.size());
    std::copy (cleaned.begin(), cleaned.end(), shapeNodes.begin());
}

float ChainMasterProcessor::shapeValueAt (float phaseValue) const
{
    juce::SpinLock::ScopedLockType lock (shapeLock);
    return evaluateShape (shapeNodes.data(), shapeNodeCount, phaseValue);
}

void ChainMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto input = getBusBuffer (buffer, true, 0);
    auto output = getBusBuffer (buffer, false, 0);
    auto sidechain = getBusBuffer (buffer, true, 1);
    if (input.getNumChannels() == 0 || output.getNumChannels() == 0)
        return;

    if (shapeLock.tryEnter())
    {
        audioShapeNodes = shapeNodes;
        audioShapeNodeCount = shapeNodeCount;
        shapeLock.exit();
    }

    const auto load = [this] (const char* id, float fallback)
    {
        auto* raw = parameters.getRawParameterValue (id);
        return raw != nullptr ? raw->load (std::memory_order_relaxed) : fallback;
    };
    const float depth = load ("depth", 1.0f);
    const float mix = load ("mix", 1.0f);
    const float smoothingMs = load ("smoothing", 2.0f);
    const bool bypass = load ("bypass", 0.0f) >= 0.5f;
    const int timeMode = juce::jlimit (0, 1, juce::roundToInt (load ("time_mode", 0.0f)));
    const int division = juce::jlimit (0, static_cast<int> (divisionBeats.size()) - 1,
                                       juce::roundToInt (load ("division", 9.0f)));
    const int loopLength = juce::jlimit (0, 2, juce::roundToInt (load ("loop_length", 0.0f)));
    const float swing = load ("swing", 0.0f);
    const float phaseOffset = load ("phase", 0.0f);
    const int triggerMode = juce::jlimit (0, 3, juce::roundToInt (load ("trigger", 0.0f)));
    const float thresholdGain = juce::Decibels::decibelsToGain (load ("threshold", -24.0f));
    const int freeRateUnit = juce::jlimit (0, 1, juce::roundToInt (load ("free_rate_unit", 0.0f)));
    const float freeRate = freeRateUnit == 0 ? load ("free_rate", 2.0f)
        : 1000.0f / std::max (load ("free_period_ms", 500.0f), 0.1f);
    const float smoothingCoefficient = std::exp (-1.0f / std::max (
        1.0f, static_cast<float> (sampleRate) * std::max (smoothingMs, 0.05f) * 0.001f));
    const float sidechainCoefficient = std::exp (-1.0f / (static_cast<float> (sampleRate) * 0.005f));
    const int loopMultiplier = 1 << loopLength;
    const double cycleBeats = divisionBeats[static_cast<std::size_t> (division)] * loopMultiplier;
    double bpm = 120.0;
    juce::Optional<double> ppqStart;
    if (auto* currentPlayHead = getPlayHead())
    {
        if (auto position = currentPlayHead->getPosition())
        {
            if (auto value = position->getBpm(); value.hasValue() && *value > 0.0)
                bpm = *value;
            ppqStart = position->getPpqPosition();
        }
    }
    const double beatsPerSample = bpm / (60.0 * sampleRate);
    const int samples = input.getNumSamples();
    const float* inputLeft = input.getReadPointer (0);
    const float* inputRight = input.getNumChannels() > 1 ? input.getReadPointer (1) : inputLeft;
    const float* sideLeft = sidechain.getNumChannels() > 0 ? sidechain.getReadPointer (0) : nullptr;
    const float* sideRight = sidechain.getNumChannels() > 1 ? sidechain.getReadPointer (1) : sideLeft;
    float* outputLeft = output.getWritePointer (0);
    float* outputRight = output.getNumChannels() > 1 ? output.getWritePointer (1) : outputLeft;
    float blockInputPeak = 0.0f, blockOutputPeak = 0.0f, blockSidechainPeak = 0.0f;
    auto midiEvent = midi.begin();
    const auto midiEnd = midi.end();
    const double ratePhaseIncrement = freeRate / sampleRate;
    const double syncedPhaseIncrement = beatsPerSample / cycleBeats;

    for (int sample = 0; sample < samples; ++sample)
    {
        const float dryLeft = inputLeft[sample];
        const float dryRight = inputRight[sample];
        const float sideLevel = sideLeft != nullptr
            ? std::max (std::abs (sideLeft[sample]), std::abs (sideRight[sample])) : 0.0f;
        sidechainEnvelope = sidechainCoefficient * sidechainEnvelope
                          + (1.0f - sidechainCoefficient) * sideLevel;
        blockInputPeak = std::max (blockInputPeak, std::max (std::abs (dryLeft), std::abs (dryRight)));
        blockSidechainPeak = std::max (blockSidechainPeak, sidechainEnvelope);

        bool midiTrigger = false;
        while (midiEvent != midiEnd && (*midiEvent).samplePosition <= sample)
        {
            const auto message = (*midiEvent).getMessage();
            midiTrigger = midiTrigger || message.isNoteOn();
            ++midiEvent;
        }
        const bool aboveThreshold = sidechainEnvelope >= thresholdGain;
        const bool audioTrigger = aboveThreshold && ! wasAboveThreshold;
        wasAboveThreshold = aboveThreshold;
        if ((triggerMode == 1 && midiTrigger) || (triggerMode == 2 && audioTrigger))
            triggeredPhase = 0.0f;

        float phaseValue = 0.0f;
        if (triggerMode == 1 || triggerMode == 2)
        {
            phaseValue = triggeredPhase + phaseOffset;
            phaseValue -= std::floor (phaseValue);
            triggeredPhase += static_cast<float> (timeMode == 0 ? syncedPhaseIncrement : ratePhaseIncrement);
            if (triggeredPhase >= 1.0f)
                triggeredPhase -= std::floor (triggeredPhase);
        }
        else if (timeMode == 0 && ppqStart.hasValue())
        {
            double cyclePosition = (*ppqStart + sample * beatsPerSample) / cycleBeats + phaseOffset;
            const double cycleNumber = std::floor (cyclePosition);
            phaseValue = static_cast<float> (cyclePosition - cycleNumber);
            if (static_cast<std::int64_t> (cycleNumber) % 2 != 0)
                phaseValue += swing;
            phaseValue -= std::floor (phaseValue);
        }
        else
        {
            phaseValue = localPhase + phaseOffset;
            phaseValue -= std::floor (phaseValue);
            localPhase += static_cast<float> (ratePhaseIncrement);
            if (localPhase >= 1.0f)
                localPhase -= std::floor (localPhase);
        }
        displayPhase.store (phaseValue, std::memory_order_relaxed);

        float effectiveDepth = depth;
        if (triggerMode == 3)
            effectiveDepth *= juce::jlimit (0.0f, 1.0f, sidechainEnvelope);
        const float shapeValue = evaluateShape (audioShapeNodes.data(), audioShapeNodeCount, phaseValue);
        const float targetGain = 1.0f - effectiveDepth * (1.0f - shapeValue);
        currentGain = smoothingCoefficient * currentGain + (1.0f - smoothingCoefficient) * targetGain;
        const float wetLeft = dryLeft * (bypass ? 1.0f : currentGain);
        const float wetRight = dryRight * (bypass ? 1.0f : currentGain);
        outputLeft[sample] = dryLeft + (wetLeft - dryLeft) * mix;
        outputRight[sample] = dryRight + (wetRight - dryRight) * mix;
        blockOutputPeak = std::max (blockOutputPeak,
            std::max (std::abs (outputLeft[sample]), std::abs (outputRight[sample])));
    }

    inputPeak.store (blockInputPeak, std::memory_order_relaxed);
    outputPeak.store (blockOutputPeak, std::memory_order_relaxed);
    sidechainPeak.store (blockSidechainPeak, std::memory_order_relaxed);
}

juce::StringArray ChainMasterProcessor::factoryPresetNames()
{
    juce::StringArray names;
    const auto parsed = juce::JSON::parse (factoryPresetJson);
    if (auto* presets = parsed.getArray())
        for (const auto& preset : *presets)
            names.add (preset.getProperty ("name", {}).toString());
    return names;
}

bool ChainMasterProcessor::applyPresetData (const juce::var& data)
{
    auto* object = data.getDynamicObject();
    if (object == nullptr)
        return false;
    const auto* points = object->getProperty ("points").getArray();
    if (points == nullptr || points->size() < 2 || points->size() > maximumShapeNodes)
        return false;
    std::vector<ShapeNode> nodes;
    nodes.reserve (points->size());
    for (const auto& pointValue : *points)
    {
        const auto* point = pointValue.getArray();
        if (point == nullptr || point->size() < 2)
            return false;
        nodes.push_back ({ static_cast<float> ((*point)[0]),
                           static_cast<float> ((*point)[1]),
                           point->size() > 2 ? static_cast<float> ((*point)[2]) : 0.0f });
    }
    setShape (nodes);
    const int division = juce::jlimit (0, static_cast<int> (divisionBeats.size()) - 1,
        static_cast<int> (object->getProperty ("division")));
    if (auto* parameter = parameters.getParameter ("division"))
        parameter->setValueNotifyingHost (static_cast<float> (division)
                                          / static_cast<float> (divisionBeats.size() - 1));
    return true;
}

void ChainMasterProcessor::loadFactoryPreset (int index)
{
    const auto parsed = juce::JSON::parse (factoryPresetJson);
    const auto* presets = parsed.getArray();
    if (presets == nullptr || index < 0 || index >= presets->size())
        return;
    applyPresetData ((*presets)[index]);
}

void ChainMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();
    auto xml = state.createXml();
    if (xml == nullptr)
        return;
    auto* shape = xml->createNewChildElement ("SHAPE");
    for (const auto& node : getShape())
    {
        auto* element = shape->createNewChildElement ("NODE");
        element->setAttribute ("x", node.x);
        element->setAttribute ("y", node.y);
        element->setAttribute ("tension", node.tension);
    }
    juce::MemoryOutputStream stream (destination, false);
    xml->writeTo (stream);
}

void ChainMasterProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size <= 0)
        return;
    auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (
        static_cast<const char*> (data), size));
    if (xml == nullptr)
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (state.isValid())
        parameters.replaceState (state);
    if (auto* shape = xml->getChildByName ("SHAPE"))
    {
        std::vector<ShapeNode> nodes;
        for (auto* node = shape->getFirstChildElement(); node != nullptr; node = node->getNextElement())
            if (node->hasTagName ("NODE"))
                nodes.push_back ({ static_cast<float> (node->getDoubleAttribute ("x")),
                                   static_cast<float> (node->getDoubleAttribute ("y")),
                                   static_cast<float> (node->getDoubleAttribute ("tension")) });
        if (! nodes.empty())
            setShape (nodes);
    }
}

juce::AudioProcessorEditor* ChainMasterProcessor::createEditor()
{
    return new ChainMasterEditor (*this);
}
