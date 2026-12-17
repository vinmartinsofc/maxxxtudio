#include "ChainMasterEditor.h"
#include "NativeEffectProcessors.h"

#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxLavaKnobControl.h"
#include "MxLayoutTokens.h"
#include "MxPluginShell.h"
#include "MxABStateHelper.h"
#include "MxSkinManager.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxSkin.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "StereoLevelMeter.h"
#include "Fonts.h"
#include "NativePluginPresets.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numeric>
#include <vector>

namespace chainMasterOptions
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
}

namespace
{
class ChainShapeEditorController final
{
public:
    ChainShapeEditorController (ChainMasterProcessor& source, mx::MxGlassDisplay& target)
        : processor (source), display (target)
    {
        display.setMouseCursor (juce::MouseCursor::CrosshairCursor);
        display.setSkin (mx::MxSkin::current());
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
        const auto plot = bounds.reduced (
            static_cast<float> (mx::MxLayoutTokens::curvePlotInsetX),
            static_cast<float> (mx::MxLayoutTokens::curvePlotInsetY));
        const auto nodes = processor.getShape();
        std::vector<float> samples;
        samples.reserve (static_cast<std::size_t> (
            mx::MxLayoutTokens::chainCurveSampleCount + 1));
        for (int sample = 0; sample <= mx::MxLayoutTokens::chainCurveSampleCount; ++sample)
        {
            const auto phaseValue = static_cast<float> (sample)
                                  / static_cast<float> (mx::MxLayoutTokens::chainCurveSampleCount);
            samples.push_back (processor.shapeValueAt (phaseValue));
        }
        mx::drawLavaCurveDisplay (g, plot, samples, skin);

        const float playhead = processor.phase();
        const float playheadX = plot.getX() + playhead * plot.getWidth();
        g.setColour (skin.lavaGlowToken.withAlpha (0.28f));
        g.drawLine (playheadX, plot.getY(), playheadX, plot.getBottom(),
                    mx::MxLayoutTokens::curvePlayheadGlowWidth);
        g.setColour (skin.lavaAmberToken);
        g.drawLine (playheadX, plot.getY(), playheadX, plot.getBottom(),
                    mx::MxLayoutTokens::curvePlayheadStroke);
        for (std::size_t index = 0; index < nodes.size(); ++index)
        {
            const auto& node = nodes[index];
            const auto centre = juce::Point<float> (
                plot.getX() + node.x * plot.getWidth(),
                plot.getBottom() - node.y * plot.getHeight());
            const auto diameter = mx::MxLayoutTokens::curveNodeRadius * 2.0f;
            const auto nodeBounds = juce::Rectangle<float> (
                centre.x - mx::MxLayoutTokens::curveNodeRadius,
                centre.y - mx::MxLayoutTokens::curveNodeRadius,
                diameter, diameter);
            const bool selected = index == selectedNode;
            g.setColour (skin.lavaGlowToken.withAlpha (selected ? 0.24f : 0.12f));
            g.fillEllipse (nodeBounds.expanded (
                mx::MxLayoutTokens::curveNodeGlowRadius
                - mx::MxLayoutTokens::curveNodeRadius));
            g.setColour (selected ? skin.lavaAmberToken : skin.lavaOrangeToken);
            g.fillEllipse (nodeBounds);
            g.setColour (skin.meterWell);
            g.drawEllipse (nodeBounds, mx::MxLayoutTokens::curveNodeBorderWidth);
        }
    }

