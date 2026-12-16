#include "DeviceView.h"
#include "IconActionButton.h"
#include "Icons.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
float readParamNormalized (const DeviceParameterBridge& bridge, const juce::String& paramId,
                           float fallback = 0.0f)
{
    return bridge.getNormalized ? bridge.getNormalized (paramId, fallback) : fallback;
}

bool isNativeIdentifier (const juce::String& id)
{
    return id.startsWith ("MaXXXtudio.");
}

juce::Colour precisionCurveAccent()
{
    return juce::Colour (0xff38bdf8);
}

void drawPrecisionDeviceMeter (juce::Graphics& g, juce::Rectangle<float> bounds, float amount)
{
    if (bounds.isEmpty())
        return;

    const float clamped = juce::jlimit (0.0f, 1.0f, amount);
    const bool overZeroDb = amount > 1.0f;
    const int segmentCount = std::clamp (static_cast<int> (bounds.getHeight() / 3.2f), 10, 24);
    constexpr float gap = 1.0f;
    const float segH = std::max (1.2f, (bounds.getHeight() - gap * static_cast<float> (segmentCount - 1))
                                       / static_cast<float> (segmentCount));
    const int activeSegments = clamped > 0.0f
        ? std::clamp (static_cast<int> (std::ceil (clamped * static_cast<float> (segmentCount))), 1, segmentCount)
        : 0;

    for (int i = 0; i < segmentCount; ++i)
    {
        const float y = bounds.getBottom() - static_cast<float> (i + 1) * segH - static_cast<float> (i) * gap;
        const auto seg = juce::Rectangle<float> (bounds.getX(), y, bounds.getWidth(), segH);
        const float level = (static_cast<float> (i) + 0.5f) / static_cast<float> (segmentCount);
        juce::Colour colour (0xff1d2128);
        if (i < activeSegments)
        {
            if (overZeroDb && i == segmentCount - 1)
                colour = juce::Colour (0xfff43f5e);
            else if (level > 0.88f)
                colour = juce::Colour (0xfff59e0b);
            else
                colour = level > 0.55f ? juce::Colour (0xff34d399) : juce::Colour (0xff22c55e);
        }
        g.setColour (colour);
        g.fillRoundedRectangle (seg, 0.8f);
    }
}

juce::File extractAudioDropFile (const juce::String& description)
{
    if (! description.startsWith ("audio:"))
        return {};
    const juce::File f (description.substring (6));
    return f.existsAsFile() ? f : juce::File();
}

const std::array<juce::Colour, 8>& eqBandPalette()
{
    static const std::array<juce::Colour, 8> colours {
        juce::Colour::fromRGB (92, 168, 255),
        juce::Colour::fromRGB (96, 210, 170),
        juce::Colour::fromRGB (145, 215, 108),
        juce::Colour::fromRGB (240, 200, 88),
        juce::Colour::fromRGB (245, 146, 86),
        juce::Colour::fromRGB (235, 104, 134),
        juce::Colour::fromRGB (194, 132, 245),
        juce::Colour::fromRGB (122, 198, 245)
    };
    return colours;
}

float eqFrequencyHz (float fNorm)
{
    return 20.0f * std::pow (1000.0f, std::clamp (fNorm, 0.0f, 1.0f));
}

float eqGainDb (float gNorm)
{
    return std::clamp (gNorm, 0.0f, 1.0f) * 36.0f - 18.0f;
}

float eqQualityValue (float qNorm)
{
    return 0.1f * std::pow (100.0f, std::clamp (qNorm, 0.0f, 1.0f));
}

float evaluateInlineBandGainDb (int filterType, float t, float fNorm, float gainDb, float qNorm)
{
    const float q = eqQualityValue (qNorm);
    const float dist = (t - fNorm) * (2.4f + std::sqrt (q) * 3.8f);
    switch (filterType)
    {
        case 0: // Bell
            return gainDb * std::exp (-dist * dist);
        case 1: // Low Shelf
        {
            const float s = 1.0f / (1.0f + std::exp ((t - fNorm) * 14.0f));
            return gainDb * s;
        }
        case 2: // High Shelf
        {
            const float s = 1.0f / (1.0f + std::exp ((fNorm - t) * 14.0f));
            return gainDb * s;
        }
        case 3: // HPF
        {
            if (t >= fNorm)
                return 0.0f;
            const float drop = (fNorm - t) * 42.0f;
            return -std::min (24.0f, drop * drop * 0.55f);
        }
        case 4: // LPF
        {
            if (t <= fNorm)
                return 0.0f;
            const float drop = (t - fNorm) * 42.0f;
            return -std::min (24.0f, drop * drop * 0.55f);
        }
        default:
            return 0.0f;
    }
}

class InlineKnob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    InlineKnob (DeviceParameterBridge paramBridge, juce::String paramId, juce::String labelText,
                bool bipolarArc = false, std::function<void()> onEdited = {},
                std::function<void (juce::ModifierKeys)> onSelect = {},
                std::function<void (juce::Point<int>)> onContextMenu = {})
        : bridge (std::move (paramBridge)), parameterId (std::move (paramId)),
          caption (std::move (labelText)), bipolar (bipolarArc),
          editedCallback (std::move (onEdited)),
          selectCallback (std::move (onSelect)),
          contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        refreshTooltip();
    }

    void setParameter (juce::String newParamId, juce::String newCaption, bool newBipolar)
    {
        if (parameterId == newParamId && caption == newCaption && bipolar == newBipolar)
            return;
        parameterId = std::move (newParamId);
        caption = std::move (newCaption);
        bipolar = newBipolar;
        refreshTooltip();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        const float labelH = 13.0f;
        auto labelArea = area.removeFromBottom (labelH);
        const float maxKnob = std::min ({ area.getWidth() - 4.0f, area.getHeight() - 2.0f, 44.0f });
        if (maxKnob < 16.0f)
            return;

        const auto knobBounds = area.withSizeKeepingCentre (maxKnob, maxKnob);
        const auto centre = knobBounds.getCentre();
        const float radius = maxKnob * 0.5f;
        const float tickRadius = radius * 0.94f;
        const float arcRadius = radius * 0.78f;
        const float capRadius = std::max (5.0f, radius * 0.65f);

        constexpr float startAngle = -juce::MathConstants<float>::pi * 0.75f;
        constexpr float endAngle = juce::MathConstants<float>::pi * 0.75f;
        const float value = std::clamp (readParamNormalized (bridge, parameterId, 0.5f), 0.0f, 1.0f);
        const float angle = startAngle + value * (endAngle - startAngle);

        // Thin recessed groove + active precision arc
        juce::Path trackArc;
        trackArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff121418));
        g.strokePath (trackArc, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto litColour = precisionCurveAccent();
        const float activeMin = bipolar ? std::min (0.0f, angle) : startAngle;
        const float activeMax = bipolar ? std::max (0.0f, angle) : angle;
        if (std::abs (activeMax - activeMin) >= 0.02f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, activeMin, activeMax, true);
            g.setColour (litColour.withAlpha (hovered || dragging ? 0.95f : 0.82f));
            g.strokePath (valueArc, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // 11-dot perimeter tick ring matching MxKnob
        constexpr int tickCount = 11;
        const auto litDotColour = litColour.interpolatedWith (juce::Colours::white, 0.35f);
        for (int i = 0; i < tickCount; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (tickCount - 1);
            const float tickAngle = startAngle + t * (endAngle - startAngle);
            const bool lit = tickAngle >= activeMin - 0.06f && tickAngle <= activeMax + 0.06f;
            const float tx = centre.x + std::sin (tickAngle) * tickRadius;
            const float ty = centre.y - std::cos (tickAngle) * tickRadius;
            const float dotSize = (i == 0 || i == 5 || i == 10) ? 2.2f : 1.75f;
            g.setColour (lit ? litDotColour.withAlpha (hovered || dragging ? 1.0f : 0.95f)
                             : theme::textDim().withAlpha (0.55f));
            g.fillEllipse (tx - dotSize * 0.5f, ty - dotSize * 0.5f, dotSize, dotSize);
        }

        // Satin dark graphite knob cap matching MxKnob
        const auto capRect = juce::Rectangle<float> (
            centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (capRect.translated (0.0f, 1.0f));
        juce::ColourGradient capGrad (juce::Colour (hovered ? 0xff2d323b : 0xff272b33),
                                      capRect.getX(), capRect.getY(),
                                      juce::Colour (0xff15171c),
                                      capRect.getX(), capRect.getBottom(), false);
        g.setGradientFill (capGrad);
        g.fillEllipse (capRect);
        g.setColour (hovered || dragging ? litColour.withAlpha (0.85f)
                                         : theme::ThemeColors::border_subtle.brighter (0.40f));
        g.drawEllipse (capRect, 1.0f);
        juce::Path topHighlight;
        topHighlight.addCentredArc (centre.x, centre.y, capRadius - 1.2f, capRadius - 1.2f, 0.0f,
                                    -juce::MathConstants<float>::pi * 0.42f,
                                    juce::MathConstants<float>::pi * 0.42f, true);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.strokePath (topHighlight, juce::PathStrokeType (0.9f));

        // Crisp white pointer notch
        const float px = centre.x + std::sin (angle) * (capRadius - 2.0f);
        const float py = centre.y - std::cos (angle) * (capRadius - 2.0f);
        const float ix = centre.x + std::sin (angle) * (capRadius * 0.24f);
        const float iy = centre.y - std::cos (angle) * (capRadius * 0.24f);
        g.setColour (juce::Colour (0xfff1f5f9));
        g.drawLine (ix, iy, px, py, 1.6f);

        g.setColour (hovered || dragging ? theme::text() : theme::textDim());
        g.setFont (theme::fontOptions (10.5f));
        g.drawText (caption, labelArea.toNearestInt(), juce::Justification::centred, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectCallback)
            selectCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;
        if (bridge.hasParameter && bridge.hasParameter (parameterId))
        {
            dragging = true;
            dragStartY = e.position.y;
            dragStartValue = readParamNormalized (bridge, parameterId, 0.5f);
            if (bridge.beginGesture)
                bridge.beginGesture (parameterId);
            refreshTooltip();
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;
        if (bridge.setNormalized)
        {
            const float sensitivity = e.mods.isShiftDown() ? 420.0f : 140.0f;
            const float delta = (dragStartY - e.position.y) / sensitivity;
            const float next = std::clamp (dragStartValue + delta, 0.0f, 1.0f);
            bridge.setNormalized (parameterId, next);
            refreshTooltip();
            repaint();
            if (editedCallback)
                editedCallback();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
            return;
        }
        if (! dragging)
            return;
        dragging = false;
        if (bridge.endGesture)
            bridge.endGesture (parameterId);
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (bridge.hasParameter && bridge.hasParameter (parameterId)
            && bridge.getDefaultNormalized && bridge.setNormalized)
        {
            if (bridge.beginGesture)
                bridge.beginGesture (parameterId);
            bridge.setNormalized (parameterId, bridge.getDefaultNormalized (parameterId));
            if (bridge.endGesture)
                bridge.endGesture (parameterId);
            refreshTooltip();
            repaint();
            if (editedCallback)
                editedCallback();
        }
    }

private:
    void refreshTooltip()
    {
        if (bridge.getValueText)
        {
            const auto valueText = bridge.getValueText (parameterId);
            if (valueText.isNotEmpty())
            {
                setTooltip (caption + ": " + valueText);
                return;
            }
        }
        setTooltip (caption);
    }

    DeviceParameterBridge bridge;
    juce::String parameterId, caption;
    bool bipolar = false;
    std::function<void()> editedCallback;
    std::function<void (juce::ModifierKeys)> selectCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    bool hovered = false, dragging = false, popupRequested = false;
    float dragStartY = 0.0f, dragStartValue = 0.0f;
};

class InlineTogglePill final : public juce::Component, public juce::SettableTooltipClient
{
public:
    InlineTogglePill (DeviceParameterBridge paramBridge, juce::String paramId, juce::String labelText,
                      std::function<void()> onEdited = {},
                      std::function<void (juce::ModifierKeys)> onSelect = {},
                      std::function<void (juce::Point<int>)> onContextMenu = {})
        : bridge (std::move (paramBridge)), parameterId (std::move (paramId)),
          caption (std::move (labelText)), editedCallback (std::move (onEdited)),
          selectCallback (std::move (onSelect)), contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        setTooltip (caption);
    }

    void setParameter (juce::String newParamId, juce::String newCaption)
    {
        parameterId = std::move (newParamId);
        caption = std::move (newCaption);
        setTooltip (caption);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool active = readParamNormalized (bridge, parameterId, 0.0f) >= 0.5f;
        const auto accent = precisionCurveAccent();
        g.setColour (active ? accent.withAlpha (hovered ? 0.28f : 0.20f)
                            : juce::Colour (0xff121419).withAlpha (hovered ? 0.96f : 0.88f));
        g.fillRoundedRectangle (r, 3.5f);
        g.setColour (active ? accent.withAlpha (0.85f)
                            : (hovered ? theme::border().brighter (0.35f)
                                       : theme::ThemeColors::border_subtle.brighter (0.15f)));
        g.drawRoundedRectangle (r, 3.5f, 1.0f);
        g.setColour (active ? juce::Colours::white : theme::textDim().brighter (0.15f));
        g.setFont (theme::fontOptions (9.0f, juce::Font::bold));
        g.drawText (caption, r.toNearestInt(), juce::Justification::centred, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectCallback)
            selectCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;
        if (bridge.hasParameter && bridge.hasParameter (parameterId) && bridge.setNormalized)
        {
            const bool next = readParamNormalized (bridge, parameterId, 0.0f) < 0.5f;
            if (bridge.beginGesture)
                bridge.beginGesture (parameterId);
            bridge.setNormalized (parameterId, next ? 1.0f : 0.0f);
            if (bridge.endGesture)
                bridge.endGesture (parameterId);
            repaint();
            if (editedCallback)
                editedCallback();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
        }
    }

private:
    DeviceParameterBridge bridge;
    juce::String parameterId, caption;
    std::function<void()> editedCallback;
    std::function<void (juce::ModifierKeys)> selectCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    bool hovered = false, popupRequested = false;
};

class EqInlineDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    EqInlineDisplay (DeviceParameterBridge paramBridge,
                     std::function<int()> getSelectedBand,
                     std::function<void (int)> onSelectBand,
                     std::function<void()> onEdited,
                     std::function<void (juce::ModifierKeys)> onSelectBox,
                     std::function<void (juce::Point<int>)> onContextMenu)
        : bridge (std::move (paramBridge)),
          selectedBandGetter (std::move (getSelectedBand)),
          selectBandCallback (std::move (onSelectBand)),
          editedCallback (std::move (onEdited)),
          selectBoxCallback (std::move (onSelectBox)),
          contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        setTooltip ("Drag node: Freq/Gain | Scroll: Q | Ctrl+Click: On/Off");
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat();
        g.setColour (theme::background().darker (0.22f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.85f));
        g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);

        // Log-freq and 0 dB hairlines
        g.setColour (theme::gridLine().withAlpha (0.30f));
        for (float fHz : { 50.0f, 100.0f, 500.0f, 1000.0f, 5000.0f, 10000.0f })
        {
            const float fNorm = std::clamp (std::log10 (fHz / 20.0f) / 3.0f, 0.0f, 1.0f);
            const float gx = box.getX() + 4.0f + fNorm * (box.getWidth() - 8.0f);
            g.drawVerticalLine (juce::roundToInt (gx), box.getY() + 2.0f, box.getBottom() - 2.0f);
        }
        g.drawHorizontalLine (juce::roundToInt (box.getCentreY()), box.getX() + 2.0f, box.getRight() - 2.0f);

        g.saveState();
        g.reduceClipRegion (box.reduced (1.5f).toNearestInt());

        const int selectedBand = selectedBandGetter ? selectedBandGetter() : 0;
        const int steps = 72;
        juce::Path curve, fillPath, selectedCurve;

        struct BandState { bool enabled; float fNorm; float gNorm; float qNorm; int type; };
        std::array<BandState, 8> bands {};
        static constexpr std::array<float, 8> defaultPos { 0.08f, 0.20f, 0.34f, 0.48f, 0.62f, 0.76f, 0.86f, 0.94f };
        for (int b = 0; b < 8; ++b)
        {
            const auto p = "band" + juce::String (b + 1) + "_";
            bands[static_cast<std::size_t> (b)] = {
                readParamNormalized (bridge, p + "enabled", 1.0f) >= 0.5f,
                readParamNormalized (bridge, p + "frequency", defaultPos[static_cast<std::size_t> (b)]),
                readParamNormalized (bridge, p + "gain", 0.5f),
                readParamNormalized (bridge, p + "quality", 0.5f),
                std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4)
            };
        }

        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (steps);
            float dbSum = 0.0f;
            float selDb = 0.0f;
            for (int b = 0; b < 8; ++b)
            {
                const auto& st = bands[static_cast<std::size_t> (b)];
                if (! st.enabled)
                    continue;
                const float bandDb = evaluateInlineBandGainDb (st.type, t, st.fNorm, eqGainDb (st.gNorm), st.qNorm);
                dbSum += bandDb;
                if (b == selectedBand)
                    selDb = bandDb;
            }
            const float normY = std::clamp (dbSum / 18.0f, -1.0f, 1.0f);
            const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
            const float py = box.getCentreY() - normY * (box.getHeight() * 0.41f);
            const float selY = box.getCentreY() - std::clamp (selDb / 18.0f, -1.0f, 1.0f) * (box.getHeight() * 0.41f);
            if (i == 0)
            {
                curve.startNewSubPath (px, py);
                selectedCurve.startNewSubPath (px, selY);
                fillPath.startNewSubPath (px, box.getCentreY());
                fillPath.lineTo (px, py);
            }
            else
            {
                curve.lineTo (px, py);
                selectedCurve.lineTo (px, selY);
                fillPath.lineTo (px, py);
            }
        }
        fillPath.lineTo (box.getRight() - 4.0f, box.getCentreY());
        fillPath.closeSubPath();
        g.setColour (precisionCurveAccent().withAlpha (0.18f));
        g.fillPath (fillPath);

        if (bands[static_cast<std::size_t> (selectedBand)].enabled)
        {
            g.setColour (eqBandPalette()[static_cast<std::size_t> (selectedBand)].withAlpha (0.45f));
            g.strokePath (selectedCurve, juce::PathStrokeType (1.2f));
        }

        g.setColour (precisionCurveAccent().withAlpha (0.94f));
        g.strokePath (curve, juce::PathStrokeType (1.7f));

        // 8 Band handles
        const auto& colours = eqBandPalette();
        for (int b = 0; b < 8; ++b)
        {
            const auto& st = bands[static_cast<std::size_t> (b)];
            const auto pt = nodePointFor (b, st.fNorm, st.gNorm, st.type);
            const bool sel = (b == selectedBand);
            const float radius = sel ? 4.8f : 3.5f;
            const auto c = colours[static_cast<std::size_t> (b)];
            if (sel)
            {
                g.setColour (c.withAlpha (0.28f));
                g.fillEllipse (pt.x - radius - 2.5f, pt.y - radius - 2.5f, (radius + 2.5f) * 2.0f, (radius + 2.5f) * 2.0f);
            }
            g.setColour (st.enabled ? c : theme::background());
            g.fillEllipse (pt.x - radius, pt.y - radius, radius * 2.0f, radius * 2.0f);
            g.setColour (sel ? juce::Colours::white : (st.enabled ? c.brighter (0.25f) : theme::textDim()));
            g.drawEllipse (pt.x - radius, pt.y - radius, radius * 2.0f, radius * 2.0f, sel ? 1.3f : 0.9f);
        }

        // Readout badge for active band
        const auto& activeSt = bands[static_cast<std::size_t> (selectedBand)];
        const float hz = eqFrequencyHz (activeSt.fNorm);
        const juce::String freqTxt = hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (hz)) + "Hz";
        const juce::String gainTxt = activeSt.type <= 2 ? (" " + juce::String (eqGainDb (activeSt.gNorm), 1) + "dB") : juce::String();
        g.setColour (theme::textDim());
        g.setFont (Fonts::mono (8.5f));
        g.drawText ("B" + juce::String (selectedBand + 1) + " " + freqTxt + gainTxt,
                    box.reduced (5.0f, 2.0f).toNearestInt(), juce::Justification::topRight, true);

        g.restoreState();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectBoxCallback)
            selectBoxCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;

        int nearestBand = findNearestBand (e.position, 14.0f);
        if (nearestBand < 0)
            nearestBand = findNearestBand (e.position, 1000.0f);
        if (nearestBand < 0)
            return;

        if (selectBandCallback)
            selectBandCallback (nearestBand);

        const auto p = "band" + juce::String (nearestBand + 1) + "_";
        if (e.mods.isCtrlDown() || e.mods.isCommandDown())
        {
            const bool nextEnabled = readParamNormalized (bridge, p + "enabled", 1.0f) < 0.5f;
            if (bridge.setNormalized)
                bridge.setNormalized (p + "enabled", nextEnabled ? 1.0f : 0.0f);
            repaint();
            if (editedCallback)
                editedCallback();
            return;
        }

        draggedBand = nearestBand;
        if (bridge.beginGesture)
        {
            bridge.beginGesture (p + "frequency");
            bridge.beginGesture (p + "gain");
        }
        updateBandFromPosition (e.position);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (draggedBand >= 0)
            updateBandFromPosition (e.position);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
            return;
        }
        if (draggedBand >= 0)
        {
            const auto p = "band" + juce::String (draggedBand + 1) + "_";
            if (bridge.endGesture)
            {
                bridge.endGesture (p + "frequency");
                bridge.endGesture (p + "gain");
            }
            draggedBand = -1;
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int b = findNearestBand (e.position, 14.0f);
        if (b < 0 || ! bridge.setNormalized)
            return;
        if (selectBandCallback)
            selectBandCallback (b);
        const auto p = "band" + juce::String (b + 1) + "_";
        if (bridge.beginGesture)
            bridge.beginGesture (p + "gain");
        bridge.setNormalized (p + "gain", 0.5f);
        if (bridge.endGesture)
            bridge.endGesture (p + "gain");
        repaint();
        if (editedCallback)
            editedCallback();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs (wheel.deltaY) < 0.0001f || ! bridge.setNormalized)
            return;
        const int b = selectedBandGetter ? selectedBandGetter() : 0;
        const auto p = "band" + juce::String (b + 1) + "_";
        const float nextQ = std::clamp (readParamNormalized (bridge, p + "quality", 0.5f) + wheel.deltaY * 0.14f, 0.0f, 1.0f);
        bridge.setNormalized (p + "quality", nextQ);
        repaint();
        if (editedCallback)
            editedCallback();
    }

