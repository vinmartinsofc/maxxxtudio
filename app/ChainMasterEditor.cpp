#include "ChainMasterEditor.h"
#include "NativeEffectProcessors.h"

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
#include <random>
#include <vector>

namespace
{
using ShapeNode = ChainMasterProcessor::ShapeNode;
using PointWeight = ChainMasterProcessor::PointWeight;

std::vector<ShapeNode> shapePresetForName (const juce::String& name)
{
    if (name == "Deep Bass Pump" || name == "Deep")
    {
        return {
            { 0.0f, 0.04f, 0.0f, PointWeight::Hard },
            { 0.12f, 0.04f, 0.42f, PointWeight::Soft },
            { 0.56f, 1.0f, 0.0f, PointWeight::Soft },
            { 1.0f, 1.0f, 0.0f, PointWeight::Soft }
        };
    }
    if (name == "Tight Kick Duck" || name == "Tight")
    {
        return {
            { 0.0f, 0.02f, 0.0f, PointWeight::Hard },
            { 0.04f, 0.02f, 0.45f, PointWeight::Soft },
            { 0.26f, 1.0f, 0.0f, PointWeight::Soft },
            { 1.0f, 1.0f, 0.0f, PointWeight::Soft }
        };
    }
    if (name == "Sub Only (<180 Hz)")
    {
        return {
            { 0.0f, 0.02f, 0.0f, PointWeight::Hard },
            { 0.08f, 0.02f, 0.35f, PointWeight::Soft },
            { 0.36f, 1.0f, 0.0f, PointWeight::Soft },
            { 1.0f, 1.0f, 0.0f, PointWeight::Soft }
        };
    }
    if (name == "Mid Pocket (350-4k)")
    {
        return {
            { 0.0f, 0.28f, 0.0f, PointWeight::Hard },
            { 0.08f, 0.28f, 0.30f, PointWeight::Soft },
            { 0.42f, 1.0f, 0.0f, PointWeight::Soft },
            { 1.0f, 1.0f, 0.0f, PointWeight::Soft }
        };
    }
    if (name == "Trim")
    {
        return {
            { 0.0f, 1.0f, 0.0f, PointWeight::Soft },
            { 0.55f, 1.0f, -0.35f, PointWeight::Soft },
            { 1.0f, 0.0f, 0.0f, PointWeight::Hard }
        };
    }
    if (name == "Trance Gate" || name == "Gate 1")
    {
        return {
            { 0.0f, 1.0f, 0.0f, PointWeight::Hard },
            { 0.44f, 1.0f, 0.0f, PointWeight::Hard },
            { 0.45f, 0.05f, 0.0f, PointWeight::Hard },
            { 0.72f, 0.05f, 0.0f, PointWeight::Hard },
            { 0.73f, 1.0f, 0.0f, PointWeight::Hard },
            { 1.0f, 1.0f, 0.0f, PointWeight::Hard }
        };
    }
    if (name == "Gate 2")
    {
        return {
            { 0.0f, 1.0f, 0.0f, PointWeight::Hard },
            { 0.20f, 1.0f, 0.0f, PointWeight::Hard },
            { 0.21f, 0.06f, 0.0f, PointWeight::Hard },
            { 0.48f, 0.06f, 0.0f, PointWeight::Hard },
            { 0.49f, 1.0f, 0.0f, PointWeight::Hard },
            { 0.70f, 1.0f, 0.0f, PointWeight::Hard },
            { 0.71f, 0.06f, 0.0f, PointWeight::Hard },
            { 0.99f, 0.06f, 0.0f, PointWeight::Hard },
            { 1.0f, 1.0f, 0.0f, PointWeight::Hard }
        };
    }
    if (name == "Sweep Up")
    {
        return {
            { 0.0f, 0.0f, 0.25f, PointWeight::Soft },
            { 1.0f, 1.0f, 0.0f, PointWeight::Soft }
        };
    }
    if (name == "Sweep Dn")
    {
        return {
            { 0.0f, 1.0f, -0.25f, PointWeight::Soft },
            { 1.0f, 0.0f, 0.0f, PointWeight::Soft }
        };
    }
    if (name == "Sine")
    {
        return {
            { 0.0f, 0.5f, 0.0f, PointWeight::Soft },
            { 0.25f, 1.0f, 0.0f, PointWeight::Soft },
            { 0.75f, 0.0f, 0.0f, PointWeight::Soft },
            { 1.0f, 0.5f, 0.0f, PointWeight::Soft }
        };
    }
    if (name == "Tri")
    {
        return {
            { 0.0f, 0.0f, 0.0f, PointWeight::Hard },
            { 0.5f, 1.0f, 0.0f, PointWeight::Hard },
            { 1.0f, 0.0f, 0.0f, PointWeight::Hard }
        };
    }
    if (name == "Flat (0 dB)")
    {
        return {
            { 0.0f, 1.0f, 0.0f, PointWeight::Hard },
            { 1.0f, 1.0f, 0.0f, PointWeight::Hard }
        };
    }
    return {
        { 0.0f, 0.06f, 0.0f, PointWeight::Hard },
        { 0.06f, 0.06f, 0.35f, PointWeight::Soft },
        { 0.36f, 1.0f, 0.0f, PointWeight::Soft },
        { 1.0f, 1.0f, 0.0f, PointWeight::Soft }
    };
}

class CompactToolButton final : public juce::Button
{
public:
    enum class IconKind
    {
        None,
        Pointer,
        Snap,
        SelectAll,
        LinePen,
        ArcPen,
        SCurvePen,
        ChevronLeft,
        ChevronRight,
        Clear,
        Randomize,
        ShiftLeft,
        ShiftRight,
        Undo,
        Redo,
        Dots
    };

    explicit CompactToolButton (IconKind kind = IconKind::None, const juce::String& text = {})
        : juce::Button (text), icon (kind), label (text)
    {
        setMouseClickGrabsKeyboardFocus (false);
    }

    void setIcon (IconKind kind) noexcept { icon = kind; repaint(); }
    void setLabelText (const juce::String& text)
    {
        if (label != text)
        {
            label = text;
            repaint();
        }
    }
    void setActive (bool shouldBeActive) noexcept
    {
        if (active != shouldBeActive)
        {
            active = shouldBeActive;
            repaint();
        }
    }
    void setSkin (const mx::MxSkin& newSkin)
    {
        skin = newSkin;
        repaint();
    }

    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        const bool enabled = isEnabled();
        auto bg = active ? skin.pillActiveBg : skin.pillInactiveBg;
        if (shouldDrawButtonAsDown)
            bg = bg.brighter (0.14f);
        else if (shouldDrawButtonAsHighlighted && enabled)
            bg = bg.brighter (0.08f);

        g.setColour (enabled ? bg : bg.withAlpha (0.45f));
        g.fillRoundedRectangle (bounds, 4.0f);

        const auto border = active
            ? skin.accent.withAlpha (0.75f)
            : (shouldDrawButtonAsHighlighted && enabled
                ? skin.pillInactiveBorder.brighter (0.25f)
                : skin.pillInactiveBorder);
        g.setColour (enabled ? border : border.withAlpha (0.4f));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

        const auto fg = enabled
            ? (active ? skin.pillActiveFg : skin.pillInactiveFg)
            : skin.pillInactiveFg.withAlpha (0.38f);
        g.setColour (fg);

        if (icon == IconKind::None)
        {
            g.setFont (Fonts::label (10.0f));
            g.drawText (label, getLocalBounds().reduced (2, 0),
                        juce::Justification::centred, false);
            return;
        }

        const auto cx = bounds.getCentreX();
        const auto cy = bounds.getCentreY();
        const float s = std::min (bounds.getWidth(), bounds.getHeight()) * 0.28f;
        juce::Path p;

        switch (icon)
        {
            case IconKind::Pointer:
                p.startNewSubPath (cx - s * 0.6f, cy - s * 0.9f);
                p.lineTo (cx - s * 0.6f, cy + s * 0.85f);
                p.lineTo (cx - s * 0.05f, cy + s * 0.35f);
                p.lineTo (cx + s * 0.35f, cy + s * 0.95f);
                p.lineTo (cx + s * 0.65f, cy + s * 0.80f);
                p.lineTo (cx + s * 0.25f, cy + s * 0.22f);
                p.lineTo (cx + s * 0.85f, cy + s * 0.22f);
                p.closeSubPath();
                g.fillPath (p);
                return;

            case IconKind::Snap:
                p.addCentredArc (cx, cy + s * 0.1f, s * 0.7f, s * 0.7f, 0.0f,
                                 juce::MathConstants<float>::pi * 0.5f,
                                 juce::MathConstants<float>::pi * 1.5f, true);
                p.startNewSubPath (cx - s * 0.7f, cy + s * 0.1f);
                p.lineTo (cx - s * 0.7f, cy - s * 0.8f);
                p.startNewSubPath (cx + s * 0.7f, cy + s * 0.1f);
                p.lineTo (cx + s * 0.7f, cy - s * 0.8f);
                g.strokePath (p, juce::PathStrokeType (1.7f));
                return;

            case IconKind::SelectAll:
            {
                const auto r = juce::Rectangle<float> (cx - s * 0.85f, cy - s * 0.85f, s * 1.7f, s * 1.7f);
                g.drawRect (r, 1.1f);
                g.fillRect (r.getX() - 1.5f, r.getY() - 1.5f, 3.0f, 3.0f);
                g.fillRect (r.getRight() - 1.5f, r.getY() - 1.5f, 3.0f, 3.0f);
                g.fillRect (r.getX() - 1.5f, r.getBottom() - 1.5f, 3.0f, 3.0f);
                g.fillRect (r.getRight() - 1.5f, r.getBottom() - 1.5f, 3.0f, 3.0f);
                return;
            }

            case IconKind::LinePen:
                g.drawLine (cx - s * 0.85f, cy + s * 0.7f, cx + s * 0.85f, cy - s * 0.7f, 1.5f);
                g.fillEllipse (cx - s * 0.85f - 2.0f, cy + s * 0.7f - 2.0f, 4.0f, 4.0f);
                g.fillEllipse (cx + s * 0.85f - 2.0f, cy - s * 0.7f - 2.0f, 4.0f, 4.0f);
                return;

            case IconKind::ArcPen:
                p.startNewSubPath (cx - s * 0.9f, cy + s * 0.6f);
                p.quadraticTo (cx - s * 0.2f, cy - s * 0.9f, cx + s * 0.9f, cy - s * 0.5f);
                g.strokePath (p, juce::PathStrokeType (1.5f));
                g.fillEllipse (cx - s * 0.9f - 2.0f, cy + s * 0.6f - 2.0f, 4.0f, 4.0f);
                g.fillEllipse (cx + s * 0.9f - 2.0f, cy - s * 0.5f - 2.0f, 4.0f, 4.0f);
                return;

            case IconKind::SCurvePen:
                p.startNewSubPath (cx - s * 0.9f, cy + s * 0.7f);
                p.cubicTo (cx - s * 0.1f, cy + s * 0.7f, cx + s * 0.1f, cy - s * 0.7f,
                           cx + s * 0.9f, cy - s * 0.7f);
                g.strokePath (p, juce::PathStrokeType (1.5f));
                g.fillEllipse (cx - s * 0.9f - 2.0f, cy + s * 0.7f - 2.0f, 4.0f, 4.0f);
                g.fillEllipse (cx + s * 0.9f - 2.0f, cy - s * 0.7f - 2.0f, 4.0f, 4.0f);
                return;

            case IconKind::ChevronLeft:
                p.startNewSubPath (cx + s * 0.35f, cy - s * 0.7f);
                p.lineTo (cx - s * 0.45f, cy);
                p.lineTo (cx + s * 0.35f, cy + s * 0.7f);
                g.strokePath (p, juce::PathStrokeType (1.5f));
                return;

            case IconKind::ChevronRight:
                p.startNewSubPath (cx - s * 0.35f, cy - s * 0.7f);
                p.lineTo (cx + s * 0.45f, cy);
                p.lineTo (cx - s * 0.35f, cy + s * 0.7f);
                g.strokePath (p, juce::PathStrokeType (1.5f));
                return;

            case IconKind::Clear:
                g.drawLine (cx - s * 0.65f, cy - s * 0.65f, cx + s * 0.65f, cy + s * 0.65f, 1.5f);
                g.drawLine (cx + s * 0.65f, cy - s * 0.65f, cx - s * 0.65f, cy + s * 0.65f, 1.5f);
                return;

            case IconKind::Randomize:
            {
                const auto r = juce::Rectangle<float> (cx - s * 0.85f, cy - s * 0.85f, s * 1.7f, s * 1.7f);
                g.drawRoundedRectangle (r, 2.0f, 1.1f);
                g.fillEllipse (cx - s * 0.45f - 1.1f, cy - s * 0.45f - 1.1f, 2.2f, 2.2f);
                g.fillEllipse (cx + s * 0.45f - 1.1f, cy + s * 0.45f - 1.1f, 2.2f, 2.2f);
                g.fillEllipse (cx - 1.1f, cy - 1.1f, 2.2f, 2.2f);
                return;
            }

            case IconKind::ShiftLeft:
                p.addTriangle (cx + s * 0.5f, cy - s * 0.7f,
                               cx + s * 0.5f, cy + s * 0.7f,
                               cx - s * 0.6f, cy);
                g.fillPath (p);
                return;

            case IconKind::ShiftRight:
                p.addTriangle (cx - s * 0.5f, cy - s * 0.7f,
                               cx - s * 0.5f, cy + s * 0.7f,
                               cx + s * 0.6f, cy);
                g.fillPath (p);
                return;

            case IconKind::Undo:
            {
                p.addCentredArc (cx + s * 0.08f, cy + s * 0.08f, s * 0.62f, s * 0.62f, 0.0f,
                                 -juce::MathConstants<float>::halfPi * 0.6f,
                                 juce::MathConstants<float>::pi * 0.85f, true);
                g.strokePath (p, juce::PathStrokeType (1.4f));
                juce::Path arrow;
                arrow.addTriangle (cx - s * 0.85f, cy - s * 0.05f,
                                   cx - s * 0.35f, cy - s * 0.55f,
                                   cx - s * 0.25f, cy + s * 0.15f);
                g.fillPath (arrow);
                return;
            }

            case IconKind::Redo:
            {
                p.addCentredArc (cx - s * 0.08f, cy + s * 0.08f, s * 0.62f, s * 0.62f, 0.0f,
                                 -juce::MathConstants<float>::pi * 0.85f,
                                 juce::MathConstants<float>::halfPi * 0.6f, true);
                g.strokePath (p, juce::PathStrokeType (1.4f));
                juce::Path arrow;
                arrow.addTriangle (cx + s * 0.85f, cy - s * 0.05f,
                                   cx + s * 0.35f, cy - s * 0.55f,
                                   cx + s * 0.25f, cy + s * 0.15f);
                g.fillPath (arrow);
                return;
            }

            case IconKind::Dots:
                g.fillEllipse (cx - s * 0.8f - 1.3f, cy - 1.3f, 2.6f, 2.6f);
                g.fillEllipse (cx - 1.3f, cy - 1.3f, 2.6f, 2.6f);
                g.fillEllipse (cx + s * 0.8f - 1.3f, cy - 1.3f, 2.6f, 2.6f);
                return;

            case IconKind::None:
                return;
        }
    }

private:
    IconKind icon = IconKind::None;
    juce::String label;
    bool active = false;
    mx::MxSkin skin = mx::MxSkin::current();
};