    void handleMouseDown (const juce::MouseEvent& event)
    {
        auto nodes = processor.getShape();
        const auto plot = display.getContentBounds().reduced (
            mx::MxLayoutTokens::curvePlotInsetX,
            mx::MxLayoutTokens::curvePlotInsetY);
        const float x = juce::jlimit (0.0f, 1.0f, (event.position.x - plot.getX()) / plot.getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, 1.0f - (event.position.y - plot.getY()) / plot.getHeight());
        auto nearest = nodes.size();
        float distance = static_cast<float> (mx::MxLayoutTokens::displayTapHitRadius);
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
        const auto plot = display.getContentBounds().reduced (
            mx::MxLayoutTokens::curvePlotInsetX,
            mx::MxLayoutTokens::curvePlotInsetY);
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

class ChainDisplayPanel final : public juce::Component
{
public:
    ChainDisplayPanel (mx::MxGlassDisplay& waveform,
                      std::array<StereoLevelMeter*,
                                 mx::MxLayoutTokens::chainMeterColumns> meterBars)
        : display (waveform), meters (meterBars)
    {
        addAndMakeVisible (display);
        const std::array<const char*, mx::MxLayoutTokens::chainMeterColumns> labels {{
            "IN", "OUT", "SC"
        }};
        const auto skin = mx::MxSkin::current();
        for (std::size_t index = 0; index < meters.size(); ++index)
        {
            auto* meter = meters[index];
            addAndMakeVisible (*meter);
            channelLabels[index].setSkin (skin);
            channelLabels[index].setTransparentBackground (true);
            channelLabels[index].setTextRole (mx::MxValueField::TextRole::Secondary);
            channelLabels[index].setFont (Fonts::label (10.0f));
            channelLabels[index].setJustificationType (juce::Justification::centred);
            channelLabels[index].setColour (juce::Label::textColourId,
                                             skin.meterScale);
            channelLabels[index].setText (labels[index], juce::dontSendNotification);
            addAndMakeVisible (channelLabels[index]);
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        const std::array<int, mx::MxLayoutTokens::chainMeterColumns> meterWidths {{
            42 + 2 + mx::MxLayoutTokens::meterWidth,
            24,
            24
        }};
        const auto meterGroupWidth =
            std::accumulate (meterWidths.begin(), meterWidths.end(), 0)
            + mx::MxLayoutTokens::chainMeterColumnGap
                * (mx::MxLayoutTokens::chainMeterColumns - 1);
        auto meterGroup = bounds.removeFromRight (meterGroupWidth);
        bounds.removeFromRight (mx::MxLayoutTokens::gap);
        display.setBounds (bounds);

        for (std::size_t index = 0; index < meters.size(); ++index)
        {
            auto column = meterGroup.removeFromLeft (meterWidths[index]);
            auto meterArea = column;
            const auto labelHeight = 14;
            auto labelRow = meterArea.removeFromTop (labelHeight);
            const auto meterCentre = index == 0
                ? static_cast<float> (column.getRight()) - 4.5f
                : static_cast<float> (column.getCentreX());
            constexpr int labelWidth = 24;
            channelLabels[index].setBounds (
                juce::roundToInt (meterCentre - labelWidth * 0.5f),
                labelRow.getY(), labelWidth, labelRow.getHeight());
            meters[index]->setBounds (meterArea);
            if (index + 1 < meters.size())
                meterGroup.removeFromLeft (mx::MxLayoutTokens::chainMeterColumnGap);
        }
    }

private:
    mx::MxGlassDisplay& display;
    std::array<StereoLevelMeter*, mx::MxLayoutTokens::chainMeterColumns> meters;
    std::array<mx::MxValueField, mx::MxLayoutTokens::chainMeterColumns> channelLabels;
};

class ChainControlPanel final : public juce::Component
{
public:
    explicit ChainControlPanel (ChainMasterProcessor& processor)
        : processor (processor),
          depth (processor.parameters, "depth", "DEPTH", mx::MxPluginKnobSize::Main,
                 mx::MxValuePill::Unit::percent, 0.0, 100.0),
          mix (processor.parameters, "mix", "MIX", mx::MxPluginKnobSize::Main,
               mx::MxValuePill::Unit::percent, 0.0, 100.0),
          smoothing (processor.parameters, "smoothing", "SMOOTH", mx::MxPluginKnobSize::Main,
                     mx::MxValuePill::Unit::milliseconds, 0.05, 50.0),
          swing (processor.parameters, "swing", "SWING", mx::MxPluginKnobSize::Main,
                 mx::MxValuePill::Unit::number, -0.5, 0.5),
          phaseOffset (processor.parameters, "phase", "PHASE", mx::MxPluginKnobSize::Main,
                       mx::MxValuePill::Unit::number, -1.0, 1.0),
          threshold (processor.parameters, "threshold", "THRESH", mx::MxPluginKnobSize::Main,
                     mx::MxValuePill::Unit::decibels, -60.0, 0.0),
          freeRate (processor.parameters, "free_rate", "RATE", mx::MxPluginKnobSize::Main,
                    mx::MxValuePill::Unit::hertz, 0.01, 20.0),
          freePeriod (processor.parameters, "free_period_ms", "PERIOD",
                      mx::MxPluginKnobSize::Main, mx::MxValuePill::Unit::milliseconds,
                      0.1, 60000.0),
          timing ("timing_mode"), division ("division"), loop ("loop_length"),
          trigger ("trigger"), rateUnit ("free_rate_unit"),
          bypass (processor.parameters, "bypass", "BYPASS"),
          snap (processor.parameters, "snap", "SNAP"),
          modeLabel ("TIME"), divisionLabel ("DIVISION"), loopLabel ("LOOP"),
          triggerLabel ("TRIGGER"),
          copy ("COPY"), paste ("PASTE"), invert ("INVERT"), flip ("FLIP"),
          shift ("SHIFT"),
          displayAndMeters (display, { &inputMeter, &outputMeter, &sidechainMeter }),
          shapeEditor (processor, display)
    {
        setName ("chain_master_controls");
        const auto skin = mx::MxSkin::current();
        for (auto* knob : { &depth, &mix, &smoothing, &swing, &phaseOffset, &threshold,
                            &freeRate, &freePeriod })
        {
            knob->setSkin (skin);
            addAndMakeVisible (*knob);
        }
        timing.addItemList (chainMasterOptions::timingNames(), 1);
        division.addItemList (chainMasterOptions::divisionNames(), 1);
        loop.addItemList (chainMasterOptions::loopNames(), 1);
        trigger.addItemList (chainMasterOptions::triggerNames(), 1);
        rateUnit.addItemList (chainMasterOptions::rateUnitNames(), 1);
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
        inputMeter.setName ("input_level_meter");
        outputMeter.setName ("output_level_meter");
        sidechainMeter.setName ("sidechain_level_meter");
        for (auto* meter : { &inputMeter, &outputMeter, &sidechainMeter })
        {
            meter->setChannelCount (1);
            meter->setChannelLabel (0, {});
        }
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
        const auto selectorHeight = mx::MxLayoutTokens::controlLabelHeight
                                  + mx::MxLayoutTokens::gap / 2
                                  + mx::MxLayoutTokens::controlHeight;
        const auto contentHeight = depth.getPreferredHeight()
                                 + mx::MxLayoutTokens::gap
                                 + selectorHeight
                                 + mx::MxLayoutTokens::gap
                                 + mx::MxLayoutTokens::controlHeight;
        area.removeFromTop (juce::jmax (
            0, (area.getHeight() - contentHeight) / 2));

        auto knobRow = area.removeFromTop (depth.getPreferredHeight());
        const int knobWidth = knobRow.getWidth() / 7;
        mx::MxLavaKnobControl* knobs[] {
            &depth, &mix, &smoothing, &swing, &phaseOffset, &threshold, &freeRate
        };
        for (int index = 0; index < 7; ++index)
            knobs[index]->setBounds (knobRow.removeFromLeft (knobWidth));
        freePeriod.setBounds (knobs[6]->getBounds());
        freePeriod.setVisible (rateUnit.getSelectedId() == 2);
        freeRate.setVisible (rateUnit.getSelectedId() != 2);

        area.removeFromTop (mx::MxLayoutTokens::gap);
        auto choices = area.removeFromTop (selectorHeight);
        const int choiceWidth = (choices.getWidth()
                                 - 4 * mx::MxLayoutTokens::gap) / 5;
        placeChoice (modeLabel, timing, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        placeChoice (divisionLabel, division, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        placeChoice (loopLabel, loop, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        placeChoice (triggerLabel, trigger, choices.removeFromLeft (choiceWidth));
        choices.removeFromLeft (mx::MxLayoutTokens::gap);
        placeChoice (rateUnitLabel, rateUnit, choices.removeFromLeft (choiceWidth));

        area.removeFromTop (mx::MxLayoutTokens::gap);
        auto actions = area.removeFromTop (mx::MxLayoutTokens::controlHeight);
        const auto actionWidth = (actions.getWidth()
                                  - 6 * mx::MxLayoutTokens::gap
                                  - mx::MxLayoutTokens::chainBypassToggleWidth
                                  - mx::MxLayoutTokens::chainSnapToggleWidth) / 5;
        for (auto* button : { &copy, &paste, &invert, &flip, &shift })
        {
            button->setBounds (actions.removeFromLeft (actionWidth));
            actions.removeFromLeft (mx::MxLayoutTokens::gap);
        }
        bypass.setBounds (actions.removeFromLeft (
            mx::MxLayoutTokens::chainBypassToggleWidth));
        actions.removeFromLeft (mx::MxLayoutTokens::gap);
        snap.setBounds (actions.removeFromLeft (
            mx::MxLayoutTokens::chainSnapToggleWidth));
    }

    mx::MxGlassDisplay& shapeDisplay() noexcept { return display; }
    ChainDisplayPanel& displayAndMetersPanel() noexcept { return displayAndMeters; }
    void setSnapEnabled (bool enabled) { shapeEditor.setSnapEnabled (enabled); }
    void setLevels (float input, float output, float sidechain)
    {
        inputMeter.setLevels (input, 0.0f);
        outputMeter.setLevels (output, 0.0f);
        sidechainMeter.setLevels (sidechain, 0.0f);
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
        label.setBounds (bounds.removeFromTop (mx::MxLayoutTokens::controlLabelHeight));
        bounds.removeFromTop (mx::MxLayoutTokens::gap / 2);
        combo.setBounds (bounds.removeFromTop (mx::MxLayoutTokens::controlHeight));
    }

    ChainMasterProcessor& processor;
    mx::MxLavaKnobControl depth, mix, smoothing, swing, phaseOffset, threshold, freeRate,
                         freePeriod;
    mx::MxComboBox timing, division, loop, trigger, rateUnit;
    mx::MxToggle bypass, snap;
    mx::MxValueField modeLabel, divisionLabel, loopLabel, triggerLabel, rateUnitLabel { "RATE UNIT" };
    mx::MxButton copy, paste, invert, flip, shift;
    StereoLevelMeter inputMeter { StereoLevelMeter::Density::Scope, true };
    StereoLevelMeter outputMeter { StereoLevelMeter::Density::Compact };
    StereoLevelMeter sidechainMeter { StereoLevelMeter::Density::Compact };
    mx::MxGlassDisplay display;
    ChainDisplayPanel displayAndMeters;
    ChainShapeEditorController shapeEditor;
};

mx::MxSizeClass sizeClassForWidth (int width)
{
    if (width < mx::MxLayoutTokens::chainSizeMWidth)
        return mx::MxSizeClass::S;
    if (width < mx::MxLayoutTokens::chainSizeLWidth)
        return mx::MxSizeClass::M;
    return mx::MxSizeClass::L;
}

int displayHeightForSizeClass (mx::MxSizeClass sizeClass)
{
    switch (sizeClass)
    {
        case mx::MxSizeClass::S: return mx::MxLayoutTokens::chainDisplayHeightS;
        case mx::MxSizeClass::M: return mx::MxLayoutTokens::chainDisplayHeightM;
        case mx::MxSizeClass::L: return mx::MxLayoutTokens::chainDisplayHeightL;
    }

    return mx::MxLayoutTokens::chainDisplayHeightM;
}

class ChainMasterEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer,
                                private juce::ChangeListener
{
public:
    explicit ChainMasterEditor (ChainMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor), chainProcessor (processor),
          controls (processor), shapePreset ("chain_shape_preset")
    {
        shell.setSizeClass (mx::MxSizeClass::M);
        shell.setDisplay (&controls.displayAndMetersPanel());
        shell.setBody (controls);
        shell.setSkin (mx::MxSkin::current());
        shell.setPresetControlsVisible (true);
        shell.setABControlVisible (true);
        abState.initialise (chainProcessor);
        shell.onABToggled = [this] (bool toB)
        {
            abState.swapTo (chainProcessor, toB);
            controls.shapeDisplay().repaint();
        };
        mx::MxSkinManager::getInstance().addChangeListener (this);
        shell.setDisplayHeightOverride (
            displayHeightForSizeClass (mx::MxSizeClass::M));
        shapePreset.setSkin (mx::MxSkin::current());
        const auto shapePresetNames = ChainMasterProcessor::factoryPresetNames();
        shapePreset.addItemList (shapePresetNames, 1);
        shapePreset.setSelectedId (1, juce::dontSendNotification);
        shapePreset.getComboBox().setTooltip (shapePresetNames[0]);
        shapePreset.getComboBox().onChange = [this, shapePresetNames]
        {
            const auto selectedIndex = shapePreset.getSelectedId() - 1;
            if (juce::isPositiveAndBelow (selectedIndex, shapePresetNames.size()))
                shapePreset.getComboBox().setTooltip (shapePresetNames[selectedIndex]);
            chainProcessor.loadFactoryPreset (selectedIndex);
            controls.shapeDisplay().repaint();
        };
        shell.addExtraAction (
            shapePreset, mx::MxPresetBar::selectorWidthForNames (shapePresetNames));
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Init"));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Soft Pump", {
            { "depth", "40%" }, { "mix", "70%" }, { "smoothing", "8 ms" },
            { "time_mode", "Sync" }, { "division", "1/4" }, { "trigger", "Free" },
            { "threshold", "-24 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Kick Duck", {
            { "depth", "75%" }, { "mix", "100%" }, { "smoothing", "2 ms" },
            { "time_mode", "Sync" }, { "division", "1/4" }, { "trigger", "Audio" },
            { "threshold", "-30 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Sidechain Bounce", {
            { "depth", "90%" }, { "mix", "90%" }, { "smoothing", "10 ms" },
            { "time_mode", "Free" }, { "free_rate", "0.8 Hz" },
            { "trigger", "Audio" }, { "threshold", "-24 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Gate / Trance", {
            { "depth", "100%" }, { "mix", "100%" }, { "smoothing", "0.5 ms" },
            { "time_mode", "Sync" }, { "division", "1/8" },
            { "trigger", "Free" }, { "threshold", "-18 dB" }
        }));
        presetManager = std::make_unique<mx::MxPresetManager> (
            chainProcessor, "Chain Master", std::move (presets),
            chainProcessor.parameters.state.getProperty ("presetName").toString().isEmpty()
                ? "Init" : chainProcessor.parameters.state.getProperty ("presetName").toString(),
            [this] (const juce::String& name)
            {
                chainProcessor.parameters.state.setProperty ("presetName", name, nullptr);
            });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this]
        {
            controls.shapeDisplay().repaint();
        };
        shell.onResetRequested = [this]
        {
            juce::String error;
            if (! presetManager->loadPreset (0, error))
            {
                juce::Logger::writeToLog (error);
                return;
            }
            if (presetController->onPresetLoaded)
                presetController->onPresetLoaded();
            presetController->refresh();
        };
        addAndMakeVisible (shell);
        setResizable (false, false);
        setSize (mx::MxLayoutTokens::chainSizeMWidth,
                 mx::MxLayoutTokens::chainSizeMHeight);
        startTimerHz (30);
    }

    ~ChainMasterEditor() override
    {
        stopTimer();
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto skin = mx::MxSkin::current();
        shell.setSkin (skin);
        shapePreset.setSkin (skin);
        controls.shapeDisplay().repaint();
        repaint();
    }

    void resized() override
    {
        const auto newSizeClass = sizeClassForWidth (getWidth());
        if (shell.getSizeClass() != newSizeClass)
        {
            shell.setSizeClass (newSizeClass);
            shell.setDisplayHeightOverride (
                displayHeightForSizeClass (newSizeClass));
        }
        shell.setBounds (getLocalBounds());
    }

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
    mx::MxComboBox shapePreset;
    mx::MxPluginShell shell { "Chain Master", "ENVELOPE / SIDECHAIN",
                              mx::MxSizeClass::M };
    MxAudioProcessorABState abState;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};
}

juce::AudioProcessorEditor* createChainMasterEditor (ChainMasterProcessor& processor)
{
    return new ChainMasterEditor (processor);
}