private:
    juce::Point<float> nodePointFor (int, float fNorm, float gNorm, int type) const
    {
        const auto box = getLocalBounds().toFloat();
        const float px = box.getX() + 6.0f + std::clamp (fNorm, 0.0f, 1.0f) * std::max (1.0f, box.getWidth() - 12.0f);
        const float effectiveGain = (type <= 2) ? (std::clamp (gNorm, 0.0f, 1.0f) - 0.5f) * 2.0f : 0.0f;
        const float py = box.getCentreY() - effectiveGain * std::max (1.0f, box.getHeight() * 0.41f);
        return { px, py };
    }

    int findNearestBand (juce::Point<float> pos, float maxDist) const
    {
        static constexpr std::array<float, 8> defaultPos { 0.08f, 0.20f, 0.34f, 0.48f, 0.62f, 0.76f, 0.86f, 0.94f };
        int best = -1;
        float bestDistSq = maxDist * maxDist;
        for (int b = 0; b < 8; ++b)
        {
            const auto p = "band" + juce::String (b + 1) + "_";
            const float fNorm = readParamNormalized (bridge, p + "frequency", defaultPos[static_cast<std::size_t> (b)]);
            const float gNorm = readParamNormalized (bridge, p + "gain", 0.5f);
            const int type = std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4);
            const float dSq = pos.getDistanceSquaredFrom (nodePointFor (b, fNorm, gNorm, type));
            if (dSq <= bestDistSq)
            {
                bestDistSq = dSq;
                best = b;
            }
        }
        return best;
    }

    void updateBandFromPosition (juce::Point<float> pos)
    {
        if (draggedBand < 0 || ! bridge.setNormalized)
            return;
        const auto box = getLocalBounds().toFloat();
        const float fNorm = std::clamp ((pos.x - (box.getX() + 6.0f)) / std::max (1.0f, box.getWidth() - 12.0f), 0.0f, 1.0f);
        const float gainNorm = std::clamp (0.5f - (pos.y - box.getCentreY()) / std::max (1.0f, box.getHeight() * 0.82f), 0.0f, 1.0f);
        const auto p = "band" + juce::String (draggedBand + 1) + "_";
        bridge.setNormalized (p + "frequency", fNorm);
        const int type = std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4);
        if (type <= 2)
            bridge.setNormalized (p + "gain", gainNorm);
        repaint();
        if (editedCallback)
            editedCallback();
    }

    DeviceParameterBridge bridge;
    std::function<int()> selectedBandGetter;
    std::function<void (int)> selectBandCallback;
    std::function<void()> editedCallback;
    std::function<void (juce::ModifierKeys)> selectBoxCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    int draggedBand = -1;
    bool popupRequested = false;
};

class EqInlineBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    EqInlineBar (DeviceParameterBridge paramBridge,
                 std::function<int()> getSelectedBand,
                 std::function<void (int)> onSelectBand,
                 std::function<void()> onEdited,
                 std::function<void (juce::ModifierKeys)> onSelectBox,
                 std::function<void (juce::Point<int>)> onContextMenu)
        : bridge (std::move (paramBridge)),
          selectedBandGetter (std::move (getSelectedBand)),
          selectBandCallback (std::move (onSelectBand)),
          editedCallback (std::move (onEdited)),
          selectBoxCallback (std::move (onSelectBox)),
          contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        setTooltip ("1-8: Select band | Double-click band: On/Off | Type: Cycle filter");
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const int selectedBand = selectedBandGetter ? selectedBandGetter() : 0;
        const auto& colours = eqBandPalette();

        auto typeRect = r.withLeft (r.getRight() - 48.0f).reduced (1.0f);
        auto onRect = typeRect.translated (-32.0f, 0.0f).withWidth (30.0f);
        auto bandsArea = r.withRight (onRect.getX() - 4.0f);
        const float cellW = bandsArea.getWidth() / 8.0f;

        for (int b = 0; b < 8; ++b)
        {
            const auto cell = juce::Rectangle<float> (
                bandsArea.getX() + static_cast<float> (b) * cellW + 1.0f,
                bandsArea.getY() + 1.0f,
                std::max (8.0f, cellW - 2.0f),
                bandsArea.getHeight() - 2.0f);
            const auto p = "band" + juce::String (b + 1) + "_";
            const bool enabled = readParamNormalized (bridge, p + "enabled", 1.0f) >= 0.5f;
            const bool sel = (b == selectedBand);
            const auto c = colours[static_cast<std::size_t> (b)];

            g.setColour (sel ? c.withAlpha (0.28f)
                             : (enabled ? theme::background().darker (0.12f)
                                        : theme::background().darker (0.28f)));
            g.fillRoundedRectangle (cell, 3.0f);
            g.setColour (sel ? c : (enabled ? c.withAlpha (0.45f) : theme::ThemeColors::border_subtle));
            g.drawRoundedRectangle (cell, 3.0f, 1.0f);
            g.setColour (enabled ? (sel ? juce::Colours::white : theme::text()) : theme::textDim().withAlpha (0.55f));
            g.setFont (theme::fontOptions (9.5f, sel ? juce::Font::bold : juce::Font::plain));
            g.drawText (juce::String (b + 1), cell.toNearestInt(), juce::Justification::centred);
        }

        const auto p = "band" + juce::String (selectedBand + 1) + "_";
        const bool bandOn = readParamNormalized (bridge, p + "enabled", 1.0f) >= 0.5f;
        g.setColour (bandOn ? theme::accent().withAlpha (0.25f) : theme::background().darker (0.2f));
        g.fillRoundedRectangle (onRect, 3.0f);
        g.setColour (bandOn ? theme::accent().withAlpha (0.8f) : theme::ThemeColors::border_subtle);
        g.drawRoundedRectangle (onRect, 3.0f, 1.0f);
        g.setColour (bandOn ? theme::text() : theme::textDim());
        g.setFont (theme::fontOptions (9.0f, juce::Font::bold));
        g.drawText ("ON", onRect.toNearestInt(), juce::Justification::centred);

        const int filterType = std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4);
        static constexpr std::array<const char*, 5> shortNames { "Bell", "LSh", "HSh", "HPF", "LPF" };
        g.setColour (theme::background().darker (0.15f));
        g.fillRoundedRectangle (typeRect, 3.0f);
        g.setColour (theme::ThemeColors::border_subtle);
        g.drawRoundedRectangle (typeRect, 3.0f, 1.0f);
        g.setColour (theme::text());
        g.drawText (shortNames[static_cast<std::size_t> (filterType)], typeRect.toNearestInt(), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectBoxCallback)
            selectBoxCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;

        const auto r = getLocalBounds().toFloat();
        auto typeRect = r.withLeft (r.getRight() - 48.0f);
        auto onRect = typeRect.translated (-32.0f, 0.0f).withWidth (30.0f);
        auto bandsArea = r.withRight (onRect.getX() - 4.0f);
        const int selectedBand = selectedBandGetter ? selectedBandGetter() : 0;
        const auto p = "band" + juce::String (selectedBand + 1) + "_";

        if (typeRect.contains (e.position) && bridge.setNormalized)
        {
            const int cur = std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4);
            const int next = (cur + 1) % 5;
            if (bridge.beginGesture)
                bridge.beginGesture (p + "type");
            bridge.setNormalized (p + "type", static_cast<float> (next) / 4.0f);
            if (bridge.endGesture)
                bridge.endGesture (p + "type");
            repaint();
            if (editedCallback)
                editedCallback();
            return;
        }
        if (onRect.contains (e.position) && bridge.setNormalized)
        {
            const bool nextOn = readParamNormalized (bridge, p + "enabled", 1.0f) < 0.5f;
            if (bridge.beginGesture)
                bridge.beginGesture (p + "enabled");
            bridge.setNormalized (p + "enabled", nextOn ? 1.0f : 0.0f);
            if (bridge.endGesture)
                bridge.endGesture (p + "enabled");
            repaint();
            if (editedCallback)
                editedCallback();
            return;
        }
        if (bandsArea.contains (e.position))
        {
            const int b = std::clamp (static_cast<int> ((e.position.x - bandsArea.getX()) / (bandsArea.getWidth() / 8.0f)), 0, 7);
            if (selectBandCallback)
                selectBandCallback (b);
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto r = getLocalBounds().toFloat();
        auto bandsArea = r.withRight (r.getRight() - 84.0f);
        if (! bandsArea.contains (e.position) || ! bridge.setNormalized)
            return;
        const int b = std::clamp (static_cast<int> ((e.position.x - bandsArea.getX()) / (bandsArea.getWidth() / 8.0f)), 0, 7);
        const auto p = "band" + juce::String (b + 1) + "_";
        const bool nextOn = readParamNormalized (bridge, p + "enabled", 1.0f) < 0.5f;
        bridge.setNormalized (p + "enabled", nextOn ? 1.0f : 0.0f);
        repaint();
        if (editedCallback)
            editedCallback();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
        }
    }