class ChainDisplayPanel final : public juce::Component
{
public:
    ChainDisplayPanel (juce::Component& toolStripComp,
                       mx::MxGlassDisplay& envelopeDisplay,
                       std::array<StereoLevelMeter*,
                                  mx::MxLayoutTokens::chainMeterColumns> meterBars)
        : toolStrip (toolStripComp), display (envelopeDisplay), meters (meterBars)
    {
        addAndMakeVisible (toolStrip);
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
            channelLabels[index].setColour (juce::Label::textColourId, skin.meterScale);
            channelLabels[index].setText (labels[index], juce::dontSendNotification);
            addAndMakeVisible (channelLabels[index]);
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        toolStrip.setBounds (bounds.removeFromLeft (28));
        bounds.removeFromLeft (4);

        const std::array<int, mx::MxLayoutTokens::chainMeterColumns> meterWidths {{
            24, 24, 24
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
            const auto meterCentre = static_cast<float> (column.getCentreX());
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
    juce::Component& toolStrip;
    mx::MxGlassDisplay& display;
    std::array<StereoLevelMeter*, mx::MxLayoutTokens::chainMeterColumns> meters;
    std::array<mx::MxValueField, mx::MxLayoutTokens::chainMeterColumns> channelLabels;
};

class ChainControlPanel final : public juce::Component
{
public:
    enum class EditTool { Pointer, LinePen, ArcPen, SCurvePen };
    enum class OscilloscopeMode { Combined, Magnitude, Stereo };

    explicit ChainControlPanel (ChainMasterProcessor& proc)
        : processor (proc),
          mix (proc.parameters, "mix", "MIX", mx::MxPluginKnobSize::Main,
               mx::MxValuePill::Unit::percent, 0.0, 100.0),
          trim (proc.parameters, "trim_db", "TRIM", mx::MxPluginKnobSize::Main,
                mx::MxValuePill::Unit::decibels, -24.0, 24.0),
          smooth (proc.parameters, "smooth", "SMOOTH", mx::MxPluginKnobSize::Main,
                  mx::MxValuePill::Unit::percent, 0.0, 100.0),
          freeRate (proc.parameters, "free_rate_hz", "RATE", mx::MxPluginKnobSize::Main,
                    mx::MxValuePill::Unit::hertz, 0.05, 50.0),
          lowFreq (proc.parameters, "low_freq", "LOW HZ", mx::MxPluginKnobSize::Main,
                   mx::MxValuePill::Unit::hertz, 20.0, 20000.0),
          highFreq (proc.parameters, "high_freq", "HIGH HZ", mx::MxPluginKnobSize::Main,
                    mx::MxValuePill::Unit::hertz, 20.0, 20000.0),
          audioThresh (proc.parameters, "audio_thresh_db", "THRESH", mx::MxPluginKnobSize::Main,
                       mx::MxValuePill::Unit::decibels, -60.0, 0.0),
          audioDetail (proc.parameters, "audio_detail", "DETAIL", mx::MxPluginKnobSize::Main,
                       mx::MxValuePill::Unit::percent, 0.0, 100.0),
          audioShift (proc.parameters, "audio_shift_ms", "SHIFT", mx::MxPluginKnobSize::Main,
                      mx::MxValuePill::Unit::milliseconds, -4.0, 4.0),
          audioLowHz (proc.parameters, "audio_low_hz", "TRIG LO", mx::MxPluginKnobSize::Main,
                      mx::MxValuePill::Unit::hertz, 20.0, 20000.0),
          audioHighHz (proc.parameters, "audio_high_hz", "TRIG HI", mx::MxPluginKnobSize::Main,
                       mx::MxValuePill::Unit::hertz, 20.0, 20000.0),
          sidechainBox ("sidechain_source"),
          divisionBox ("division_sync"),
          audioAlgoBox ("audio_algo_box"),
          showScToggle (proc.parameters, "show_sidechain", "SHOW SC"),
          scListenToggle (proc.parameters, "sc_listen", "LISTEN SC"),
          bandToggle (proc.parameters, "band_enabled", "FREQ BAND"),
          bypass (proc.parameters, "bypass", "BYPASS"),
          sidechainLabel ("SIDECHAIN TRIGGER"),
          scStatusLabel ("IDLE"),
          audioAlgoLabel ("TRANSIENT ALGO"),
          displayAndMeters (toolStripPanel, display, { &inputMeter, &outputMeter, &sidechainMeter })
    {
        setName ("chain_master_controls");
        const auto skin = mx::MxSkin::current();

        for (auto* knob : { &mix, &trim, &smooth, &freeRate, &lowFreq, &highFreq })
        {
            knob->setSkin (skin);
            addAndMakeVisible (*knob);
        }
        for (auto* knob : { &audioThresh, &audioDetail, &audioShift, &audioLowHz, &audioHighHz })
        {
            knob->setSkin (skin);
            addChildComponent (*knob);
        }

        // Left tool strip buttons inside display panel
        const auto initToolBtn = [this, &skin] (CompactToolButton& btn,
                                                CompactToolButton::IconKind icon,
                                                const juce::String& tip)
        {
            btn.setIcon (icon);
            btn.setTooltip (tip);
            btn.setSkin (skin);
            toolStripPanel.addAndMakeVisible (btn);
        };
        initToolBtn (ptrToolBtn, CompactToolButton::IconKind::Pointer,
                     "Pointer: click/drag points, drag empty space to multi-select");
        initToolBtn (snapToolBtn, CompactToolButton::IconKind::Snap,
                     "Snap points to beat/triplet grid");
        initToolBtn (selectAllBtn, CompactToolButton::IconKind::SelectAll,
                     "Select all envelope points");
        initToolBtn (linePenBtn, CompactToolButton::IconKind::LinePen,
                     "Line Pen: draw straight lines on grid (click again to repeat)");
        initToolBtn (arcPenBtn, CompactToolButton::IconKind::ArcPen,
                     "Arc Pen: draw curved arcs on grid (click again to repeat)");
        initToolBtn (sCurvePenBtn, CompactToolButton::IconKind::SCurvePen,
                     "S-Curve Pen: draw S-curves on grid (click again to repeat)");

        ptrToolBtn.onClick = [this] { setActiveTool (EditTool::Pointer); };
        snapToolBtn.onClick = [this]
        {
            snapEnabled = ! snapEnabled;
            refreshToolStripStyles();
            display.repaint();
        };
        selectAllBtn.onClick = [this] { selectAllNodes(); };
        linePenBtn.onClick = [this] { setActiveTool (EditTool::LinePen); };
        arcPenBtn.onClick = [this] { setActiveTool (EditTool::ArcPen); };
        sCurvePenBtn.onClick = [this] { setActiveTool (EditTool::SCurvePen); };

        display.setSkin (skin);
        display.setMouseCursor (juce::MouseCursor::CrosshairCursor);
        display.setContentPainter ([this] (juce::Graphics& g, juce::Rectangle<float> area)
        {
            paintEnvelopeDisplay (g, area);
        });
        display.onMouseDown = [this] (const juce::MouseEvent& event) { handleDisplayMouseDown (event); };
        display.onMouseDrag = [this] (const juce::MouseEvent& event) { handleDisplayMouseDrag (event); };
        display.onMouseUp = [this] (const juce::MouseEvent& event) { handleDisplayMouseUp (event); };
        display.onMouseWheelMove = [this] (
            const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
        {
            handleDisplayMouseWheel (event, wheel);
        };

        // LFO Settings & Control Strip
        lfoModeBtn.setTooltip ("Toggle Sync (Bars/Beats) vs Hertz (Free Rate)");
        lfoModeBtn.onClick = [this]
        {
            if (auto* p = processor.parameters.getParameter ("lfo_mode"))
            {
                const int next = p->getValue() >= 0.5f ? 0 : 1;
                p->setValueNotifyingHost (static_cast<float> (next));
            }
            refreshModeButtons();
        };
        addAndMakeVisible (lfoModeBtn);

        divPrevBtn.setIcon (CompactToolButton::IconKind::ChevronLeft);
        divPrevBtn.setTooltip ("Previous Sync Division");
        divPrevBtn.onClick = [this] { stepDivision (-1); };
        addAndMakeVisible (divPrevBtn);

        divisionBox.setSkin (skin);
        divisionBox.getComboBox().setTooltip ("Envelope cycle duration synced to tempo");
        divisionBox.addItemList ({
            "1/32", "1/16T", "1/16", "1/16D",
            "1/8T", "1/8", "1/8D",
            "1/4T", "1/4", "1/4D",
            "1/2T", "1/2", "1/2D",
            "1 Bar", "2 Bars", "4 Bars", "8 Bars"
        }, 1);
        divisionBox.attachTo (processor.parameters, "division");
        addAndMakeVisible (divisionBox);

        divNextBtn.setIcon (CompactToolButton::IconKind::ChevronRight);
        divNextBtn.setTooltip ("Next Sync Division");
        divNextBtn.onClick = [this] { stepDivision (1); };
        addAndMakeVisible (divNextBtn);

        const auto setTriggerMode = [this] (int idx)
        {
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (
                    processor.parameters.getParameter ("trigger_mode")))
                p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (idx)));
            refreshModeButtons();
        };
        trigSyncBtn.setLabelText ("Sync");
        trigSyncBtn.setTooltip ("Trigger Mode: Sync to project clock");
        trigSyncBtn.onClick = [setTriggerMode] { setTriggerMode (0); };
        trigMidiBtn.setLabelText ("MIDI");
        trigMidiBtn.setTooltip ("Trigger Mode: Restart LFO on incoming MIDI Note-On");
        trigMidiBtn.onClick = [setTriggerMode] { setTriggerMode (1); };
        trigAudioBtn.setLabelText ("Audio");
        trigAudioBtn.setTooltip ("Trigger Mode: Restart LFO on audio/sidechain transients");
        trigAudioBtn.onClick = [setTriggerMode] { setTriggerMode (2); };
        addAndMakeVisible (trigSyncBtn);
        addAndMakeVisible (trigMidiBtn);
        addAndMakeVisible (trigAudioBtn);

        loopBtn.setTooltip ("Toggle continuous Looping vs 1-Shot mode (with End Marker)");
        loopBtn.onClick = [this]
        {
            if (auto* p = processor.parameters.getParameter ("looping"))
                p->setValueNotifyingHost (p->getValue() >= 0.5f ? 0.0f : 1.0f);
            refreshModeButtons();
            display.repaint();
        };
        addAndMakeVisible (loopBtn);

        trigSetupBtn.setLabelText ("Trig Setup");
        trigSetupBtn.setTooltip ("Show Audio Trigger Setup (Threshold, Algorithm, Detail, Shift, Filter)");
        trigSetupBtn.onClick = [this]
        {
            showingAudioSetup = ! showingAudioSetup;
            updateAudioSetupVisibility();
            refreshModeButtons();
            resized();
        };
        addAndMakeVisible (trigSetupBtn);

        // LFO Wave Action Buttons
        clearWaveBtn.setIcon (CompactToolButton::IconKind::Clear);
        clearWaveBtn.setTooltip ("Clear points (selected points or reset to flat 0 dB)");
        clearWaveBtn.onClick = [this] { clearSelectedOrAll(); };
        randWaveBtn.setIcon (CompactToolButton::IconKind::Randomize);
        randWaveBtn.setTooltip ("Randomize wave (Shift-click: vertical values only)");
        randWaveBtn.onClick = [this] { randomizeWave (juce::ModifierKeys::getCurrentModifiers().isShiftDown()); };
        doubleWaveBtn.setLabelText ("2x");
        doubleWaveBtn.setTooltip ("Double-time wave or selection (Shift-click: 3x triple-time)");
        doubleWaveBtn.onClick = [this] { repeatWavePattern (juce::ModifierKeys::getCurrentModifiers().isShiftDown() ? 3 : 2); };
        shiftLeftBtn.setIcon (CompactToolButton::IconKind::ShiftLeft);
        shiftLeftBtn.setTooltip ("Shift wave left 1 grid step (Shift-click: fine 1/16 step)");
        shiftLeftBtn.onClick = [this] { shiftWave (-1, juce::ModifierKeys::getCurrentModifiers().isShiftDown()); };
        shiftRightBtn.setIcon (CompactToolButton::IconKind::ShiftRight);
        shiftRightBtn.setTooltip ("Shift wave right 1 grid step (Shift-click: fine 1/16 step)");
        shiftRightBtn.onClick = [this] { shiftWave (1, juce::ModifierKeys::getCurrentModifiers().isShiftDown()); };
        undoWaveBtn.setIcon (CompactToolButton::IconKind::Undo);
        undoWaveBtn.setTooltip ("Undo last envelope edit");
        undoWaveBtn.onClick = [this] { undoWave(); };
        redoWaveBtn.setIcon (CompactToolButton::IconKind::Redo);
        redoWaveBtn.setTooltip ("Redo envelope edit");
        redoWaveBtn.onClick = [this] { redoWave(); };
        moreWaveBtn.setIcon (CompactToolButton::IconKind::Dots);
        moreWaveBtn.setTooltip ("Wave & Oscilloscope Menu (Flip, Invert, Copy/Paste, Triplet Grid, Scope Mode)");
        moreWaveBtn.onClick = [this]
        {
            showShapeContextMenu (moreWaveBtn.getScreenBounds().getBottomLeft());
        };
        for (auto* btn : { &clearWaveBtn, &randWaveBtn, &doubleWaveBtn, &shiftLeftBtn,
                           &shiftRightBtn, &undoWaveBtn, &redoWaveBtn, &moreWaveBtn })
        {
            btn->setSkin (skin);
            addAndMakeVisible (*btn);
        }

        // Quick Wave Presets Bar
        const std::array<const char*, 10> presetLabels {{
            "Sidechain", "Deep", "Tight", "Trim", "Gate 1",
            "Gate 2", "Sweep Up", "Sweep Dn", "Sine", "Tri"
        }};
        for (std::size_t i = 0; i < presetLabels.size(); ++i)
        {
            auto& btn = wavePresetButtons[i];
            btn.setLabelText (presetLabels[i]);
            btn.setTooltip ("Load " + juce::String (presetLabels[i]) + " wave (Shift-click: keep current Y range)");
            btn.setSkin (skin);
            const juce::String name = presetLabels[i];
            btn.onClick = [this, name]
            {
                applyWavePreset (name, juce::ModifierKeys::getCurrentModifiers().isShiftDown());
            };
            addAndMakeVisible (btn);
        }

        // Exclusive Sidechain & Band Footer + Audio Trigger Algo selector
        sidechainBox.setSkin (skin);
        sidechainBox.getComboBox().setTooltip ("Select external sidechain track (or None for Sync/Internal)");
        sidechainBox.getComboBox().onChange = [this]
        {
            if (updatingSidechainCombo)
                return;
            const int selectedId = sidechainBox.getSelectedId();
            const int sourceTrackId = selectedId <= 1 ? 0 : selectedId - 1;
            if (this->processor.onSidechainSourceSelected)
                this->processor.onSidechainSourceSelected (sourceTrackId);
            else
                this->processor.setSidechainSourceTrackId (sourceTrackId);

            if (sourceTrackId > 0)
            {
                if (auto* trig = dynamic_cast<juce::RangedAudioParameter*> (
                        this->processor.parameters.getParameter ("trigger_mode")))
                {
                    if (juce::roundToInt (trig->convertFrom0to1 (trig->getValue())) == 0)
                        trig->setValueNotifyingHost (trig->convertTo0to1 (2.0f));
                }
            }
            refreshModeButtons();
        };
        addAndMakeVisible (sidechainBox);

        audioAlgoBox.setSkin (skin);
        audioAlgoBox.getComboBox().setTooltip ("Transient detection algorithm (Drums, General, Complex)");
        audioAlgoBox.addItemList ({ "Drums", "General", "Complex" }, 1);
        audioAlgoBox.attachTo (processor.parameters, "audio_algo");
        addChildComponent (audioAlgoBox);

        for (auto* label : { &sidechainLabel, &scStatusLabel, &audioAlgoLabel })
        {
            label->setSkin (skin);
            label->setTransparentBackground (true);
            label->setTextRole (mx::MxValueField::TextRole::Secondary);
            label->setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
            label->setJustificationType (juce::Justification::centredLeft);
        }
        scStatusLabel.setJustificationType (juce::Justification::centredRight);
        scStatusLabel.setTooltip ("Live sidechain / trigger activity indicator");
        addAndMakeVisible (sidechainLabel);
        addAndMakeVisible (scStatusLabel);
        addChildComponent (audioAlgoLabel);

        showScToggle.setSkin (skin);
        showScToggle.setTooltip ("Overlay external sidechain waveform onto main display");
        scListenToggle.setSkin (skin);
        scListenToggle.setTooltip ("Audition the incoming sidechain / trigger audio directly through Chain Master");
        bandToggle.setSkin (skin);
        bypass.setSkin (skin);
        addAndMakeVisible (showScToggle);
        addAndMakeVisible (scListenToggle);
        addAndMakeVisible (bandToggle);
        addAndMakeVisible (bypass);

        inputMeter.setName ("input_level_meter");
        outputMeter.setName ("output_level_meter");
        sidechainMeter.setName ("sidechain_level_meter");
        for (auto* meter : { &inputMeter, &outputMeter, &sidechainMeter })
        {
            meter->setChannelCount (1);
            meter->setChannelLabel (0, {});
        }
        refreshSidechainSources();
        refreshToolStripStyles();
        refreshModeButtons();
        updateBandControlsState();
        updateAudioSetupVisibility();
        updateTriggerFeedback();
    }

    ~ChainControlPanel() override
    {
        display.setContentPainter ({});
        display.onMouseDown = {};
        display.onMouseDrag = {};
        display.onMouseUp = {};
        display.onMouseWheelMove = {};
    }

    void refreshSkin()
    {
        const auto skin = mx::MxSkin::current();
        for (auto* knob : { &mix, &trim, &smooth, &freeRate, &lowFreq, &highFreq,
                            &audioThresh, &audioDetail, &audioShift, &audioLowHz, &audioHighHz })
            knob->setSkin (skin);
        display.setSkin (skin);
        sidechainBox.setSkin (skin);
        divisionBox.setSkin (skin);
        audioAlgoBox.setSkin (skin);
        sidechainLabel.setSkin (skin);
        scStatusLabel.setSkin (skin);
        audioAlgoLabel.setSkin (skin);
        showScToggle.setSkin (skin);
        scListenToggle.setSkin (skin);
        bandToggle.setSkin (skin);
        bypass.setSkin (skin);
        for (auto* btn : { &clearWaveBtn, &randWaveBtn, &doubleWaveBtn, &shiftLeftBtn,
                           &shiftRightBtn, &undoWaveBtn, &redoWaveBtn, &moreWaveBtn })
            btn->setSkin (skin);
        for (auto& btn : wavePresetButtons)
            btn.setSkin (skin);
        refreshToolStripStyles();
        refreshModeButtons();
    }

    void refreshSidechainSources()
    {
        std::vector<std::pair<int, juce::String>> sources;
        if (processor.sidechainSourcesProvider)
            sources = processor.sidechainSourcesProvider();
        else
            sources.push_back ({ 0, "None (Sync / Int)" });

        const int activeSource = processor.getSidechainSourceTrackId();
        const int targetItemId = activeSource <= 0 ? 1 : (activeSource + 1);

        auto& box = sidechainBox.getComboBox();
        bool changed = box.getNumItems() != static_cast<int> (sources.size());
        if (! changed)
        {
            for (int i = 0; i < static_cast<int> (sources.size()); ++i)
            {
                const int itemId = sources[static_cast<std::size_t> (i)].first <= 0
                    ? 1 : (sources[static_cast<std::size_t> (i)].first + 1);
                if (box.getItemId (i) != itemId
                    || box.getItemText (i) != sources[static_cast<std::size_t> (i)].second)
                {
                    changed = true;
                    break;
                }
            }
        }

        updatingSidechainCombo = true;
        if (changed)
        {
            box.clear (juce::dontSendNotification);
            for (const auto& [trackId, name] : sources)
                box.addItem (name, trackId <= 0 ? 1 : (trackId + 1));
        }
        if (box.indexOfItemId (targetItemId) >= 0)
            box.setSelectedId (targetItemId, juce::dontSendNotification);
        else if (box.getNumItems() > 0)
            box.setSelectedId (1, juce::dontSendNotification);
        updatingSidechainCombo = false;
    }

    void updateBandControlsState()
    {
        const bool bandEnabled =
            processor.parameters.getRawParameterValue ("band_enabled")->load (std::memory_order_relaxed) >= 0.5f;
        lowFreq.setEnabled (bandEnabled);
        highFreq.setEnabled (bandEnabled);
        lowFreq.setAlpha (bandEnabled ? 1.0f : 0.45f);
        highFreq.setAlpha (bandEnabled ? 1.0f : 0.45f);

        const bool hertzMode =
            processor.parameters.getRawParameterValue ("lfo_mode")->load (std::memory_order_relaxed) >= 0.5f;
        freeRate.setEnabled (hertzMode);
        freeRate.setAlpha (hertzMode ? 1.0f : 0.45f);
        divisionBox.setEnabled (! hertzMode);
        divPrevBtn.setEnabled (! hertzMode);
        divNextBtn.setEnabled (! hertzMode);
        divisionBox.setAlpha (hertzMode ? 0.45f : 1.0f);

        refreshModeButtons();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8, 6);

        // Row 1: LFO Mode, Division, Trigger Mode, Loop/1-Shot, Trig Setup, Wave Actions
        auto lfoRow = area.removeFromTop (24);
        lfoModeBtn.setBounds (lfoRow.removeFromLeft (44));
        lfoRow.removeFromLeft (4);
        divPrevBtn.setBounds (lfoRow.removeFromLeft (20));
        divisionBox.setBounds (lfoRow.removeFromLeft (76));
        divNextBtn.setBounds (lfoRow.removeFromLeft (20));
        lfoRow.removeFromLeft (6);

        trigSyncBtn.setBounds (lfoRow.removeFromLeft (42));
        trigMidiBtn.setBounds (lfoRow.removeFromLeft (42));
        trigAudioBtn.setBounds (lfoRow.removeFromLeft (46));
        lfoRow.removeFromLeft (6);

        loopBtn.setBounds (lfoRow.removeFromLeft (54));
        lfoRow.removeFromLeft (4);
        trigSetupBtn.setBounds (lfoRow.removeFromLeft (74));

        // Right-aligned wave edit actions
        moreWaveBtn.setBounds (lfoRow.removeFromRight (26));
        lfoRow.removeFromRight (3);
        redoWaveBtn.setBounds (lfoRow.removeFromRight (28));
        lfoRow.removeFromRight (2);
        undoWaveBtn.setBounds (lfoRow.removeFromRight (28));
        lfoRow.removeFromRight (4);
        shiftRightBtn.setBounds (lfoRow.removeFromRight (24));
        lfoRow.removeFromRight (2);
        shiftLeftBtn.setBounds (lfoRow.removeFromRight (24));
        lfoRow.removeFromRight (4);
        doubleWaveBtn.setBounds (lfoRow.removeFromRight (28));
        lfoRow.removeFromRight (2);
        randWaveBtn.setBounds (lfoRow.removeFromRight (26));
        lfoRow.removeFromRight (2);
        clearWaveBtn.setBounds (lfoRow.removeFromRight (26));

        // Tool strip vertical layout
        auto ts = toolStripPanel.getLocalBounds();
        for (auto* btn : { &ptrToolBtn, &snapToolBtn, &selectAllBtn, &linePenBtn, &arcPenBtn, &sCurvePenBtn })
        {
            btn->setBounds (ts.removeFromTop (24));
            ts.removeFromTop (4);
        }

        area.removeFromTop (6);
        // Row 2: Wave Presets bar
        auto presetRow = area.removeFromTop (22);
        const int presetW = presetRow.getWidth() / static_cast<int> (wavePresetButtons.size());
        for (std::size_t i = 0; i < wavePresetButtons.size(); ++i)
        {
            auto cell = (i + 1 == wavePresetButtons.size()) ? presetRow : presetRow.removeFromLeft (presetW);
            wavePresetButtons[i].setBounds (cell.reduced (1, 0));
        }

        area.removeFromTop (6);
        // Row 3: Knobs (either Main Shaper knobs OR Audio Trigger Setup knobs)
        auto knobRow = area.removeFromTop (mix.getPreferredHeight());
        if (! showingAudioSetup)
        {
            const int colW = knobRow.getWidth() / 6;
            mx::MxLavaKnobControl* knobs[] { &mix, &trim, &smooth, &freeRate, &lowFreq, &highFreq };
            for (int index = 0; index < 6; ++index)
                knobs[index]->setBounds (knobRow.removeFromLeft (colW));
        }
        else
        {
            const int colW = knobRow.getWidth() / 6;
            mx::MxLavaKnobControl* trigKnobs[] {
                &audioThresh, &audioDetail, &audioShift, &audioLowHz, &audioHighHz
            };
            for (int index = 0; index < 5; ++index)
                trigKnobs[index]->setBounds (knobRow.removeFromLeft (colW));
            auto algoCell = knobRow.reduced (4, 8);
            audioAlgoLabel.setBounds (algoCell.removeFromTop (mx::MxLayoutTokens::controlLabelHeight));
            algoCell.removeFromTop (4);
            audioAlgoBox.setBounds (algoCell.removeFromTop (mx::MxLayoutTokens::controlHeight));
        }

        area.removeFromTop (6);
        // Row 4: Exclusive Sidechain & Band Footer
        const int selectorHeight = mx::MxLayoutTokens::controlLabelHeight
                                 + 3
                                 + mx::MxLayoutTokens::controlHeight;
        auto bottomRow = area.removeFromTop (selectorHeight);
        auto bypassArea = bottomRow.removeFromRight (mx::MxLayoutTokens::chainBypassToggleWidth);
        bypass.setBounds (bypassArea.removeFromBottom (mx::MxLayoutTokens::controlHeight));
        bottomRow.removeFromRight (mx::MxLayoutTokens::gap);

        auto bandArea = bottomRow.removeFromRight (96);
        bandToggle.setBounds (bandArea.removeFromBottom (mx::MxLayoutTokens::controlHeight));
        bottomRow.removeFromRight (mx::MxLayoutTokens::gap);

        auto showScArea = bottomRow.removeFromRight (86);
        showScToggle.setBounds (showScArea.removeFromBottom (mx::MxLayoutTokens::controlHeight));
        bottomRow.removeFromRight (mx::MxLayoutTokens::gap);

        auto listenScArea = bottomRow.removeFromRight (92);
        scListenToggle.setBounds (listenScArea.removeFromBottom (mx::MxLayoutTokens::controlHeight));
        bottomRow.removeFromRight (mx::MxLayoutTokens::gap);

        auto labelRow = bottomRow.removeFromTop (mx::MxLayoutTokens::controlLabelHeight);
        scStatusLabel.setBounds (labelRow.removeFromRight (std::min (150, labelRow.getWidth() / 2)));
        sidechainLabel.setBounds (labelRow);
        bottomRow.removeFromTop (3);
        sidechainBox.setBounds (bottomRow.removeFromTop (mx::MxLayoutTokens::controlHeight));
    }

    mx::MxGlassDisplay& shapeDisplay() noexcept { return display; }
    ChainDisplayPanel& displayAndMetersPanel() noexcept { return displayAndMeters; }
    void setLevels (float input, float output, float sidechain)
    {
        inputMeter.setLevels (input, 0.0f);
        outputMeter.setLevels (output, 0.0f);
        sidechainMeter.setLevels (sidechain, 0.0f);
    }

    void updateTriggerFeedback()
    {
        const auto skin = mx::MxSkin::current();
        const int sourceTrack = processor.getSidechainSourceTrackId();
        const int trigMode = juce::roundToInt (
            processor.parameters.getRawParameterValue ("trigger_mode")->load (std::memory_order_relaxed));
        const float scPeak = processor.sidechainLevel();
        const float flash = processor.triggerFlashLevel();

        juce::String status;
        juce::Colour colour = skin.textSecondary;
        if (flash > 0.08f)
        {
            const float db = scPeak > 0.0005f
                ? juce::Decibels::gainToDecibels (scPeak)
                : juce::Decibels::gainToDecibels (std::max (processor.inputLevel(), 0.0005f));
            status = sourceTrack > 0
                ? ("TRIG! " + juce::String (db, 1) + " dB")
                : "TRIG!";
            colour = juce::Colour (0xfff59e0b);
        }
        else if (sourceTrack > 0)
        {
            if (scPeak > 0.001f)
            {
                const float scDb = juce::Decibels::gainToDecibels (scPeak);
                status = "SC " + juce::String (scDb, 1) + " dB";
                colour = skin.accent;
            }
            else
            {
                status = "SC NO SIGNAL";
                colour = skin.textSecondary.withAlpha (0.7f);
            }
        }
        else if (trigMode == 2)
        {
            status = "INT AUDIO TRIG";
            colour = skin.textSecondary;
        }
        else if (trigMode == 1)
        {
            status = "MIDI TRIG";
            colour = skin.textSecondary;
        }
        else
        {
            status = "TEMPO SYNC";
            colour = skin.textSecondary;
        }

        scStatusLabel.setText (status, juce::dontSendNotification);
        scStatusLabel.setColour (juce::Label::textColourId, colour);
    }

private:
    enum class DragMode { None, Node, Tension, Marquee, MoveSelection, ScaleTop, ScaleBottom, ScaleLeft, ScaleRight, EndMarker };