private:
    DeviceParameterBridge bridge;
    std::function<int()> selectedBandGetter;
    std::function<void (int)> selectBandCallback;
    std::function<void()> editedCallback;
    std::function<void (juce::ModifierKeys)> selectBoxCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    bool popupRequested = false;
};

class InlineDrumGrid final : public juce::Component,
                             public juce::DragAndDropTarget,
                             public juce::FileDragAndDropTarget,
                             public juce::SettableTooltipClient
{
public:
    InlineDrumGrid (std::function<void (int pad)> onTrigger,
                    std::function<bool (int pad, const juce::File&)> onLoadSample,
                    std::function<void (juce::ModifierKeys)> onSelectBox,
                    std::function<void (juce::Point<int>)> onContextMenu)
        : triggerCallback (std::move (onTrigger)),
          loadSampleCallback (std::move (onLoadSample)),
          selectBoxCallback (std::move (onSelectBox)),
          contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        setTooltip ("Click pad to trigger | Drop audio sample to load pad");
    }

    void updateFromTelemetry (const DeviceTelemetry& t)
    {
        loadedMask = t.drumLoadedMask;
        padNames = t.drumPadNames;
        bool changed = false;
        for (int pad = 0; pad < 15; ++pad)
        {
            const auto idx = static_cast<std::size_t> (pad);
            const auto seq = t.drumTriggerSeq[idx];
            if (seqInitialised && seq != lastTriggerSeq[idx])
            {
                padFlashAlpha[idx] = 1.0f;
                changed = true;
            }
            else if (padFlashAlpha[idx] > 0.0f)
            {
                padFlashAlpha[idx] = std::max (0.0f, padFlashAlpha[idx] - 0.16f);
                changed = true;
            }
            lastTriggerSeq[idx] = seq;
        }
        seqInitialised = true;
        if (changed)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        for (int slot = 0; slot < 14; ++slot)
        {
            const int pad = slotPads[static_cast<std::size_t> (slot)];
            const auto cell = cellBoundsForSlot (slot);
            const auto idx = static_cast<std::size_t> (pad);
            const bool loaded = (loadedMask & (1u << pad)) != 0;
            const float flash = padFlashAlpha[idx];
            const bool hovered = (hoveredPad == pad);
            const bool dropTarget = (dropTargetPad == pad);

            auto fill = loaded ? theme::accent().withAlpha (0.24f) : theme::background().darker (0.20f);
            if (hovered && ! dropTarget)
                fill = fill.brighter (0.12f);
            if (flash > 0.01f)
                fill = fill.interpolatedWith (theme::accent().brighter (0.35f), flash * 0.85f);
            if (dropTarget)
                fill = theme::accent().withAlpha (0.42f);

            g.setColour (fill);
            g.fillRoundedRectangle (cell, 4.0f);
            g.setColour (dropTarget ? juce::Colours::white
                                    : (flash > 0.1f || loaded ? theme::accent().withAlpha (0.78f)
                                                              : theme::ThemeColors::border_subtle));
            g.drawRoundedRectangle (cell, 4.0f, dropTarget ? 1.5f : 1.0f);

            g.setColour (flash > 0.3f ? juce::Colours::white : (loaded ? theme::text() : theme::textDim()));
            g.setFont (Fonts::mono (10.0f));
            const auto inner = cell.reduced (3.0f, 2.0f);
            if (loaded && padNames[idx].isNotEmpty())
            {
                g.drawText (slotKeys[static_cast<std::size_t> (slot)], inner.toNearestInt(),
                            juce::Justification::topLeft, false);
                g.setFont (theme::fontOptions (8.5f));
                g.setColour (flash > 0.3f ? juce::Colours::white : theme::textDim().brighter (0.2f));
                g.drawText (padNames[idx], inner.toNearestInt(),
                            juce::Justification::bottomLeft, true);
            }
            else
            {
                g.drawText (slotKeys[static_cast<std::size_t> (slot)], inner.toNearestInt(),
                            juce::Justification::centred, false);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int pad = padAt (e.position);
        if (pad != hoveredPad)
        {
            hoveredPad = pad;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (hoveredPad >= 0)
        {
            hoveredPad = -1;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectBoxCallback)
            selectBoxCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;
        const int pad = padAt (e.position);
        if (pad >= 0)
        {
            padFlashAlpha[static_cast<std::size_t> (pad)] = 1.0f;
            repaint();
            if (triggerCallback)
                triggerCallback (pad);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
        }
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        return extractAudioDropFile (details.description.toString()).existsAsFile();
    }

    void itemDragEnter (const SourceDetails& details) override { updateDropPad (details.localPosition.toFloat()); }
    void itemDragMove (const SourceDetails& details) override { updateDropPad (details.localPosition.toFloat()); }
    void itemDragExit (const SourceDetails&) override { clearDropPad(); }

    void itemDropped (const SourceDetails& details) override
    {
        const int pad = padAt (details.localPosition.toFloat());
        clearDropPad();
        const auto file = extractAudioDropFile (details.description.toString());
        if (pad >= 0 && file.existsAsFile() && loadSampleCallback)
            loadSampleCallback (pad, file);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return ! files.isEmpty() && juce::File (files[0]).existsAsFile();
    }

    void fileDragEnter (const juce::StringArray&, int x, int y) override { updateDropPad ({ static_cast<float> (x), static_cast<float> (y) }); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { updateDropPad ({ static_cast<float> (x), static_cast<float> (y) }); }
    void fileDragExit (const juce::StringArray&) override { clearDropPad(); }

    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        const int pad = padAt ({ static_cast<float> (x), static_cast<float> (y) });
        clearDropPad();
        if (pad >= 0 && ! files.isEmpty() && loadSampleCallback)
            loadSampleCallback (pad, juce::File (files[0]));
    }

private:
    static constexpr std::array<int, 14> slotPads { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14 };
    static constexpr std::array<const char*, 14> slotKeys {
        "A", "W", "S", "E", "D", "F", "T", "G", "Y", "H", "U", "K", "O", "L"
    };

    juce::Rectangle<float> cellBoundsForSlot (int slot) const
    {
        const auto bounds = getLocalBounds().toFloat();
        const int cols = 7, rows = 2;
        const float gap = 4.0f;
        const float cellW = (bounds.getWidth() - gap * (cols - 1)) / cols;
        const float cellH = (bounds.getHeight() - gap * (rows - 1)) / rows;
        const int r = slot / cols;
        const int c = slot % cols;
        return { bounds.getX() + static_cast<float> (c) * (cellW + gap),
                 bounds.getY() + static_cast<float> (r) * (cellH + gap),
                 cellW, cellH };
    }

    int padAt (juce::Point<float> pos) const
    {
        for (int slot = 0; slot < 14; ++slot)
            if (cellBoundsForSlot (slot).contains (pos))
                return slotPads[static_cast<std::size_t> (slot)];
        return -1;
    }

    void updateDropPad (juce::Point<float> pos)
    {
        const int next = padAt (pos);
        if (next != dropTargetPad)
        {
            dropTargetPad = next;
            repaint();
        }
    }

    void clearDropPad()
    {
        if (dropTargetPad >= 0)
        {
            dropTargetPad = -1;
            repaint();
        }
    }

    std::function<void (int)> triggerCallback;
    std::function<bool (int, const juce::File&)> loadSampleCallback;
    std::function<void (juce::ModifierKeys)> selectBoxCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    std::uint32_t loadedMask = 0;
    std::array<juce::String, 15> padNames {};
    std::array<std::uint32_t, 15> lastTriggerSeq {};
    std::array<float, 15> padFlashAlpha {};
    bool seqInitialised = false, popupRequested = false;
    int hoveredPad = -1, dropTargetPad = -1;
};
} // namespace

class DeviceView::Box : public juce::Component, public juce::DragAndDropTarget
{
    class IconButton final : public juce::TextButton
    {
    public:
        IconButton (icons::Icon icon, juce::String tooltip, bool invertActiveState = false)
            : juce::TextButton (), icon (icon), invertActiveState (invertActiveState)
        {
            setTooltip (tooltip);
            setName (tooltip);
            setMouseClickGrabsKeyboardFocus (false);
            setWantsKeyboardFocus (false);
        }

        void setPillMode (bool enabled)
        {
            pillMode = enabled;
            repaint();
        }

        void setSubtleHeader (bool enabled)
        {
            subtleHeader = enabled;
            repaint();
        }

        void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
        {
            const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
            const auto active = invertActiveState ? ! getToggleState() : getToggleState();
            if (pillMode)
            {
                const float r = bounds.getHeight() * 0.5f;
                const auto trackFill = active
                    ? theme::ThemeColors::transport_play.withAlpha (isMouseOver ? 0.95f : 0.85f)
                    : theme::background().darker (isButtonDown ? 0.25f : 0.15f);
                g.setColour (trackFill);
                g.fillRoundedRectangle (bounds, r);
                g.setColour (active ? theme::ThemeColors::transport_play.brighter (0.15f)
                                    : theme::ThemeColors::border_subtle);
                g.drawRoundedRectangle (bounds, r, 1.0f);
                const float knobSize = std::max (6.0f, bounds.getHeight() - 4.0f);
                const float knobX = active ? bounds.getRight() - knobSize - 2.0f
                                           : bounds.getX() + 2.0f;
                g.setColour (active ? juce::Colours::white : theme::textDim());
                g.fillEllipse (knobX, bounds.getCentreY() - knobSize * 0.5f, knobSize, knobSize);
                return;
            }

            if (subtleHeader)
            {
                const bool cardHovered = getParentComponent() != nullptr
                                         && getParentComponent()->isMouseOver (true);
                if (isMouseOver || isButtonDown)
                {
                    g.setColour (isButtonDown ? theme::pressed() : theme::hover());
                    g.fillRoundedRectangle (bounds, 4.0f);
                }
                const float iconAlpha = (isMouseOver || isButtonDown) ? 0.95f
                                      : (cardHovered ? 0.72f : 0.28f);
                const auto iconColour = (isMouseOver || isButtonDown ? theme::text()
                                        : active ? theme::accent() : theme::textDim())
                                            .withAlpha (iconAlpha);
                if (const auto* drawable = icons::get (icon, iconColour, 14))
                    drawable->drawWithin (g, getLocalBounds().reduced (3).toFloat(),
                                          juce::RectanglePlacement::centred, 1.0f);
                return;
            }

            const auto fill = isButtonDown ? theme::pressed()
                            : active ? theme::panel().interpolatedWith (theme::accent(), 0.12f)
                            : isMouseOver ? theme::hover() : theme::control();
            g.setColour (fill);
            g.fillRoundedRectangle (bounds, 5.0f);
            if (const auto* drawable = icons::get (
                    icon, isMouseOver || isButtonDown ? theme::text() :
                    active ? theme::accent() : theme::textDim(), 18))
                drawable->drawWithin (g, getLocalBounds().reduced (5).toFloat(),
                                      juce::RectanglePlacement::centred, 1.0f);
        }

    private:
        icons::Icon icon;
        bool invertActiveState;
        bool pillMode = false;
        bool subtleHeader = false;
    };

public:
    Box (const DeviceInfo& d, DeviceView& o, bool canMoveLeft, bool canMoveRight,
         DeviceParameterBridge paramBridge)
        : info (d), owner (o), bridge (std::move (paramBridge)),
          nativePlugin (isNativeIdentifier (d.pluginIdentifier))
    {
        addAndMakeVisible (openButton);
        addAndMakeVisible (bypassButton);
        addAndMakeVisible (moveLeftButton);
        addAndMakeVisible (moveRightButton);
        addAndMakeVisible (removeButton);
        addAndMakeVisible (foldButton);
        foldButton.setVisible (false);
        moveLeftButton.setEnabled (canMoveLeft);
        moveRightButton.setEnabled (canMoveRight);
        openButton.setTooltip ("Open or restore the plugin window");
        openButton.setName ("Open or restore the plugin window");
        bypassButton.setName (info.isBypassed ? "Plugin Bypassed" : "Active Plugin");
        removeButton.setName ("Remove Plugin");
        moveLeftButton.setTooltip (theme::ui ("Move this plugin one position to the left"));
        moveRightButton.setTooltip (theme::ui ("Move this plugin one position to the right"));
        openButton.onClick = [this] { if (owner.onOpen) owner.onOpen (owner.trackId, info.id); };
        bypassButton.setClickingTogglesState (true);
        bypassButton.setToggleState (info.isBypassed, juce::dontSendNotification);
        bypassButton.setTooltip (info.isBypassed ? "Enable Plugin" : "Bypass Plugin");
        removeButton.setTooltip ("Remove Plugin");
        bypassButton.onClick = [this]
        {
            const int tid = owner.trackId, did = info.id;
            const bool bypassed = bypassButton.getToggleState();
            setBypassed (bypassed);
            if (owner.onBypass)
                owner.onBypass (tid, did, bypassed);
        };
        removeButton.onClick = [this]
        {
            const int tid = owner.trackId, did = info.id;
            auto cb = owner.onRemove;                                // The box will be destroyed in the callback.
            juce::MessageManager::callAsync ([cb, tid, did] { if (cb) cb (tid, did); });
        };
        const auto requestMove = [this] (int direction)
        {
            const int tid = owner.trackId, did = info.id;
            auto cb = owner.onMove;
            juce::MessageManager::callAsync ([cb, tid, did, direction]
            {
                if (cb) cb (tid, did, direction);
            });
        };
        moveLeftButton.onClick = [requestMove] { requestMove (-1); };
        moveRightButton.onClick = [requestMove] { requestMove (1); };
        foldButton.onClick = [this]
        {
            if (info.groupId > 0)
                owner.toggleGroupCollapse (info.groupId);
        };
        openButton.setMouseClickGrabsKeyboardFocus (false);
        bypassButton.setMouseClickGrabsKeyboardFocus (false);
        moveLeftButton.setMouseClickGrabsKeyboardFocus (false);
        moveRightButton.setMouseClickGrabsKeyboardFocus (false);
        removeButton.setMouseClickGrabsKeyboardFocus (false);
        foldButton.setMouseClickGrabsKeyboardFocus (false);
        openButton.setWantsKeyboardFocus (false);
        bypassButton.setWantsKeyboardFocus (false);
        moveLeftButton.setWantsKeyboardFocus (false);
        moveRightButton.setWantsKeyboardFocus (false);
        removeButton.setWantsKeyboardFocus (false);
        foldButton.setWantsKeyboardFocus (false);
        setWantsKeyboardFocus (false);

        if (nativePlugin)
            buildInlineControls();
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        dragStarted = false;
        popupMenuRequested = event.mods.isPopupMenu();
        if (! popupMenuRequested || ! owner.isDeviceSelected (info.id))
            owner.selectDevice (info, event.mods);
        else
            owner.grabKeyboardFocus();
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (dragStarted || ! event.mods.isLeftButtonDown() || event.getDistanceFromDragStart() < 6)
            return;

        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            const auto image = juce::ScaledImage (createComponentSnapshot (getLocalBounds()));
            const bool copy = event.mods.isCtrlDown() || event.mods.isCommandDown();
            container->startDragging (dragSourceDescription (copy), this, image, false, nullptr,
                                      &event.source);
            dragStarted = true;
        }
    }

    void mouseUp (const juce::MouseEvent& event) override
    {
        dragStarted = false;
        if (popupMenuRequested)
            owner.showDeviceContextMenu (info.id, event.getScreenPosition());
        popupMenuRequested = false;
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
            return owner.isInterestedInDragSource (details);

        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        if (! owner.draggedDevice (details, sourceTrackId, sourceDeviceId, copy))
            return false;
        if (sourceTrackId == owner.trackId)
            return ! copy && details.description.toString().startsWith ("device-order:")
                && info.groupId == 0 && ! info.isInstrument && sourceDeviceId != info.id;
        return owner.canAcceptDeviceTransfer
            && owner.canAcceptDeviceTransfer (sourceTrackId, sourceDeviceId, owner.trackId, copy);
    }

    void itemDragEnter (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
            owner.itemDragEnter (detailsInOwner (details));
        else
            updateDropTarget (details);
    }

    void itemDragMove (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
            owner.itemDragMove (detailsInOwner (details));
        else
            updateDropTarget (details);
    }

    void itemDragExit (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
        {
            owner.itemDragExit (detailsInOwner (details));
            return;
        }

        dropAfterTarget = false;
        dropHighlight = false;
        repaint();
    }

    void itemDropped (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
        {
            owner.itemDropped (detailsInOwner (details));
            return;
        }

        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        if (! owner.draggedDevice (details, sourceTrackId, sourceDeviceId, copy))
            return;

        const bool afterTarget = details.localPosition.x >= getWidth() / 2;
        const int targetDeviceId = info.id;
        auto cb = owner.onReorder;
        dropHighlight = false;
        repaint();
        if (sourceTrackId == owner.trackId && ! copy
            && details.description.toString().startsWith ("device-order:"))
            juce::MessageManager::callAsync ([cb, sourceTrackId, sourceDeviceId,
                                               targetDeviceId, afterTarget]
            {
                if (cb) cb (sourceTrackId, sourceDeviceId, targetDeviceId, afterTarget);
            });
        else if (owner.onDeviceTransferRequested)
        {
            const int targetTrackId = owner.trackId;
            const int insertionIndex = owner.insertionIndexAt (
                owner.getLocalPoint (this, details.localPosition).x);
            auto transfer = owner.onDeviceTransferRequested;
            juce::MessageManager::callAsync ([transfer, sourceTrackId, sourceDeviceId,
                                              targetTrackId, insertionIndex, copy]
            {
                transfer (sourceTrackId, sourceDeviceId, targetTrackId, insertionIndex, copy);
            });
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool selected = owner.isDeviceSelected (info.id);
        const bool hovered = isMouseOver (true);
        const bool bypassed = info.isBypassed;

        const auto base = theme::panelLight();
        juce::ColourGradient bodyGrad (base.brighter (0.04f), r.getX(), r.getY(),
                                       base.darker (0.08f), r.getX(), r.getBottom(), false);
        g.setGradientFill (bodyGrad);
        g.fillRoundedRectangle (r, 7.0f);
        if (selected)
        {
            g.setColour (theme::accent().withAlpha (0.08f));
            g.fillRoundedRectangle (r, 7.0f);
        }

        if (! nativePlugin)
        {
            const auto stripColour = selected ? theme::accent()
                : bypassed ? theme::textDim().withAlpha (0.35f)
                : info.isInstrument ? theme::midiTrack()
                                    : theme::audioTrack();
            g.saveState();
            juce::Path cardShape;
            cardShape.addRoundedRectangle (r, 7.0f);
            g.reduceClipRegion (cardShape);
            g.setColour (stripColour);
            g.fillRect (r.withHeight (4.0f));
            g.restoreState();
        }

        // 6-dot drag grip on top-right.
        const float gripX = r.getRight() - 15.0f;
        const float gripY = r.getY() + 10.0f;
        g.setColour (theme::textDim().withAlpha (hovered ? 0.72f : 0.38f));
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 2; ++col)
                g.fillEllipse (gripX + static_cast<float> (col) * 3.5f,
                               gripY + static_cast<float> (row) * 3.5f, 1.8f, 1.8f);

        if (nativePlugin && ! rackCollapsed)
        {
            paintNativeHeaderAndBody (g, r, bypassed);
        }
        else
        {
            const auto led = juce::Rectangle<float> (r.getX() + 9.0f, r.getY() + 10.0f, 6.0f, 6.0f);
            if (! bypassed)
            {
                g.setColour (theme::ThemeColors::transport_play.withAlpha (0.28f));
                g.fillEllipse (led.expanded (2.0f));
                g.setColour (theme::ThemeColors::transport_play);
                g.fillEllipse (led);
            }
            else
            {
                g.setColour (theme::background().darker (0.25f));
                g.fillEllipse (led);
                g.setColour (theme::border());
                g.drawEllipse (led, 0.8f);
            }

            if (rackCollapsed)
            {
                g.setColour (theme::text());
                g.setFont (theme::fontOptions (14.5f, juce::Font::bold));
                g.drawText ("Rack (" + juce::String (rackSize) + ")",
                            getLocalBounds().reduced (10, 0).withTrimmedLeft (10).withTrimmedTop (14).withHeight (32),
                            juce::Justification::centredLeft, true);
                g.setColour (theme::textDim());
                g.setFont (theme::fontOptions (11.5f));
                g.drawText (theme::ui ("Serial Chain"), 10, 46, getWidth() - 20, 16,
                            juce::Justification::centredLeft);
            }
            else
            {
                g.setColour (bypassed ? theme::textDim() : theme::text());
                g.setFont (theme::fontOptions (14.0f, juce::Font::bold));
                auto title = getLocalBounds().reduced (10, 0).withTrimmedLeft (10).withTrimmedRight (16)
                                             .withTrimmedTop (14).withHeight (32);
                if (rackHeader)
                    title = title.withTrimmedRight (16);
                g.drawText (info.name, title, juce::Justification::centredLeft, true);
                g.setColour (theme::textDim());
                g.setFont (theme::fontOptions (11.5f));
                g.drawText (bypassed ? theme::ui ("Bypassed")
                                     : (info.isInstrument ? theme::ui ("VST3 Instrument") : theme::ui ("VST3 Effect")),
                            10, 46, getWidth() - 20, 16, juce::Justification::centredLeft);
            }
        }

        g.setColour (selected ? theme::accent().withAlpha (0.85f)
                              : (hovered ? theme::border().brighter (0.32f)
                                         : theme::ThemeColors::border_subtle));
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (! dropHighlight)
            return;
        g.setColour (theme::accent());
        g.fillRect (dropAfterTarget ? getWidth() - 4 : 0, 0, 4, getHeight());
    }

    void resized() override
    {
        if (nativePlugin)
        {
            const auto r = getLocalBounds().reduced (2);
            bypassButton.setBounds (r.getX() + 10, r.getY() + 8, 28, 16);
            int rightX = r.getRight() - 22;
            if (rackHeader)
            {
                foldButton.setBounds (rightX - 18, r.getY() + 7, 18, 18);
                rightX -= 20;
            }
            else
            {
                foldButton.setBounds ({});
            }
            removeButton.setBounds (rightX - 18, r.getY() + 7, 18, 18);
            rightX -= 20;
            openButton.setBounds (rightX - 18, r.getY() + 7, 18, 18);
            rightX -= 20;
            moveRightButton.setBounds (rightX - 16, r.getY() + 7, 16, 18);
            rightX -= 17;
            moveLeftButton.setBounds (rightX - 16, r.getY() + 7, 16, 18);

            layoutInlineControls (r);
            return;
        }

        foldButton.setBounds (getWidth() - 30, 6, 24, 24);
        auto a = getLocalBounds().reduced (10).removeFromBottom (34);
        removeButton.setBounds (a.removeFromRight (22));
        a.removeFromRight (3);
        moveRightButton.setBounds (a.removeFromRight (24));
        a.removeFromRight (3);
        moveLeftButton.setBounds (a.removeFromRight (24));
        a.removeFromRight (3);
        bypassButton.setBounds (a.removeFromRight (34));
        a.removeFromRight (3);
        openButton.setBounds (a.removeFromRight (34));
    }

    int preferredWidth() const noexcept
    {
        if (! nativePlugin || rackCollapsed)
            return 190;
        const auto& id = info.pluginIdentifier;
        if (id == AudioEngine::meterMasterPluginIdentifier)
            return 236;
        if (id == AudioEngine::harmonicMasterPluginIdentifier
            || id == AudioEngine::compMasterPluginIdentifier)
            return 292;
        if (id == AudioEngine::drumRackPluginIdentifier)
            return 328;
        if (id == AudioEngine::eqMasterPluginIdentifier)
            return 344;
        return 268;
    }

    bool isNativeDevice() const noexcept { return nativePlugin; }

    void updateTelemetry (const DeviceTelemetry& nextTelemetry)
    {
        telemetry = nextTelemetry;
        if (info.isBypassed)
        {
            smoothedOutLeft *= 0.5f;
            smoothedOutRight *= 0.5f;
            smoothedGr *= 0.5f;
        }
        else
        {
            smoothedOutLeft = std::max (telemetry.outputLeft, smoothedOutLeft * 0.78f);
            smoothedOutRight = std::max (telemetry.outputRight, smoothedOutRight * 0.78f);
            smoothedGr = std::max (std::abs (telemetry.gainReductionDb), smoothedGr * 0.80f);
        }
        if (inlineDrumGrid != nullptr)
            inlineDrumGrid->updateFromTelemetry (nextTelemetry);
        for (auto& knob : inlineKnobs)
            knob->repaint();
        for (auto& toggle : inlineToggles)
            toggle->repaint();
        if (eqDisplay != nullptr)
            eqDisplay->repaint();
        if (eqBar != nullptr)
            eqBar->repaint();
        repaint();
    }

    int groupId() const noexcept { return info.groupId; }
    const DeviceInfo& deviceInfo() const noexcept { return info; }
    bool canMoveLeft() const noexcept { return moveLeftButton.isEnabled(); }
    bool canMoveRight() const noexcept { return moveRightButton.isEnabled(); }
    void setBypassed (bool bypassed)
    {
        info.isBypassed = bypassed;
        bypassButton.setToggleState (bypassed, juce::dontSendNotification);
        bypassButton.setTooltip (bypassed ? "Enable Plugin" : "Bypass Plugin");
        bypassButton.setName (bypassed ? "Plugin Bypassed" : "Active Plugin");
        bypassButton.repaint();
    }

    void setRackState (bool isHeader, bool collapsed, int size)
    {
        rackHeader = isHeader;
        rackCollapsed = isHeader && collapsed;
        rackSize = size;
        foldButton.setVisible (isHeader);
        foldButton.setCollapsed (collapsed);
        foldButton.setTooltip (collapsed ? theme::ui ("Expand Rack") : theme::ui ("Collapse Rack"));
        openButton.setVisible (! rackCollapsed);
        bypassButton.setVisible (! rackCollapsed);
        moveLeftButton.setVisible (! rackCollapsed);
        moveRightButton.setVisible (! rackCollapsed);
        removeButton.setVisible (! rackCollapsed);
        for (auto& knob : inlineKnobs)
            knob->setVisible (! rackCollapsed);
        for (auto& toggle : inlineToggles)
            toggle->setVisible (! rackCollapsed);
        if (eqDisplay != nullptr)
            eqDisplay->setVisible (! rackCollapsed);
        if (eqBar != nullptr)
            eqBar->setVisible (! rackCollapsed);
        if (inlineDrumGrid != nullptr)
            inlineDrumGrid->setVisible (! rackCollapsed);
        repaint();
    }

private:
    void selectEqBand (int band)
    {
        selectedEqBand = std::clamp (band, 0, 7);
        if (info.pluginIdentifier == AudioEngine::eqMasterPluginIdentifier && inlineKnobs.size() >= 3)
        {
            const auto p = "band" + juce::String (selectedEqBand + 1) + "_";
            inlineKnobs[0]->setParameter (p + "frequency", "Freq", false);
            inlineKnobs[1]->setParameter (p + "gain", "Gain", true);
            inlineKnobs[2]->setParameter (p + "quality", "Q", false);
        }
        if (eqDisplay != nullptr)
            eqDisplay->repaint();
        if (eqBar != nullptr)
            eqBar->repaint();
    }

    void buildInlineControls()
    {
        bypassButton.setPillMode (true);
        openButton.setSubtleHeader (true);
        removeButton.setSubtleHeader (true);

        const auto onChildSelect = [this] (juce::ModifierKeys mods)
        {
            owner.selectDevice (info, mods);
        };
        const auto onChildContextMenu = [this] (juce::Point<int> screenPos)
        {
            owner.showDeviceContextMenu (info.id, screenPos);
        };
        const auto onEdited = [this] { repaint(); };

        const auto addKnob = [this, &onEdited, &onChildSelect, &onChildContextMenu] (
            const juce::String& paramId, const juce::String& label, bool bipolar = false)
        {
            auto knob = std::make_unique<InlineKnob> (
                bridge, paramId, label, bipolar, onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*knob);
            inlineKnobs.push_back (std::move (knob));
        };

        const auto addToggle = [this, &onEdited, &onChildSelect, &onChildContextMenu] (
            const juce::String& paramId, const juce::String& label)
        {
            auto pill = std::make_unique<InlineTogglePill> (
                bridge, paramId, label, onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*pill);
            inlineToggles.push_back (std::move (pill));
        };

        const auto& id = info.pluginIdentifier;
        if (id == AudioEngine::harmonicMasterPluginIdentifier)
        {
            addKnob ("input_db", "Input", true);
            addKnob ("effect", "Effect");
            addKnob ("curve", "Curve", true);
            addKnob ("output_db", "Output", true);
            addToggle ("band_split", "3-Band");
            addToggle ("clip_0db", "Clip 0dB");
        }
        else if (id == AudioEngine::compMasterPluginIdentifier)
        {
            addKnob ("threshold", "Thresh");
            addKnob ("ratio", "Ratio");
            addKnob ("attack", "Attack");
            addKnob ("release", "Release");
        }
        else if (id == AudioEngine::eqMasterPluginIdentifier)
        {
            eqDisplay = std::make_unique<EqInlineDisplay> (
                bridge,
                [this] { return selectedEqBand; },
                [this] (int band) { selectEqBand (band); },
                onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*eqDisplay);

            eqBar = std::make_unique<EqInlineBar> (
                bridge,
                [this] { return selectedEqBand; },
                [this] (int band) { selectEqBand (band); },
                onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*eqBar);

            addKnob ("band1_frequency", "Freq", false);
            addKnob ("band1_gain", "Gain", true);
            addKnob ("band1_quality", "Q", false);
            addKnob ("output_gain", "Out", true);
            selectEqBand (0);
        }
        else if (id == AudioEngine::drumRackPluginIdentifier)
        {
            const int tid = owner.trackId;
            const int did = info.id;
            inlineDrumGrid = std::make_unique<InlineDrumGrid> (
                [this, tid, did] (int pad)
                {
                    if (owner.onTriggerDrumPad)
                        owner.onTriggerDrumPad (tid, did, pad);
                },
                [this, tid, did] (int pad, const juce::File& file)
                {
                    return owner.onLoadDrumPadSample && owner.onLoadDrumPadSample (tid, did, pad, file);
                },
                onChildSelect, onChildContextMenu);
            addAndMakeVisible (*inlineDrumGrid);
        }
        else if (id == AudioEngine::chainMasterPluginIdentifier)
        {
            addKnob ("depth", "Depth");
            addKnob ("smoothing", "Smooth");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::utilityPluginIdentifier)
        {
            addKnob ("gain", "Gain", true);
            addKnob ("width", "Width");
            addKnob ("balance", "Pan", true);
        }
        else if (id == AudioEngine::chorusMasterPluginIdentifier)
        {
            addKnob ("rate", "Rate");
            addKnob ("depth", "Depth");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::delayMasterPluginIdentifier)
        {
            addKnob ("delay_ms", "Time");
            addKnob ("feedback", "Feedback");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::echoMasterPluginIdentifier)
        {
            addKnob ("delay_ms", "Echo");
            addKnob ("feedback", "Feedback");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::reverbMasterPluginIdentifier)
        {
            addKnob ("decay_s", "Decay");
            addKnob ("size", "Size");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::filterMasterPluginIdentifier)
        {
            addKnob ("filter_1_cutoff", "Cutoff");
            addKnob ("filter_1_q", "Res");
            addKnob ("mix", "Mix");
        }
    }

    void layoutInlineControls (juce::Rectangle<int> cardBounds)
    {
        auto body = cardBounds.reduced (10, 8).withTrimmedTop (26);
        const auto& id = info.pluginIdentifier;
        if (body.isEmpty())
        {
            displayBounds = {};
            meterBounds = {};
            return;
        }

        if (id == AudioEngine::meterMasterPluginIdentifier)
        {
            displayBounds = {};
            meterBounds = body.toFloat();
            return;
        }

        if (id == AudioEngine::drumRackPluginIdentifier)
        {
            displayBounds = {};
            meterBounds = body.removeFromRight (22).toFloat();
            body.removeFromRight (6);
            if (inlineDrumGrid != nullptr)
                inlineDrumGrid->setBounds (body);
            return;
        }

        const bool isComp = id == AudioEngine::compMasterPluginIdentifier;
        const bool hasMeter = id == AudioEngine::harmonicMasterPluginIdentifier
                           || id == AudioEngine::eqMasterPluginIdentifier
                           || isComp
                           || id == AudioEngine::chainMasterPluginIdentifier
                           || id == AudioEngine::utilityPluginIdentifier
                           || id == AudioEngine::chorusMasterPluginIdentifier
                           || id == AudioEngine::delayMasterPluginIdentifier
                           || id == AudioEngine::echoMasterPluginIdentifier
                           || id == AudioEngine::reverbMasterPluginIdentifier
                           || id == AudioEngine::filterMasterPluginIdentifier
                           || id == AudioEngine::scopeMasterPluginIdentifier;
        if (hasMeter)
        {
            meterBounds = body.removeFromRight (isComp ? 40 : 20).toFloat();
            body.removeFromRight (6);
        }
        else
        {
            meterBounds = {};
        }

        if (id == AudioEngine::eqMasterPluginIdentifier && eqDisplay != nullptr && eqBar != nullptr)
        {
            const int knobAreaH = std::clamp (body.getHeight() / 3, 46, 54);
            auto knobRow = body.removeFromBottom (knobAreaH);
            body.removeFromBottom (4);
            auto barRow = body.removeFromBottom (18);
            body.removeFromBottom (4);
            eqDisplay->setBounds (body);
            eqBar->setBounds (barRow);
            displayBounds = {};

            const int count = static_cast<int> (inlineKnobs.size());
            const int colW = knobRow.getWidth() / std::max (1, count);
            for (int i = 0; i < count; ++i)
                inlineKnobs[static_cast<std::size_t> (i)]->setBounds (
                    knobRow.getX() + i * colW, knobRow.getY(), colW, knobRow.getHeight());
            return;
        }

        if (inlineKnobs.empty())
        {
            displayBounds = body.toFloat();
            return;
        }

        const int knobAreaH = std::clamp (body.getHeight() / 2, 50, 58);
        auto knobRow = body.removeFromBottom (knobAreaH);
        body.removeFromBottom (6);

        displayBounds = body.toFloat();
        if (id == AudioEngine::harmonicMasterPluginIdentifier && inlineToggles.size() == 2)
        {
            const int pillX = body.getX() + 5;
            const int pillY = body.getY() + 5;
            inlineToggles[0]->setBounds (pillX, pillY, 46, 16);
            inlineToggles[1]->setBounds (pillX + 50, pillY, 52, 16);
            inlineToggles[0]->toFront (false);
            inlineToggles[1]->toFront (false);
        }
        const int count = static_cast<int> (inlineKnobs.size());
        const int colW = knobRow.getWidth() / std::max (1, count);
        for (int i = 0; i < count; ++i)
            inlineKnobs[static_cast<std::size_t> (i)]->setBounds (
                knobRow.getX() + i * colW, knobRow.getY(), colW, knobRow.getHeight());
    }

    void paintNativeHeaderAndBody (juce::Graphics& g, juce::Rectangle<float> r, bool bypassed)
    {
        g.setColour (bypassed ? theme::textDim() : theme::text());
        g.setFont (theme::fontOptions (13.5f, juce::Font::bold));
        const int titleLeft = static_cast<int> (r.getX()) + 44;
        const int titleRight = std::max (titleLeft + 20, static_cast<int> (r.getRight()) - 98);
        g.drawText (info.name, titleLeft, static_cast<int> (r.getY()) + 6,
                    titleRight - titleLeft, 20, juce::Justification::centredLeft, true);

        g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.65f));
        g.drawHorizontalLine (juce::roundToInt (r.getY() + 30.0f), r.getX() + 8.0f, r.getRight() - 8.0f);

        const auto& id = info.pluginIdentifier;
        if (id == AudioEngine::meterMasterPluginIdentifier)
        {
            paintMeterMasterCard (g, r.reduced (10.0f, 8.0f).withTrimmedTop (28.0f));
            return;
        }

        if (! displayBounds.isEmpty() && displayBounds.getHeight() > 14.0f)
            paintDisplayArea (g, displayBounds);

        if (id == AudioEngine::compMasterPluginIdentifier)
        {
            paintCompMeters (g, meterBounds);
            return;
        }

        if (! meterBounds.isEmpty())
            paintStereoMeter (g, meterBounds, smoothedOutLeft, smoothedOutRight);
    }

    void paintDisplayWell (juce::Graphics& g, juce::Rectangle<float> box)
    {
        g.setColour (theme::background().darker (0.20f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.85f));
        g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (theme::gridLine().withAlpha (0.30f));
        for (int i = 1; i < 4; ++i)
        {
            const float x = box.getX() + box.getWidth() * static_cast<float> (i) * 0.25f;
            g.drawVerticalLine (juce::roundToInt (x), box.getY() + 2.0f, box.getBottom() - 2.0f);
        }
        for (int i = 1; i < 3; ++i)
        {
            const float y = box.getY() + box.getHeight() * static_cast<float> (i) / 3.0f;
            g.drawHorizontalLine (juce::roundToInt (y), box.getX() + 2.0f, box.getRight() - 2.0f);
        }
    }

    void paintDisplayArea (juce::Graphics& g, juce::Rectangle<float> box)
    {
        paintDisplayWell (g, box);
        g.saveState();
        g.reduceClipRegion (box.reduced (1.5f).toNearestInt());

        const auto& id = info.pluginIdentifier;
        const auto curveAccent = precisionCurveAccent();
        juce::Path curve;
        const int steps = 48;
        if (id == AudioEngine::harmonicMasterPluginIdentifier)
        {
            const float drive = 0.8f + readParamNormalized (bridge, "input_db", 0.5f) * 2.8f;
            const float density = readParamNormalized (bridge, "effect", 0.0f);
            const float bias = (readParamNormalized (bridge, "curve", 0.5f) - 0.5f) * 1.4f;
            juce::Path fillPath;
            for (int i = 0; i <= steps; ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (steps);
                const float xNorm = t * 2.0f - 1.0f;
                const float shaped = std::tanh (xNorm * (drive + density * 2.0f) + bias) * 0.82f;
                const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
                const float py = box.getCentreY() - shaped * (box.getHeight() * 0.42f);
                if (i == 0)
                {
                    curve.startNewSubPath (px, py);
                    fillPath.startNewSubPath (px, box.getBottom() - 2.0f);
                    fillPath.lineTo (px, py);
                }
                else
                {
                    curve.lineTo (px, py);
                    fillPath.lineTo (px, py);
                }
            }
            fillPath.lineTo (box.getRight() - 4.0f, box.getBottom() - 2.0f);
            fillPath.closeSubPath();
            g.setColour (curveAccent.withAlpha (0.14f));
            g.fillPath (fillPath);
            g.setColour (curveAccent.withAlpha (0.92f));
            g.strokePath (curve, juce::PathStrokeType (1.8f));
        }
        else if (id == AudioEngine::compMasterPluginIdentifier)
        {
            const float threshNorm = std::clamp (readParamNormalized (bridge, "threshold", 0.55f), 0.12f, 0.88f);
            const float ratioNorm = std::clamp (readParamNormalized (bridge, "ratio", 0.35f), 0.0f, 1.0f);
            const float slope = 1.0f / (1.0f + ratioNorm * 8.0f);
            g.setColour (theme::textDim().withAlpha (0.24f));
            g.drawLine (box.getX() + 4.0f, box.getBottom() - 4.0f,
                        box.getRight() - 4.0f, box.getY() + 4.0f, 1.0f);
            juce::Path fillPath;
            for (int i = 0; i <= steps; ++i)
            {
                const float x = static_cast<float> (i) / static_cast<float> (steps);
                const float excess = x - threshNorm;
                const float softKnee = 0.08f;
                float y = x;
                if (excess > softKnee)
                    y = threshNorm + excess * slope;
                else if (excess > -softKnee)
                {
                    const float k = (excess + softKnee) / (2.0f * softKnee);
                    y = x - (1.0f - slope) * k * k * softKnee * 0.5f;
                }
                const float px = box.getX() + 4.0f + x * (box.getWidth() - 8.0f);
                const float py = box.getBottom() - 4.0f - std::clamp (y, 0.0f, 1.0f) * (box.getHeight() - 8.0f);
                if (i == 0)
                {
                    curve.startNewSubPath (px, py);
                    fillPath.startNewSubPath (px, box.getBottom() - 4.0f);
                    fillPath.lineTo (px, py);
                }
                else
                {
                    curve.lineTo (px, py);
                    fillPath.lineTo (px, py);
                }
            }
            fillPath.lineTo (box.getRight() - 4.0f, box.getBottom() - 4.0f);
            fillPath.closeSubPath();
            g.setColour (curveAccent.withAlpha (0.14f));
            g.fillPath (fillPath);
            g.setColour (curveAccent.withAlpha (0.94f));
            g.strokePath (curve, juce::PathStrokeType (1.8f));
        }
        else if (id == AudioEngine::compMasterPluginIdentifier)
        {
            const float threshNorm = std::clamp (readParamNormalized (bridge, "threshold", 0.55f), 0.12f, 0.88f);
            const float ratioNorm = std::clamp (readParamNormalized (bridge, "ratio", 0.35f), 0.0f, 1.0f);
            const float slope = 1.0f / (1.0f + ratioNorm * 8.0f);
            g.setColour (theme::textDim().withAlpha (0.24f));
            g.drawLine (box.getX() + 4.0f, box.getBottom() - 4.0f,
                        box.getRight() - 4.0f, box.getY() + 4.0f, 1.0f);
            juce::Path fillPath;
            for (int i = 0; i <= steps; ++i)
            {
                const float x = static_cast<float> (i) / static_cast<float> (steps);
                const float excess = x - threshNorm;
                const float softKnee = 0.08f;
                float y = x;
                if (excess > softKnee)
                    y = threshNorm + excess * slope;
                else if (excess > -softKnee)
                {
                    const float k = (excess + softKnee) / (2.0f * softKnee);
                    y = x - (1.0f - slope) * k * k * softKnee * 0.5f;
                }
                const float px = box.getX() + 4.0f + x * (box.getWidth() - 8.0f);
                const float py = box.getBottom() - 4.0f - std::clamp (y, 0.0f, 1.0f) * (box.getHeight() - 8.0f);
                if (i == 0)
                {
                    curve.startNewSubPath (px, py);
                    fillPath.startNewSubPath (px, box.getBottom() - 4.0f);
                    fillPath.lineTo (px, py);
                }
                else
                {
                    curve.lineTo (px, py);
                    fillPath.lineTo (px, py);
                }
            }
            fillPath.lineTo (box.getRight() - 4.0f, box.getBottom() - 4.0f);
            fillPath.closeSubPath();
            g.setColour (curveAccent.withAlpha (0.14f));
            g.fillPath (fillPath);
            g.setColour (curveAccent.withAlpha (0.94f));
            g.strokePath (curve, juce::PathStrokeType (1.8f));
        }
        else if (id == AudioEngine::chainMasterPluginIdentifier)
        {
            for (int i = 0; i < 32; ++i)
            {
                const float t = static_cast<float> (i) / 31.0f;
                const float val = telemetry.traceCount == 32 ? telemetry.trace[static_cast<std::size_t> (i)] : t;
                const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
                const float py = box.getBottom() - 4.0f - std::clamp (val, 0.0f, 1.0f) * (box.getHeight() - 8.0f);
                if (i == 0) curve.startNewSubPath (px, py);
                else        curve.lineTo (px, py);
            }
            g.setColour (curveAccent);
            g.strokePath (curve, juce::PathStrokeType (1.8f));
            const float phaseX = box.getX() + 4.0f + std::clamp (telemetry.phase, 0.0f, 1.0f) * (box.getWidth() - 8.0f);
            g.setColour (theme::text().withAlpha (0.75f));
            g.drawVerticalLine (juce::roundToInt (phaseX), box.getY() + 2.0f, box.getBottom() - 2.0f);
        }
        else if (id == AudioEngine::filterMasterPluginIdentifier)
        {
            const float cutoff = readParamNormalized (bridge, "filter_1_cutoff", 0.7f);
            const float res = readParamNormalized (bridge, "filter_1_q", 0.25f);
            for (int i = 0; i <= steps; ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (steps);
                const float slope = t <= cutoff ? 1.0f : std::exp (-(t - cutoff) * 14.0f);
                const float bump = res * 0.45f * std::exp (-std::pow ((t - cutoff) * 16.0f, 2.0f));
                const float val = std::clamp (slope * 0.62f + bump, 0.05f, 0.95f);
                const float px = box.getX() + 3.0f + t * (box.getWidth() - 6.0f);
                const float py = box.getBottom() - 4.0f - val * (box.getHeight() - 8.0f);
                if (i == 0) curve.startNewSubPath (px, py);
                else        curve.lineTo (px, py);
            }
            g.setColour (curveAccent);
            g.strokePath (curve, juce::PathStrokeType (1.8f));
        }
        else if (id == AudioEngine::reverbMasterPluginIdentifier)
        {
            const float decay = 0.2f + readParamNormalized (bridge, "decay_s", 0.3f) * 0.8f;
            const float size = readParamNormalized (bridge, "size", 0.55f);
            juce::Path fillPath;
            for (int i = 0; i <= steps; ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (steps);
                const float amp = std::exp (-t * (4.2f - decay * 2.8f)) * (0.45f + 0.50f * size);
                const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
                const float py = box.getBottom() - 4.0f - amp * (box.getHeight() - 10.0f);
                if (i == 0)
                {
                    curve.startNewSubPath (px, py);
                    fillPath.startNewSubPath (px, box.getBottom() - 4.0f);
                    fillPath.lineTo (px, py);
                }
                else
                {
                    curve.lineTo (px, py);
                    fillPath.lineTo (px, py);
                }
            }
            fillPath.lineTo (box.getRight() - 4.0f, box.getBottom() - 4.0f);
            fillPath.closeSubPath();
            g.setColour (curveAccent.withAlpha (0.18f));
            g.fillPath (fillPath);
            g.setColour (curveAccent.withAlpha (0.90f));
            g.strokePath (curve, juce::PathStrokeType (1.7f));
        }
        else if (id == AudioEngine::delayMasterPluginIdentifier
                 || id == AudioEngine::echoMasterPluginIdentifier)
        {
            const float fb = readParamNormalized (bridge, "feedback", 0.35f);
            const int taps = 6;
            for (int i = 0; i < taps; ++i)
            {
                const float amp = std::pow (std::clamp (fb * 0.88f + 0.12f, 0.15f, 0.92f),
                                            static_cast<float> (i));
                const float tx = box.getX() + 14.0f + static_cast<float> (i) * (box.getWidth() - 28.0f) / static_cast<float> (taps - 1);
                const float th = amp * (box.getHeight() - 12.0f);
                g.setColour (curveAccent.withAlpha (0.85f - 0.10f * static_cast<float> (i)));
                g.fillRoundedRectangle (tx - 3.0f, box.getBottom() - 4.0f - th, 6.0f, th, 2.0f);
            }
        }
        else if (id == AudioEngine::scopeMasterPluginIdentifier)
        {
            g.setColour (theme::ThemeColors::transport_play);
            if (telemetry.traceCount > 1)
            {
                for (int i = 0; i < telemetry.traceCount; ++i)
                {
                    const float t = static_cast<float> (i) / static_cast<float> (telemetry.traceCount - 1);
                    const float px = box.getX() + 3.0f + t * (box.getWidth() - 6.0f);
                    const float py = box.getCentreY() - std::clamp (telemetry.trace[static_cast<std::size_t> (i)], -1.0f, 1.0f) * (box.getHeight() * 0.42f);
                    if (i == 0) curve.startNewSubPath (px, py);
                    else        curve.lineTo (px, py);
                }
                g.strokePath (curve, juce::PathStrokeType (1.6f));
            }
            else
            {
                g.drawHorizontalLine (juce::roundToInt (box.getCentreY()), box.getX() + 4.0f, box.getRight() - 4.0f);
            }
        }
        else
        {
            const float phaseOffset = telemetry.phase * juce::MathConstants<float>::twoPi;
            const float depth = id == AudioEngine::chorusMasterPluginIdentifier
                ? readParamNormalized (bridge, "depth", 0.5f)
                : std::max (0.25f, readParamNormalized (bridge, "width", 0.5f));
            for (int i = 0; i <= steps; ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (steps);
                const float y = std::sin (t * juce::MathConstants<float>::twoPi * 2.0f + phaseOffset)
                              * (0.22f + 0.65f * depth);
                const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
                const float py = box.getCentreY() - y * (box.getHeight() * 0.36f);
                if (i == 0) curve.startNewSubPath (px, py);
                else        curve.lineTo (px, py);
            }
            g.setColour (curveAccent);
            g.strokePath (curve, juce::PathStrokeType (1.7f));
        }
        g.restoreState();
    }

    void paintStereoMeter (juce::Graphics& g, juce::Rectangle<float> bounds,
                           float leftPeak, float rightPeak)
    {
        if (bounds.isEmpty())
            return;
        auto barArea = bounds;
        juce::Rectangle<float> labelArea;
        if (barArea.getHeight() > 36.0f)
        {
            labelArea = barArea.removeFromBottom (11.0f);
            barArea.removeFromBottom (2.0f);
        }
        const float gap = 2.5f;
        const float colW = std::clamp ((barArea.getWidth() - gap) * 0.5f, 3.5f, 6.0f);
        const float totalW = colW * 2.0f + gap;
        const float startX = barArea.getCentreX() - totalW * 0.5f;
        auto leftRect = juce::Rectangle<float> (startX, barArea.getY(), colW, barArea.getHeight());
        auto rightRect = juce::Rectangle<float> (startX + colW + gap, barArea.getY(), colW, barArea.getHeight());
        drawPrecisionDeviceMeter (g, leftRect, theme::meterAmount (leftPeak));
        drawPrecisionDeviceMeter (g, rightRect, theme::meterAmount (rightPeak));
        if (! labelArea.isEmpty())
        {
            g.setColour (theme::textDim());
            g.setFont (Fonts::mono (7.5f));
            g.drawText ("OUT", labelArea.expanded (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, false);
        }
    }

    void paintCompMeters (juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        if (bounds.isEmpty())
            return;
        auto labels = bounds.removeFromBottom (11.0f);
        bounds.removeFromBottom (2.0f);
        auto grArea = bounds.removeFromLeft (bounds.getWidth() * 0.36f);
        bounds.removeFromLeft (4.0f);
        auto outArea = bounds;

        const float grAmount = std::clamp (smoothedGr / 24.0f, 0.0f, 1.0f);
        drawPrecisionDeviceMeter (
            g,
            grArea.withWidth (std::min (6.0f, grArea.getWidth())).withCentre ({ grArea.getCentreX(), grArea.getCentreY() }),
            grAmount);
        const float outGap = 2.5f;
        const float outW = std::clamp ((outArea.getWidth() - outGap) * 0.5f, 3.5f, 6.0f);
        const float outStartX = outArea.getCentreX() - (outW * 2.0f + outGap) * 0.5f;
        drawPrecisionDeviceMeter (g, { outStartX, outArea.getY(), outW, outArea.getHeight() },
                                  theme::meterAmount (smoothedOutLeft));
        drawPrecisionDeviceMeter (g, { outStartX + outW + outGap, outArea.getY(), outW, outArea.getHeight() },
                                  theme::meterAmount (smoothedOutRight));

        g.setColour (theme::textDim());
        g.setFont (Fonts::mono (7.5f));
        g.drawText ("GR", labels.withWidth (grArea.getWidth()).expanded (2.0f, 0.0f).toNearestInt(),
                    juce::Justification::centred, false);
        g.drawText ("OUT", labels.withLeft (outArea.getX()).expanded (2.0f, 0.0f).toNearestInt(),
                    juce::Justification::centred, false);
    }

    void paintMeterMasterCard (juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        paintDisplayWell (g, bounds);
        auto inner = bounds.reduced (8.0f, 6.0f);
        auto bottomRow = inner.removeFromBottom (16.0f);
        auto drRow = inner.removeFromBottom (16.0f);
        auto labelRow = inner.removeFromBottom (12.0f);
        inner.removeFromBottom (3.0f);

        const float meterW = std::max (6.0f, (inner.getWidth() - 18.0f) / 4.0f);
        const std::array<float, 4> levels {
            theme::meterAmount (smoothedOutLeft),
            theme::meterAmount (smoothedOutRight),
            theme::meterAmount (info.isBypassed ? 0.0f : telemetry.rmsLeft),
            theme::meterAmount (info.isBypassed ? 0.0f : telemetry.rmsRight)
        };
        static constexpr std::array<const char*, 4> names { "PK L", "PK R", "RMS L", "RMS R" };
        g.setFont (Fonts::mono (8.0f));
        for (int i = 0; i < 4; ++i)
        {
            auto col = juce::Rectangle<float> (
                inner.getX() + static_cast<float> (i) * (meterW + 6.0f),
                inner.getY(), meterW, inner.getHeight());
            drawPrecisionDeviceMeter (
                g, col.withWidth (std::min (8.0f, col.getWidth())).withCentre ({ col.getCentreX(), col.getCentreY() }),
                levels[static_cast<std::size_t> (i)]);
            g.setColour (theme::textDim());
            g.drawText (names[static_cast<std::size_t> (i)],
                        juce::Rectangle<int> (juce::roundToInt (col.getX() - 3.0f), juce::roundToInt (labelRow.getY()),
                                              juce::roundToInt (col.getWidth() + 6.0f), juce::roundToInt (labelRow.getHeight())),
                        juce::Justification::centred, false);
        }

        const float avgDr = 0.5f * (telemetry.dynamicRangeLeft + telemetry.dynamicRangeRight);
        g.setColour (theme::text());
        g.setFont (Fonts::mono (10.5f));
        g.drawText ("DR " + juce::String (avgDr, 1) + " dB",
                    drRow.toNearestInt(), juce::Justification::centredLeft);

        g.setColour (theme::textDim());
        g.setFont (Fonts::mono (9.0f));
        g.drawText ("CORR " + juce::String (telemetry.correlation, 2),
                    bottomRow.toNearestInt(), juce::Justification::centredLeft);

        g.setColour (telemetry.over ? theme::recording() : theme::textDim().withAlpha (0.45f));
        g.drawText ("OVER", bottomRow.toNearestInt(), juce::Justification::centredRight);
    }

    juce::var dragSourceDescription (bool copy) const
    {
        const auto source = juce::String (owner.trackId) + ":" + juce::String (info.id);
        if (! copy && ! info.isInstrument && info.groupId == 0)
            return "device-order:" + source;
        return juce::String (copy ? "device-copy:" : "device-move:") + source;
    }

    void updateDropTarget (const SourceDetails& details)
    {
        dropAfterTarget = details.localPosition.x >= getWidth() / 2;
        dropHighlight = true;
        repaint();
    }

    SourceDetails detailsInOwner (const SourceDetails& details) const
    {
        auto ownerDetails = details;
        ownerDetails.localPosition = owner.getLocalPoint (this, details.localPosition);
        return ownerDetails;
    }

    DeviceInfo info;
    DeviceView& owner;
    DeviceParameterBridge bridge;
    bool nativePlugin = false;
    std::vector<std::unique_ptr<InlineKnob>> inlineKnobs;
    std::vector<std::unique_ptr<InlineTogglePill>> inlineToggles;
    std::unique_ptr<EqInlineDisplay> eqDisplay;
    std::unique_ptr<EqInlineBar> eqBar;
    std::unique_ptr<InlineDrumGrid> inlineDrumGrid;
    int selectedEqBand = 0;
    juce::Rectangle<float> displayBounds, meterBounds;
    DeviceTelemetry telemetry {};
    float smoothedOutLeft = 0.0f, smoothedOutRight = 0.0f, smoothedGr = 0.0f;
    bool rackHeader = false, rackCollapsed = false;
    int rackSize = 0;
    bool dragStarted = false, dropHighlight = false, dropAfterTarget = false, popupMenuRequested = false;
    IconButton openButton { icons::Icon::OpenWindow, "Open or restore the plugin window" };
    IconButton bypassButton { icons::Icon::Power, "Enable or bypass plugin", true };
    IconActionButton moveLeftButton { icons::IconId::ChevronLeft, "Move plugin left" },
                     moveRightButton { icons::IconId::ChevronRight, "Move plugin right" };
    IconButton removeButton { icons::Icon::Close, "Remove Plugin" };
    IconActionButton foldButton { icons::IconId::ChevronDown, "Collapse rack" };
};