    void updateAudioSetupVisibility()
    {
        for (auto* knob : { &mix, &trim, &smooth, &freeRate, &lowFreq, &highFreq })
            knob->setVisible (! showingAudioSetup);
        for (auto* knob : { &audioThresh, &audioDetail, &audioShift, &audioLowHz, &audioHighHz })
            knob->setVisible (showingAudioSetup);
        audioAlgoLabel.setVisible (showingAudioSetup);
        audioAlgoBox.setVisible (showingAudioSetup);
    }

    void refreshToolStripStyles()
    {
        const auto skin = mx::MxSkin::current();
        for (auto* btn : { &ptrToolBtn, &snapToolBtn, &selectAllBtn, &linePenBtn, &arcPenBtn, &sCurvePenBtn })
            btn->setSkin (skin);
        ptrToolBtn.setActive (activeTool == EditTool::Pointer);
        snapToolBtn.setActive (snapEnabled);
        selectAllBtn.setActive (! selectedNodes.empty());
        linePenBtn.setActive (activeTool == EditTool::LinePen);
        arcPenBtn.setActive (activeTool == EditTool::ArcPen);
        sCurvePenBtn.setActive (activeTool == EditTool::SCurvePen);
    }

    void refreshModeButtons()
    {
        const auto skin = mx::MxSkin::current();
        const bool hertz = processor.parameters.getRawParameterValue ("lfo_mode")->load (std::memory_order_relaxed) >= 0.5f;
        const int trigMode = juce::roundToInt (
            processor.parameters.getRawParameterValue ("trigger_mode")->load (std::memory_order_relaxed));
        const bool looping = processor.parameters.getRawParameterValue ("looping")->load (std::memory_order_relaxed) >= 0.5f;

        for (auto* btn : { &lfoModeBtn, &divPrevBtn, &divNextBtn, &trigSyncBtn,
                           &trigMidiBtn, &trigAudioBtn, &loopBtn, &trigSetupBtn })
            btn->setSkin (skin);

        lfoModeBtn.setLabelText (hertz ? "Hz" : "Sync");
        lfoModeBtn.setActive (hertz);
        trigSyncBtn.setActive (trigMode == 0);
        trigMidiBtn.setActive (trigMode == 1);
        trigAudioBtn.setActive (trigMode == 2);
        loopBtn.setLabelText (looping ? "Loop" : "1-Shot");
        loopBtn.setActive (! looping);
        trigSetupBtn.setActive (showingAudioSetup);

        undoWaveBtn.setEnabled (! undoStack.empty());
        redoWaveBtn.setEnabled (! redoStack.empty());
    }

    void setActiveTool (EditTool tool)
    {
        activeTool = tool;
        display.setMouseCursor (tool == EditTool::Pointer
            ? juce::MouseCursor::CrosshairCursor
            : juce::MouseCursor::PointingHandCursor);
        refreshToolStripStyles();
        display.repaint();
    }

    void pushUndoSnapshot()
    {
        undoStack.push_back (processor.getShape());
        if (undoStack.size() > 48)
            undoStack.erase (undoStack.begin());
        redoStack.clear();
        refreshModeButtons();
    }

    void applyNewShape (const std::vector<ShapeNode>& next, bool recordUndo = true)
    {
        if (recordUndo)
            pushUndoSnapshot();
        processor.setShape (next);
        display.repaint();
    }

    void undoWave()
    {
        if (undoStack.empty())
            return;
        redoStack.push_back (processor.getShape());
        processor.setShape (undoStack.back());
        undoStack.pop_back();
        selectedNodes.clear();
        refreshModeButtons();
        refreshToolStripStyles();
        display.repaint();
    }

    void redoWave()
    {
        if (redoStack.empty())
            return;
        undoStack.push_back (processor.getShape());
        processor.setShape (redoStack.back());
        redoStack.pop_back();
        selectedNodes.clear();
        refreshModeButtons();
        refreshToolStripStyles();
        display.repaint();
    }

    int gridSubdivisions() const noexcept { return tripletGrid ? 12 : 16; }

    float snapX (float x, const juce::ModifierKeys& mods) const noexcept
    {
        if ((! snapEnabled && ! mods.isShiftDown()) || mods.isAltDown())
            return std::clamp (x, 0.0f, 1.0f);
        const float step = 1.0f / static_cast<float> (gridSubdivisions());
        return std::clamp (std::round (x / step) * step, 0.0f, 1.0f);
    }