DeviceView::DeviceView (TaskRegistry& taskRegistry) : registry (taskRegistry)
{
    setWantsKeyboardFocus (true);
    horizontalScrollBar.setAutoHide (false);
    horizontalScrollBar.setSingleStepSize (96.0);
    horizontalScrollBar.setColour (juce::ScrollBar::backgroundColourId, theme::panel());
    horizontalScrollBar.setColour (juce::ScrollBar::trackColourId, theme::border());
    horizontalScrollBar.setColour (juce::ScrollBar::thumbColourId, theme::accent());
    horizontalScrollBar.setWantsKeyboardFocus (true);
    horizontalScrollBar.addListener (this);
    horizontalScrollBar.addKeyListener (this);
    horizontalScrollBar.setMouseClickGrabsKeyboardFocus (true);
    registry.addListener (*this);
}

DeviceView::~DeviceView()
{
    stopTimer();
    horizontalScrollBar.removeListener (this);
    horizontalScrollBar.removeKeyListener (this);
    registry.removeListener (*this);
}

void DeviceView::timerCallback()
{
    if (! isVisible() || ! telemetryProvider)
        return;
    for (auto& box : boxes)
        if (box->isVisible() && box->isNativeDevice())
            box->updateTelemetry (telemetryProvider (trackId, box->deviceInfo().id));
}