    void stepDivision (int delta)
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (
            processor.parameters.getParameter ("division"));
        if (p == nullptr)
            return;
        const int current = juce::roundToInt (p->convertFrom0to1 (p->getValue()));
        const int next = std::clamp (current + delta, 0, 16);
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (next)));
    }

    void selectAllNodes()
    {
        const auto nodes = processor.getShape();
        if (selectedNodes.size() == nodes.size())
            selectedNodes.clear();
        else
        {
            selectedNodes.resize (nodes.size());
            std::iota (selectedNodes.begin(), selectedNodes.end(), 0);
        }
        refreshToolStripStyles();
        display.repaint();
    }

    void clearSelectedOrAll()
    {
        auto nodes = processor.getShape();
        if (! selectedNodes.empty() && selectedNodes.size() < nodes.size())
        {
            std::vector<ShapeNode> kept;
            for (std::size_t i = 0; i < nodes.size(); ++i)
            {
                const bool isEnd = i == 0 || i + 1 == nodes.size();
                const bool isSel = std::find (selectedNodes.begin(), selectedNodes.end(),
                                              static_cast<int> (i)) != selectedNodes.end();
                if (isEnd || ! isSel)
                    kept.push_back (nodes[i]);
            }
            selectedNodes.clear();
            applyNewShape (kept);
        }
        else
        {
            selectedNodes.clear();
            applyNewShape (shapePresetForName ("Flat (0 dB)"));
        }
        refreshToolStripStyles();
    }

    void randomizeWave (bool verticalOnly)
    {
        auto nodes = processor.getShape();
        if (nodes.size() < 3)
        {
            nodes = {
                { 0.0f, 0.2f, 0.0f, PointWeight::Soft },
                { 0.25f, 0.8f, 0.0f, PointWeight::Soft },
                { 0.50f, 0.3f, 0.0f, PointWeight::Soft },
                { 0.75f, 0.9f, 0.0f, PointWeight::Soft },
                { 1.0f, 0.5f, 0.0f, PointWeight::Soft }
            };
        }
        std::mt19937 rng (static_cast<unsigned> (juce::Time::getMillisecondCounter()));
        std::uniform_real_distribution<float> distY (0.05f, 1.0f);
        std::uniform_real_distribution<float> distT (-0.5f, 0.5f);
        std::uniform_real_distribution<float> distJ (-0.06f, 0.06f);
        std::uniform_int_distribution<int> distW (0, 2);

        const bool hasSel = ! selectedNodes.empty();
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            if (hasSel && std::find (selectedNodes.begin(), selectedNodes.end(),
                                     static_cast<int> (i)) == selectedNodes.end())
                continue;
            nodes[i].y = distY (rng);
            nodes[i].tension = distT (rng);
            nodes[i].weight = static_cast<PointWeight> (distW (rng));
            if (! verticalOnly && i > 0 && i + 1 < nodes.size())
            {
                const float lo = nodes[i - 1].x + 0.02f;
                const float hi = nodes[i + 1].x - 0.02f;
                if (hi > lo)
                    nodes[i].x = std::clamp (snapX (nodes[i].x + distJ (rng), {}), lo, hi);
            }
        }
        applyNewShape (nodes);
    }

    void repeatWavePattern (int factor)
    {
        const auto nodes = processor.getShape();
        if (nodes.size() < 2 || factor < 2)
            return;
        std::vector<ShapeNode> tiled;
        const float inv = 1.0f / static_cast<float> (factor);
        for (int rep = 0; rep < factor; ++rep)
        {
            const float base = static_cast<float> (rep) * inv;
            for (std::size_t i = 0; i < nodes.size(); ++i)
            {
                if (tiled.size() >= static_cast<std::size_t> (ChainMasterProcessor::maximumShapeNodes))
                    break;
                ShapeNode n = nodes[i];
                n.x = base + n.x * inv;
                tiled.push_back (n);
            }
        }
        selectedNodes.clear();
        applyNewShape (tiled);
    }

    void shiftWave (int dir, bool fine)
    {
        auto nodes = processor.getShape();
        const float step = (1.0f / static_cast<float> (gridSubdivisions())) * (fine ? 0.0625f : 1.0f);
        const float offset = static_cast<float> (dir) * step;
        std::vector<ShapeNode> shifted;
        shifted.reserve (nodes.size());
        for (const auto& node : nodes)
        {
            float nx = std::fmod (node.x + offset, 1.0f);
            if (nx < 0.0f)
                nx += 1.0f;
            shifted.push_back ({ nx, node.y, node.tension, node.weight });
        }
        selectedNodes.clear();
        applyNewShape (shifted);
    }

    void applyWavePreset (const juce::String& name, bool keepYRange)
    {
        auto next = shapePresetForName (name);
        if (keepYRange)
        {
            const auto current = processor.getShape();
            float minY = 1.0f, maxY = 0.0f;
            for (const auto& n : current)
            {
                minY = std::min (minY, n.y);
                maxY = std::max (maxY, n.y);
            }
            if (maxY - minY > 0.05f)
                for (auto& n : next)
                    n.y = minY + n.y * (maxY - minY);
        }
        selectedNodes.clear();
        applyNewShape (next);
    }

    juce::Rectangle<float> plotBoundsFrom (juce::Rectangle<float> area) const noexcept
    {
        return area.reduced (
            static_cast<float> (mx::MxLayoutTokens::curvePlotInsetX),
            static_cast<float> (mx::MxLayoutTokens::curvePlotInsetY));
    }

    void paintEnvelopeDisplay (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto plot = plotBoundsFrom (area);
        const auto skin = mx::MxSkin::current();
        if (plot.getWidth() < 8.0f || plot.getHeight() < 8.0f)
            return;

        // Beat/Triplet grid
        const int subDiv = gridSubdivisions();
        if (snapEnabled || tripletGrid || activeTool != EditTool::Pointer)
        {
            g.setColour (skin.labelText.withAlpha (0.045f));
            for (int i = 1; i < subDiv; ++i)
            {
                if (i % (subDiv / 4) == 0)
                    continue;
                const float x = plot.getX() + plot.getWidth() * (static_cast<float> (i) / static_cast<float> (subDiv));
                g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
            }
        }
        g.setColour (skin.labelText.withAlpha (0.09f));
        for (int i = 1; i < 4; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * static_cast<float> (i) * 0.25f;
            const float y = plot.getY() + plot.getHeight() * static_cast<float> (i) * 0.25f;
            g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
            g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        }

        // Live Oscilloscope (Combined / Magnitude / Stereo + Show External Sidechain)
        ChainMasterProcessor::WaveformSnapshot snapshot;
        processor.copyWaveformSnapshot (snapshot);
        const bool showExternalSc =
            processor.parameters.getRawParameterValue ("show_sidechain")->load (std::memory_order_relaxed) >= 0.5f;

        const auto drawSymWave = [&] (const std::array<float, ChainMasterProcessor::waveformBinCount>& bins,
                                      float centerY, float halfH, juce::Colour fillCol, juce::Colour strokeCol)
        {
            juce::Path path;
            bool any = false;
            constexpr int count = ChainMasterProcessor::waveformBinCount;
            for (int i = 0; i < count; ++i)
            {
                const float amp = std::clamp (bins[static_cast<std::size_t> (i)], 0.0f, 1.0f);
                if (amp > 0.002f) any = true;
                const float x = plot.getX() + (static_cast<float> (i) + 0.5f) / static_cast<float> (count) * plot.getWidth();
                const float yTop = centerY - amp * halfH;
                if (i == 0) path.startNewSubPath (x, yTop);
                else        path.lineTo (x, yTop);
            }
            for (int i = count - 1; i >= 0; --i)
            {
                const float amp = std::clamp (bins[static_cast<std::size_t> (i)], 0.0f, 1.0f);
                const float x = plot.getX() + (static_cast<float> (i) + 0.5f) / static_cast<float> (count) * plot.getWidth();
                path.lineTo (x, centerY + amp * halfH);
            }
            path.closeSubPath();
            if (! any)
                return;
            g.setColour (fillCol);
            g.fillPath (path);
            if (strokeCol.getAlpha() > 0)
            {
                g.setColour (strokeCol);
                g.strokePath (path, juce::PathStrokeType (1.0f));
            }
        };

        if (oscMode == OscilloscopeMode::Combined)
        {
            drawSymWave (snapshot.dry, plot.getCentreY(), plot.getHeight() * 0.44f,
                         skin.textSecondary.withAlpha (0.14f), juce::Colours::transparentBlack);
            drawSymWave (snapshot.wet, plot.getCentreY(), plot.getHeight() * 0.44f,
                         skin.accent.withAlpha (0.24f), skin.accent.withAlpha (0.38f));
        }
        else if (oscMode == OscilloscopeMode::Magnitude)
        {
            auto drawMag = [&] (const std::array<float, ChainMasterProcessor::waveformBinCount>& bins,
                                juce::Colour fillCol, juce::Colour strokeCol)
            {
                juce::Path path;
                bool any = false;
                constexpr int count = ChainMasterProcessor::waveformBinCount;
                path.startNewSubPath (plot.getX(), plot.getBottom());
                for (int i = 0; i < count; ++i)
                {
                    const float amp = std::clamp (bins[static_cast<std::size_t> (i)], 0.0f, 1.0f);
                    if (amp > 0.002f) any = true;
                    const float x = plot.getX() + (static_cast<float> (i) + 0.5f) / static_cast<float> (count) * plot.getWidth();
                    path.lineTo (x, plot.getBottom() - amp * plot.getHeight() * 0.92f);
                }
                path.lineTo (plot.getRight(), plot.getBottom());
                path.closeSubPath();
                if (! any) return;
                g.setColour (fillCol);
                g.fillPath (path);
                if (strokeCol.getAlpha() > 0)
                {
                    g.setColour (strokeCol);
                    g.strokePath (path, juce::PathStrokeType (1.0f));
                }
            };
            drawMag (snapshot.dry, skin.textSecondary.withAlpha (0.14f), juce::Colours::transparentBlack);
            drawMag (snapshot.wet, skin.accent.withAlpha (0.24f), skin.accent.withAlpha (0.38f));
        }
        else
        {
            const float topCY = plot.getY() + plot.getHeight() * 0.25f;
            const float botCY = plot.getY() + plot.getHeight() * 0.75f;
            const float laneH = plot.getHeight() * 0.21f;
            drawSymWave (snapshot.dryLeft, topCY, laneH, skin.textSecondary.withAlpha (0.13f), juce::Colours::transparentBlack);
            drawSymWave (snapshot.wetLeft, topCY, laneH, skin.accent.withAlpha (0.24f), skin.accent.withAlpha (0.36f));
            drawSymWave (snapshot.dryRight, botCY, laneH, skin.textSecondary.withAlpha (0.13f), juce::Colours::transparentBlack);
            drawSymWave (snapshot.wetRight, botCY, laneH, skin.accent.withAlpha (0.24f), skin.accent.withAlpha (0.36f));
        }

        if (showExternalSc)
        {
            drawSymWave (snapshot.sidechain, plot.getCentreY(), plot.getHeight() * 0.44f,
                         juce::Colour (0xfff59e0b).withAlpha (0.18f),
                         juce::Colour (0xfff59e0b).withAlpha (0.55f));
        }

        const int trigMode = juce::roundToInt (
            processor.parameters.getRawParameterValue ("trigger_mode")->load (std::memory_order_relaxed));
        if (trigMode == 2 && (showExternalSc || showingAudioSetup))
        {
            const float threshDb = processor.parameters.getRawParameterValue ("audio_thresh_db")
                                       ->load (std::memory_order_relaxed);
            const float threshLin = std::clamp (std::pow (10.0f, threshDb / 20.0f), 0.0f, 1.0f);
            const float dy = threshLin * (plot.getHeight() * 0.44f);
            const float cy = plot.getCentreY();
            const std::array<float, 2> dash { 4.0f, 4.0f };
            g.setColour (juce::Colour (0xfff59e0b).withAlpha (0.72f));
            for (const float lineY : { cy - dy, cy + dy })
                g.drawDashedLine (juce::Line<float> (plot.getX(), lineY, plot.getRight(), lineY),
                                  dash.data(), 2, 1.0f);
        }

        // Exclusive Chain Master Band Split strip
        const bool bandEnabled =
            processor.parameters.getRawParameterValue ("band_enabled")->load (std::memory_order_relaxed) >= 0.5f;
        const float lowHz = processor.parameters.getRawParameterValue ("low_freq")->load (std::memory_order_relaxed);
        const float highHz = processor.parameters.getRawParameterValue ("high_freq")->load (std::memory_order_relaxed);
        if (bandEnabled)
        {
            const auto normFreq = [] (float hz)
            {
                return std::clamp (std::log10 (std::max (hz, 20.0f) / 20.0f) / 3.0f, 0.0f, 1.0f);
            };
            const float x0 = plot.getX() + normFreq (lowHz) * plot.getWidth();
            const float x1 = plot.getX() + normFreq (std::max (lowHz * 1.05f, highHz)) * plot.getWidth();
            g.setColour (skin.accent.withAlpha (0.55f));
            g.fillRoundedRectangle (x0, plot.getBottom() - 5.0f, std::max (2.0f, x1 - x0), 3.5f, 1.75f);
        }

        // Modulation Trace (shows actual smoothed gain behind sharp LFO wave)
        {
            juce::Path tracePath;
            bool started = false;
            constexpr int count = ChainMasterProcessor::waveformBinCount;
            for (int i = 0; i < count; ++i)
            {
                const float val = snapshot.modulationTrace[static_cast<std::size_t> (i)];
                if (val <= 0.0f && ! started)
                    continue;
                const float x = plot.getX() + (static_cast<float> (i) + 0.5f) / static_cast<float> (count) * plot.getWidth();
                const float y = plot.getBottom() - std::clamp (val, 0.0f, 1.0f) * plot.getHeight();
                if (! started) { tracePath.startNewSubPath (x, y); started = true; }
                else           { tracePath.lineTo (x, y); }
            }
            if (started)
            {
                g.setColour (skin.textPrimary.withAlpha (0.32f));
                g.strokePath (tracePath, juce::PathStrokeType (1.2f));
            }
        }

        // Main Volume Envelope Curve
        juce::Path curve, fill;
        constexpr int points = mx::MxLayoutTokens::chainCurveSampleCount;
        for (int i = 0; i < points; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (points - 1);
            const float val = processor.envelopeValueAt (t);
            const float px = plot.getX() + t * plot.getWidth();
            const float py = plot.getBottom() - val * plot.getHeight();
            if (i == 0)
            {
                curve.startNewSubPath (px, py);
                fill.startNewSubPath (px, plot.getBottom());
                fill.lineTo (px, py);
            }
            else
            {
                curve.lineTo (px, py);
                fill.lineTo (px, py);
            }
        }
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.closeSubPath();

        g.setColour (skin.accent.withAlpha (0.08f));
        g.fillPath (fill);
        g.setColour (skin.accent);
        g.strokePath (curve, juce::PathStrokeType (2.2f));

        // Multi-selection bounding box
        const auto nodes = processor.getShape();
        if (selectedNodes.size() >= 2)
        {
            const auto box = selectionBounds (nodes, plot);
            if (! box.isEmpty())
            {
                g.setColour (skin.accent.withAlpha (0.12f));
                g.fillRect (box);
                g.setColour (skin.accent.withAlpha (0.78f));
                g.drawRect (box, 1.2f);
                for (const auto& handlePt : std::array<juce::Point<float>, 4> {{
                    { box.getCentreX(), box.getY() },
                    { box.getCentreX(), box.getBottom() },
                    { box.getX(), box.getCentreY() },
                    { box.getRight(), box.getCentreY() }
                }})
                {
                    g.setColour (skin.textPrimary);
                    g.fillRect (handlePt.x - 3.0f, handlePt.y - 3.0f, 6.0f, 6.0f);
                }
            }
        }

        // Segment midpoint tension handles
        for (std::size_t i = 0; i + 1 < nodes.size(); ++i)
        {
            if ((nodes[i + 1].x - nodes[i].x) * plot.getWidth() < 18.0f)
                continue;
            const float midX = 0.5f * (nodes[i].x + nodes[i + 1].x);
            const float midY = processor.envelopeValueAt (midX);
            const float hx = plot.getX() + midX * plot.getWidth();
            const float hy = plot.getBottom() - midY * plot.getHeight();
            const bool activeSeg = dragMode == DragMode::Tension && activeSegment == static_cast<int> (i);
            g.setColour (skin.accent.brighter (0.4f).withAlpha (activeSeg ? 0.95f : 0.60f));
            g.drawEllipse (hx - 3.2f, hy - 3.2f, 6.4f, 6.4f, activeSeg ? 1.8f : 1.2f);
        }

        // Control point nodes (Hard = diamond/square, Medium = solid dot, Soft = ringed dot)
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            const auto& node = nodes[i];
            const float nx = plot.getX() + node.x * plot.getWidth();
            const float ny = plot.getBottom() - node.y * plot.getHeight();
            const bool isSelected = static_cast<int> (i) == primaryNode
                || std::find (selectedNodes.begin(), selectedNodes.end(),
                              static_cast<int> (i)) != selectedNodes.end();
            const float r = isSelected ? 5.2f : 4.2f;
            if (isSelected)
            {
                g.setColour (skin.accent.withAlpha (0.28f));
                g.fillEllipse (nx - 9.0f, ny - 9.0f, 18.0f, 18.0f);
            }
            const auto nodeCol = isSelected ? skin.accent.brighter (0.45f) : skin.accent;
            if (node.weight == PointWeight::Hard)
            {
                g.setColour (skin.meterWell);
                g.fillRect (nx - r - 1.0f, ny - r - 1.0f, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f);
                g.setColour (nodeCol);
                g.fillRect (nx - r, ny - r, r * 2.0f, r * 2.0f);
            }
            else if (node.weight == PointWeight::Medium)
            {
                g.setColour (skin.meterWell);
                g.fillEllipse (nx - r - 1.0f, ny - r - 1.0f, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f);
                g.setColour (nodeCol);
                g.fillEllipse (nx - r, ny - r, r * 2.0f, r * 2.0f);
            }
            else
            {
                g.setColour (skin.meterWell);
                g.fillEllipse (nx - r - 1.0f, ny - r - 1.0f, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f);
                g.setColour (nodeCol);
                g.drawEllipse (nx - r, ny - r, r * 2.0f, r * 2.0f, 1.8f);
                g.fillEllipse (nx - 1.8f, ny - 1.8f, 3.6f, 3.6f);
            }
        }

        // 1-Shot End Marker
        const bool looping = processor.parameters.getRawParameterValue ("looping")->load (std::memory_order_relaxed) >= 0.5f;
        if (! looping)
        {
            const float endNorm = std::clamp (
                processor.parameters.getRawParameterValue ("end_marker")->load (std::memory_order_relaxed),
                0.05f, 1.0f);
            const float ex = plot.getX() + endNorm * plot.getWidth();
            g.setColour (skin.textPrimary.withAlpha (0.85f));
            g.drawVerticalLine (juce::roundToInt (ex), plot.getY(), plot.getBottom());
            g.fillRoundedRectangle (ex - 13.0f, plot.getY() + 1.0f, 26.0f, 13.0f, 2.5f);
            g.setColour (skin.meterWell);
            g.setFont (Fonts::label (9.0f));
            g.drawText ("END", juce::Rectangle<float> (ex - 13.0f, plot.getY() + 1.0f, 26.0f, 13.0f),
                        juce::Justification::centred, false);
        }

        // Marquee drag box
        if (dragMode == DragMode::Marquee)
        {
            const auto mr = juce::Rectangle<float>::leftTopRightBottom (
                std::min (marqueeStart.x, marqueeEnd.x),
                std::min (marqueeStart.y, marqueeEnd.y),
                std::max (marqueeStart.x, marqueeEnd.x),
                std::max (marqueeStart.y, marqueeEnd.y));
            g.setColour (skin.accent.withAlpha (0.14f));
            g.fillRect (mr);
            g.setColour (skin.accent.withAlpha (0.85f));
            g.drawRect (mr, 1.0f);
        }

        // Playhead sweep cursor
        const float activePhase = processor.phase();
        if (activePhase > 0.0f)
        {
            const float cursorX = plot.getX() + activePhase * plot.getWidth();
            g.setColour (skin.textPrimary.withAlpha (0.65f));
            g.drawVerticalLine (juce::roundToInt (cursorX), plot.getY(), plot.getBottom());
        }

        // dB axis labels & exclusive spectrum / GR badges
        g.setFont (Fonts::label (9.5f));
        g.setColour (skin.textSecondary.withAlpha (0.60f));
        g.drawText ("0 dB", plot.toNearestInt().withTrimmedTop (18).withHeight (12),
                    juce::Justification::topLeft, false);
        g.drawText ("-6 dB", juce::Rectangle<int> (
                        juce::roundToInt (plot.getX()),
                        juce::roundToInt (plot.getCentreY()) - 6, 36, 12),
                    juce::Justification::centredLeft, false);
        g.drawText ("-inf", plot.toNearestInt().withTrimmedTop (static_cast<int> (plot.getHeight()) - 14),
                    juce::Justification::bottomLeft, false);

        const auto formatHz = [] (float hz)
        {
            return hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz"
                                 : juce::String (juce::roundToInt (hz)) + " Hz";
        };
        const juce::String badge = bandEnabled
            ? "BAND  " + formatHz (lowHz) + " - " + formatHz (std::max (lowHz * 1.05f, highHz))
            : "FULL SPECTRUM";
        g.setFont (Fonts::label (10.0f));
        g.setColour (bandEnabled ? skin.accent : skin.textSecondary);
        g.drawText (badge, plot.toNearestInt().withHeight (14), juce::Justification::topLeft, false);

        const float gr = processor.currentGainReduction();
        if (gr > 0.001f)
        {
            const float grDb = juce::Decibels::gainToDecibels (std::max (1.0f - gr, 0.01f));
            g.setColour (skin.accent);
            g.drawText ("GR " + juce::String (grDb, 1) + " dB",
                        plot.toNearestInt().withHeight (14), juce::Justification::topRight, false);
        }

        const bool listenSc = processor.parameters.getRawParameterValue ("sc_listen")
                                  ->load (std::memory_order_relaxed) >= 0.5f;
        const float trigFlash = processor.triggerFlashLevel();
        if (listenSc || trigFlash > 0.05f)
        {
            const juce::String pillText = listenSc ? "LISTEN SC ACTIVE" : "TRIG";
            const int pillW = listenSc ? 122 : 46;
            const auto pillRect = juce::Rectangle<float> (
                plot.getCentreX() - static_cast<float> (pillW) * 0.5f,
                plot.getY() + 2.0f, static_cast<float> (pillW), 14.0f);
            const auto pillCol = juce::Colour (0xfff59e0b).withAlpha (listenSc ? 0.92f : std::clamp (trigFlash, 0.25f, 1.0f));
            g.setColour (skin.meterWell.withAlpha (0.90f));
            g.fillRoundedRectangle (pillRect, 3.0f);
            g.setColour (pillCol);
            g.drawRoundedRectangle (pillRect, 3.0f, 1.0f);
            g.setFont (Fonts::label (9.0f));
            g.drawText (pillText, pillRect, juce::Justification::centred, false);
        }
    }

    juce::Rectangle<float> selectionBounds (
        const std::vector<ShapeNode>& nodes, const juce::Rectangle<float>& plot) const noexcept
    {
        if (selectedNodes.size() < 2)
            return {};
        float minX = 1.0f, maxX = 0.0f, minY = 1.0f, maxY = 0.0f;
        for (const int idx : selectedNodes)
        {
            if (idx < 0 || idx >= static_cast<int> (nodes.size()))
                continue;
            minX = std::min (minX, nodes[static_cast<std::size_t> (idx)].x);
            maxX = std::max (maxX, nodes[static_cast<std::size_t> (idx)].x);
            minY = std::min (minY, nodes[static_cast<std::size_t> (idx)].y);
            maxY = std::max (maxY, nodes[static_cast<std::size_t> (idx)].y);
        }
        return juce::Rectangle<float>::leftTopRightBottom (
            plot.getX() + minX * plot.getWidth() - 5.0f,
            plot.getBottom() - maxY * plot.getHeight() - 5.0f,
            plot.getX() + maxX * plot.getWidth() + 5.0f,
            plot.getBottom() - minY * plot.getHeight() + 5.0f);
    }

    int findNearestNode (const std::vector<ShapeNode>& nodes, const juce::Rectangle<float>& plot,
                         juce::Point<float> pos, float maxDistPx) const noexcept
    {
        int best = -1;
        float bestDist = maxDistPx;
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            const float nx = plot.getX() + nodes[i].x * plot.getWidth();
            const float ny = plot.getBottom() - nodes[i].y * plot.getHeight();
            const float d = std::hypot (pos.x - nx, pos.y - ny);
            if (d < bestDist)
            {
                bestDist = d;
                best = static_cast<int> (i);
            }
        }
        return best;
    }

    int findNearestTensionHandle (const std::vector<ShapeNode>& nodes, const juce::Rectangle<float>& plot,
                                  juce::Point<float> pos, float maxDistPx) const noexcept
    {
        int best = -1;
        float bestDist = maxDistPx;
        for (std::size_t i = 0; i + 1 < nodes.size(); ++i)
        {
            if ((nodes[i + 1].x - nodes[i].x) * plot.getWidth() < 18.0f)
                continue;
            const float midX = 0.5f * (nodes[i].x + nodes[i + 1].x);
            const float midY = processor.envelopeValueAt (midX);
            const float hx = plot.getX() + midX * plot.getWidth();
            const float hy = plot.getBottom() - midY * plot.getHeight();
            const float d = std::hypot (pos.x - hx, pos.y - hy);
            if (d < bestDist)
            {
                bestDist = d;
                best = static_cast<int> (i);
            }
        }
        return best;
    }

    void stampPenShape (float x0, float y0, float x1, float y1, EditTool penTool)
    {
        const float startX = std::min (x0, x1);
        const float endX = std::max (x0, x1);
        if (endX - startX < 0.01f)
            return;

        auto baseNodes = penBaseNodes;
        std::vector<ShapeNode> kept;
        for (const auto& n : baseNodes)
            if (n.x < startX - 0.002f || n.x > endX + 0.002f)
                kept.push_back (n);

        if (penTool == EditTool::LinePen)
        {
            kept.push_back ({ startX, y0, 0.0f, PointWeight::Hard });
            kept.push_back ({ endX, y1, 0.0f, PointWeight::Hard });
        }
        else if (penTool == EditTool::ArcPen)
        {
            kept.push_back ({ startX, y0, y1 >= y0 ? 0.55f : -0.55f, PointWeight::Soft });
            kept.push_back ({ endX, y1, 0.0f, PointWeight::Soft });
        }
        else if (penTool == EditTool::SCurvePen)
        {
            const float midX = 0.5f * (startX + endX);
            const float midY = 0.5f * (y0 + y1);
            kept.push_back ({ startX, y0, 0.0f, PointWeight::Soft });
            kept.push_back ({ midX, midY, 0.0f, PointWeight::Soft });
            kept.push_back ({ endX, y1, 0.0f, PointWeight::Soft });
        }

        lastPenStartY = y0;
        lastPenEndY = y1;
        lastPenWidth = endX - startX;
        lastPenEndX = endX;
        hasLastPenStamp = true;
        applyNewShape (kept, false);
    }

    void showNodeWeightMenu (int nodeIndex, juce::Point<int> screenPos)
    {
        auto nodes = processor.getShape();
        if (nodeIndex < 0 || nodeIndex >= static_cast<int> (nodes.size()))
            return;
        const auto currentWeight = nodes[static_cast<std::size_t> (nodeIndex)].weight;
        juce::PopupMenu menu;
        menu.addItem (1, "Soft Point", true, currentWeight == PointWeight::Soft);
        menu.addItem (2, "Medium Point", true, currentWeight == PointWeight::Medium);
        menu.addItem (3, "Hard Point", true, currentWeight == PointWeight::Hard);
        if (nodeIndex > 0 && nodeIndex + 1 < static_cast<int> (nodes.size()))
        {
            menu.addSeparator();
            menu.addItem (4, "Delete Point");
        }
        juce::Component::SafePointer<ChainControlPanel> safeThis (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screenPos.x, screenPos.y, 1, 1 }),
            [safeThis, nodeIndex] (int res)
            {
                if (safeThis == nullptr)
                    return;
                auto list = safeThis->processor.getShape();
                if (nodeIndex < 0 || nodeIndex >= static_cast<int> (list.size()))
                    return;
                if (res >= 1 && res <= 3)
                {
                    list[static_cast<std::size_t> (nodeIndex)].weight =
                        static_cast<PointWeight> (res - 1);
                    safeThis->applyNewShape (list);
                }
                else if (res == 4 && nodeIndex > 0 && nodeIndex + 1 < static_cast<int> (list.size()))
                {
                    list.erase (list.begin() + nodeIndex);
                    safeThis->primaryNode = -1;
                    safeThis->selectedNodes.clear();
                    safeThis->applyNewShape (list);
                }
            });
    }

    void showShapeContextMenu (juce::Point<int> screenPos)
    {
        juce::PopupMenu menu;
        menu.addSectionHeader ("WAVE");
        menu.addItem (1, "Select All Points");
        menu.addItem (2, "Move Points to Grid");
        menu.addItem (3, "Flip Horizontal");
        menu.addItem (4, "Invert Vertical");
        menu.addItem (5, "Copy Wave");
        menu.addItem (6, "Paste Wave", ! waveClipboard.empty());
        menu.addSeparator();
        menu.addSectionHeader ("GRID");
        menu.addItem (7, "Snap to Grid", true, snapEnabled);
        menu.addItem (8, "Triplet Grid", true, tripletGrid);
        menu.addSeparator();
        menu.addSectionHeader ("OSCILLOSCOPE");
        menu.addItem (9, "Combined", true, oscMode == OscilloscopeMode::Combined);
        menu.addItem (10, "Magnitude", true, oscMode == OscilloscopeMode::Magnitude);
        menu.addItem (11, "Stereo (L/R)", true, oscMode == OscilloscopeMode::Stereo);

        juce::Component::SafePointer<ChainControlPanel> safeThis (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screenPos.x, screenPos.y, 1, 1 }),
            [safeThis] (int result)
            {
                if (safeThis == nullptr)
                    return;
                switch (result)
                {
                    case 1: safeThis->selectAllNodes(); break;
                    case 2:
                    {
                        auto nodes = safeThis->processor.getShape();
                        const float step = 1.0f / static_cast<float> (safeThis->gridSubdivisions());
                        for (std::size_t i = 1; i + 1 < nodes.size(); ++i)
                            nodes[i].x = std::clamp (std::round (nodes[i].x / step) * step, 0.005f, 0.995f);
                        safeThis->applyNewShape (nodes);
                        break;
                    }
                    case 3:
                    {
                        auto nodes = safeThis->processor.getShape();
                        std::reverse (nodes.begin(), nodes.end());
                        for (auto& node : nodes)
                            node.x = 1.0f - node.x;
                        safeThis->applyNewShape (nodes);
                        break;
                    }
                    case 4:
                    {
                        auto nodes = safeThis->processor.getShape();
                        for (auto& node : nodes)
                            node.y = 1.0f - node.y;
                        safeThis->applyNewShape (nodes);
                        break;
                    }
                    case 5:
                        safeThis->waveClipboard = safeThis->processor.getShape();
                        break;
                    case 6:
                        if (! safeThis->waveClipboard.empty())
                            safeThis->applyNewShape (safeThis->waveClipboard);
                        break;
                    case 7:
                        safeThis->snapEnabled = ! safeThis->snapEnabled;
                        safeThis->refreshToolStripStyles();
                        safeThis->display.repaint();
                        break;
                    case 8:
                        safeThis->tripletGrid = ! safeThis->tripletGrid;
                        safeThis->display.repaint();
                        break;
                    case 9:
                        safeThis->oscMode = OscilloscopeMode::Combined;
                        safeThis->display.repaint();
                        break;
                    case 10:
                        safeThis->oscMode = OscilloscopeMode::Magnitude;
                        safeThis->display.repaint();
                        break;
                    case 11:
                        safeThis->oscMode = OscilloscopeMode::Stereo;
                        safeThis->display.repaint();
                        break;
                    default: break;
                }
            });
    }

    void handleDisplayMouseDown (const juce::MouseEvent& event)
    {
        const auto plot = plotBoundsFrom (display.getContentBounds());
        if (plot.getWidth() < 8.0f || plot.getHeight() < 8.0f)
            return;

        // Pen tool workflow (unless holding Shift for temporary pointer)
        if (activeTool != EditTool::Pointer && ! event.mods.isShiftDown() && ! event.mods.isPopupMenu())
        {
            pushUndoSnapshot();
            penBaseNodes = processor.getShape();
            const float step = 1.0f / static_cast<float> (gridSubdivisions());
            const float rawX = std::clamp ((event.position.x - plot.getX()) / plot.getWidth(), 0.0f, 1.0f);
            const float rawY = std::clamp (1.0f - (event.position.y - plot.getY()) / plot.getHeight(), 0.0f, 1.0f);
            penStartX = std::floor (rawX / step) * step;
            penStartY = rawY;
            penDragged = false;
            dragMode = DragMode::None;
            const float width = hasLastPenStamp ? lastPenWidth : step;
            const float targetX = hasLastPenStamp && std::abs (rawX - lastPenEndX) < step * 0.5f
                ? lastPenEndX : penStartX;
            stampPenShape (targetX, hasLastPenStamp ? lastPenStartY : rawY,
                           std::min (1.0f, targetX + width),
                           hasLastPenStamp ? lastPenEndY : (1.0f - rawY * 0.5f),
                           activeTool);
            return;
        }

        auto nodes = processor.getShape();

        // Check End Marker handle in 1-Shot mode
        const bool looping = processor.parameters.getRawParameterValue ("looping")->load (std::memory_order_relaxed) >= 0.5f;
        if (! looping)
        {
            const float endNorm = std::clamp (
                processor.parameters.getRawParameterValue ("end_marker")->load (std::memory_order_relaxed),
                0.05f, 1.0f);
            const float ex = plot.getX() + endNorm * plot.getWidth();
            if (std::abs (event.position.x - ex) <= 8.0f && event.position.y <= plot.getY() + 18.0f)
            {
                dragMode = DragMode::EndMarker;
                return;
            }
        }

        const int hitNode = findNearestNode (nodes, plot, event.position, 11.0f);
        const int hitTension = hitNode < 0
            ? findNearestTensionHandle (nodes, plot, event.position, 10.0f) : -1;

        if (event.mods.isPopupMenu())
        {
            if (hitNode >= 0)
            {
                showNodeWeightMenu (hitNode, event.getScreenPosition());
                return;
            }
            if (hitTension >= 0)
            {
                pushUndoSnapshot();
                nodes[static_cast<std::size_t> (hitTension)].tension = 0.0f;
                processor.setShape (nodes);
                display.repaint();
                return;
            }
            showShapeContextMenu (event.getScreenPosition());
            return;
        }

        // Shift-click breakpoint cycles point weight (Soft -> Medium -> Hard)
        if (hitNode >= 0 && event.mods.isShiftDown())
        {
            pushUndoSnapshot();
            auto& w = nodes[static_cast<std::size_t> (hitNode)].weight;
            w = static_cast<PointWeight> ((static_cast<int> (w) + 1) % 3);
            processor.setShape (nodes);
            display.repaint();
            return;
        }

        if (event.getNumberOfClicks() >= 2 && hitNode > 0 && hitNode + 1 < static_cast<int> (nodes.size()))
        {
            nodes.erase (nodes.begin() + hitNode);
            primaryNode = -1;
            selectedNodes.clear();
            dragMode = DragMode::None;
            applyNewShape (nodes);
            refreshToolStripStyles();
            return;
        }

        // Check multi-selection box handles / body
        if (selectedNodes.size() >= 2 && hitNode < 0)
        {
            const auto selBox = selectionBounds (nodes, plot);
            if (selBox.expanded (6.0f).contains (event.position))
            {
                pushUndoSnapshot();
                selectionBaselineNodes = nodes;
                dragStartNorm = {
                    std::clamp ((event.position.x - plot.getX()) / plot.getWidth(), 0.0f, 1.0f),
                    std::clamp (1.0f - (event.position.y - plot.getY()) / plot.getHeight(), 0.0f, 1.0f)
                };
                if (std::abs (event.position.y - selBox.getY()) <= 6.0f)
                    dragMode = DragMode::ScaleTop;
                else if (std::abs (event.position.y - selBox.getBottom()) <= 6.0f)
                    dragMode = DragMode::ScaleBottom;
                else if (std::abs (event.position.x - selBox.getX()) <= 6.0f)
                    dragMode = DragMode::ScaleLeft;
                else if (std::abs (event.position.x - selBox.getRight()) <= 6.0f)
                    dragMode = DragMode::ScaleRight;
                else
                    dragMode = DragMode::MoveSelection;
                return;
            }
        }

        if (hitNode >= 0)
        {
            pushUndoSnapshot();
            primaryNode = hitNode;
            if (std::find (selectedNodes.begin(), selectedNodes.end(), hitNode) == selectedNodes.end())
                selectedNodes.clear();
            dragMode = DragMode::Node;
            refreshToolStripStyles();
            display.repaint();
            return;
        }

        if (hitTension >= 0)
        {
            pushUndoSnapshot();
            activeSegment = hitTension;
            dragStartY = event.position.y;
            dragStartTension = nodes[static_cast<std::size_t> (hitTension)].tension;
            dragMode = DragMode::Tension;
            display.repaint();
            return;
        }

        // Ctrl-click or double-click empty space adds point immediately; single-click adds point unless dragging marquee
        if (event.mods.isCtrlDown())
        {
            if (nodes.size() >= static_cast<std::size_t> (ChainMasterProcessor::maximumShapeNodes))
                return;
            pushUndoSnapshot();
            const float x = snapX (
                std::clamp ((event.position.x - plot.getX()) / plot.getWidth(), 0.002f, 0.998f),
                event.mods);
            const float y = std::clamp (1.0f - (event.position.y - plot.getY()) / plot.getHeight(), 0.0f, 1.0f);
            nodes.push_back ({ x, y, 0.0f, PointWeight::Soft });
            processor.setShape (nodes);
            const auto updated = processor.getShape();
            primaryNode = static_cast<int> (std::min_element (
                updated.begin(), updated.end(), [x] (const ShapeNode& a, const ShapeNode& b)
                { return std::abs (a.x - x) < std::abs (b.x - x); }) - updated.begin());
            selectedNodes.clear();
            dragMode = DragMode::Node;
            display.repaint();
            return;
        }

        // Start marquee / click-to-insert candidate
        marqueeStart = event.position;
        marqueeEnd = event.position;
        marqueeMoved = false;
        dragMode = DragMode::Marquee;
    }

    void handleDisplayMouseDrag (const juce::MouseEvent& event)
    {
        const auto plot = plotBoundsFrom (display.getContentBounds());
        if (plot.getWidth() < 8.0f || plot.getHeight() < 8.0f)
            return;

        if (activeTool != EditTool::Pointer && ! event.mods.isShiftDown())
        {
            penDragged = true;
            const float rawX = std::clamp ((event.position.x - plot.getX()) / plot.getWidth(), 0.0f, 1.0f);
            const float rawY = std::clamp (1.0f - (event.position.y - plot.getY()) / plot.getHeight(), 0.0f, 1.0f);
            const float snappedEnd = snapX (rawX, juce::ModifierKeys::shiftModifier);
            stampPenShape (penStartX, penStartY, snappedEnd, rawY, activeTool);
            return;
        }

        if (dragMode == DragMode::EndMarker)
        {
            const float normX = std::clamp ((event.position.x - plot.getX()) / plot.getWidth(), 0.05f, 1.0f);
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (
                    processor.parameters.getParameter ("end_marker")))
                p->setValueNotifyingHost (p->convertTo0to1 (normX));
            display.repaint();
            return;
        }

        if (dragMode == DragMode::Marquee)
        {
            marqueeEnd = event.position;
            if (marqueeStart.getDistanceFrom (marqueeEnd) > 4.0f)
                marqueeMoved = true;
            display.repaint();
            return;
        }

        auto nodes = processor.getShape();
        if (dragMode == DragMode::Tension
            && activeSegment >= 0
            && activeSegment + 1 < static_cast<int> (nodes.size()))
        {
            const float delta = (dragStartY - event.position.y) / 70.0f;
            nodes[static_cast<std::size_t> (activeSegment)].tension =
                std::clamp (dragStartTension + delta, -1.0f, 1.0f);
            processor.setShape (nodes);
            display.repaint();
            return;
        }

        if (dragMode == DragMode::MoveSelection
            || dragMode == DragMode::ScaleTop || dragMode == DragMode::ScaleBottom
            || dragMode == DragMode::ScaleLeft || dragMode == DragMode::ScaleRight)
        {
            const float curX = std::clamp ((event.position.x - plot.getX()) / plot.getWidth(), 0.0f, 1.0f);
            const float curY = std::clamp (1.0f - (event.position.y - plot.getY()) / plot.getHeight(), 0.0f, 1.0f);
            const float dx = curX - dragStartNorm.x;
            const float dy = curY - dragStartNorm.y;

            auto next = selectionBaselineNodes;
            float minX = 1.0f, maxX = 0.0f, minY = 1.0f, maxY = 0.0f;
            for (const int idx : selectedNodes)
            {
                if (idx < 0 || idx >= static_cast<int> (selectionBaselineNodes.size())) continue;
                const auto& bn = selectionBaselineNodes[static_cast<std::size_t> (idx)];
                minX = std::min (minX, bn.x); maxX = std::max (maxX, bn.x);
                minY = std::min (minY, bn.y); maxY = std::max (maxY, bn.y);
            }
            const float spanX = std::max (0.01f, maxX - minX);
            const float spanY = std::max (0.01f, maxY - minY);

            for (const int idx : selectedNodes)
            {
                if (idx < 0 || idx >= static_cast<int> (next.size())) continue;
                auto& n = next[static_cast<std::size_t> (idx)];
                const auto& bn = selectionBaselineNodes[static_cast<std::size_t> (idx)];
                if (dragMode == DragMode::MoveSelection)
                {
                    n.y = std::clamp (bn.y + dy, 0.0f, 1.0f);
                    if (idx > 0 && idx + 1 < static_cast<int> (next.size()))
                        n.x = std::clamp (bn.x + dx, 0.002f, 0.998f);
                }
                else if (dragMode == DragMode::ScaleTop)
                {
                    const float newMax = std::clamp (maxY + dy, minY + 0.01f, 1.0f);
                    n.y = std::clamp (minY + ((bn.y - minY) / spanY) * (newMax - minY), 0.0f, 1.0f);
                }
                else if (dragMode == DragMode::ScaleBottom)
                {
                    const float newMin = std::clamp (minY + dy, 0.0f, maxY - 0.01f);
                    n.y = std::clamp (maxY - ((maxY - bn.y) / spanY) * (maxY - newMin), 0.0f, 1.0f);
                }
                else if (dragMode == DragMode::ScaleLeft && idx > 0 && idx + 1 < static_cast<int> (next.size()))
                {
                    const float newMin = std::clamp (minX + dx, 0.002f, maxX - 0.01f);
                    n.x = std::clamp (maxX - ((maxX - bn.x) / spanX) * (maxX - newMin), 0.002f, 0.998f);
                }
                else if (dragMode == DragMode::ScaleRight && idx > 0 && idx + 1 < static_cast<int> (next.size()))
                {
                    const float newMax = std::clamp (maxX + dx, minX + 0.01f, 0.998f);
                    n.x = std::clamp (minX + ((bn.x - minX) / spanX) * (newMax - minX), 0.002f, 0.998f);
                }
            }
            processor.setShape (next);
            display.repaint();
            return;
        }

        if (dragMode != DragMode::Node
            || primaryNode < 0
            || primaryNode >= static_cast<int> (nodes.size()))
            return;

        const float y = std::clamp (1.0f - (event.position.y - plot.getY()) / plot.getHeight(), 0.0f, 1.0f);
        auto& node = nodes[static_cast<std::size_t> (primaryNode)];
        node.y = y;

        if (primaryNode > 0 && primaryNode + 1 < static_cast<int> (nodes.size()))
        {
            const float minX = nodes[static_cast<std::size_t> (primaryNode - 1)].x + 0.004f;
            const float maxX = nodes[static_cast<std::size_t> (primaryNode + 1)].x - 0.004f;
            const float rawX = (event.position.x - plot.getX()) / plot.getWidth();
            node.x = std::clamp (snapX (rawX, event.mods), minX, std::max (minX, maxX));
        }

        processor.setShape (nodes);
        display.repaint();
    }

    void handleDisplayMouseUp (const juce::MouseEvent& event)
    {
        const auto plot = plotBoundsFrom (display.getContentBounds());
        if (dragMode == DragMode::Marquee && plot.getWidth() >= 8.0f && plot.getHeight() >= 8.0f)
        {
            auto nodes = processor.getShape();
            if (marqueeMoved)
            {
                const auto mr = juce::Rectangle<float>::leftTopRightBottom (
                    std::min (marqueeStart.x, marqueeEnd.x),
                    std::min (marqueeStart.y, marqueeEnd.y),
                    std::max (marqueeStart.x, marqueeEnd.x),
                    std::max (marqueeStart.y, marqueeEnd.y));
                selectedNodes.clear();
                for (std::size_t i = 0; i < nodes.size(); ++i)
                {
                    const float nx = plot.getX() + nodes[i].x * plot.getWidth();
                    const float ny = plot.getBottom() - nodes[i].y * plot.getHeight();
                    if (mr.contains (nx, ny))
                        selectedNodes.push_back (static_cast<int> (i));
                }
                primaryNode = -1;
            }
            else if (nodes.size() < static_cast<std::size_t> (ChainMasterProcessor::maximumShapeNodes))
            {
                selectedNodes.clear();
                const float x = snapX (
                    std::clamp ((event.position.x - plot.getX()) / plot.getWidth(), 0.002f, 0.998f),
                    event.mods);
                const float y = std::clamp (1.0f - (event.position.y - plot.getY()) / plot.getHeight(), 0.0f, 1.0f);
                nodes.push_back ({ x, y, 0.0f, PointWeight::Soft });
                applyNewShape (nodes);
                const auto updated = processor.getShape();
                primaryNode = static_cast<int> (std::min_element (
                    updated.begin(), updated.end(), [x] (const ShapeNode& a, const ShapeNode& b)
                    { return std::abs (a.x - x) < std::abs (b.x - x); }) - updated.begin());
            }
            refreshToolStripStyles();
        }
        dragMode = DragMode::None;
        activeSegment = -1;
        display.repaint();
    }

    void handleDisplayMouseWheel (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
    {
        const auto plot = plotBoundsFrom (display.getContentBounds());
        if (plot.getWidth() < 8.0f)
            return;
        const float x = std::clamp ((event.position.x - plot.getX()) / plot.getWidth(), 0.0f, 1.0f);
        auto nodes = processor.getShape();
        for (std::size_t i = 0; i + 1 < nodes.size(); ++i)
        {
            if (x >= nodes[i].x && x <= nodes[i + 1].x)
            {
                pushUndoSnapshot();
                nodes[i].tension = std::clamp (nodes[i].tension + wheel.deltaY * 0.25f, -1.0f, 1.0f);
                processor.setShape (nodes);
                display.repaint();
                break;
            }
        }
    }

    ChainMasterProcessor& processor;
    mx::MxLavaKnobControl mix, trim, smooth, freeRate, lowFreq, highFreq;
    mx::MxLavaKnobControl audioThresh, audioDetail, audioShift, audioLowHz, audioHighHz;
    mx::MxComboBox sidechainBox, divisionBox, audioAlgoBox;
    mx::MxToggle showScToggle, scListenToggle, bandToggle, bypass;
    mx::MxValueField sidechainLabel, scStatusLabel, audioAlgoLabel;
    StereoLevelMeter inputMeter { StereoLevelMeter::Density::Compact };
    StereoLevelMeter outputMeter { StereoLevelMeter::Density::Compact };
    StereoLevelMeter sidechainMeter { StereoLevelMeter::Density::Compact };
    juce::Component toolStripPanel;
    CompactToolButton ptrToolBtn, snapToolBtn, selectAllBtn, linePenBtn, arcPenBtn, sCurvePenBtn;
    CompactToolButton lfoModeBtn, divPrevBtn, divNextBtn, trigSyncBtn, trigMidiBtn, trigAudioBtn, loopBtn, trigSetupBtn;
    CompactToolButton clearWaveBtn, randWaveBtn, doubleWaveBtn, shiftLeftBtn, shiftRightBtn, undoWaveBtn, redoWaveBtn, moreWaveBtn;
    std::array<CompactToolButton, 10> wavePresetButtons;
    mx::MxGlassDisplay display;
    ChainDisplayPanel displayAndMeters;
    bool updatingSidechainCombo = false;
    bool snapEnabled = false;
    bool tripletGrid = false;
    bool showingAudioSetup = false;
    EditTool activeTool = EditTool::Pointer;
    OscilloscopeMode oscMode = OscilloscopeMode::Combined;
    DragMode dragMode = DragMode::None;
    int primaryNode = -1;
    int activeSegment = -1;
    std::vector<int> selectedNodes;
    std::vector<ShapeNode> selectionBaselineNodes;
    std::vector<ShapeNode> waveClipboard;
    std::vector<ShapeNode> penBaseNodes;
    std::vector<std::vector<ShapeNode>> undoStack, redoStack;
    juce::Point<float> marqueeStart, marqueeEnd, dragStartNorm;
    bool marqueeMoved = false;
    float dragStartY = 0.0f;
    float dragStartTension = 0.0f;
    float penStartX = 0.0f, penStartY = 1.0f;
    float lastPenStartY = 1.0f, lastPenEndY = 0.0f, lastPenWidth = 0.25f, lastPenEndX = 0.0f;
    bool penDragged = false, hasLastPenStamp = false;
};

class ChainMasterEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer,
                                private juce::ChangeListener
{
public:
    explicit ChainMasterEditor (ChainMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor), chainProcessor (processor),
          controls (processor)
    {
        shell.setSizeClass (mx::MxSizeClass::L);
        shell.setDisplay (&controls.displayAndMetersPanel());
        shell.setBody (controls);
        shell.setSkin (mx::MxSkin::current());
        shell.setPresetControlsVisible (true);
        shell.setABControlVisible (true);
        abState.initialise (chainProcessor);
        shell.onABToggled = [this] (bool toB)
        {
            abState.swapTo (chainProcessor, toB);
            controls.refreshSidechainSources();
            controls.shapeDisplay().repaint();
        };
        mx::MxSkinManager::getInstance().addChangeListener (this);
        shell.setDisplayHeightOverride (216);

        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Init", {
            { "division", "1/4" }, { "smooth", "12%" }, { "trim_db", "0.0 dB" },
            { "mix", "100%" }, { "band_enabled", "Off" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Tight Kick Duck", {
            { "division", "1/4" }, { "smooth", "8%" }, { "trim_db", "0.0 dB" },
            { "mix", "100%" }, { "band_enabled", "Off" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Deep Bass Pump", {
            { "division", "1/4" }, { "smooth", "18%" }, { "trim_db", "0.0 dB" },
            { "mix", "90%" }, { "band_enabled", "Off" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Sub Only (<180 Hz)", {
            { "division", "1/4" }, { "smooth", "10%" }, { "mix", "100%" }, { "band_enabled", "On" },
            { "low_freq", "20 Hz" }, { "high_freq", "180 Hz" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Mid Pocket (350-4k)", {
            { "division", "1/4" }, { "smooth", "15%" }, { "mix", "85%" }, { "band_enabled", "On" },
            { "low_freq", "350 Hz" }, { "high_freq", "4000 Hz" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Trance Gate", {
            { "division", "1/2" }, { "smooth", "10%" }, { "mix", "100%" }, { "band_enabled", "Off" }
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
            const auto name = chainProcessor.parameters.state.getProperty ("presetName").toString();
            chainProcessor.setShape (shapePresetForName (name));
            controls.updateBandControlsState();
            controls.shapeDisplay().repaint();
        };
        shell.onResetRequested = [this]
        {
            juce::String error;
            if (! presetManager->loadPreset (0, error))
                return;
            if (presetController->onPresetLoaded)
                presetController->onPresetLoaded();
            presetController->refresh();
        };
        addAndMakeVisible (shell);
        setResizable (false, false);
        setSize (760, 500);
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
        controls.refreshSkin();
        controls.shapeDisplay().repaint();
        repaint();
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    void timerCallback() override
    {
        controls.refreshSidechainSources();
        controls.updateBandControlsState();
        controls.updateTriggerFeedback();
        controls.shapeDisplay().repaint();
        controls.setLevels (chainProcessor.inputLevel(), chainProcessor.outputLevel(),
                            chainProcessor.sidechainLevel());
    }

    ChainMasterProcessor& chainProcessor;
    ChainControlPanel controls;
    mx::MxPluginShell shell { "Chain Master", "VOLUMESHAPER / SIDECHAIN & BAND",
                              mx::MxSizeClass::L };
    MxAudioProcessorABState abState;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};
}

juce::AudioProcessorEditor* createChainMasterEditor (ChainMasterProcessor& processor)
{
    return new ChainMasterEditor (processor);
}