bool DeviceView::keyPressed (const juce::KeyPress& key)
{
    if (key.isKeyCode (juce::KeyPress::leftKey)
        || key.isKeyCode (juce::KeyPress::rightKey))
    {
        horizontalScrollBar.moveScrollbarInSteps (
            key.isKeyCode (juce::KeyPress::leftKey) ? -1 : 1, juce::sendNotification);
        return true;
    }

    if (key.isKeyCode (juce::KeyPress::deleteKey)
        || key.isKeyCode (juce::KeyPress::backspaceKey))
    {
        const auto selected = selectedDevicesInOrder();
        if (! selected.empty() && onRemove)
        {
            const int targetTrackId = trackId;
            for (const int id : selected)
                onRemove (targetTrackId, id);
            return true;
        }
        return false;
    }

    const bool ctrl = key.getModifiers().isCtrlDown() || key.getModifiers().isCommandDown();
    const auto keyCode = juce::CharacterFunctions::toUpperCase (static_cast<juce::juce_wchar> (key.getKeyCode()));
    if (ctrl && keyCode == 'C')
    {
        const auto selected = selectedDevicesInOrder();
        if (! selected.empty() && onCopyDevices)
            onCopyDevices (trackId, selected);
        return true;
    }
    if (ctrl && keyCode == 'V')
    {
        if (canPasteDevices && canPasteDevices() && onPasteDevices)
            onPasteDevices (trackId);
        return true;
    }
    if (! ctrl || keyCode != 'G')
        return false;

    const auto selected = selectedDevicesInOrder();
    if (key.getModifiers().isShiftDown())
    {
        if (onUngroupRequested)
            onUngroupRequested (trackId, selected);
    }
    else if (onGroupRequested)
    {
        onGroupRequested (trackId, selected);
    }
    return true;
}

bool DeviceView::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    return keyPressed (key);
}

bool DeviceView::isInterestedInDragSource (const SourceDetails& details)
{
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
        return extractAudioDropFile (description).existsAsFile();
    if (description.startsWith ("plugin:"))
        return canAcceptPluginDrop
            && canAcceptPluginDrop (trackId, description.substring (7));

    int sourceTrackId = -1, sourceDeviceId = -1;
    bool copy = false;
    return draggedDevice (details, sourceTrackId, sourceDeviceId, copy)
        && sourceTrackId != trackId && canAcceptDeviceTransfer
        && canAcceptDeviceTransfer (sourceTrackId, sourceDeviceId, trackId, copy);
}

void DeviceView::itemDragEnter (const SourceDetails& details)
{
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
    {
        if (onAudioDropHover)
            onAudioDropHover (extractAudioDropFile (description),
                              localPointToGlobal (details.localPosition), true);
        return;
    }
    int sourceTrackId = -1, sourceDeviceId = -1;
    bool copy = false;
    const bool isDeviceTransfer = draggedDevice (details, sourceTrackId, sourceDeviceId, copy);
    setMouseCursor (isDeviceTransfer && ! copy ? juce::MouseCursor::DraggingHandCursor
                                               : juce::MouseCursor::CopyingCursor);
    updatePluginDrop (details);
}

void DeviceView::itemDragMove (const SourceDetails& details)
{
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
    {
        if (onAudioDropHover)
            onAudioDropHover (extractAudioDropFile (description),
                              localPointToGlobal (details.localPosition), true);
        return;
    }
    int sourceTrackId = -1, sourceDeviceId = -1;
    bool copy = false;
    const bool isDeviceTransfer = draggedDevice (details, sourceTrackId, sourceDeviceId, copy);
    setMouseCursor (isDeviceTransfer && ! copy ? juce::MouseCursor::DraggingHandCursor
                                               : juce::MouseCursor::CopyingCursor);
    updatePluginDrop (details);
}

void DeviceView::itemDragExit (const SourceDetails& details)
{
    if (details.description.toString().startsWith ("audio:"))
    {
        if (onAudioDropHover)
            onAudioDropHover ({}, localPointToGlobal (details.localPosition), false);
        return;
    }
    setMouseCursor (juce::MouseCursor::NormalCursor);
    pluginDragOver = false;
    pluginDropIndex = -1;
    repaint();
}

void DeviceView::itemDropped (const SourceDetails& details)
{
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
    {
        const auto screenPos = localPointToGlobal (details.localPosition);
        const auto file = extractAudioDropFile (description);
        if (onAudioDropHover)
            onAudioDropHover ({}, screenPos, false);
        if (onAudioDropIntercept && file.existsAsFile())
            onAudioDropIntercept (file, screenPos);
        return;
    }

    const int insertionIndex = insertionIndexAt (details.localPosition.x);
    const int targetTrackId = trackId;
    auto callback = onPluginDropped;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    pluginDragOver = false;
    pluginDropIndex = -1;
    repaint();
    if (description.startsWith ("plugin:"))
    {
        const auto identifier = description.substring (7);
        juce::MessageManager::callAsync ([callback, targetTrackId, identifier, insertionIndex]
        {
            if (callback) callback (targetTrackId, identifier, insertionIndex);
        });
    }
    else
    {
        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        if (draggedDevice (details, sourceTrackId, sourceDeviceId, copy)
            && sourceTrackId != targetTrackId && onDeviceTransferRequested)
        {
            auto transfer = onDeviceTransferRequested;
            juce::MessageManager::callAsync ([transfer, sourceTrackId, sourceDeviceId,
                                              targetTrackId, insertionIndex, copy]
            {
                transfer (sourceTrackId, sourceDeviceId, targetTrackId, insertionIndex, copy);
            });
        }
    }
}

bool DeviceView::isInterestedInFileDrag (const juce::StringArray& files)
{
    return ! files.isEmpty() && juce::File (files[0]).existsAsFile();
}

void DeviceView::fileDragEnter (const juce::StringArray& files, int x, int y)
{
    if (onAudioDropHover && ! files.isEmpty())
        onAudioDropHover (juce::File (files[0]), localPointToGlobal (juce::Point<int> (x, y)), true);
}

void DeviceView::fileDragMove (const juce::StringArray& files, int x, int y)
{
    if (onAudioDropHover && ! files.isEmpty())
        onAudioDropHover (juce::File (files[0]), localPointToGlobal (juce::Point<int> (x, y)), true);
}

void DeviceView::fileDragExit (const juce::StringArray&)
{
    if (onAudioDropHover)
        onAudioDropHover ({}, {}, false);
}

void DeviceView::filesDropped (const juce::StringArray& files, int x, int y)
{
    const auto screenPos = localPointToGlobal (juce::Point<int> (x, y));
    if (onAudioDropHover)
        onAudioDropHover ({}, screenPos, false);
    if (onAudioDropIntercept && ! files.isEmpty())
        onAudioDropIntercept (juce::File (files[0]), screenPos);
}

void DeviceView::mouseUp (const juce::MouseEvent& event)
{
    if (popupMenuRequested)
        showDeviceContextMenu (-1, event.getScreenPosition());
    popupMenuRequested = false;
}

void DeviceView::mouseDown (const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    popupMenuRequested = event.mods.isPopupMenu();
}

int DeviceView::insertionIndexAt (int x) const
{
    for (std::size_t i = 0; i < boxes.size();)
    {
        const int groupId = boxes[i]->groupId();
        if (groupId == 0)
        {
            if (x < boxes[i]->getX() + boxes[i]->getWidth() / 2)
                return static_cast<int> (i);
            ++i;
            continue;
        }

        std::size_t last = i;
        while (last + 1 < boxes.size() && boxes[last + 1]->groupId() == groupId)
            ++last;
        const int midpoint = collapsedGroupIds.contains (groupId)
            ? boxes[i]->getX() + boxes[i]->getWidth() / 2
            : boxes[i]->getX() + (boxes[last]->getRight() - boxes[i]->getX()) / 2;
        if (x < midpoint)
            return static_cast<int> (i);
        i = last + 1;
    }
    return static_cast<int> (boxes.size());
}

bool DeviceView::draggedDevice (const SourceDetails& details, int& sourceTrackId,
                                int& sourceDeviceId, bool& copy) const
{
    copy = false;
    const auto description = details.description.toString();
    const auto prefix = description.startsWith ("device-order:") ? juce::String ("device-order:")
        : description.startsWith ("device-move:") ? juce::String ("device-move:")
        : description.startsWith ("device-copy:") ? juce::String ("device-copy:")
        : juce::String();
    if (prefix.isEmpty())
        return false;

    const auto payload = description.substring (prefix.length());
    const int separator = payload.indexOfChar (':');
    if (separator <= 0)
        return false;

    sourceTrackId = payload.substring (0, separator).getIntValue();
    sourceDeviceId = payload.substring (separator + 1).getIntValue();
    copy = description.startsWith ("device-copy:");
    return sourceTrackId >= 0 && sourceDeviceId > 0;
}

void DeviceView::updatePluginDrop (const SourceDetails& details)
{
    pluginDragOver = true;
    pluginDropIndex = insertionIndexAt (details.localPosition.x);
    repaint();
}

void DeviceView::setDevices (int id, const juce::String& name, const std::vector<DeviceInfo>& devices)
{
    if (trackId != id)
    {
        selectedDeviceIds.clear();
        collapsedGroupIds.clear();
        horizontalScrollOffset = 0;
        anchorDeviceId = -1;
    }
    trackId = id;
    trackName = name;

    std::set<int> deviceIds, groupIds;
    for (const auto& device : devices)
    {
        deviceIds.insert (device.id);
        if (device.groupId > 0)
            groupIds.insert (device.groupId);
    }
    for (auto it = selectedDeviceIds.begin(); it != selectedDeviceIds.end();)
        if (! deviceIds.contains (*it))
            it = selectedDeviceIds.erase (it);
        else
            ++it;
    for (auto it = collapsedGroupIds.begin(); it != collapsedGroupIds.end();)
        if (! groupIds.contains (*it))
            it = collapsedGroupIds.erase (it);
        else
            ++it;

    boxes.clear();
    removeAllChildren();
    bool hasNative = false;
    for (std::size_t i = 0; i < devices.size(); ++i)
    {
        const bool canMoveLeft = i > 0 && ! devices[i].isInstrument && ! devices[i - 1].isInstrument
                              && devices[i].groupId == 0 && devices[i - 1].groupId == 0;
        const bool canMoveRight = i + 1 < devices.size() && ! devices[i].isInstrument
                               && ! devices[i + 1].isInstrument && devices[i].groupId == 0
                               && devices[i + 1].groupId == 0;
        auto bridge = parameterBridgeProvider
            ? parameterBridgeProvider (trackId, devices[i].id)
            : DeviceParameterBridge {};
        boxes.push_back (std::make_unique<Box> (devices[i], *this, canMoveLeft, canMoveRight, std::move (bridge)));
        if (boxes.back()->isNativeDevice())
            hasNative = true;
        addAndMakeVisible (*boxes.back());
    }
    if (hasNative && telemetryProvider)
        startTimerHz (30);
    else
        stopTimer();
    addAndMakeVisible (horizontalScrollBar);
    resized();
    refreshLoadingIndicators();
    repaint();
}

void DeviceView::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    const auto newOffset = static_cast<int> (newRangeStart);
    if (horizontalScrollOffset == newOffset)
        return;
    horizontalScrollOffset = newOffset;
    resized();
    repaint();
}

void DeviceView::taskRegistryChanged()
{
    refreshLoadingIndicators();
}

void DeviceView::refreshLoadingIndicators()
{
    std::set<std::string> activeTargets;
    if (trackId >= 0)
    {
        const auto prefix = "track:" + juce::String (trackId) + ":plugin";
        for (const auto& task : registry.tasksForTarget (prefix))
        {
            // The target suffix identifies the slot that will receive the plugin.
            if (! task.target.startsWith (prefix + ":"))
                continue;

            const auto slotText = task.target.substring (prefix.length() + 1);
            const int slot = slotText.getIntValue();
            if (slot < 0 || juce::String (slot) != slotText)
                continue;

            const auto key = task.target.toStdString();
            activeTargets.insert (key);
            auto [indicator, inserted] = loadingIndicators.try_emplace (key);
            if (inserted)
                indicator->second.indicator = std::make_unique<ActivityIndicator> (registry, task.target);

            indicator->second.slot = slot;
            if (indicator->second.indicator->getParentComponent() != this)
                addChildComponent (*indicator->second.indicator);
        }
    }

    for (auto indicator = loadingIndicators.begin(); indicator != loadingIndicators.end();)
    {
        if (! activeTargets.contains (indicator->first))
        {
            removeChildComponent (indicator->second.indicator.get());
            indicator = loadingIndicators.erase (indicator);
        }
        else
        {
            ++indicator;
        }
    }

    resized();
    repaint();
}

void DeviceView::positionLoadingIndicators()
{
    for (auto& [target, loading] : loadingIndicators)
    {
        juce::ignoreUnused (target);
        juce::Component* anchor = nullptr;

        if (loading.slot >= 0 && loading.slot < static_cast<int> (boxes.size()))
        {
            auto* candidate = boxes[static_cast<std::size_t> (loading.slot)].get();
            if (candidate->isVisible())
            {
                anchor = candidate;
            }
            else if (candidate->groupId() > 0)
            {
                for (std::size_t index = 0; index <= static_cast<std::size_t> (loading.slot); ++index)
                    if (boxes[index]->groupId() == candidate->groupId())
                    {
                        anchor = boxes[index].get();
                        break;
                    }
            }
        }

        if (anchor != nullptr)
        {
            loading.indicator->setBounds (anchor->getX() + anchor->getWidth() - 28,
                                          anchor->getY() + 4, 24, 24);
        }
        else
        {
            int right = 8;
            for (const auto& box : boxes)
                if (box->isVisible())
                    right = std::max (right, box->getRight() + 6);
            const int x = std::min (right, std::max (8, getWidth() - 30));
            loading.indicator->setBounds (x, 8, 24, 24);
        }
    }
}

void DeviceView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel());
    theme::drawChromeSurface (g, getLocalBounds().toFloat(), theme::cardRadius, theme::panel());

    for (std::size_t i = 0; i < boxes.size();)
    {
        const int groupId = boxes[i]->groupId();
        if (groupId == 0 || collapsedGroupIds.contains (groupId))
        {
            ++i;
            continue;
        }

        std::size_t last = i;
        while (last + 1 < boxes.size() && boxes[last + 1]->groupId() == groupId)
            ++last;

        const float left = static_cast<float> (boxes[i]->getX() - 4);
        const float right = static_cast<float> (boxes[last]->getRight() + 4);
        const float bottom = static_cast<float> (boxes[last]->getBottom() + 4);
        const auto rackRect = juce::Rectangle<float> (left, 2.0f, right - left, std::max (20.0f, bottom - 2.0f));
        g.setColour (theme::background().darker (0.14f));
        g.fillRoundedRectangle (rackRect, 8.0f);
        g.setColour (theme::accent().withAlpha (0.32f));
        g.drawRoundedRectangle (rackRect, 8.0f, 1.0f);

        const int rackCount = static_cast<int> (last - i + 1);
        const auto label = juce::Rectangle<float> (left + 8.0f, 3.0f, 76.0f, 14.0f);
        g.setColour (theme::accent().brighter (0.25f));
        g.setFont (theme::fontOptions (10.5f, juce::Font::bold));
        g.drawText ("RACK (" + juce::String (rackCount) + ")", label.toNearestInt(),
                    juce::Justification::centredLeft, true);
        i = last + 1;
    }

    for (std::size_t i = 0; i + 1 < boxes.size(); ++i)
    {
        if (! boxes[i]->isVisible() || ! boxes[i + 1]->isVisible())
            continue;
        const float cx = static_cast<float> (boxes[i]->getRight() + boxes[i + 1]->getX()) * 0.5f;
        const float cy = static_cast<float> (boxes[i]->getY() + boxes[i]->getBottom()) * 0.5f;
        juce::Path arrow;
        arrow.addTriangle (cx - 2.0f, cy - 3.5f, cx - 2.0f, cy + 3.5f, cx + 2.5f, cy);
        g.setColour (theme::textDim().withAlpha (0.65f));
        g.fillPath (arrow);
    }

    g.setColour (theme::textDim());
    g.setFont (theme::fontOptions (13.5f));
    if (boxes.empty())
    {
        if (trackId == 0)
            g.drawFittedText (theme::ui ("The Master track has no effects.\nDouble-click a plugin in the list to add mastering effects.\n(The Master track only accepts effects.)"),
                              getLocalBounds().reduced (20), juce::Justification::centred, 4);
        else
            g.drawFittedText (theme::ui ("Track \"") + trackName + theme::ui ("\" has no devices.\nDouble-click a plugin in the list to add it.\n(The instrument goes first; effects are added after it.)"),
                              getLocalBounds().reduced (20), juce::Justification::centred, 4);
    }
}

void DeviceView::paintOverChildren (juce::Graphics& g)
{
    if (! pluginDragOver)
        return;

    g.setColour (theme::accent());
    if (boxes.empty())
    {
        g.drawFittedText (theme::ui ("Drop a plugin here to add it"),
                          getLocalBounds().reduced (20), juce::Justification::centred, 1);
        return;
    }

    int x = 0;
    if (pluginDropIndex >= static_cast<int> (boxes.size()))
    {
        for (std::size_t i = 0; i < boxes.size();)
        {
            const int groupId = boxes[i]->groupId();
            if (groupId > 0 && collapsedGroupIds.contains (groupId))
            {
                x = boxes[i]->getRight();
                while (i + 1 < boxes.size() && boxes[i + 1]->groupId() == groupId)
                    ++i;
            }
            else
            {
                x = boxes[i]->getRight();
            }
            ++i;
        }
        x += 2;
    }
    else
    {
        x = boxes[static_cast<std::size_t> (pluginDropIndex)]->getX() - 3;
    }
    g.fillRect (x - 1, 4, 3, getHeight() - 8);
}

void DeviceView::resized()
{
    constexpr int gap = 10;
    const auto boxStride = [] (int w) { return w + 6; };
    int totalWidth = 8;
    for (std::size_t i = 0; i < boxes.size();)
    {
        const int groupId = boxes[i]->groupId();
        if (groupId == 0)
        {
            const int w = boxes[i]->preferredWidth();
            totalWidth += boxes[i]->isNativeDevice() ? (w + gap) : boxStride (w);
            ++i;
            continue;
        }

        std::size_t last = i;
        while (last + 1 < boxes.size() && boxes[last + 1]->groupId() == groupId)
            ++last;
        if (collapsedGroupIds.contains (groupId))
        {
            totalWidth += boxStride (190);
        }
        else
        {
            for (std::size_t j = i; j <= last; ++j)
            {
                const int w = boxes[j]->preferredWidth();
                totalWidth += boxes[j]->isNativeDevice() ? (w + gap) : boxStride (w);
            }
        }
        i = last + 1;
    }
    totalWidth += 8;

    const int maximumOffset = std::max (0, totalWidth - getWidth());
    horizontalScrollOffset = std::clamp (horizontalScrollOffset, 0, maximumOffset);
    const bool needsScrollbar = maximumOffset > 0;
    horizontalScrollBar.setVisible (needsScrollbar);
    horizontalScrollBar.setRangeLimits (0.0, static_cast<double> (std::max (1, totalWidth)),
                                        juce::dontSendNotification);
    horizontalScrollBar.setCurrentRange (static_cast<double> (horizontalScrollOffset),
                                         static_cast<double> (std::max (1, getWidth())),
                                         juce::dontSendNotification);

    const int cardBottom = needsScrollbar ? getHeight() - 28 : getHeight() - 8;
    int x = 8;
    for (std::size_t i = 0; i < boxes.size();)
    {
        const int groupId = boxes[i]->groupId();
        if (groupId == 0)
        {
            boxes[i]->setRackState (false, false, 0);
            boxes[i]->setVisible (true);
            const int w = boxes[i]->preferredWidth();
            boxes[i]->setBounds (x - horizontalScrollOffset, 8, w,
                                 std::max (1, cardBottom - 8));
            x += boxes[i]->isNativeDevice() ? (w + gap) : boxStride (w);
            ++i;
            continue;
        }

        std::size_t last = i;
        while (last + 1 < boxes.size() && boxes[last + 1]->groupId() == groupId)
            ++last;

        const int count = static_cast<int> (last - i + 1);
        const bool collapsed = collapsedGroupIds.contains (groupId);
        if (collapsed)
        {
            boxes[i]->setRackState (true, true, count);
            boxes[i]->setVisible (true);
            boxes[i]->setBounds (x - horizontalScrollOffset, 8, 190,
                                 std::max (1, cardBottom - 8));
            for (std::size_t j = i + 1; j <= last; ++j)
            {
                boxes[j]->setVisible (false);
                boxes[j]->setBounds ({});
            }
            x += boxStride (190);
        }
        else
        {
            for (std::size_t j = i; j <= last; ++j)
            {
                boxes[j]->setRackState (j == i, false, count);
                boxes[j]->setVisible (true);
                const int w = boxes[j]->preferredWidth();
                boxes[j]->setBounds (x - horizontalScrollOffset, 20, w,
                                     std::max (1, cardBottom - 20));
                x += boxes[j]->isNativeDevice() ? (w + gap) : boxStride (w);
            }
        }
        i = last + 1;
    }

    if (needsScrollbar)
    {
        const int scrollbarWidth = std::min (280, std::max (1, getWidth() - 16));
        horizontalScrollBar.setBounds (getWidth() - scrollbarWidth - 8,
                                       getHeight() - 20, scrollbarWidth, 14);
    }

    positionLoadingIndicators();
}

void DeviceView::selectDevice (const DeviceInfo& device, juce::ModifierKeys modifiers)
{
    grabKeyboardFocus();
    if (modifiers.isShiftDown() && anchorDeviceId >= 0)
    {
        int startIdx = -1, endIdx = -1;
        for (int i = 0; i < static_cast<int> (boxes.size()); ++i)
        {
            if (boxes[static_cast<std::size_t> (i)]->deviceInfo().id == anchorDeviceId)
                startIdx = i;
            if (boxes[static_cast<std::size_t> (i)]->deviceInfo().id == device.id)
                endIdx = i;
        }
        if (startIdx >= 0 && endIdx >= 0)
        {
            if (startIdx > endIdx)
                std::swap (startIdx, endIdx);
            if (! (modifiers.isCtrlDown() || modifiers.isCommandDown()))
                selectedDeviceIds.clear();
            for (int i = startIdx; i <= endIdx; ++i)
            {
                const int gId = boxes[static_cast<std::size_t> (i)]->groupId();
                if (gId > 0)
                {
                    for (const auto& box : boxes)
                        if (box->groupId() == gId)
                            selectedDeviceIds.insert (box->deviceInfo().id);
                }
                else
                {
                    selectedDeviceIds.insert (boxes[static_cast<std::size_t> (i)]->deviceInfo().id);
                }
            }
            grabKeyboardFocus();
            repaint();
            return;
        }
    }

    std::vector<int> targets;
    if (device.groupId > 0)
    {
        for (const auto& box : boxes)
            if (box->groupId() == device.groupId)
                targets.push_back (box->deviceInfo().id);
    }
    else
    {
        targets.push_back (device.id);
    }

    const bool additive = modifiers.isCtrlDown() || modifiers.isCommandDown();
    if (! additive)
        selectedDeviceIds.clear();

    const bool allSelected = std::all_of (targets.begin(), targets.end(),
        [this] (int id) { return selectedDeviceIds.contains (id); });
    for (const auto id : targets)
        if (additive && allSelected)
            selectedDeviceIds.erase (id);
        else
            selectedDeviceIds.insert (id);

    anchorDeviceId = device.id;
    grabKeyboardFocus();
    repaint();
}

std::vector<int> DeviceView::selectedDevicesInOrder() const
{
    std::vector<int> selected;
    for (const auto& box : boxes)
        if (selectedDeviceIds.contains (box->deviceInfo().id))
            selected.push_back (box->deviceInfo().id);
    return selected;
}

bool DeviceView::isDeviceSelected (int deviceId) const
{
    return selectedDeviceIds.contains (deviceId);
}

bool DeviceView::canGroupSelection() const
{
    const auto selected = selectedDevicesInOrder();
    if (selected.size() < 2)
        return false;

    const std::set<int> selectedSet (selected.begin(), selected.end());
    std::vector<std::size_t> indices;
    for (std::size_t i = 0; i < boxes.size(); ++i)
        if (selectedSet.contains (boxes[i]->deviceInfo().id))
            indices.push_back (i);

    if (indices.size() != selected.size() || indices.back() - indices.front() + 1 != indices.size())
        return false;

    for (std::size_t i = indices.front(); i <= indices.back(); ++i)
        if (! selectedSet.contains (boxes[i]->deviceInfo().id)
            || (boxes[i]->deviceInfo().isInstrument && i != 0))
            return false;

    for (const auto& box : boxes)
        if (box->groupId() > 0 && selectedSet.contains (box->deviceInfo().id))
            for (const auto& member : boxes)
                if (member->groupId() == box->groupId()
                    && ! selectedSet.contains (member->deviceInfo().id))
                    return false;

    return true;
}

bool DeviceView::canUngroupSelection() const
{
    return std::any_of (boxes.begin(), boxes.end(), [this] (const auto& box)
    {
        return box->groupId() > 0 && selectedDeviceIds.contains (box->deviceInfo().id);
    });
}

void DeviceView::showDeviceContextMenu (int deviceId, juce::Point<int> screenPosition)
{
    int clickedGroupId = 0;
    const Box* clickedBox = nullptr;
    for (const auto& box : boxes)
        if (box->deviceInfo().id == deviceId)
        {
            clickedBox = box.get();
            clickedGroupId = box->groupId();
            break;
        }

    juce::PopupMenu menu;
    if (clickedBox != nullptr)
    {
        const auto info = clickedBox->deviceInfo();
        menu.addItem (10, "Open Plugin Interface", static_cast<bool> (onOpen));
        menu.addItem (11, info.isBypassed ? "Enable Plugin" : "Disable Plugin", static_cast<bool> (onBypass));
        menu.addItem (12, "Move Plugin Earlier", clickedBox->canMoveLeft() && static_cast<bool> (onMove));
        menu.addItem (13, "Move Plugin Later", clickedBox->canMoveRight() && static_cast<bool> (onMove));
        menu.addItem (14, "Remove Plugin", static_cast<bool> (onRemove));
        menu.addItem (15, "Copy configured plugin(s) (Ctrl+C)",
                      ! selectedDevicesInOrder().empty() && static_cast<bool> (onCopyDevices));
        menu.addSeparator();
    }
    menu.addItem (16, "Paste configured plugin(s) (Ctrl+V)",
                  canPasteDevices && canPasteDevices() && static_cast<bool> (onPasteDevices));
    menu.addItem (1, "Group Selected in Rack (Ctrl+G)", canGroupSelection() && static_cast<bool> (onGroupRequested));
    menu.addItem (2, "Ungroup Rack (Ctrl+Shift+G)", canUngroupSelection() && static_cast<bool> (onUngroupRequested));
    if (clickedGroupId > 0)
    {
        menu.addSeparator();
        menu.addItem (3, collapsedGroupIds.contains (clickedGroupId) ? "Expand Rack" : "Collapse Rack");
    }

    juce::Component::SafePointer<DeviceView> safeThis (this);
    const auto selected = selectedDevicesInOrder();
    const int targetTrackId = trackId;
    const bool wasBypassed = clickedBox != nullptr && clickedBox->deviceInfo().isBypassed;
    const juce::PopupMenu::Options options;
    menu.showMenuAsync (options.withTargetScreenArea ({ screenPosition.x, screenPosition.y, 1, 1 }),
        [safeThis, selected, clickedGroupId, deviceId, targetTrackId, wasBypassed] (int result)
        {
            if (safeThis == nullptr)
                return;
            if (result == 10 && safeThis->onOpen)
                safeThis->onOpen (targetTrackId, deviceId);
            else if (result == 11)
            {
                for (auto& box : safeThis->boxes)
                    if (box->deviceInfo().id == deviceId)
                        box->setBypassed (! wasBypassed);
                if (safeThis->onBypass)
                    safeThis->onBypass (targetTrackId, deviceId, ! wasBypassed);
            }
            else if (result == 12 && safeThis->onMove)
                safeThis->onMove (targetTrackId, deviceId, -1);
            else if (result == 13 && safeThis->onMove)
                safeThis->onMove (targetTrackId, deviceId, 1);
            else if (result == 14 && safeThis->onRemove)
                safeThis->onRemove (targetTrackId, deviceId);
            else if (result == 15 && safeThis->onCopyDevices)
                safeThis->onCopyDevices (targetTrackId, selected);
            else if (result == 16 && safeThis->onPasteDevices)
                safeThis->onPasteDevices (targetTrackId);
            else if (result == 1 && safeThis->onGroupRequested)
                safeThis->onGroupRequested (safeThis->trackId, selected);
            else if (result == 2 && safeThis->onUngroupRequested)
                safeThis->onUngroupRequested (safeThis->trackId, selected);
            else if (result == 3)
                safeThis->toggleGroupCollapse (clickedGroupId);
        });
}

void DeviceView::toggleGroupCollapse (int groupId)
{
    if (groupId <= 0)
        return;
    if (! collapsedGroupIds.erase (groupId))
        collapsedGroupIds.insert (groupId);
    grabKeyboardFocus();
    resized();
    repaint();
}
