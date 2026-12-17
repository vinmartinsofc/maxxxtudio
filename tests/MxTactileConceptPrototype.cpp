#include "Fonts.h"
#include "Icons.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace proto
{
struct Palette
{
    inline static const juce::Colour bgCanvas        { 0xff0d0f13 };
    inline static const juce::Colour bgSidebar       { 0xff121419 };
    inline static const juce::Colour bgPanel         { 0xff16181e };
    inline static const juce::Colour cardTop         { 0xff22252d };
    inline static const juce::Colour cardBottom      { 0xff16181e };
    inline static const juce::Colour recessedWell    { 0xff0b0d11 };
    inline static const juce::Colour displayBgTop    { 0xff0d1117 };
    inline static const juce::Colour displayBgBottom { 0xff090c10 };
    inline static const juce::Colour borderSubtle    { 0xff282c36 };
    inline static const juce::Colour borderBright    { 0xff3b4150 };
    inline static const juce::Colour textPrimary     { 0xffedf0f5 };
    inline static const juce::Colour textSecondary   { 0xff8d95a5 };
    inline static const juce::Colour textMuted       { 0xff5a6170 };

    // Concept 1 Tactile Anodized knob arc & hardware accents
    inline static const juce::Colour arcTrack        { 0xff0c0e12 };
    inline static const juce::Colour arcIceDeep      { 0xff5b8db8 };
    inline static const juce::Colour arcIceMid       { 0xff8ec5f0 };
    inline static const juce::Colour arcIceBright    { 0xffcbe7ff };

    // Glass display precision signal cyan
    inline static const juce::Colour signalCyan      { 0xff38bdf8 };
    inline static const juce::Colour signalCyanSoft  { 0xff7dd3fc };

    // Semantic audio/transport colors
    inline static const juce::Colour emerald         { 0xff34d399 };
    inline static const juce::Colour meterYellow     { 0xfffacc15 };
    inline static const juce::Colour meterAmber      { 0xfff59e0b };
    inline static const juce::Colour meterRed        { 0xffef4444 };
    inline static const juce::Colour muteAmber       { 0xffd97706 };
    inline static const juce::Colour soloBlue        { 0xff38bdf8 };
    inline static const juce::Colour clipTrackBlue   { 0xff4b8be8 };
    inline static const juce::Colour clipTrackViolet { 0xff8b5cf6 };
};

void drawAnodizedCard (juce::Graphics& g, juce::Rectangle<float> bounds,
                       float radius = 7.0f, bool selected = false)
{
    if (bounds.isEmpty())
        return;

    juce::Path card;
    card.addRoundedRectangle (bounds, radius);

    g.setColour (juce::Colours::black.withAlpha (0.42f));
    g.fillRoundedRectangle (bounds.translated (0.0f, 1.5f), radius);

    juce::ColourGradient fill (Palette::cardTop, bounds.getX(), bounds.getY(),
                               Palette::cardBottom, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (card);

    // Subtle machined top edge highlight
    {
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (card);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawHorizontalLine (juce::roundToInt (bounds.getY() + 1.0f),
                              bounds.getX() + 2.0f, bounds.getRight() - 2.0f);
    }

    g.setColour (selected ? Palette::arcIceMid.withAlpha (0.65f) : Palette::borderSubtle);
    g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
}

void drawRecessedWell (juce::Graphics& g, juce::Rectangle<float> bounds,
                       float radius = 4.0f, bool activeBorder = false)
{
    if (bounds.isEmpty())
        return;

    g.setColour (Palette::recessedWell);
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawHorizontalLine (juce::roundToInt (bounds.getY() + 1.0f),
                          bounds.getX() + 2.0f, bounds.getRight() - 2.0f);

    g.setColour (activeBorder ? Palette::signalCyan.withAlpha (0.55f)
                              : Palette::borderSubtle.withAlpha (0.9f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
}

void drawTactileAnodizedKnob (juce::Graphics& g, juce::Rectangle<float> bounds,
                              float normValue, bool bipolar, bool highlighted,
                              bool enabled = true,
                              std::optional<juce::Colour> arcOverride = std::nullopt)
{
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight());
    if (diameter < 12.0f)
        return;

    const auto centre = bounds.getCentre();
    const float radius = diameter * 0.5f;
    constexpr float startAngle = -juce::MathConstants<float>::pi * 0.75f;
    constexpr float endAngle = juce::MathConstants<float>::pi * 0.75f;

    const float clamped = std::clamp (normValue, 0.0f, 1.0f);
    const float angle = startAngle + clamped * (endAngle - startAngle);
    const float originAngle = bipolar ? 0.0f : startAngle;

    const float arcThickness = std::clamp (diameter * 0.072f, 2.0f, 3.8f);
    const float arcRadius = radius - arcThickness * 0.55f - 1.0f;
    const float capRadius = std::max (5.0f, arcRadius - arcThickness * 0.75f - std::max (1.8f, diameter * 0.045f));

    // 1. Recessed moat groove
    {
        juce::Path moat;
        moat.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                            startAngle, endAngle, true);
        g.setColour (Palette::arcTrack);
        g.strokePath (moat, juce::PathStrokeType (
            arcThickness + 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.strokePath (moat, juce::PathStrokeType (
            0.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 2. Smooth continuous luminous anodized arc (no perimeter dots)
    const float activeMin = std::min (originAngle, angle);
    const float activeMax = std::max (originAngle, angle);
    if (enabled && std::abs (activeMax - activeMin) >= 0.015f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                activeMin, activeMax, true);

        const auto baseCol = arcOverride.value_or (Palette::arcIceMid);
        const auto brightCol = arcOverride ? baseCol.interpolatedWith (juce::Colours::white, 0.45f)
                                           : Palette::arcIceBright;

        // Soft anodized bloom
        g.setColour (baseCol.withAlpha (highlighted ? 0.24f : 0.14f));
        g.strokePath (valueArc, juce::PathStrokeType (
            arcThickness + 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Main smooth frosted blue arc
        juce::ColourGradient arcGrad (
            Palette::arcIceDeep.interpolatedWith (baseCol, 0.55f),
            centre.x - arcRadius, centre.y + arcRadius * 0.4f,
            brightCol,
            centre.x + arcRadius * 0.5f, centre.y - arcRadius, false);
        g.setGradientFill (arcGrad);
        g.strokePath (valueArc, juce::PathStrokeType (
            arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Specular center hairline
        g.setColour (brightCol.withAlpha (highlighted ? 0.65f : 0.42f));
        g.strokePath (valueArc, juce::PathStrokeType (
            std::max (0.8f, arcThickness * 0.34f),
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3. Dark physical well shadow under cap
    const juce::Rectangle<float> capRect (
        centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillEllipse (capRect.expanded (1.2f).translated (0.0f, 1.4f));

    // 4. Machined outer bevel ring
    {
        juce::ColourGradient bezelGrad (
            juce::Colour (highlighted ? 0xff49505e : 0xff3b404c),
            capRect.getX(), capRect.getY(),
            juce::Colour (0xff101216),
            capRect.getX(), capRect.getBottom(), false);
        g.setGradientFill (bezelGrad);
        g.fillEllipse (capRect);
    }

    // 5. Recessed inner brushed anodized cap face
    const float innerRadius = std::max (3.5f, capRadius - std::max (1.4f, diameter * 0.055f));
    const juce::Rectangle<float> innerRect (
        centre.x - innerRadius, centre.y - innerRadius, innerRadius * 2.0f, innerRadius * 2.0f);
    {
        // Radial + directional brushed titanium sheen
        juce::ColourGradient faceGrad (
            juce::Colour (highlighted ? 0xff323742 : 0xff282c35),
            centre.x - innerRadius * 0.35f, centre.y - innerRadius * 0.65f,
            juce::Colour (0xff14161b),
            centre.x + innerRadius * 0.4f, centre.y + innerRadius * 0.85f, true);
        g.setGradientFill (faceGrad);
        g.fillEllipse (innerRect);

        // Subtle metallic specular sheen across upper-left to lower-right
        juce::ColourGradient sheen (
            juce::Colours::white.withAlpha (0.09f), innerRect.getX(), innerRect.getY(),
            juce::Colours::transparentBlack, innerRect.getRight(), innerRect.getBottom(), false);
        g.setGradientFill (sheen);
        g.fillEllipse (innerRect);

        // Machined chamfer groove around inner cap
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawEllipse (innerRect, 0.9f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (innerRect.reduced (0.8f), 0.7f);
    }

    // Outer specular highlight arc at top
    {
        juce::Path topRim;
        topRim.addCentredArc (centre.x, centre.y, capRadius - 0.6f, capRadius - 0.6f, 0.0f,
                              -juce::MathConstants<float>::pi * 0.38f,
                              juce::MathConstants<float>::pi * 0.38f, true);
        g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.32f : 0.20f));
        g.strokePath (topRim, juce::PathStrokeType (0.9f));
    }

    // 6. Crisp machined indicator notch
    const float ptrInner = innerRadius * 0.28f;
    const float ptrOuter = capRadius - 1.5f;
    const float ix = centre.x + std::sin (angle) * ptrInner;
    const float iy = centre.y - std::cos (angle) * ptrInner;
    const float ox = centre.x + std::sin (angle) * ptrOuter;
    const float oy = centre.y - std::cos (angle) * ptrOuter;

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine (ix, iy + 0.8f, ox, oy + 0.8f, std::clamp (diameter * 0.052f, 1.5f, 2.3f));
    g.setColour (enabled ? juce::Colour (0xfff4f7fb) : Palette::textMuted);
    g.drawLine (ix, iy, ox, oy, std::clamp (diameter * 0.048f, 1.4f, 2.1f));
}

void drawSegmentedMeter (juce::Graphics& g, juce::Rectangle<float> bounds,
                         float levelNorm, bool isGainReduction = false,
                         bool clipped = false)
{
    if (bounds.isEmpty())
        return;

    const int segments = std::clamp (static_cast<int> (bounds.getHeight() / 3.4f), 10, 28);
    constexpr float gap = 1.2f;
    const float segH = std::max (1.2f, (bounds.getHeight() - gap * static_cast<float> (segments - 1))
                                       / static_cast<float> (segments));
    const float clamped = std::clamp (levelNorm, 0.0f, 1.0f);
    const int active = clamped > 0.005f
        ? std::clamp (static_cast<int> (std::ceil (clamped * static_cast<float> (segments))), 1, segments)
        : 0;

    for (int i = 0; i < segments; ++i)
    {
        const int idx = isGainReduction ? (segments - 1 - i) : i;
        const float y = bounds.getBottom() - static_cast<float> (idx + 1) * segH
                      - static_cast<float> (idx) * gap;
        const juce::Rectangle<float> seg (bounds.getX(), y, bounds.getWidth(), segH);

        const float normPos = (static_cast<float> (i) + 0.5f) / static_cast<float> (segments);
        const bool lit = i < active;

        juce::Colour c (0xff191c23);
        if (lit)
        {
            if (isGainReduction)
            {
                c = normPos > 0.72f ? Palette::meterAmber : Palette::emerald;
            }
            else
            {
                if (clipped && i == segments - 1)
                    c = Palette::meterRed;
                else if (normPos > 0.88f)
                    c = Palette::meterRed;
                else if (normPos > 0.72f)
                    c = Palette::meterYellow;
                else
                    c = Palette::emerald;
            }
        }
        g.setColour (c);
        g.fillRoundedRectangle (seg, 0.8f);
    }
}

class TactileKnob final : public juce::Component
{
public:
    using Formatter = std::function<juce::String (float)>;

    TactileKnob (juce::String labelText, float defaultVal, bool isBipolar,
                 Formatter fmt, bool showValuePill = true, bool labelOnTop = false)
        : label (std::move (labelText)),
          value (defaultVal),
          defaultValue (defaultVal),
          bipolar (isBipolar),
          formatter (std::move (fmt)),
          valuePillVisible (showValuePill),
          topLabel (labelOnTop)
    {
        setRepaintsOnMouseActivity (true);
    }

    void setValue (float newValue, juce::NotificationType notify = juce::sendNotificationSync)
    {
        const float clamped = std::clamp (newValue, 0.0f, 1.0f);
        if (std::abs (value - clamped) < 1.0e-5f)
            return;
        value = clamped;
        repaint();
        if (notify != juce::dontSendNotification && onChange)
            onChange (value);
    }

    float getValue() const noexcept { return value; }
    void setArcColor (std::optional<juce::Colour> col) { arcOverride = col; repaint(); }
    void setEnabledState (bool shouldBeEnabled) { enabledState = shouldBeEnabled; repaint(); }

    std::function<void (float)> onChange;

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        const float labelH = 13.0f;
        const float pillH = valuePillVisible ? 18.0f : 0.0f;

        juce::Rectangle<float> labelRect, pillRect;
        if (topLabel)
        {
            labelRect = area.removeFromTop (labelH);
            area.removeFromTop (2.0f);
            if (valuePillVisible)
            {
                pillRect = area.removeFromBottom (pillH);
                area.removeFromBottom (3.0f);
            }
        }
        else
        {
            if (valuePillVisible)
            {
                pillRect = area.removeFromBottom (pillH);
                area.removeFromBottom (1.0f);
            }
            labelRect = area.removeFromBottom (labelH);
            area.removeFromBottom (2.0f);
        }

        const float knobSize = std::min ({ area.getWidth(), area.getHeight(), 64.0f });
        const auto knobBounds = area.withSizeKeepingCentre (knobSize, knobSize);

        drawTactileAnodizedKnob (g, knobBounds, value, bipolar,
                                 hovered || dragging, enabledState, arcOverride);

        g.setColour ((hovered || dragging) ? Palette::textPrimary : Palette::textSecondary);
        g.setFont (Fonts::label (knobSize < 34.0f ? 9.5f : 10.5f));
        g.drawText (label, labelRect, juce::Justification::centred, true);

        if (valuePillVisible && ! pillRect.isEmpty())
        {
            const float pillW = std::min (pillRect.getWidth() - 4.0f, std::max (54.0f, knobSize + 10.0f));
            const auto well = pillRect.withSizeKeepingCentre (pillW, 17.0f);
            drawRecessedWell (g, well, 3.5f, dragging);
            g.setColour (dragging ? Palette::arcIceBright : Palette::textPrimary);
            g.setFont (Fonts::mono (10.5f));
            const auto text = formatter ? formatter (value) : juce::String (juce::roundToInt (value * 100.0f)) + "%";
            g.drawText (text, well, juce::Justification::centred, true);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! enabledState)
            return;
        dragging = true;
        dragStartY = e.position.y;
        dragStartValue = value;
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;
        const float sensitivity = e.mods.isShiftDown() ? 420.0f : 155.0f;
        const float next = dragStartValue + (dragStartY - e.position.y) / sensitivity;
        setValue (next, juce::sendNotificationSync);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragging = false;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (enabledState)
            setValue (defaultValue, juce::sendNotificationSync);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (! enabledState)
            return;
        const float step = e.mods.isShiftDown() ? 0.004f : 0.02f;
        setValue (value + wheel.deltaY * step * 2.0f, juce::sendNotificationSync);
    }

private:
    juce::String label;
    float value = 0.5f;
    float defaultValue = 0.5f;
    bool bipolar = false;
    Formatter formatter;
    bool valuePillVisible = true;
    bool topLabel = false;
    bool hovered = false;
    bool dragging = false;
    bool enabledState = true;
    float dragStartY = 0.0f;
    float dragStartValue = 0.0f;
    std::optional<juce::Colour> arcOverride;
};

class TactileFader final : public juce::Component
{
public:
    explicit TactileFader (float initial = 0.72f) : value (initial), defaultVal (initial) {}

    float getValue() const noexcept { return value; }
    void setValue (float v, juce::NotificationType notify = juce::sendNotificationSync)
    {
        const float clamped = std::clamp (v, 0.0f, 1.0f);
        if (std::abs (clamped - value) < 1.0e-5f)
            return;
        value = clamped;
        repaint();
        if (notify != juce::dontSendNotification && onChange)
            onChange (value);
    }

    std::function<void (float)> onChange;

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        const float capH = 22.0f;
        const float capW = std::min (20.0f, area.getWidth() - 2.0f);
        const float travelTop = area.getY() + capH * 0.5f + 2.0f;
        const float travelBottom = area.getBottom() - capH * 0.5f - 2.0f;
        const float travel = std::max (1.0f, travelBottom - travelTop);

        // Recessed slot
        const juce::Rectangle<float> slot (area.getCentreX() - 3.0f, travelTop - 4.0f, 6.0f, travel + 8.0f);
        g.setColour (Palette::recessedWell);
        g.fillRoundedRectangle (slot, 3.0f);
        g.setColour (Palette::borderSubtle.withAlpha (0.8f));
        g.drawRoundedRectangle (slot, 3.0f, 0.9f);

        // Unity tick at 0.72
        const float unityY = travelBottom - 0.72f * travel;
        g.setColour (Palette::textMuted);
        g.drawHorizontalLine (juce::roundToInt (unityY), area.getX() + 1.0f, slot.getX() - 2.0f);
        g.drawHorizontalLine (juce::roundToInt (unityY), slot.getRight() + 2.0f, area.getRight() - 1.0f);

        // Cap
        const float capCentreY = travelBottom - value * travel;
        const juce::Rectangle<float> cap (area.getCentreX() - capW * 0.5f,
                                          capCentreY - capH * 0.5f, capW, capH);

        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 3.0f);

        const float boost = (hovered || dragging) ? 0.08f : 0.0f;
        juce::ColourGradient metal (
            juce::Colour (0xff8a92a0).brighter (boost), cap.getX(), cap.getY(),
            juce::Colour (0xff494f5c).brighter (boost), cap.getX(), cap.getBottom(), false);
        metal.addColour (0.48, juce::Colour (0xff676e7c).brighter (boost));
        g.setGradientFill (metal);
        g.fillRoundedRectangle (cap, 3.0f);

        for (int i = 0; i < 4; ++i)
        {
            const float ry = cap.getY() + 4.0f + static_cast<float> (i) * 4.2f;
            g.setColour (juce::Colours::black.withAlpha (0.38f));
            g.fillRect (cap.getX() + 2.0f, ry, cap.getWidth() - 4.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.fillRect (cap.getX() + 2.0f, ry + 1.0f, cap.getWidth() - 4.0f, 0.8f);
        }

        g.setColour (juce::Colour (0xfff3f6fa));
        g.fillRect (cap.getX() + 2.0f, capCentreY - 0.6f, cap.getWidth() - 4.0f, 1.3f);

        g.setColour (juce::Colour (0xff1a1d24));
        g.drawRoundedRectangle (cap.reduced (0.5f), 3.0f, 1.0f);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = true;
        updateFromY (e.position.y);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging)
            updateFromY (e.position.y);
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { setValue (defaultVal); }

private:
    void updateFromY (float y)
    {
        const float capH = 22.0f;
        const float travelTop = capH * 0.5f + 2.0f;
        const float travelBottom = static_cast<float> (getHeight()) - capH * 0.5f - 2.0f;
        const float travel = std::max (1.0f, travelBottom - travelTop);
        setValue (1.0f - (y - travelTop) / travel);
    }

    float value = 0.72f;
    float defaultVal = 0.72f;
    bool hovered = false;
    bool dragging = false;
};

class TactileSwitch final : public juce::Component
{
public:
    explicit TactileSwitch (bool initial = true) : state (initial) {}
    bool getState() const noexcept { return state; }
    void setState (bool s, juce::NotificationType notify = juce::sendNotificationSync)
    {
        if (state == s)
            return;
        state = s;
        repaint();
        if (notify != juce::dontSendNotification && onToggle)
            onToggle (state);
    }
    std::function<void (bool)> onToggle;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float rad = r.getHeight() * 0.5f;
        g.setColour (state ? Palette::emerald.withAlpha (hovered ? 0.95f : 0.85f)
                           : Palette::recessedWell);
        g.fillRoundedRectangle (r, rad);
        g.setColour (state ? Palette::emerald.brighter (0.25f) : Palette::borderSubtle);
        g.drawRoundedRectangle (r, rad, 1.0f);

        const float thumbD = r.getHeight() - 4.0f;
        const float thumbX = state ? (r.getRight() - thumbD - 2.0f) : (r.getX() + 2.0f);
        const juce::Rectangle<float> thumb (thumbX, r.getY() + 2.0f, thumbD, thumbD);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (thumb.translated (0.0f, 0.8f));
        g.setColour (juce::Colour (0xfff1f5f9));
        g.fillEllipse (thumb);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked())
            setState (! state);
    }

private:
    bool state = true;
    bool hovered = false;
};

class PillButton final : public juce::Component
{
public:
    PillButton (juce::String text, bool toggle = true,
                juce::Colour activeColor = Palette::arcIceMid)
        : caption (std::move (text)), isToggle (toggle), activeAccent (activeColor)
    {
        setRepaintsOnMouseActivity (true);
    }

    void setCaption (juce::String text) { caption = std::move (text); repaint(); }
    void setActive (bool a) { active = a; repaint(); }
    bool isActive() const noexcept { return active; }

    std::function<void (bool)> onClick;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool lit = isToggle ? active : down;
        juce::ColourGradient grad (
            lit ? activeAccent.withAlpha (0.22f)
                : juce::Colour (hovered ? 0xff292d38 : 0xff21252f),
            r.getX(), r.getY(),
            lit ? activeAccent.withAlpha (0.12f) : juce::Colour (0xff161920),
            r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, 4.5f);
        g.setColour (lit ? activeAccent.withAlpha (0.82f)
                         : (hovered ? Palette::borderBright : Palette::borderSubtle));
        g.drawRoundedRectangle (r, 4.5f, 1.0f);

        g.setColour (lit ? juce::Colours::white : (hovered ? Palette::textPrimary : Palette::textSecondary));
        g.setFont (Fonts::strong (10.5f));
        g.drawText (caption, r, juce::Justification::centred, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; down = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false;
        if (e.mouseWasClicked())
        {
            if (isToggle)
                active = ! active;
            if (onClick)
                onClick (active);
        }
        repaint();
    }

private:
    juce::String caption;
    bool isToggle = true;
    bool active = false;
    bool hovered = false;
    bool down = false;
    juce::Colour activeAccent;
};

struct PluginState
{
    int activePlugin = 0; // 0 = Harmonic, 1 = Comp, 2 = EQ
    bool harmonicBypassed = false;
    bool threeBand = true;
    bool clipZeroDb = true;
    bool abIsB = false;
    int harmonicPreset = 0;

    // Harmonic params (0..1)
    float harmIn = 0.65f;     // +3.5 dB
    float harmEffect = 0.48f; // 48%
    float harmCurve = 0.60f;  // +12
    float harmOut = 0.46f;    // -1.0 dB

    // Snapshot B for A/B testing
    float harmInB = 0.80f;
    float harmEffectB = 0.72f;
    float harmCurveB = 0.32f;
    float harmOutB = 0.38f;

    // Comp params
    float compThresh = 0.56f;
    float compRatio = 0.35f;
    float compAttack = 0.30f;
    float compRelease = 0.45f;
    bool compBypassed = false;

    // EQ params
    std::array<float, 4> bandFreq { 0.14f, 0.36f, 0.62f, 0.84f };
    std::array<float, 4> bandGain { 0.58f, 0.38f, 0.68f, 0.54f };
    std::array<float, 4> bandQ    { 0.42f, 0.55f, 0.48f, 0.38f };
    int selectedEqBand = 2;
    float eqOut = 0.50f;
    bool eqBypassed = false;

    // Animated telemetry
    float outLeft = 0.74f;
    float outRight = 0.71f;
    float gainReduction = 0.54f;
};

class InteractivePluginDisplay final : public juce::Component
{
public:
    explicit InteractivePluginDisplay (PluginState& s) : state (s)
    {
        addAndMakeVisible (pillThreeBand);
        addAndMakeVisible (pillClipZero);
        pillThreeBand.setActive (state.threeBand);
        pillClipZero.setActive (state.clipZeroDb);
        pillThreeBand.onClick = [this] (bool on)
        {
            state.threeBand = on;
            if (onParamEdited)
                onParamEdited();
            repaint();
        };
        pillClipZero.onClick = [this] (bool on)
        {
            state.clipZeroDb = on;
            if (onParamEdited)
                onParamEdited();
            repaint();
        };
    }

    std::function<void()> onParamEdited;

    void syncFromState()
    {
        const bool isHarmonic = state.activePlugin == 0;
        pillThreeBand.setVisible (isHarmonic);
        pillClipZero.setVisible (isHarmonic);
        pillThreeBand.setActive (state.threeBand);
        pillClipZero.setActive (state.clipZeroDb);
        repaint();
    }

    void resized() override
    {
        const int y = 12;
        pillThreeBand.setBounds (14, y, 56, 20);
        pillClipZero.setBounds (76, y, 62, 20);
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        drawRecessedWell (g, bounds, 7.0f, false);

        const auto inner = bounds.reduced (2.0f);
        juce::Path clip;
        clip.addRoundedRectangle (inner, 6.0f);
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (clip);

        juce::ColourGradient bg (Palette::displayBgTop, inner.getX(), inner.getY(),
                                 Palette::displayBgBottom, inner.getX(), inner.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRect (inner);

        // Precision grid
        const int vLines = 16;
        const int hLines = 8;
        for (int i = 1; i < vLines; ++i)
        {
            const float x = inner.getX() + inner.getWidth() * static_cast<float> (i) / static_cast<float> (vLines);
            g.setColour (juce::Colours::white.withAlpha (i % 4 == 0 ? 0.08f : 0.032f));
            g.drawVerticalLine (juce::roundToInt (x), inner.getY(), inner.getBottom());
        }
        for (int i = 1; i < hLines; ++i)
        {
            const float y = inner.getY() + inner.getHeight() * static_cast<float> (i) / static_cast<float> (hLines);
            g.setColour (juce::Colours::white.withAlpha (i == hLines / 2 ? 0.10f : 0.032f));
            g.drawHorizontalLine (juce::roundToInt (y), inner.getX(), inner.getRight());
        }

        const auto plot = inner.reduced (18.0f, 16.0f);
        if (state.activePlugin == 0)
            paintHarmonicCurve (g, plot);
        else if (state.activePlugin == 1)
            paintCompCurve (g, plot);
        else
            paintEqCurve (g, plot);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto plot = getLocalBounds().toFloat().reduced (20.0f, 18.0f);
        draggedNode = -1;
        if (state.activePlugin == 0)
        {
            const auto nodes = harmonicNodes (plot);
            for (int i = 0; i < 3; ++i)
                if (e.position.getDistanceFrom (nodes[static_cast<std::size_t> (i)]) < 15.0f)
                    draggedNode = i;
        }
        else if (state.activePlugin == 1)
        {
            const auto pt = compKneePoint (plot);
            if (e.position.getDistanceFrom (pt) < 18.0f)
                draggedNode = 0;
        }
        else
        {
            for (int i = 0; i < 4; ++i)
            {
                const float nx = plot.getX() + state.bandFreq[static_cast<std::size_t> (i)] * plot.getWidth();
                const float ny = plot.getBottom() - state.bandGain[static_cast<std::size_t> (i)] * plot.getHeight();
                if (e.position.getDistanceFrom ({ nx, ny }) < 15.0f)
                {
                    draggedNode = i;
                    state.selectedEqBand = i;
                    if (onParamEdited)
                        onParamEdited();
                    repaint();
                    break;
                }
            }
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (draggedNode < 0)
            return;
        const auto plot = getLocalBounds().toFloat().reduced (20.0f, 18.0f);
        const float nx = std::clamp ((e.position.x - plot.getX()) / std::max (1.0f, plot.getWidth()), 0.0f, 1.0f);
        const float ny = std::clamp ((plot.getBottom() - e.position.y) / std::max (1.0f, plot.getHeight()), 0.0f, 1.0f);

        if (state.activePlugin == 0)
        {
            if (draggedNode == 0)
                state.harmIn = std::clamp (1.0f - ny * 1.15f + 0.12f, 0.0f, 1.0f);
            else if (draggedNode == 1)
            {
                state.harmCurve = nx;
                state.harmEffect = ny;
            }
            else if (draggedNode == 2)
                state.harmOut = ny;
        }
        else if (state.activePlugin == 1)
        {
            state.compThresh = std::clamp (nx, 0.12f, 0.88f);
            state.compRatio = std::clamp (1.0f - ny, 0.0f, 1.0f);
        }
        else
        {
            state.bandFreq[static_cast<std::size_t> (draggedNode)] = nx;
            state.bandGain[static_cast<std::size_t> (draggedNode)] = ny;
        }

        if (onParamEdited)
            onParamEdited();
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { draggedNode = -1; }

private:
    std::array<juce::Point<float>, 3> harmonicNodes (juce::Rectangle<float> plot) const
    {
        const float drive = 0.7f + state.harmIn * 2.5f + state.harmEffect * 1.8f;
        const float bias = (state.harmCurve - 0.5f) * 1.3f;
        const float outScale = 0.55f + state.harmOut * 0.45f;
        const auto eval = [&] (float t)
        {
            const float x = t * 2.0f - 1.0f;
            float y = std::tanh (x * drive + bias) * outScale;
            if (state.clipZeroDb)
                y = std::clamp (y, -0.88f, 0.88f);
            const float py = plot.getCentreY() - y * (plot.getHeight() * 0.44f);
            return juce::Point<float> (plot.getX() + t * plot.getWidth(), py);
        };
        return { eval (0.36f), eval (0.52f), eval (0.68f) };
    }

    juce::Point<float> compKneePoint (juce::Rectangle<float> plot) const
    {
        return {
            plot.getX() + state.compThresh * plot.getWidth(),
            plot.getBottom() - state.compThresh * plot.getHeight()
        };
    }

    void paintHarmonicCurve (juce::Graphics& g, juce::Rectangle<float> plot)
    {
        // Unity diagonal reference
        g.setColour (Palette::textMuted.withAlpha (0.28f));
        g.drawLine (plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.0f);

        const float drive = 0.7f + state.harmIn * 2.5f + state.harmEffect * 1.8f;
        const float bias = (state.harmCurve - 0.5f) * 1.3f;
        const float outScale = 0.55f + state.harmOut * 0.45f;

        juce::Path curve, fill;
        constexpr int steps = 120;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (steps);
            const float x = t * 2.0f - 1.0f;
            float y = std::tanh (x * drive + bias) * outScale;
            if (state.clipZeroDb)
                y = std::clamp (y, -0.88f, 0.88f);
            const float px = plot.getX() + t * plot.getWidth();
            const float py = plot.getCentreY() - y * (plot.getHeight() * 0.44f);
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

        const float opacity = state.harmonicBypassed ? 0.35f : 1.0f;
        juce::ColourGradient areaFill (
            Palette::signalCyan.withAlpha (0.22f * opacity), plot.getCentreX(), plot.getY(),
            juce::Colours::transparentBlack, plot.getCentreX(), plot.getBottom(), false);
        g.setGradientFill (areaFill);
        g.fillPath (fill);

        g.setColour (Palette::signalCyan.withAlpha (0.25f * opacity));
        g.strokePath (curve, juce::PathStrokeType (5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (Palette::signalCyanSoft.withAlpha (0.95f * opacity));
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // 3 interactive crosshair nodes + tangent guide lines
        const auto nodes = harmonicNodes (plot);
        g.setColour (juce::Colours::white.withAlpha (0.35f * opacity));
        g.drawLine (nodes[0].x, nodes[0].y, nodes[1].x, nodes[1].y, 1.0f);
        g.drawLine (nodes[1].x, nodes[1].y, nodes[2].x, nodes[2].y, 1.0f);

        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            const auto& p = nodes[i];
            const bool activeNode = draggedNode == static_cast<int> (i);
            g.setColour (Palette::signalCyan.withAlpha (0.25f * opacity));
            g.fillEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f);
            g.setColour (juce::Colour (0xff0e1319));
            g.fillEllipse (p.x - 5.5f, p.y - 5.5f, 11.0f, 11.0f);
            g.setColour ((activeNode ? juce::Colours::white : Palette::textPrimary).withAlpha (opacity));
            g.drawEllipse (p.x - 5.5f, p.y - 5.5f, 11.0f, 11.0f, 1.3f);
            g.drawHorizontalLine (juce::roundToInt (p.y), p.x - 3.5f, p.x + 3.5f);
            g.drawVerticalLine (juce::roundToInt (p.x), p.y - 3.5f, p.y + 3.5f);
        }
    }

    void paintCompCurve (juce::Graphics& g, juce::Rectangle<float> plot)
    {
        g.setColour (Palette::textMuted.withAlpha (0.28f));
        g.drawLine (plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.0f);

        const float thresh = std::clamp (state.compThresh, 0.12f, 0.88f);
        const float slope = 1.0f / (1.0f + state.compRatio * 8.0f);
        const float opacity = state.compBypassed ? 0.35f : 1.0f;

        juce::Path curve, fill;
        constexpr int steps = 96;
        for (int i = 0; i <= steps; ++i)
        {
            const float x = static_cast<float> (i) / static_cast<float> (steps);
            const float excess = x - thresh;
            float y = x;
            constexpr float knee = 0.08f;
            if (excess > knee)
                y = thresh + excess * slope;
            else if (excess > -knee)
            {
                const float k = (excess + knee) / (2.0f * knee);
                y = x - (1.0f - slope) * k * k * knee * 0.5f;
            }
            const float px = plot.getX() + x * plot.getWidth();
            const float py = plot.getBottom() - std::clamp (y, 0.0f, 1.0f) * plot.getHeight();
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

        g.setColour (Palette::signalCyan.withAlpha (0.16f * opacity));
        g.fillPath (fill);
        g.setColour (Palette::signalCyanSoft.withAlpha (0.95f * opacity));
        g.strokePath (curve, juce::PathStrokeType (2.0f));

        const auto kp = compKneePoint (plot);
        g.setColour (Palette::signalCyan.withAlpha (0.28f * opacity));
        g.fillEllipse (kp.x - 9.0f, kp.y - 9.0f, 18.0f, 18.0f);
        g.setColour (juce::Colours::white.withAlpha (opacity));
        g.drawEllipse (kp.x - 5.0f, kp.y - 5.0f, 10.0f, 10.0f, 1.4f);
    }

    void paintEqCurve (juce::Graphics& g, juce::Rectangle<float> plot)
    {
        const float opacity = state.eqBypassed ? 0.35f : 1.0f;
        juce::Path curve, fill;
        constexpr int steps = 120;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (steps);
            float sum = 0.0f;
            for (std::size_t b = 0; b < 4; ++b)
            {
                const float gain = (state.bandGain[b] - 0.5f) * 2.0f;
                const float width = 0.06f + (1.0f - state.bandQ[b]) * 0.14f;
                const float d = (t - state.bandFreq[b]) / width;
                sum += gain * std::exp (-d * d);
            }
            const float px = plot.getX() + t * plot.getWidth();
            const float py = plot.getCentreY() - std::clamp (sum, -0.95f, 0.95f) * (plot.getHeight() * 0.45f);
            if (i == 0)
            {
                curve.startNewSubPath (px, py);
                fill.startNewSubPath (px, plot.getCentreY());
                fill.lineTo (px, py);
            }
            else
            {
                curve.lineTo (px, py);
                fill.lineTo (px, py);
            }
        }
        fill.lineTo (plot.getRight(), plot.getCentreY());
        fill.closeSubPath();

        g.setColour (Palette::signalCyan.withAlpha (0.16f * opacity));
        g.fillPath (fill);
        g.setColour (Palette::signalCyanSoft.withAlpha (0.95f * opacity));
        g.strokePath (curve, juce::PathStrokeType (2.0f));

        static const std::array<juce::Colour, 4> bandCols {
            juce::Colour (0xff5ca8ff), juce::Colour (0xff52dd83),
            juce::Colour (0xfff0c858), juce::Colour (0xfff4515e)
        };
        for (int i = 0; i < 4; ++i)
        {
            const float nx = plot.getX() + state.bandFreq[static_cast<std::size_t> (i)] * plot.getWidth();
            const float ny = plot.getBottom() - state.bandGain[static_cast<std::size_t> (i)] * plot.getHeight();
            const bool sel = state.selectedEqBand == i;
            g.setColour (bandCols[static_cast<std::size_t> (i)].withAlpha ((sel ? 0.32f : 0.16f) * opacity));
            g.fillEllipse (nx - 9.0f, ny - 9.0f, 18.0f, 18.0f);
            g.setColour (bandCols[static_cast<std::size_t> (i)].withAlpha (opacity));
            g.fillEllipse (nx - 4.5f, ny - 4.5f, 9.0f, 9.0f);
            if (sel)
            {
                g.setColour (juce::Colours::white.withAlpha (opacity));
                g.drawEllipse (nx - 6.0f, ny - 6.0f, 12.0f, 12.0f, 1.2f);
            }
        }
    }

    PluginState& state;
    PillButton pillThreeBand { "3-Band", true, Palette::signalCyan };
    PillButton pillClipZero  { "Clip 0dB", true, Palette::signalCyan };
    int draggedNode = -1;
};

class SideMeterRail final : public juce::Component
{
public:
    explicit SideMeterRail (PluginState& s) : state (s) {}

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        drawRecessedWell (g, area, 6.0f, false);
        area = area.reduced (5.0f, 6.0f);

        auto bottomCaptions = area.removeFromBottom (13.0f);
        auto topClip = area.removeFromTop (10.0f);
        area.removeFromTop (4.0f);
        area.removeFromBottom (3.0f);

        const float outW = 11.0f;
        const float grW = 11.0f;
        const float scaleW = 18.0f;

        auto leftOut = area.removeFromLeft (outW);
        area.removeFromLeft (2.0f);
        auto rightOut = area.removeFromLeft (outW);
        auto scaleArea = area.removeFromLeft (scaleW);
        auto grBar = area.removeFromLeft (grW);

        // Clip LED cap above OUT
        const bool clipped = state.harmIn > 0.92f && state.harmOut > 0.85f;
        g.setColour (clipped ? Palette::meterRed : juce::Colour (0xff232731));
        g.fillRoundedRectangle (topClip.withX (leftOut.getX()).withWidth (outW * 2.0f + 2.0f).withHeight (5.0f), 1.5f);

        drawSegmentedMeter (g, leftOut, state.outLeft, false, clipped);
        drawSegmentedMeter (g, rightOut, state.outRight, false, clipped);
        drawSegmentedMeter (g, grBar, state.gainReduction, true, false);

        g.setColour (Palette::textMuted);
        g.setFont (Fonts::mono (8.0f));
        static constexpr std::array<const char*, 6> ticks { "0", "-6", "-12", "-24", "-36", "-48" };
        for (std::size_t i = 0; i < ticks.size(); ++i)
        {
            const float ty = scaleArea.getY()
                + (static_cast<float> (i) / static_cast<float> (ticks.size() - 1)) * (scaleArea.getHeight() - 9.0f);
            g.drawText (ticks[i],
                        juce::Rectangle<float> (scaleArea.getX(), ty, scaleArea.getWidth(), 9.0f),
                        juce::Justification::centred, false);
        }

        g.setColour (Palette::textSecondary);
        g.setFont (Fonts::strong (9.0f));
        g.drawText ("OUT", juce::Rectangle<float> (leftOut.getX() - 2.0f, bottomCaptions.getY(),
                                                   outW * 2.0f + 6.0f, bottomCaptions.getHeight()),
                    juce::Justification::centred, false);
        g.drawText (state.activePlugin == 0 ? "FX" : "GR",
                    juce::Rectangle<float> (grBar.getX() - 3.0f, bottomCaptions.getY(),
                                            grW + 6.0f, bottomCaptions.getHeight()),
                    juce::Justification::centred, false);
    }

private:
    PluginState& state;
};

class RefactoredPluginWindow final : public juce::Component
{
public:
    explicit RefactoredPluginWindow (PluginState& s)
        : state (s),
          display (s),
          meterRail (s),
          k1 ("Input", s.harmIn, true, [] (float v) { return formatDb ((v - 0.5f) * 24.0f); }),
          k2 ("Effect", s.harmEffect, false, [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }),
          k3 ("Curve", s.harmCurve, true, [] (float v)
          {
              const int c = juce::roundToInt ((v - 0.5f) * 120.0f);
              return (c > 0 ? "+" : "") + juce::String (c);
          }),
          k4 ("Output", s.harmOut, true, [] (float v) { return formatDb ((v - 0.5f) * 24.0f); })
    {
        addAndMakeVisible (powerSwitch);
        addAndMakeVisible (prevPreset);
        addAndMakeVisible (presetPill);
        addAndMakeVisible (nextPreset);
        addAndMakeVisible (resetBtn);
        addAndMakeVisible (abBtn);
        addAndMakeVisible (display);
        addAndMakeVisible (meterRail);
        addAndMakeVisible (k1);
        addAndMakeVisible (k2);
        addAndMakeVisible (k3);
        addAndMakeVisible (k4);

        powerSwitch.onToggle = [this] (bool on)
        {
            if (state.activePlugin == 0) state.harmonicBypassed = ! on;
            else if (state.activePlugin == 1) state.compBypassed = ! on;
            else state.eqBypassed = ! on;
            notifyChanged();
        };

        prevPreset.onClick = [this] (bool) { cyclePreset (-1); };
        nextPreset.onClick = [this] (bool) { cyclePreset (1); };
        presetPill.onClick = [this] (bool) { cyclePreset (1); };
        resetBtn.onClick = [this] (bool)
        {
            state.harmIn = 0.50f;
            state.harmEffect = 0.25f;
            state.harmCurve = 0.50f;
            state.harmOut = 0.50f;
            syncFromState();
            notifyChanged();
        };
        abBtn.onClick = [this] (bool on)
        {
            std::swap (state.harmIn, state.harmInB);
            std::swap (state.harmEffect, state.harmEffectB);
            std::swap (state.harmCurve, state.harmCurveB);
            std::swap (state.harmOut, state.harmOutB);
            state.abIsB = on;
            abBtn.setCaption (on ? "B" : "A/B");
            syncFromState();
            notifyChanged();
        };

        display.onParamEdited = [this] { syncFromState(); notifyChanged(); };

        k1.onChange = [this] (float v)
        {
            if (state.activePlugin == 0) state.harmIn = v;
            else if (state.activePlugin == 1) state.compThresh = v;
            else state.bandFreq[static_cast<std::size_t> (state.selectedEqBand)] = v;
            display.repaint();
            notifyChanged();
        };
        k2.onChange = [this] (float v)
        {
            if (state.activePlugin == 0) state.harmEffect = v;
            else if (state.activePlugin == 1) state.compRatio = v;
            else state.bandGain[static_cast<std::size_t> (state.selectedEqBand)] = v;
            display.repaint();
            notifyChanged();
        };
        k3.onChange = [this] (float v)
        {
            if (state.activePlugin == 0) state.harmCurve = v;
            else if (state.activePlugin == 1) state.compAttack = v;
            else state.bandQ[static_cast<std::size_t> (state.selectedEqBand)] = v;
            display.repaint();
            notifyChanged();
        };
        k4.onChange = [this] (float v)
        {
            if (state.activePlugin == 0) state.harmOut = v;
            else if (state.activePlugin == 1) state.compRelease = v;
            else state.eqOut = v;
            display.repaint();
            notifyChanged();
        };

        syncFromState();
    }

    std::function<void()> onStateChanged;

    void syncFromState()
    {
        display.syncFromState();
        if (state.activePlugin == 0)
        {
            powerSwitch.setState (! state.harmonicBypassed, juce::dontSendNotification);
            k1.setValue (state.harmIn, juce::dontSendNotification);
            k2.setValue (state.harmEffect, juce::dontSendNotification);
            k3.setValue (state.harmCurve, juce::dontSendNotification);
            k4.setValue (state.harmOut, juce::dontSendNotification);
        }
        else if (state.activePlugin == 1)
        {
            powerSwitch.setState (! state.compBypassed, juce::dontSendNotification);
            k1.setValue (state.compThresh, juce::dontSendNotification);
            k2.setValue (state.compRatio, juce::dontSendNotification);
            k3.setValue (state.compAttack, juce::dontSendNotification);
            k4.setValue (state.compRelease, juce::dontSendNotification);
        }
        else
        {
            powerSwitch.setState (! state.eqBypassed, juce::dontSendNotification);
            const auto b = static_cast<std::size_t> (state.selectedEqBand);
            k1.setValue (state.bandFreq[b], juce::dontSendNotification);
            k2.setValue (state.bandGain[b], juce::dontSendNotification);
            k3.setValue (state.bandQ[b], juce::dontSendNotification);
            k4.setValue (state.eqOut, juce::dontSendNotification);
        }
        repaint();
    }

    void tickMeters() { meterRail.repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        drawAnodizedCard (g, bounds, 10.0f, false);

        const auto header = bounds.reduced (16.0f, 12.0f).withHeight (34.0f);
        g.setColour (Palette::borderSubtle.withAlpha (0.7f));
        g.drawHorizontalLine (juce::roundToInt (header.getBottom() + 6.0f),
                              bounds.getX() + 14.0f, bounds.getRight() - 14.0f);

        const juce::String title = state.activePlugin == 0 ? "Harmonic Master"
                                 : state.activePlugin == 1 ? "Comp Master" : "EQ Master";
        const juce::String sub = state.activePlugin == 0 ? "CURVE / BAND SPLIT"
                               : state.activePlugin == 1 ? "OPTICAL / SOFT KNEE"
                                                         : ("BAND " + juce::String (state.selectedEqBand + 1) + " / 8-BAND LINEAR");

        const float textX = header.getX() + 52.0f;
        g.setColour (Palette::textPrimary);
        g.setFont (Fonts::heading (15.5f));
        g.drawText (title, juce::Rectangle<float> (textX, header.getY(), 220.0f, 18.0f),
                    juce::Justification::centredLeft, true);

        g.setColour (Palette::textSecondary);
        g.setFont (Fonts::label (9.5f));
        g.drawText (sub, juce::Rectangle<float> (textX, header.getY() + 18.0f, 220.0f, 13.0f),
                    juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16, 12);
        auto header = area.removeFromTop (34);
        powerSwitch.setBounds (header.getX(), header.getY() + 5, 42, 22);

        abBtn.setBounds (header.removeFromRight (44).withHeight (26).withY (header.getY() + 4));
        header.removeFromRight (6);
        resetBtn.setBounds (header.removeFromRight (52).withHeight (26).withY (header.getY() + 4));
        header.removeFromRight (8);

        nextPreset.setBounds (header.removeFromRight (24).withHeight (26).withY (header.getY() + 4));
        presetPill.setBounds (header.removeFromRight (148).withHeight (26).withY (header.getY() + 4));
        prevPreset.setBounds (header.removeFromRight (24).withHeight (26).withY (header.getY() + 4));

        area.removeFromTop (14);
        auto rightRail = area.removeFromRight (64);
        meterRail.setBounds (rightRail);
        area.removeFromRight (14);

        auto knobRow = area.removeFromBottom (104);
        area.removeFromBottom (12);
        display.setBounds (area);

        const int colW = knobRow.getWidth() / 4;
        k1.setBounds (knobRow.getX(), knobRow.getY(), colW, knobRow.getHeight());
        k2.setBounds (knobRow.getX() + colW, knobRow.getY(), colW, knobRow.getHeight());
        k3.setBounds (knobRow.getX() + colW * 2, knobRow.getY(), colW, knobRow.getHeight());
        k4.setBounds (knobRow.getX() + colW * 3, knobRow.getY(), colW, knobRow.getHeight());
    }

private:
    static juce::String formatDb (float db)
    {
        if (std::abs (db) < 0.05f) return "0.0 dB";
        return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
    }

    void cyclePreset (int dir)
    {
        static constexpr std::array<const char*, 4> names {
            "Preset: Warm Tape", "Preset: Tube Drive", "Preset: Bright Edge", "Preset: Master Glue"
        };
        state.harmonicPreset = (state.harmonicPreset + dir + 4) % 4;
        presetPill.setCaption (names[static_cast<std::size_t> (state.harmonicPreset)]);
        if (state.harmonicPreset == 0) { state.harmIn = 0.65f; state.harmEffect = 0.48f; state.harmCurve = 0.60f; state.harmOut = 0.46f; }
        if (state.harmonicPreset == 1) { state.harmIn = 0.78f; state.harmEffect = 0.68f; state.harmCurve = 0.72f; state.harmOut = 0.36f; }
        if (state.harmonicPreset == 2) { state.harmIn = 0.56f; state.harmEffect = 0.36f; state.harmCurve = 0.28f; state.harmOut = 0.48f; }
        if (state.harmonicPreset == 3) { state.harmIn = 0.54f; state.harmEffect = 0.24f; state.harmCurve = 0.54f; state.harmOut = 0.50f; }
        syncFromState();
        notifyChanged();
    }

    void notifyChanged()
    {
        if (onStateChanged)
            onStateChanged();
    }

    PluginState& state;
    TactileSwitch powerSwitch { true };
    PillButton prevPreset { "<", false };
    PillButton presetPill { "Preset: Warm Tape", false };
    PillButton nextPreset { ">", false };
    PillButton resetBtn   { "Reset", false };
    PillButton abBtn      { "A/B", true };
    InteractivePluginDisplay display;
    SideMeterRail meterRail;
    TactileKnob k1, k2, k3, k4;
};

class RackDeviceCard final : public juce::Component
{
public:
    RackDeviceCard (int pluginIndex, PluginState& s)
        : index (pluginIndex),
          state (s),
          k1 (index == 0 ? "In" : index == 1 ? "Thresh" : "Freq", 0.5f, index != 1, {}, false, false),
          k2 (index == 0 ? "Mix" : index == 1 ? "Ratio" : "Gain", 0.5f, index == 2, {}, false, false),
          k3 (index == 0 ? "Drive" : index == 1 ? "Attack" : "Q", 0.5f, index == 0, {}, false, false),
          k4 (index == 0 ? "Out" : index == 1 ? "Release" : "Out", 0.5f, index != 1, {}, false, false)
    {
        addAndMakeVisible (k1);
        addAndMakeVisible (k2);
        addAndMakeVisible (k3);
        addAndMakeVisible (k4);

        k1.onChange = [this] (float v)
        {
            if (index == 0) state.harmIn = v;
            else if (index == 1) state.compThresh = v;
            else state.bandFreq[static_cast<std::size_t> (state.selectedEqBand)] = v;
            if (onChanged) onChanged (index);
            repaint();
        };
        k2.onChange = [this] (float v)
        {
            if (index == 0) state.harmEffect = v;
            else if (index == 1) state.compRatio = v;
            else state.bandGain[static_cast<std::size_t> (state.selectedEqBand)] = v;
            if (onChanged) onChanged (index);
            repaint();
        };
        k3.onChange = [this] (float v)
        {
            if (index == 0) state.harmCurve = v;
            else if (index == 1) state.compAttack = v;
            else state.bandQ[static_cast<std::size_t> (state.selectedEqBand)] = v;
            if (onChanged) onChanged (index);
            repaint();
        };
        k4.onChange = [this] (float v)
        {
            if (index == 0) state.harmOut = v;
            else if (index == 1) state.compRelease = v;
            else state.eqOut = v;
            if (onChanged) onChanged (index);
            repaint();
        };
        syncFromState();
    }

    std::function<void (int)> onSelectPlugin;
    std::function<void (int)> onChanged;

    void syncFromState()
    {
        if (index == 0)
        {
            k1.setValue (state.harmIn, juce::dontSendNotification);
            k2.setValue (state.harmEffect, juce::dontSendNotification);
            k3.setValue (state.harmCurve, juce::dontSendNotification);
            k4.setValue (state.harmOut, juce::dontSendNotification);
        }
        else if (index == 1)
        {
            k1.setValue (state.compThresh, juce::dontSendNotification);
            k2.setValue (state.compRatio, juce::dontSendNotification);
            k3.setValue (state.compAttack, juce::dontSendNotification);
            k4.setValue (state.compRelease, juce::dontSendNotification);
        }
        else
        {
            const auto b = static_cast<std::size_t> (state.selectedEqBand);
            k1.setValue (state.bandFreq[b], juce::dontSendNotification);
            k2.setValue (state.bandGain[b], juce::dontSendNotification);
            k3.setValue (state.bandQ[b], juce::dontSendNotification);
            k4.setValue (state.eqOut, juce::dontSendNotification);
        }
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.position.y < 28.0f)
        {
            if (e.position.x < 28.0f)
            {
                if (index == 0) state.harmonicBypassed = ! state.harmonicBypassed;
                else if (index == 1) state.compBypassed = ! state.compBypassed;
                else state.eqBypassed = ! state.eqBypassed;
                if (onChanged) onChanged (index);
                repaint();
            }
            else if (onSelectPlugin)
            {
                onSelectPlugin (index);
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const bool selected = state.activePlugin == index;
        drawAnodizedCard (g, r, 7.0f, selected);

        const bool bypassed = index == 0 ? state.harmonicBypassed
                            : index == 1 ? state.compBypassed : state.eqBypassed;
        const juce::String name = index == 0 ? "Harmonic Master"
                                : index == 1 ? "Comp Master" : "EQ Master";

        // Header LED + title
        const juce::Rectangle<float> led (r.getX() + 10.0f, r.getY() + 10.0f, 8.0f, 8.0f);
        g.setColour (bypassed ? Palette::textMuted : Palette::emerald);
        g.fillEllipse (led);

        g.setColour (bypassed ? Palette::textSecondary : Palette::textPrimary);
        g.setFont (Fonts::strong (11.5f));
        g.drawText (name, juce::Rectangle<float> (r.getX() + 24.0f, r.getY() + 4.0f, r.getWidth() - 34.0f, 20.0f),
                    juce::Justification::centredLeft, true);

        g.setColour (Palette::borderSubtle.withAlpha (0.7f));
        g.drawHorizontalLine (juce::roundToInt (r.getY() + 26.0f), r.getX() + 8.0f, r.getRight() - 8.0f);

        // Mini display preview left
        if (! miniDisplay.isEmpty())
        {
            drawRecessedWell (g, miniDisplay, 5.0f, false);
            g.saveState();
            g.reduceClipRegion (miniDisplay.reduced (2.0f).toNearestInt());
            paintMiniCurve (g, miniDisplay.reduced (6.0f));
            g.restoreState();
        }

        // Right vertical meter
        if (! meterBox.isEmpty())
        {
            if (index == 1)
            {
                const float w = 6.0f;
                drawSegmentedMeter (g, { meterBox.getX() + 1.0f, meterBox.getY(), w, meterBox.getHeight() - 12.0f },
                                    state.gainReduction, true);
                drawSegmentedMeter (g, { meterBox.getX() + 12.0f, meterBox.getY(), w, meterBox.getHeight() - 12.0f },
                                    state.outLeft, false);
                drawSegmentedMeter (g, { meterBox.getX() + 20.0f, meterBox.getY(), w, meterBox.getHeight() - 12.0f },
                                    state.outRight, false);
                g.setColour (Palette::textMuted);
                g.setFont (Fonts::mono (7.5f));
                g.drawText ("GR", juce::Rectangle<float> (meterBox.getX() - 2.0f, meterBox.getBottom() - 10.0f, 14.0f, 10.0f),
                            juce::Justification::centred, false);
                g.drawText ("OUT", juce::Rectangle<float> (meterBox.getX() + 12.0f, meterBox.getBottom() - 10.0f, 24.0f, 10.0f),
                            juce::Justification::centred, false);
            }
            else
            {
                const float w = 6.5f;
                drawSegmentedMeter (g, { meterBox.getX() + 2.0f, meterBox.getY(), w, meterBox.getHeight() - 12.0f },
                                    state.outLeft, false);
                drawSegmentedMeter (g, { meterBox.getX() + 11.0f, meterBox.getY(), w, meterBox.getHeight() - 12.0f },
                                    state.outRight, false);
                g.setColour (Palette::textMuted);
                g.setFont (Fonts::mono (7.5f));
                g.drawText ("OUT", meterBox.withTop (meterBox.getBottom() - 10.0f), juce::Justification::centred, false);
            }
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 8).withTrimmedTop (24);
        const int meterW = index == 1 ? 36 : 22;
        meterBox = area.removeFromRight (meterW).toFloat();
        area.removeFromRight (6);

        const int dispW = std::clamp (area.getWidth() * 34 / 100, 74, 118);
        miniDisplay = area.removeFromLeft (dispW).toFloat();
        area.removeFromLeft (6);

        const int colW = area.getWidth() / 4;
        k1.setBounds (area.getX(), area.getY(), colW, area.getHeight());
        k2.setBounds (area.getX() + colW, area.getY(), colW, area.getHeight());
        k3.setBounds (area.getX() + colW * 2, area.getY(), colW, area.getHeight());
        k4.setBounds (area.getX() + colW * 3, area.getY(), colW, area.getHeight());
    }

private:
    void paintMiniCurve (juce::Graphics& g, juce::Rectangle<float> plot) const
    {
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (juce::roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());
        g.drawVerticalLine (juce::roundToInt (plot.getCentreX()), plot.getY(), plot.getBottom());

        juce::Path p, fill;
        constexpr int steps = 40;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (steps);
            float py = plot.getCentreY();
            if (index == 0)
            {
                const float drive = 0.8f + state.harmIn * 2.4f + state.harmEffect * 1.6f;
                const float bias = (state.harmCurve - 0.5f) * 1.2f;
                const float y = std::tanh ((t * 2.0f - 1.0f) * drive + bias);
                py = plot.getCentreY() - y * plot.getHeight() * 0.42f;
            }
            else if (index == 1)
            {
                const float thresh = std::clamp (state.compThresh, 0.12f, 0.88f);
                const float slope = 1.0f / (1.0f + state.compRatio * 8.0f);
                const float y = t > thresh ? (thresh + (t - thresh) * slope) : t;
                py = plot.getBottom() - y * plot.getHeight();
            }
            else
            {
                float sum = 0.0f;
                for (std::size_t b = 0; b < 4; ++b)
                {
                    const float gain = (state.bandGain[b] - 0.5f) * 2.0f;
                    const float width = 0.06f + (1.0f - state.bandQ[b]) * 0.14f;
                    const float d = (t - state.bandFreq[b]) / width;
                    sum += gain * std::exp (-d * d);
                }
                py = plot.getCentreY() - std::clamp (sum, -0.9f, 0.9f) * plot.getHeight() * 0.42f;
            }
            const float px = plot.getX() + t * plot.getWidth();
            if (i == 0)
            {
                p.startNewSubPath (px, py);
                fill.startNewSubPath (px, plot.getBottom());
                fill.lineTo (px, py);
            }
            else
            {
                p.lineTo (px, py);
                fill.lineTo (px, py);
            }
        }
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.closeSubPath();
        g.setColour (Palette::signalCyan.withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (Palette::signalCyanSoft);
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }

    int index;
    PluginState& state;
    juce::Rectangle<float> miniDisplay, meterBox;
    TactileKnob k1, k2, k3, k4;
};

class TactileIconButton final : public juce::Component
{
public:
    TactileIconButton (icons::IconId iconToUse, bool isToggleBtn = false,
                       juce::Colour activeAccentCol = Palette::arcIceMid)
        : icon (iconToUse), isToggle (isToggleBtn), activeAccent (activeAccentCol)
    {
        setRepaintsOnMouseActivity (true);
    }

    void setIcon (icons::IconId newIcon) { icon = newIcon; repaint(); }
    void setActive (bool a) { active = a; repaint(); }
    bool isActive() const noexcept { return active; }

    std::function<void (bool)> onClick;

    void paint (juce::Graphics& g) override
    {
        const auto plate = getLocalBounds().toFloat().reduced (1.0f);
        const bool lit = isToggle ? active : down;

        auto base = lit ? juce::Colour (0xff262b36).interpolatedWith (activeAccent, 0.22f)
                        : juce::Colour (hovered ? 0xff282c36 : 0xff1e222a);
        juce::ColourGradient face (base.brighter (0.06f), plate.getX(), plate.getY(),
                                   base.darker (0.10f), plate.getX(), plate.getBottom(), false);
        g.setGradientFill (face);
        g.fillRoundedRectangle (plate, 5.0f);

        g.setColour (lit ? activeAccent.withAlpha (0.85f)
                         : (hovered ? Palette::borderBright : Palette::borderSubtle));
        g.drawRoundedRectangle (plate, 5.0f, 1.0f);

        g.setColour (juce::Colours::white.withAlpha (lit ? 0.14f : 0.06f));
        g.drawHorizontalLine (juce::roundToInt (plate.getY() + 1.0f),
                              plate.getX() + 3.0f, plate.getRight() - 3.0f);

        if (lit && isToggle)
        {
            g.setColour (activeAccent);
            g.fillRoundedRectangle (plate.getCentreX() - 7.0f, plate.getBottom() - 3.0f, 14.0f, 2.0f, 1.0f);
        }

        const float iconSz = std::min (plate.getWidth(), plate.getHeight()) * 0.52f;
        const auto iconBounds = plate.withSizeKeepingCentre (iconSz, iconSz);
        const auto stroke = lit ? activeAccent.brighter (0.35f)
                                : (hovered ? Palette::textPrimary : Palette::textSecondary);
        icons::draw (g, icon, iconBounds, stroke, activeAccent, lit);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; down = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false;
        if (e.mouseWasClicked())
        {
            if (isToggle)
                active = ! active;
            if (onClick)
                onClick (active);
        }
        repaint();
    }

private:
    icons::IconId icon;
    bool isToggle = false;
    bool active = false;
    bool hovered = false;
    bool down = false;
    juce::Colour activeAccent;
};

class HorizontalSendFader final : public juce::Component
{
public:
    HorizontalSendFader (juce::String nameText, float initial = 0.3f)
        : label (std::move (nameText)), value (initial), defaultVal (initial)
    {
        setRepaintsOnMouseActivity (true);
    }

    void setValue (float v, juce::NotificationType notify = juce::sendNotificationSync)
    {
        const float clamped = std::clamp (v, 0.0f, 1.0f);
        if (std::abs (clamped - value) < 1.0e-5f)
            return;
        value = clamped;
        repaint();
        if (notify != juce::dontSendNotification && onChange)
            onChange (value);
    }

    float getValue() const noexcept { return value; }
    std::function<void (float)> onChange;

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        const float labelW = 42.0f;
        const float valW = 34.0f;
        auto lblArea = area.removeFromLeft (labelW);
        auto valArea = area.removeFromRight (valW);
        auto trackArea = area.reduced (4.0f, 0.0f);

        g.setColour ((hovered || dragging) ? Palette::textPrimary : Palette::textSecondary);
        g.setFont (Fonts::label (8.5f));
        g.drawText (label, lblArea, juce::Justification::centredLeft, true);

        const float db = value <= 0.02f ? -60.0f : (value - 0.8f) * 30.0f;
        const juce::String dbStr = db <= -59.5f ? "-inf"
            : (std::abs (db) < 0.05f ? "0.0" : (db > 0.0f ? "+" : "") + juce::String (db, 1));
        g.setColour (dragging ? Palette::arcIceBright : Palette::textSecondary);
        g.setFont (Fonts::mono (8.5f));
        g.drawText (dbStr, valArea, juce::Justification::centredRight, false);

        const float cy = trackArea.getCentreY();
        const juce::Rectangle<float> slot (trackArea.getX(), cy - 2.5f, trackArea.getWidth(), 5.0f);
        g.setColour (Palette::recessedWell);
        g.fillRoundedRectangle (slot, 2.5f);
        g.setColour (Palette::borderSubtle.withAlpha (0.85f));
        g.drawRoundedRectangle (slot, 2.5f, 0.8f);

        const float fillW = value * slot.getWidth();
        if (fillW > 1.0f)
        {
            juce::ColourGradient fill (Palette::arcIceDeep, slot.getX(), cy,
                                       Palette::arcIceMid, slot.getX() + fillW, cy, false);
            g.setGradientFill (fill);
            g.fillRoundedRectangle (slot.withWidth (fillW), 2.5f);
        }

        const float capW = 9.0f;
        const float capH = 13.0f;
        const float capX = slot.getX() + value * (slot.getWidth() - capW);
        const juce::Rectangle<float> cap (capX, cy - capH * 0.5f, capW, capH);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (cap.translated (0.0f, 1.0f), 2.0f);
        juce::ColourGradient capGrad (juce::Colour (0xff8a92a0), cap.getX(), cap.getY(),
                                      juce::Colour (0xff494f5c), cap.getX(), cap.getBottom(), false);
        g.setGradientFill (capGrad);
        g.fillRoundedRectangle (cap, 2.0f);
        g.setColour (juce::Colour (0xfff1f5f9));
        g.fillRect (cap.getCentreX() - 0.6f, cap.getY() + 2.0f, 1.2f, cap.getHeight() - 4.0f);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { dragging = true; updateFromX (e.position.x); }
    void mouseDrag (const juce::MouseEvent& e) override { if (dragging) updateFromX (e.position.x); }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { setValue (defaultVal); }

private:
    void updateFromX (float x)
    {
        const float left = 46.0f;
        const float right = static_cast<float> (getWidth()) - 38.0f;
        setValue ((x - left) / std::max (1.0f, right - left));
    }

    juce::String label;
    float value = 0.3f;
    float defaultVal = 0.3f;
    bool hovered = false;
    bool dragging = false;
};

class ArrangementTrackHeader final : public juce::Component
{
public:
    ArrangementTrackHeader (juce::String indexTag, juce::String trackName,
                            juce::Colour accentColour, float initVol, float initPan,
                            float initSend, float meterBase)
        : indexText (std::move (indexTag)),
          nameText (std::move (trackName)),
          trackColour (accentColour),
          volKnob ("VOL", initVol, false, [] (float v)
          {
              const float db = v <= 0.01f ? -60.0f : (v - 0.72f) * 30.0f;
              return db <= -59.5f ? juce::String ("-inf")
                  : (std::abs (db) < 0.05f ? juce::String ("0.0 dB")
                     : juce::String (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB");
          }, true, false),
          panKnob ("PAN", initPan, true, [] (float v)
          {
              const int p = juce::roundToInt ((v - 0.5f) * 100.0f);
              if (std::abs (p) < 2) return juce::String ("C");
              return (p < 0 ? "L" : "R") + juce::String (std::abs (p));
          }, true, false),
          sendFader ("SEND A", initSend),
          baseLevel (meterBase)
    {
        addAndMakeVisible (muteBtn);
        addAndMakeVisible (soloBtn);
        addAndMakeVisible (armBtn);
        addAndMakeVisible (volKnob);
        addAndMakeVisible (panKnob);
        addAndMakeVisible (sendFader);
    }

    void tickMeter (float phase)
    {
        const float drive = volKnob.getValue() / 0.72f;
        dispL = muteBtn.isActive() ? 0.0f : std::clamp (baseLevel * drive * (0.85f + 0.15f * std::sin (phase)), 0.0f, 1.0f);
        dispR = muteBtn.isActive() ? 0.0f : std::clamp (baseLevel * drive * (0.85f + 0.15f * std::cos (phase * 1.1f)), 0.0f, 1.0f);
        repaint (meterBox.toNearestInt());
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        drawAnodizedCard (g, r.reduced (2.0f, 1.0f), 5.0f, false);
        g.setColour (trackColour);
        g.fillRoundedRectangle (r.getX() + 3.0f, r.getY() + 2.0f, 3.5f, r.getHeight() - 4.0f, 1.5f);

        // Top row: Track title
        g.setColour (Palette::textPrimary);
        g.setFont (Fonts::strong (10.5f));
        g.drawText (indexText + "  " + nameText,
                    juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 5.0f, r.getWidth() - 104.0f, 18.0f),
                    juce::Justification::centredLeft, true);

        g.setColour (Palette::borderSubtle.withAlpha (0.55f));
        g.drawHorizontalLine (juce::roundToInt (r.getY() + 25.0f), r.getX() + 10.0f, meterBox.getX() - 6.0f);

        // Right stereo meter bay
        drawRecessedWell (g, meterBox, 3.0f);
        const auto inner = meterBox.reduced (3.0f, 4.0f);
        const float barW = 4.5f;
        drawSegmentedMeter (g, { inner.getX(), inner.getY(), barW, inner.getHeight() - 10.0f }, dispL, false);
        drawSegmentedMeter (g, { inner.getX() + barW + 2.0f, inner.getY(), barW, inner.getHeight() - 10.0f }, dispR, false);
        g.setColour (Palette::textMuted);
        g.setFont (Fonts::mono (7.0f));
        g.drawText ("OUT", meterBox.withTop (meterBox.getBottom() - 12.0f).expanded (4.0f, 0.0f),
                    juce::Justification::centred, false);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6, 4);
        meterBox = area.removeFromRight (22).toFloat();
        area.removeFromRight (5);
        area.removeFromLeft (6);

        auto topRow = area.removeFromTop (20);
        armBtn.setBounds (topRow.removeFromRight (20).reduced (0, 1));
        topRow.removeFromRight (3);
        soloBtn.setBounds (topRow.removeFromRight (20).reduced (0, 1));
        topRow.removeFromRight (3);
        muteBtn.setBounds (topRow.removeFromRight (20).reduced (0, 1));

        area.removeFromTop (2);
        auto sendRow = area.removeFromBottom (17);
        sendFader.setBounds (sendRow);
        area.removeFromBottom (2);

        const int halfW = area.getWidth() / 2;
        volKnob.setBounds (area.getX(), area.getY(), halfW, area.getHeight());
        panKnob.setBounds (area.getX() + halfW, area.getY(), halfW, area.getHeight());
    }

private:
    juce::String indexText, nameText;
    juce::Colour trackColour;
    PillButton muteBtn { "M", true, Palette::muteAmber };
    PillButton soloBtn { "S", true, Palette::soloBlue };
    PillButton armBtn  { "R", true, Palette::meterRed };
    TactileKnob volKnob, panKnob;
    HorizontalSendFader sendFader;
    juce::Rectangle<float> meterBox;
    float baseLevel = 0.72f, dispL = 0.72f, dispR = 0.68f;
};

class MicroSwitch final : public juce::Component
{
public:
    MicroSwitch (juce::String text, bool isToggleBtn = true, bool initialActive = false)
        : caption (std::move (text)), isToggle (isToggleBtn), active (initialActive)
    {
        setRepaintsOnMouseActivity (true);
    }

    void setActive (bool a) { active = a; repaint(); }
    bool isActive() const noexcept { return active; }

    std::function<void (bool)> onClick;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool lit = isToggle ? active : down;

        if (lit)
        {
            juce::ColourGradient fill (juce::Colour (0xff263140), r.getX(), r.getY(),
                                       juce::Colour (0xff1d2532), r.getX(), r.getBottom(), false);
            g.setGradientFill (fill);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (Palette::arcIceDeep.withAlpha (0.85f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawHorizontalLine (juce::roundToInt (r.getY() + 1.0f),
                                  r.getX() + 3.0f, r.getRight() - 3.0f);
        }
        else
        {
            g.setColour (hovered ? juce::Colour (0xff1f232c) : juce::Colour (0xff15181f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (hovered ? Palette::borderBright : Palette::borderSubtle.withAlpha (0.9f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
        }

        g.setColour (lit ? Palette::textPrimary : (hovered ? Palette::textPrimary : Palette::textSecondary));
        g.setFont (Fonts::label (10.5f));
        g.drawText (caption, r.reduced (4.0f, 0.0f), juce::Justification::centred, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; down = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false;
        if (e.mouseWasClicked())
        {
            if (isToggle)
                active = ! active;
            if (onClick)
                onClick (active);
        }
        repaint();
    }

private:
    juce::String caption;
    bool isToggle = true;
    bool active = false;
    bool hovered = false;
    bool down = false;
};

class PianoRollConceptView final : public juce::Component
{
public:
    PianoRollConceptView()
    {
        for (auto* b : { &btnScale, &btnHighlight, &btnFold, &btnFoldScale,
                         &btnTriplets, &btnDraw, &btnSnap, &btnPreview })
        {
            b->setActive (b == &btnHighlight || b == &btnSnap || b == &btnPreview);
            addAndMakeVisible (*b);
        }
        addAndMakeVisible (btnGrooves);
    }

    void setPlayheadBeat (float beat) { playheadBeat = beat; repaint(); }

    void paint (juce::Graphics& g) override
    {
        // Left Inspector: 3 Tactile Anodized Cards (Scale, Clip Length, Grid & Input)
        const auto drawCardHeader = [&] (juce::Rectangle<int> card, const juce::String& title)
        {
            drawAnodizedCard (g, card.toFloat(), 6.0f, false);
            g.setColour (Palette::textSecondary);
            g.setFont (Fonts::strong (9.0f));
            g.drawText (title, card.getX() + 8, card.getY() + 4, card.getWidth() - 16, 13,
                        juce::Justification::centredLeft, false);
        };

        auto drawDropdownWell = [&] (juce::Rectangle<int> well, const juce::String& text, bool centeredText = false)
        {
            drawRecessedWell (g, well.toFloat(), 4.0f);
            g.setColour (Palette::textPrimary);
            g.setFont (Fonts::mono (10.5f));
            if (centeredText)
            {
                g.drawText (text, well.withTrimmedRight (14), juce::Justification::centred, false);
            }
            else
            {
                g.drawText (text, well.reduced (8, 0).withTrimmedRight (14), juce::Justification::centredLeft, false);
            }
            const auto chev = juce::Rectangle<float> (
                static_cast<float> (well.getRight() - 15),
                static_cast<float> (well.getCentreY()) - 4.0f, 8.0f, 8.0f);
            icons::draw (g, icons::IconId::ChevronDown, chev, Palette::textSecondary, Palette::arcIceMid, false);
        };

        drawCardHeader (scaleCard, "SCALE");
        drawDropdownWell (rootWell, "C", true);
        drawDropdownWell (modeWell, "Minor");

        drawCardHeader (lengthCard, "CLIP LENGTH");
        drawDropdownWell (lengthWell, "8 bars");

        drawCardHeader (gridCard, "GRID & INPUT");
        drawDropdownWell (gridWell, "1/16");

        // Main Piano Roll frame
        const auto rollF = rollArea.toFloat();
        drawRecessedWell (g, rollF, 6.0f, false);

        const int keyW = 46;
        const int rulerH = 22;
        const int velH = 44;
        const auto topLeftGutter = juce::Rectangle<float> (rollF.getX() + 1.0f, rollF.getY() + 1.0f,
                                                           static_cast<float> (keyW), static_cast<float> (rulerH));
        const auto rulerRect = juce::Rectangle<float> (topLeftGutter.getRight(), rollF.getY() + 1.0f,
                                                       rollF.getWidth() - keyW - 2.0f, static_cast<float> (rulerH));
        const auto keysRect = juce::Rectangle<float> (rollF.getX() + 1.0f, topLeftGutter.getBottom(),
                                                      static_cast<float> (keyW), rollF.getHeight() - rulerH - velH - 2.0f);
        const auto gridRect = juce::Rectangle<float> (rulerRect.getX(), keysRect.getY(),
                                                      rulerRect.getWidth(), keysRect.getHeight());
        const auto velGutter = juce::Rectangle<float> (rollF.getX() + 1.0f, keysRect.getBottom(),
                                                       static_cast<float> (keyW), static_cast<float> (velH));
        const auto velRect = juce::Rectangle<float> (gridRect.getX(), velGutter.getY(),
                                                     gridRect.getWidth(), static_cast<float> (velH));

        // Ruler
        g.setColour (Palette::bgPanel);
        g.fillRect (topLeftGutter);
        g.fillRect (rulerRect);
        g.setColour (Palette::borderSubtle);
        g.drawHorizontalLine (juce::roundToInt (rulerRect.getBottom()), rollF.getX(), rollF.getRight());
        g.drawVerticalLine (juce::roundToInt (keysRect.getRight()), rollF.getY(), rollF.getBottom());

        for (int bar = 1; bar <= 8; ++bar)
        {
            const float bx = rulerRect.getX() + static_cast<float> (bar - 1) * (rulerRect.getWidth() / 8.0f);
            g.setColour (Palette::borderSubtle.withAlpha (0.55f));
            g.drawVerticalLine (juce::roundToInt (bx), rulerRect.getY(), velRect.getBottom());
            g.setColour (Palette::textSecondary);
            g.setFont (Fonts::mono (9.0f));
            g.drawText (juce::String (bar), juce::Rectangle<float> (bx + 4.0f, rulerRect.getY(), 24.0f, rulerRect.getHeight()),
                        juce::Justification::centredLeft, false);
        }

        // Piano keys & note grid rows (14 visible pitches)
        constexpr int rows = 14;
        const float rowH = gridRect.getHeight() / static_cast<float> (rows);
        static constexpr std::array<bool, 12> isBlack { false, true, false, true, false, false, true, false, true, false, true, false };
        static constexpr std::array<bool, 12> inCMinor { true, false, true, true, false, true, false, true, true, false, true, false };

        for (int r = 0; r < rows; ++r)
        {
            const int pitch = 67 - r; // G3 down to F#2
            const int pc = ((pitch % 12) + 12) % 12;
            const bool black = isBlack[static_cast<std::size_t> (pc)];
            const bool scaleMember = btnHighlight.isActive() && inCMinor[static_cast<std::size_t> (pc)];
            const float ry = gridRect.getY() + static_cast<float> (r) * rowH;

            // Key
            const juce::Rectangle<float> keyBox (keysRect.getX(), ry, keysRect.getWidth() - 1.0f, rowH);
            g.setColour (black ? juce::Colour (0xff12141a) : juce::Colour (0xff272b35));
            g.fillRect (keyBox);
            if (black)
            {
                g.setColour (juce::Colour (0xff0b0d11));
                g.fillRect (keyBox.withWidth (keyBox.getWidth() * 0.62f).reduced (0.0f, 1.0f));
            }
            g.setColour (Palette::borderSubtle.withAlpha (0.45f));
            g.drawHorizontalLine (juce::roundToInt (ry + rowH), keysRect.getX(), gridRect.getRight());
            if (pc == 0)
            {
                g.setColour (Palette::textPrimary);
                g.setFont (Fonts::mono (8.5f));
                g.drawText ("C" + juce::String (pitch / 12 - 2), keyBox.reduced (3.0f, 0.0f),
                            juce::Justification::centredRight, false);
            }

            // Grid lane
            juce::Colour laneBg = black ? juce::Colour (0xff0b0d12) : juce::Colour (0xff10131a);
            if (scaleMember)
                laneBg = laneBg.interpolatedWith (juce::Colour (0xff2a354b), 0.28f);
            g.setColour (laneBg);
            g.fillRect (gridRect.getX(), ry, gridRect.getWidth(), rowH - 0.5f);
        }

        // Sub-beat vertical grid lines
        for (int s = 1; s < 32; ++s)
        {
            if (s % 4 == 0) continue;
            const float sx = gridRect.getX() + static_cast<float> (s) * (gridRect.getWidth() / 32.0f);
            g.setColour (Palette::borderSubtle.withAlpha (0.24f));
            g.drawVerticalLine (juce::roundToInt (sx), gridRect.getY(), gridRect.getBottom());
        }

        // Sample MIDI Notes (Anodized glass style) + Velocity lane
        struct DemoNote { int row; float startStep; float lenSteps; float vel; bool selected; };
        static constexpr std::array<DemoNote, 11> notes {{
            { 11, 0.0f, 3.0f, 0.85f, false }, { 9, 3.0f, 2.0f, 0.72f, false },
            { 7,  6.0f, 2.0f, 0.90f, true  }, { 4, 8.0f, 3.5f, 0.80f, false },
            { 7, 12.0f, 2.0f, 0.68f, false }, { 9, 14.0f, 2.0f, 0.74f, false },
            { 11, 16.0f, 3.0f, 0.88f, false }, { 6, 19.5f, 2.5f, 0.76f, false },
            { 4, 22.0f, 3.0f, 0.92f, true  }, { 2, 26.0f, 2.5f, 0.82f, false },
            { 4, 29.0f, 2.5f, 0.70f, false }
        }};

        g.setColour (Palette::bgPanel.darker (0.2f));
        g.fillRect (velGutter);
        g.setColour (Palette::recessedWell);
        g.fillRect (velRect);
        g.setColour (Palette::borderSubtle);
        g.drawHorizontalLine (juce::roundToInt (velRect.getY()), rollF.getX(), rollF.getRight());
        g.setColour (Palette::textMuted);
        g.setFont (Fonts::label (8.0f));
        g.drawText ("VEL", velGutter.reduced (4.0f, 2.0f), juce::Justification::topLeft, false);
        g.setFont (Fonts::mono (7.5f));
        g.drawText ("127", velGutter.reduced (4.0f, 2.0f), juce::Justification::topRight, false);
        g.drawText ("0", velGutter.reduced (4.0f, 2.0f), juce::Justification::bottomRight, false);

        const float stepW = gridRect.getWidth() / 32.0f;
        for (const auto& n : notes)
        {
            const juce::Rectangle<float> nr (
                gridRect.getX() + n.startStep * stepW + 1.0f,
                gridRect.getY() + static_cast<float> (n.row) * rowH + 1.0f,
                n.lenSteps * stepW - 2.0f,
                std::max (4.0f, rowH - 2.0f));

            const auto col = n.selected ? Palette::arcIceBright : Palette::clipTrackBlue;
            g.setColour (col.withAlpha (0.28f + n.vel * 0.35f));
            g.fillRoundedRectangle (nr, 2.5f);
            g.setColour (col.withAlpha (0.9f));
            g.fillRoundedRectangle (nr.withHeight (2.0f), 1.0f);
            g.drawRoundedRectangle (nr, 2.5f, n.selected ? 1.2f : 0.8f);

            // Velocity stem
            const float vx = nr.getX() + 3.0f;
            const float stemH = n.vel * (velRect.getHeight() - 8.0f);
            g.setColour (col.withAlpha (0.8f));
            g.drawLine (vx, velRect.getBottom() - 2.0f, vx, velRect.getBottom() - 2.0f - stemH, 2.0f);
            g.fillEllipse (vx - 2.5f, velRect.getBottom() - 4.5f - stemH, 5.0f, 5.0f);
        }

        // Playhead
        const float px = gridRect.getX() + std::fmod (playheadBeat / 16.0f, 1.0f) * gridRect.getWidth();
        g.setColour (Palette::textPrimary.withAlpha (0.85f));
        g.drawVerticalLine (juce::roundToInt (px), rulerRect.getY(), velRect.getBottom());
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto side = area.removeFromLeft (204);
        area.removeFromLeft (8);
        rollArea = area;

        scaleCard = side.removeFromTop (88);
        {
            auto inner = scaleCard.reduced (8, 5).withTrimmedTop (15);
            auto r1 = inner.removeFromTop (20);
            rootWell = r1.removeFromLeft (52);
            r1.removeFromLeft (5);
            modeWell = r1;
            inner.removeFromTop (4);
            auto r2 = inner.removeFromTop (20);
            const int half = (r2.getWidth() - 5) / 2;
            btnScale.setBounds (r2.removeFromLeft (half));
            r2.removeFromLeft (5);
            btnHighlight.setBounds (r2);
            inner.removeFromTop (4);
            auto r3 = inner.removeFromTop (20);
            btnFold.setBounds (r3.removeFromLeft (half));
            r3.removeFromLeft (5);
            btnFoldScale.setBounds (r3);
        }

        side.removeFromTop (6);
        lengthCard = side.removeFromTop (44);
        {
            auto inner = lengthCard.reduced (8, 5).withTrimmedTop (15);
            lengthWell = inner.removeFromTop (20);
        }

        side.removeFromTop (6);
        gridCard = side;
        {
            auto inner = gridCard.reduced (8, 5).withTrimmedTop (15);
            auto r1 = inner.removeFromTop (20);
            const int half = (r1.getWidth() - 5) / 2;
            gridWell = r1.removeFromLeft (half);
            r1.removeFromLeft (5);
            btnTriplets.setBounds (r1);
            inner.removeFromTop (4);
            auto r2 = inner.removeFromTop (20);
            btnDraw.setBounds (r2.removeFromLeft (half));
            r2.removeFromLeft (5);
            btnSnap.setBounds (r2);
            inner.removeFromTop (4);
            auto r3 = inner.removeFromTop (20);
            btnPreview.setBounds (r3.removeFromLeft (half));
            r3.removeFromLeft (5);
            btnGrooves.setBounds (r3);
        }
    }

private:
    float playheadBeat = 3.2f;
    juce::Rectangle<int> scaleCard, lengthCard, gridCard, rollArea;
    juce::Rectangle<int> rootWell, modeWell, lengthWell, gridWell;
    MicroSwitch btnScale     { "Scale", true, false };
    MicroSwitch btnHighlight { "Highlight", true, true };
    MicroSwitch btnFold      { "Fold", true, false };
    MicroSwitch btnFoldScale { "Scale Fold", true, false };
    MicroSwitch btnTriplets  { "Triplets", true, false };
    MicroSwitch btnDraw      { "Draw", true, false };
    MicroSwitch btnSnap      { "Snap", true, true };
    MicroSwitch btnPreview   { "Preview", true, true };
    MicroSwitch btnGrooves   { "Grooves...", false, false };
};

class MixerChannelCard final : public juce::Component
{
public:
    MixerChannelCard (juce::String leftMeta, juce::String nameText, juce::String rightMeta,
                      bool isMasterStrip, float initialVol, float initialPan,
                      float initL, float initR)
        : metaLeft (std::move (leftMeta)),
          channelName (std::move (nameText)),
          metaRight (std::move (rightMeta)),
          master (isMasterStrip),
          volKnob ("VOL", initialVol, false, [] (float v)
          {
              const float db = v <= 0.01f ? -60.0f : (v - 0.72f) * 30.0f;
              return db <= -59.5f ? juce::String ("-inf")
                  : (std::abs (db) < 0.05f ? juce::String ("0.0 dB")
                     : juce::String (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB");
          }, true, true),
          panKnob ("PAN", initialPan, true, [] (float v)
          {
              const int p = juce::roundToInt ((v - 0.5f) * 100.0f);
              if (std::abs (p) < 2) return juce::String ("C");
              return (p < 0 ? "L" : "R") + juce::String (std::abs (p));
          }, true, true),
          s1 (master ? "BUS" : "SEND A", master ? 0.45f : 0.28f, false, {}, false, false),
          s2 (master ? "DRIVE" : "SEND B", master ? 0.34f : 0.18f, false, {}, false, false),
          s3 (master ? "WIDTH" : "SEND C", master ? 0.62f : 0.42f, false, {}, false, false),
          s4 (master ? "CEILING" : "SEND D", master ? 0.85f : 0.12f, false, {}, false, false),
          sendA ("SEND A", 0.38f),
          sendB ("SEND B", 0.22f),
          sendC ("SEND C", 0.52f),
          meterL (initL),
          meterR (initR)
    {
        addAndMakeVisible (volKnob);
        addAndMakeVisible (panKnob);
        if (master)
        {
            addAndMakeVisible (s1);
            addAndMakeVisible (s2);
            addAndMakeVisible (s3);
            addAndMakeVisible (s4);
        }
        else
        {
            addAndMakeVisible (sendA);
            addAndMakeVisible (sendB);
            addAndMakeVisible (sendC);
            addAndMakeVisible (muteBtn);
            addAndMakeVisible (soloBtn);
        }
    }

    void setAnimatedLevels (float phase)
    {
        const float drive = volKnob.getValue() / 0.72f;
        const float pulse = 0.86f + 0.14f * std::sin (phase);
        dispL = std::clamp (meterL * drive * pulse, 0.0f, 1.0f);
        dispR = std::clamp (meterR * drive * (0.86f + 0.14f * std::cos (phase * 1.15f)), 0.0f, 1.0f);
        if (! muteBtn.isActive())
            repaint (meterBounds.toNearestInt());
        else
        {
            dispL = 0.0f;
            dispR = 0.0f;
            repaint (meterBounds.toNearestInt());
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        drawAnodizedCard (g, bounds, 7.0f, false);

        // Header bar
        const auto header = bounds.withHeight (24.0f).reduced (10.0f, 0.0f);
        g.setColour (Palette::borderSubtle.withAlpha (0.7f));
        g.drawHorizontalLine (24, bounds.getX() + 6.0f, bounds.getRight() - 6.0f);

        g.setColour (Palette::textMuted);
        g.setFont (Fonts::label (8.5f));
        g.drawText (metaLeft, header.withWidth (68.0f), juce::Justification::centredLeft, true);
        g.drawText (metaRight, header.withTrimmedLeft (header.getWidth() - 68.0f),
                    juce::Justification::centredRight, true);

        g.setColour (Palette::textPrimary);
        g.setFont (Fonts::strong (10.5f));
        g.drawText (channelName, header, juce::Justification::centred, true);

        // Fader + Meter right bay
        if (! meterBounds.isEmpty())
        {
            const auto& area = meterBounds;
            const float barW = 5.5f;
            const float scaleW = 20.0f;
            const float mx = area.getX();
            drawSegmentedMeter (g, { mx, area.getY() + 8.0f, barW, area.getHeight() - 12.0f }, dispL, false);
            drawSegmentedMeter (g, { mx + barW + 2.0f, area.getY() + 8.0f, barW, area.getHeight() - 12.0f }, dispR, false);

            g.setColour (Palette::textMuted);
            g.setFont (Fonts::mono (7.5f));
            static constexpr std::array<const char*, 9> marks { "+6", "+3", "0", "-3", "-6", "-12", "-24", "-36", "-inf" };
            for (std::size_t i = 0; i < marks.size(); ++i)
            {
                const float y = area.getY() + 6.0f
                    + (static_cast<float> (i) / static_cast<float> (marks.size() - 1)) * (area.getHeight() - 16.0f);
                g.drawText (marks[i],
                            juce::Rectangle<float> (mx + barW * 2.0f + 4.0f, y, scaleW, 8.0f),
                            juce::Justification::centredLeft, false);
            }
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 8).withTrimmedTop (22);
        meterBounds = area.removeFromRight (38).toFloat();
        area.removeFromRight (8);

        auto msRow = area.removeFromBottom (22);
        area.removeFromBottom (4);
        if (! master)
        {
            const int btnW = (msRow.getWidth() - 6) / 2;
            muteBtn.setBounds (msRow.removeFromLeft (btnW));
            msRow.removeFromLeft (6);
            soloBtn.setBounds (msRow.removeFromLeft (btnW));
        }

        auto topKnobs = area.removeFromTop (84);
        const int halfW = topKnobs.getWidth() / 2;
        volKnob.setBounds (topKnobs.getX(), topKnobs.getY(), halfW, topKnobs.getHeight());
        panKnob.setBounds (topKnobs.getX() + halfW, topKnobs.getY(), halfW, topKnobs.getHeight());

        area.removeFromTop (4);
        if (master)
        {
            const int rowH = area.getHeight() / 2;
            const int colW = area.getWidth() / 2;
            s1.setBounds (area.getX(), area.getY(), colW, rowH);
            s2.setBounds (area.getX() + colW, area.getY(), colW, rowH);
            s3.setBounds (area.getX(), area.getY() + rowH, colW, rowH);
            s4.setBounds (area.getX() + colW, area.getY() + rowH, colW, rowH);
        }
        else
        {
            const int sendH = std::clamp (area.getHeight() / 3, 18, 24);
            sendA.setBounds (area.removeFromTop (sendH));
            sendB.setBounds (area.removeFromTop (sendH));
            sendC.setBounds (area.removeFromTop (sendH));
        }
    }

private:
    juce::String metaLeft, channelName, metaRight;
    bool master = false;
    TactileKnob volKnob, panKnob, s1, s2, s3, s4;
    HorizontalSendFader sendA, sendB, sendC;
    PillButton muteBtn { "M", true, Palette::muteAmber };
    PillButton soloBtn { "S", true, Palette::soloBlue };
    juce::Rectangle<float> meterBounds;
    float meterL = 0.7f, meterR = 0.68f, dispL = 0.7f, dispR = 0.68f;
};

class ConceptPrototypeContent final : public juce::Component, private juce::Timer
{
public:
    ConceptPrototypeContent (int initialView, int initialDock = 2)
        : activeView (initialView),
          activeDock (initialDock),
          pluginWindow (pluginState),
          rack0 (0, pluginState),
          rack1 (1, pluginState),
          rack2 (2, pluginState),
          trackHeader1 ("01", "SYNTH BASS", Palette::clipTrackBlue, 0.64f, 0.36f, 0.42f, 0.72f),
          trackHeader2 ("02", "VOCAL MAIN", Palette::clipTrackViolet, 0.58f, 0.50f, 0.28f, 0.78f),
          strip1 ("IN: MIDI 1", "01 MIDI", "OUT: BUS", false, 0.64f, 0.36f, 0.72f, 0.66f),
          strip2 ("IN: MIC 1", "02 AUDIO", "OUT: BUS", false, 0.58f, 0.50f, 0.78f, 0.74f),
          strip3 ("RETURN 1", "R1 REVERB", "OUT: BUS", false, 0.44f, 0.50f, 0.58f, 0.60f),
          strip4 ("STEREO OUT", "BUS MASTER", "ANALOG BUS", true, 0.72f, 0.50f, 0.82f, 0.80f)
    {
        addAndMakeVisible (tabDawView);
        addAndMakeVisible (tabPluginView);
        tabDawView.setActive (activeView == 0);
        tabPluginView.setActive (activeView == 1);

        tabDawView.onClick = [this] (bool) { switchTopView (0); };
        tabPluginView.onClick = [this] (bool) { switchTopView (1); };

        // Transport (real MaXXXtudio SVG icons)
        addAndMakeVisible (btnRewind);
        addAndMakeVisible (btnStop);
        addAndMakeVisible (btnPlay);
        addAndMakeVisible (btnRec);
        addAndMakeVisible (btnLoop);
        addAndMakeVisible (btnMetronome);
        addAndMakeVisible (btnProject);
        addAndMakeVisible (btnSettings);
        btnPlay.setActive (true);
        btnPlay.setIcon (icons::IconId::Pause);
        btnLoop.setActive (true);
        btnMetronome.setActive (true);
        btnPlay.onClick = [this] (bool on)
        {
            playing = on;
            btnPlay.setIcon (on ? icons::IconId::Pause : icons::IconId::Play);
        };
        btnStop.onClick = [this] (bool)
        {
            playing = false;
            btnPlay.setActive (false);
            btnPlay.setIcon (icons::IconId::Play);
            playheadBeat = 1.0f;
            repaint();
        };

        // Arrangement track headers (knobs + send fader)
        addAndMakeVisible (trackHeader1);
        addAndMakeVisible (trackHeader2);

        // Dock tabs inside DAW view: CLIP | DEVICES | MIXER CONSOLE
        addAndMakeVisible (dockClipTab);
        addAndMakeVisible (dockDevicesTab);
        addAndMakeVisible (dockMixerTab);
        dockClipTab.setActive (activeDock == 0);
        dockDevicesTab.setActive (activeDock == 1);
        dockMixerTab.setActive (activeDock == 2);
        dockClipTab.onClick = [this] (bool) { switchDock (0); };
        dockDevicesTab.onClick = [this] (bool) { switchDock (1); };
        dockMixerTab.onClick = [this] (bool) { switchDock (2); };

        // Mixer strips
        for (auto* s : { &strip1, &strip2, &strip3, &strip4 })
            addAndMakeVisible (*s);

        // Piano Roll
        addAndMakeVisible (pianoRollView);

        // Floating Plugin + Rack
        addAndMakeVisible (pluginWindow);
        for (auto* r : { &rack0, &rack1, &rack2 })
        {
            addAndMakeVisible (*r);
            r->onSelectPlugin = [this] (int idx)
            {
                pluginState.activePlugin = idx;
                pluginWindow.syncFromState();
                rack0.repaint();
                rack1.repaint();
                rack2.repaint();
            };
            r->onChanged = [this] (int idx)
            {
                if (pluginState.activePlugin == idx)
                    pluginWindow.syncFromState();
            };
        }

        pluginWindow.onStateChanged = [this]
        {
            rack0.syncFromState();
            rack1.syncFromState();
            rack2.syncFromState();
        };

        updateVisibility();
        startTimerHz (30);
    }

    ~ConceptPrototypeContent() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Palette::bgCanvas);

        // Top prototype switcher bar
        g.setColour (juce::Colour (0xff12151b));
        g.fillRect (0, 0, getWidth(), 34);
        g.setColour (Palette::borderSubtle);
        g.drawHorizontalLine (34, 0.0f, static_cast<float> (getWidth()));

        g.setColour (Palette::textSecondary);
        g.setFont (Fonts::strong (10.5f));
        g.drawText ("MAXXXTUDIO PROTOTYPE  |  TACTILE ANODIZED PRECISION",
                    14, 0, 420, 34, juce::Justification::centredLeft, true);

        if (activeView == 0)
            paintDawView (g);
        else
            paintPluginProposalBackdrop (g);
    }

    void resized() override
    {
        const int topBarH = 34;
        tabPluginView.setBounds (getWidth() - 224, 4, 210, 26);
        tabDawView.setBounds (getWidth() - 420, 4, 188, 26);

        auto area = getLocalBounds().withTrimmedTop (topBarH);
        if (activeView == 0)
        {
            auto transport = area.removeFromTop (50);
            const int tx = 14;
            const int ty = transport.getY() + 10;
            btnRewind.setBounds (tx, ty, 30, 30);
            btnStop.setBounds (tx + 34, ty, 30, 30);
            btnPlay.setBounds (tx + 68, ty, 34, 30);
            btnRec.setBounds (tx + 106, ty, 30, 30);
            btnLoop.setBounds (tx + 140, ty, 30, 30);
            btnMetronome.setBounds (tx + 178, ty, 30, 30);

            btnSettings.setBounds (getWidth() - 44, ty, 30, 30);
            btnProject.setBounds (getWidth() - 78, ty, 30, 30);

            auto mainArea = area;
            browserBounds = mainArea.removeFromLeft (206);
            auto rightPane = mainArea;
            const int dockH = std::clamp (rightPane.getHeight() * 46 / 100, 260, 296);
            auto dock = rightPane.removeFromBottom (dockH);
            arrangementBounds = rightPane;

            const int headerColW = 228;
            const int rulerTop = arrangementBounds.getY() + 24;
            const int laneH = 114;
            trackHeader1.setBounds (arrangementBounds.getRight() - headerColW, rulerTop, headerColW, laneH);
            trackHeader2.setBounds (arrangementBounds.getRight() - headerColW, rulerTop + laneH + 4, headerColW, laneH);

            auto dockHeader = dock.removeFromTop (30).reduced (10, 4);
            dockTabRail = dockHeader.withWidth (268);
            dockClipTab.setBounds (dockHeader.removeFromLeft (72));
            dockHeader.removeFromLeft (3);
            dockDevicesTab.setBounds (dockHeader.removeFromLeft (84));
            dockHeader.removeFromLeft (3);
            dockMixerTab.setBounds (dockHeader.removeFromLeft (106));

            dockBodyBounds = dock.reduced (10, 6);
            layoutDockContent();
        }
        else
        {
            auto rackArea = area.removeFromBottom (148).reduced (16, 10);
            rackArea.removeFromTop (22);
            const int gap = 12;
            const int cardW = (rackArea.getWidth() - gap * 2) / 3;
            rack0.setBounds (rackArea.getX(), rackArea.getY(), cardW, rackArea.getHeight());
            rack1.setBounds (rackArea.getX() + cardW + gap, rackArea.getY(), cardW, rackArea.getHeight());
            rack2.setBounds (rackArea.getX() + (cardW + gap) * 2, rackArea.getY(), cardW, rackArea.getHeight());

            auto center = area.reduced (24, 16);
            const int pw = std::min (680, center.getWidth());
            const int ph = std::min (396, center.getHeight());
            pluginWindow.setBounds (center.withSizeKeepingCentre (pw, ph));
        }
    }

private:
    void switchTopView (int v)
    {
        activeView = v;
        tabDawView.setActive (v == 0);
        tabPluginView.setActive (v == 1);
        updateVisibility();
        resized();
        repaint();
    }

    void switchDock (int d)
    {
        activeDock = d;
        dockClipTab.setActive (d == 0);
        dockDevicesTab.setActive (d == 1);
        dockMixerTab.setActive (d == 2);
        updateVisibility();
        layoutDockContent();
        repaint();
    }

    void updateVisibility()
    {
        const bool isDaw = activeView == 0;
        for (auto* c : { static_cast<juce::Component*> (&btnRewind),
                         static_cast<juce::Component*> (&btnStop),
                         static_cast<juce::Component*> (&btnPlay),
                         static_cast<juce::Component*> (&btnRec),
                         static_cast<juce::Component*> (&btnLoop),
                         static_cast<juce::Component*> (&btnMetronome),
                         static_cast<juce::Component*> (&btnProject),
                         static_cast<juce::Component*> (&btnSettings),
                         static_cast<juce::Component*> (&trackHeader1),
                         static_cast<juce::Component*> (&trackHeader2),
                         static_cast<juce::Component*> (&dockClipTab),
                         static_cast<juce::Component*> (&dockDevicesTab),
                         static_cast<juce::Component*> (&dockMixerTab) })
            c->setVisible (isDaw);

        const bool showClip = isDaw && activeDock == 0;
        pianoRollView.setVisible (showClip);

        const bool showDevices = ! isDaw || activeDock == 1;
        for (auto* r : { &rack0, &rack1, &rack2 })
            r->setVisible (showDevices);

        const bool showMixer = isDaw && activeDock == 2;
        for (auto* s : { &strip1, &strip2, &strip3, &strip4 })
            s->setVisible (showMixer);

        pluginWindow.setVisible (! isDaw);
    }

    void layoutDockContent()
    {
        if (activeView != 0)
            return;

        if (activeDock == 0)
        {
            pianoRollView.setBounds (dockBodyBounds);
        }
        else if (activeDock == 1)
        {
            const int gap = 10;
            const int w = (dockBodyBounds.getWidth() - gap * 2) / 3;
            const int h = std::min (132, dockBodyBounds.getHeight());
            const int y = dockBodyBounds.getY() + (dockBodyBounds.getHeight() - h) / 2;
            rack0.setBounds (dockBodyBounds.getX(), y, w, h);
            rack1.setBounds (dockBodyBounds.getX() + w + gap, y, w, h);
            rack2.setBounds (dockBodyBounds.getX() + (w + gap) * 2, y, w, h);
        }
        else
        {
            const int gap = 10;
            const int w = (dockBodyBounds.getWidth() - gap * 3) / 4;
            strip1.setBounds (dockBodyBounds.getX(), dockBodyBounds.getY(), w, dockBodyBounds.getHeight());
            strip2.setBounds (dockBodyBounds.getX() + w + gap, dockBodyBounds.getY(), w, dockBodyBounds.getHeight());
            strip3.setBounds (dockBodyBounds.getX() + (w + gap) * 2, dockBodyBounds.getY(), w, dockBodyBounds.getHeight());
            strip4.setBounds (dockBodyBounds.getX() + (w + gap) * 3, dockBodyBounds.getY(), w, dockBodyBounds.getHeight());
        }
    }

    void paintDawView (juce::Graphics& g)
    {
        // Transport background
        const auto transport = juce::Rectangle<float> (0.0f, 35.0f, static_cast<float> (getWidth()), 50.0f);
        g.setColour (Palette::bgPanel);
        g.fillRect (transport);
        g.setColour (Palette::borderSubtle);
        g.drawHorizontalLine (85, 0.0f, static_cast<float> (getWidth()));

        // Central unified hardware LCD pod
        const float lcdW = 360.0f;
        const juce::Rectangle<float> lcd (
            (static_cast<float> (getWidth()) - lcdW) * 0.5f, 43.0f, lcdW, 34.0f);
        drawRecessedWell (g, lcd, 5.0f, false);

        const int totalCentis = static_cast<int> (playheadBeat * 50.0f);
        const int mins = totalCentis / 6000;
        const int secs = (totalCentis / 100) % 60;
        const int cs = totalCentis % 100;
        const auto timeStr = juce::String (mins).paddedLeft ('0', 2) + ":"
                           + juce::String (secs).paddedLeft ('0', 2) + "."
                           + juce::String (cs).paddedLeft ('0', 2);

        g.setColour (Palette::textPrimary);
        g.setFont (Fonts::mono (15.5f));
        g.drawText (timeStr, lcd.withWidth (124.0f), juce::Justification::centred, false);

        g.setColour (Palette::borderSubtle);
        g.drawVerticalLine (juce::roundToInt (lcd.getX() + 124.0f), lcd.getY() + 6.0f, lcd.getBottom() - 6.0f);
        g.drawVerticalLine (juce::roundToInt (lcd.getX() + 218.0f), lcd.getY() + 6.0f, lcd.getBottom() - 6.0f);
        g.drawVerticalLine (juce::roundToInt (lcd.getX() + 266.0f), lcd.getY() + 6.0f, lcd.getBottom() - 6.0f);

        g.setColour (Palette::textPrimary);
        g.setFont (Fonts::mono (13.0f));
        g.drawText ("124.00 BPM", juce::Rectangle<float> (lcd.getX() + 126.0f, lcd.getY(), 90.0f, lcd.getHeight()),
                    juce::Justification::centred, false);
        g.drawText ("4/4", juce::Rectangle<float> (lcd.getX() + 220.0f, lcd.getY(), 44.0f, lcd.getHeight()),
                    juce::Justification::centred, false);

        g.setColour (Palette::textSecondary);
        g.setFont (Fonts::label (9.5f));
        g.drawText ("DSP: 24%", juce::Rectangle<float> (lcd.getX() + 272.0f, lcd.getY() + 4.0f, 80.0f, 12.0f),
                    juce::Justification::centredLeft, false);
        g.setColour (Palette::bgPanel);
        g.fillRoundedRectangle (lcd.getX() + 272.0f, lcd.getY() + 20.0f, 76.0f, 5.0f, 2.0f);
        g.setColour (Palette::arcIceMid);
        g.fillRoundedRectangle (lcd.getX() + 272.0f, lcd.getY() + 20.0f, 22.0f, 5.0f, 2.0f);

        // Right status pill
        const juce::Rectangle<float> srPill (static_cast<float> (getWidth()) - 310.0f, 47.0f, 118.0f, 26.0f);
        drawRecessedWell (g, srPill, 5.0f, false);
        g.setColour (Palette::textPrimary);
        g.setFont (Fonts::mono (10.5f));
        g.drawText ("48.0 kHz / 24-bit", srPill, juce::Justification::centred, false);

        g.setColour (Palette::textSecondary);
        g.setFont (Fonts::label (9.0f));
        g.drawText ("CPU", static_cast<int> (srPill.getRight() + 12), 45, 28, 12, juce::Justification::centredLeft);
        g.drawText ("Disk", static_cast<int> (srPill.getRight() + 12), 60, 28, 12, juce::Justification::centredLeft);
        g.setColour (Palette::recessedWell);
        g.fillRoundedRectangle (srPill.getRight() + 42.0f, 49.0f, 48.0f, 5.0f, 2.0f);
        g.fillRoundedRectangle (srPill.getRight() + 42.0f, 64.0f, 48.0f, 5.0f, 2.0f);
        g.setColour (Palette::arcIceMid);
        g.fillRoundedRectangle (srPill.getRight() + 42.0f, 49.0f, 16.0f, 5.0f, 2.0f);
        g.fillRoundedRectangle (srPill.getRight() + 42.0f, 64.0f, 8.0f, 5.0f, 2.0f);

        // Left File & Plugin Browser (real MaXXXtudio Audio / Fav / VST / Native layout)
        const auto bBounds = browserBounds.toFloat();
        g.setColour (Palette::bgSidebar);
        g.fillRect (bBounds);
        g.setColour (Palette::borderSubtle);
        g.drawVerticalLine (browserBounds.getRight() - 1, bBounds.getY(), bBounds.getBottom());

        auto bArea = browserBounds.reduced (8, 8);
        // Mode tabs: Audio | Fav | VST | Native
        auto tabRow = bArea.removeFromTop (24);
        drawRecessedWell (g, tabRow.toFloat(), 5.0f);
        static constexpr std::array<const char*, 4> browserTabs { "Audio", "Fav", "VST", "Native" };
        const int tabW = tabRow.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
        {
            const auto tRect = juce::Rectangle<float> (
                static_cast<float> (tabRow.getX() + i * tabW + 2),
                static_cast<float> (tabRow.getY() + 2),
                static_cast<float> (tabW - 4),
                static_cast<float> (tabRow.getHeight() - 4));
            if (i == 0)
            {
                drawAnodizedCard (g, tRect, 3.5f, true);
                g.setColour (Palette::textPrimary);
            }
            else
            {
                g.setColour (Palette::textSecondary);
            }
            g.setFont (Fonts::strong (9.5f));
            g.drawText (browserTabs[static_cast<std::size_t> (i)], tRect, juce::Justification::centred, false);
        }

        bArea.removeFromTop (6);
        auto searchRow = bArea.removeFromTop (24);
        drawRecessedWell (g, searchRow.toFloat(), 4.0f);
        g.setColour (Palette::textMuted);
        g.setFont (Fonts::body (10.5f));
        g.drawText ("Search audio files...", searchRow.reduced (8, 0), juce::Justification::centredLeft, true);

        bArea.removeFromTop (6);
        auto pathRow = bArea.removeFromTop (20);
        drawRecessedWell (g, pathRow.toFloat(), 3.5f);
        icons::draw (g, icons::IconId::ChevronLeft,
                     { static_cast<float> (pathRow.getX() + 6), static_cast<float> (pathRow.getCentreY()) - 4.0f, 8.0f, 8.0f },
                     Palette::textSecondary, Palette::arcIceMid, false);
        icons::draw (g, icons::IconId::ChevronRight,
                     { static_cast<float> (pathRow.getX() + 18), static_cast<float> (pathRow.getCentreY()) - 4.0f, 8.0f, 8.0f },
                     Palette::textMuted, Palette::arcIceMid, false);
        g.setColour (Palette::borderSubtle);
        g.drawVerticalLine (pathRow.getX() + 31, static_cast<float> (pathRow.getY() + 4),
                            static_cast<float> (pathRow.getBottom() - 4));
        g.setColour (Palette::textSecondary);
        g.setFont (Fonts::mono (9.0f));
        g.drawText ("Samples / Vocals", pathRow.withTrimmedLeft (37).reduced (2, 0),
                    juce::Justification::centredLeft, true);

        bArea.removeFromTop (6);
        auto previewBox = bArea.removeFromBottom (54);
        bArea.removeFromBottom (6);

        // Tree items (folders + wav samples)
        struct BrowserRow { bool isFolder; bool open; int indent; const char* title; const char* badge; bool selected; };
        static constexpr std::array<BrowserRow, 10> rows {{
            { true,  false, 0, "Drums & Percussion", "42", false },
            { true,  false, 0, "Bass & Synths",      "28", false },
            { true,  true,  0, "Vocals",             "14", false },
            { true,  true,  1, "Lead Hooks",         "6",  false },
            { false, false, 2, "Vocal_Main_124.wav", "124", true  },
            { false, false, 2, "Vocal_Chop_Am.wav",  "124", false },
            { false, false, 2, "Vocal_Adlib_02.wav", "WAV", false },
            { false, false, 1, "Backing_Harmony.wav","124", false },
            { true,  false, 0, "FX & Risers",        "19", false },
            { true,  false, 0, "Field Recordings",   "11", false }
        }};

        for (std::size_t i = 0; i < rows.size() && bArea.getHeight() >= 22; ++i)
        {
            const auto& row = rows[i];
            const auto rowR = bArea.removeFromTop (22).toFloat();
            if (row.selected)
            {
                g.setColour (Palette::arcIceMid.withAlpha (0.16f));
                g.fillRoundedRectangle (rowR, 3.5f);
                g.setColour (Palette::arcIceMid.withAlpha (0.45f));
                g.drawRoundedRectangle (rowR.reduced (0.5f), 3.5f, 0.8f);
            }

            const float indentX = rowR.getX() + 4.0f + static_cast<float> (row.indent) * 11.0f;
            if (row.isFolder)
            {
                const juce::Rectangle<float> chevBox (indentX + 1.0f, rowR.getCentreY() - 3.5f, 7.0f, 7.0f);
                icons::draw (g, row.open ? icons::IconId::ChevronDown : icons::IconId::ChevronRight,
                             chevBox, Palette::textMuted, Palette::arcIceMid, false);
                if (const auto* folderIcon = icons::get (icons::Icon::Folder, Palette::arcIceMid.withAlpha (0.8f), 12))
                    folderIcon->drawWithin (g, { indentX + 11.0f, rowR.getY() + 5.0f, 12.0f, 12.0f },
                                            juce::RectanglePlacement::centred, 1.0f);
                g.setColour (row.open ? Palette::textPrimary : Palette::textSecondary);
                g.setFont (Fonts::label (10.5f));
                g.drawText (row.title, juce::Rectangle<float> (indentX + 26.0f, rowR.getY(), rowR.getRight() - indentX - 50.0f, rowR.getHeight()),
                            juce::Justification::centredLeft, true);
                g.setColour (Palette::textMuted);
                g.setFont (Fonts::mono (8.5f));
                g.drawText (row.badge, rowR.withTrimmedRight (5.0f), juce::Justification::centredRight, false);
            }
            else
            {
                if (const auto* wavIcon = icons::get (icons::Icon::AudioFile,
                        row.selected ? Palette::arcIceBright : Palette::clipTrackViolet, 12))
                    wavIcon->drawWithin (g, { indentX + 2.0f, rowR.getY() + 5.0f, 12.0f, 12.0f },
                                         juce::RectanglePlacement::centred, 1.0f);
                g.setColour (row.selected ? Palette::textPrimary : Palette::textSecondary);
                g.setFont (Fonts::body (10.5f));
                g.drawText (row.title, juce::Rectangle<float> (indentX + 18.0f, rowR.getY(), rowR.getRight() - indentX - 48.0f, rowR.getHeight()),
                            juce::Justification::centredLeft, true);
                const juce::Rectangle<float> tag (rowR.getRight() - 28.0f, rowR.getY() + 4.0f, 25.0f, 14.0f);
                drawRecessedWell (g, tag, 2.5f);
                g.setColour (Palette::textMuted);
                g.setFont (Fonts::mono (7.5f));
                g.drawText (row.badge, tag, juce::Justification::centred, false);
            }
        }

        // Bottom Audio Audition Strip
        drawAnodizedCard (g, previewBox.toFloat(), 5.0f, false);
        auto pInner = previewBox.reduced (6, 5);
        auto pTop = pInner.removeFromTop (14);
        g.setColour (Palette::textPrimary);
        g.setFont (Fonts::strong (9.0f));
        g.drawText ("Vocal_Main_124.wav", pTop.withTrimmedRight (42), juce::Justification::centredLeft, true);
        g.setColour (Palette::textMuted);
        g.setFont (Fonts::mono (8.0f));
        g.drawText ("00:08", pTop, juce::Justification::centredRight, false);
        pInner.removeFromTop (3);
        drawRecessedWell (g, pInner.toFloat(), 3.0f);
        const auto miniWave = pInner.reduced (4, 3).toFloat();
        g.setColour (Palette::clipTrackViolet.brighter (0.35f).withAlpha (0.85f));
        for (int x = 0; x < static_cast<int> (miniWave.getWidth()); x += 2)
        {
            const std::uint32_t h = ((static_cast<std::uint32_t> (x) * 2654435761u) >> 24) & 0xffu;
            const float env = 0.25f + 0.75f * (static_cast<float> (h) / 255.0f);
            const float amp = env * miniWave.getHeight() * 0.45f;
            g.drawVerticalLine (juce::roundToInt (miniWave.getX() + static_cast<float> (x)),
                                miniWave.getCentreY() - amp, miniWave.getCentreY() + amp);
        }

        // Arrangement + right-docked track headers (with knobs + send fader)
        const auto arr = arrangementBounds.toFloat();
        g.setColour (Palette::bgCanvas);
        g.fillRect (arr);

        const float headerColW = 228.0f;
        const auto timeline = arr.withTrimmedRight (headerColW);
        const auto trackHeaders = arr.withLeft (timeline.getRight());

        // Ruler
        const auto ruler = timeline.withHeight (22.0f);
        g.setColour (Palette::bgPanel);
        g.fillRect (ruler);
        g.setColour (Palette::borderSubtle);
        g.drawHorizontalLine (juce::roundToInt (ruler.getBottom()), arr.getX(), arr.getRight());
        for (int bar = 1; bar <= 12; ++bar)
        {
            const float x = timeline.getX() + static_cast<float> (bar - 1) * (timeline.getWidth() / 12.0f);
            g.setColour (Palette::borderSubtle.withAlpha (0.45f));
            g.drawVerticalLine (juce::roundToInt (x), ruler.getY(), timeline.getBottom());
            g.setColour (Palette::textSecondary);
            g.setFont (Fonts::mono (9.5f));
            g.drawText (bar == 1 ? "Bar 1" : juce::String (bar),
                        juce::Rectangle<float> (x + 4.0f, ruler.getY(), 36.0f, ruler.getHeight()),
                        juce::Justification::centredLeft, false);
        }

        // Two tracks (114px tall to match real ArrangementTrackHeader with knobs + send fader)
        const float laneH = 114.0f;
        const auto lane1 = timeline.withY (ruler.getBottom() + 2.0f).withHeight (laneH);
        const auto lane2 = lane1.translated (0.0f, laneH + 4.0f);

        auto drawClip = [&] (juce::Rectangle<float> clipRect, juce::Colour col, const juce::String& name, bool isMidi)
        {
            g.setColour (col.withAlpha (0.20f));
            g.fillRoundedRectangle (clipRect, 5.0f);
            g.setColour (col.withAlpha (0.75f));
            g.fillRoundedRectangle (clipRect.withHeight (4.0f), 2.0f);
            g.setColour (col.withAlpha (0.55f));
            g.drawRoundedRectangle (clipRect.reduced (0.5f), 5.0f, 1.0f);
            g.setColour (Palette::textPrimary);
            g.setFont (Fonts::strong (10.0f));
            g.drawText (name, clipRect.reduced (8.0f, 5.0f).withHeight (14.0f), juce::Justification::centredLeft, true);

            if (isMidi)
            {
                g.setColour (col.brighter (0.35f).withAlpha (0.85f));
                for (int n = 0; n < 16; ++n)
                {
                    const float nx = clipRect.getX() + 10.0f + static_cast<float> (n) * ((clipRect.getWidth() - 24.0f) / 16.0f);
                    const float ny = clipRect.getY() + 26.0f + static_cast<float> ((n * 7) % 5) * 6.5f;
                    g.fillRoundedRectangle (nx, ny, 22.0f, 4.5f, 1.5f);
                }
            }
            else
            {
                // High-density realistic Peak + RMS transient waveform (no smooth sine blobs)
                const auto plot = clipRect.reduced (6.0f, 4.0f).withTrimmedTop (18.0f);
                const float cy = plot.getCentreY();
                const float halfH = std::max (2.0f, plot.getHeight() * 0.48f);
                const int cols = std::max (64, static_cast<int> (plot.getWidth()));

                std::vector<juce::Point<float>> peakTop, peakBot, rmsTop, rmsBot;
                peakTop.reserve (static_cast<std::size_t> (cols));
                peakBot.reserve (static_cast<std::size_t> (cols));
                rmsTop.reserve (static_cast<std::size_t> (cols));
                rmsBot.reserve (static_cast<std::size_t> (cols));

                // Syllable / transient hit table (time 0..1, peak amp, decay rate)
                struct Hit { float pos; float amp; float decay; };
                static constexpr std::array<Hit, 15> hits {{
                    { 0.03f, 0.88f, 38.0f }, { 0.08f, 0.66f, 24.0f }, { 0.14f, 0.94f, 28.0f },
                    { 0.21f, 0.48f, 42.0f }, { 0.28f, 0.82f, 22.0f }, { 0.35f, 0.98f, 30.0f },
                    { 0.41f, 0.54f, 26.0f }, { 0.50f, 0.91f, 25.0f }, { 0.56f, 0.72f, 32.0f },
                    { 0.63f, 0.95f, 20.0f }, { 0.71f, 0.61f, 34.0f }, { 0.78f, 0.86f, 24.0f },
                    { 0.85f, 0.79f, 28.0f }, { 0.91f, 0.64f, 36.0f }, { 0.96f, 0.36f, 48.0f }
                }};

                for (int c = 0; c < cols; ++c)
                {
                    const float t = static_cast<float> (c) / static_cast<float> (cols - 1);
                    float env = 0.015f;
                    for (const auto& h : hits)
                    {
                        if (t >= h.pos)
                            env = std::max (env, h.amp * std::exp (-(t - h.pos) * h.decay));
                    }

                    // Deterministic per-pixel jagged transient hash (non-periodic)
                    std::uint32_t hashA = static_cast<std::uint32_t> (c) * 747796405u + 2891336453u;
                    hashA = ((hashA >> ((hashA >> 28) + 4u)) ^ hashA) * 277803737u;
                    std::uint32_t hashB = static_cast<std::uint32_t> (c + 97) * 1597334677u;
                    hashB = ((hashB >> 16) ^ hashB) * 2246822519u;

                    const float randUp = static_cast<float> (hashA & 0xffu) / 255.0f;
                    const float randDn = static_cast<float> (hashB & 0xffu) / 255.0f;
                    const float up = std::clamp (env * (0.35f + 0.65f * randUp), 0.015f, 0.98f);
                    const float dn = std::clamp (env * (0.32f + 0.66f * randDn), 0.015f, 0.96f);
                    const float rms = std::clamp (env * (0.28f + 0.18f * (randUp + randDn) * 0.5f),
                                                  0.01f, std::min (up, dn) * 0.78f);

                    const float x = plot.getX() + t * plot.getWidth();
                    peakTop.emplace_back (x, cy - up * halfH);
                    peakBot.emplace_back (x, cy + dn * halfH);
                    rmsTop.emplace_back (x, cy - rms * halfH);
                    rmsBot.emplace_back (x, cy + rms * halfH);
                }

                auto buildEnv = [] (const std::vector<juce::Point<float>>& top,
                                    const std::vector<juce::Point<float>>& bot)
                {
                    juce::Path path;
                    path.startNewSubPath (top.front());
                    for (std::size_t i = 1; i < top.size(); ++i) path.lineTo (top[i]);
                    for (auto i = bot.size(); i-- > 0;) path.lineTo (bot[i]);
                    path.closeSubPath();
                    return path;
                };

                const auto peakEnv = buildEnv (peakTop, peakBot);
                const auto rmsEnv = buildEnv (rmsTop, rmsBot);

                g.setColour (col.withAlpha (0.12f));
                g.drawHorizontalLine (juce::roundToInt (cy), plot.getX(), plot.getRight());
                g.setColour (col.withAlpha (0.28f));
                g.fillPath (peakEnv);
                g.setColour (col.brighter (0.45f).withAlpha (0.85f));
                g.fillPath (rmsEnv);

                juce::Path contour;
                contour.startNewSubPath (peakTop.front());
                for (std::size_t i = 1; i < peakTop.size(); ++i) contour.lineTo (peakTop[i]);
                contour.startNewSubPath (peakBot.front());
                for (std::size_t i = 1; i < peakBot.size(); ++i) contour.lineTo (peakBot[i]);
                g.setColour (col.brighter (0.58f).withAlpha (0.45f));
                g.strokePath (contour, juce::PathStrokeType (0.65f));
            }
        };

        drawClip (lane1.withWidth (timeline.getWidth() * 0.78f).reduced (4.0f, 4.0f),
                  Palette::clipTrackBlue, "SYNTH BASS", true);
        drawClip (lane2.withWidth (timeline.getWidth() * 0.78f).reduced (4.0f, 4.0f),
                  Palette::clipTrackViolet, "VOCAL MAIN", false);

        // Animated playhead
        const float playX = timeline.getX() + std::fmod (playheadBeat / 24.0f, 1.0f) * timeline.getWidth();
        g.setColour (Palette::textPrimary.withAlpha (0.85f));
        g.drawVerticalLine (juce::roundToInt (playX), ruler.getY(), timeline.getBottom());

        // Right-docked track header column backdrop
        g.setColour (Palette::bgPanel);
        g.fillRect (trackHeaders);
        g.setColour (Palette::borderSubtle);
        g.drawVerticalLine (juce::roundToInt (trackHeaders.getX()), trackHeaders.getY(), trackHeaders.getBottom());
        g.setColour (Palette::textMuted);
        g.setFont (Fonts::strong (8.5f));
        g.drawText ("TRACK HEADERS", trackHeaders.withHeight (22.0f).reduced (8.0f, 0.0f),
                    juce::Justification::centredLeft, false);

        // Bottom dock frame + segmented tab rail + clip summary badge
        const float dockTop = arr.getBottom();
        g.setColour (Palette::bgSidebar);
        g.fillRect (arr.getX(), dockTop, arr.getWidth(), static_cast<float> (getHeight()) - dockTop);
        g.setColour (Palette::borderSubtle);
        g.drawHorizontalLine (juce::roundToInt (dockTop), arr.getX(), arr.getRight());

        if (! dockTabRail.isEmpty())
            drawRecessedWell (g, dockTabRail.toFloat().expanded (2.0f, 1.5f), 5.5f, false);

        if (activeDock == 0)
        {
            const juce::Rectangle<float> badge (
                static_cast<float> (dockBodyBounds.getRight() - 230),
                static_cast<float> (dockTabRail.getY()), 230.0f, static_cast<float> (dockTabRail.getHeight()));
            drawRecessedWell (g, badge, 4.5f, false);
            g.setColour (Palette::textSecondary);
            g.setFont (Fonts::mono (10.0f));
            g.drawText ("SYNTH BASS  |  8 bars  |  C Minor", badge.reduced (8.0f, 0.0f),
                        juce::Justification::centred, true);
        }
    }

    void paintPluginProposalBackdrop (juce::Graphics& g)
    {
        // Subtle radial studio vignette
        juce::ColourGradient bg (juce::Colour (0xff171b22), static_cast<float> (getWidth()) * 0.5f,
                                 static_cast<float> (getHeight()) * 0.35f,
                                 Palette::bgCanvas, 0.0f, 0.0f, true);
        g.setGradientFill (bg);
        g.fillRect (0, 35, getWidth(), getHeight() - 35);

        const int rackY = getHeight() - 148;
        g.setColour (Palette::borderSubtle);
        g.drawHorizontalLine (rackY, 0.0f, static_cast<float> (getWidth()));
        g.setColour (Palette::bgSidebar.withAlpha (0.85f));
        g.fillRect (0, rackY + 1, getWidth(), 147);

        g.setColour (Palette::textSecondary);
        g.setFont (Fonts::strong (10.5f));
        g.drawText ("DEVICES RACK  (Click a device header to inspect in MxPluginShell 2.0)",
                    16, rackY + 6, 520, 20, juce::Justification::centredLeft, true);
    }

    void timerCallback() override
    {
        animPhase += 0.14f;
        if (playing)
            playheadBeat += 0.08f;

        const float pulse = 0.72f + 0.24f * std::sin (animPhase);
        pluginState.outLeft = std::clamp (0.45f + pluginState.harmOut * 0.55f * pulse, 0.05f, 0.96f);
        pluginState.outRight = std::clamp (0.43f + pluginState.harmOut * 0.54f * (0.72f + 0.24f * std::cos (animPhase * 0.9f)), 0.05f, 0.96f);
        pluginState.gainReduction = std::clamp (0.18f + pluginState.harmEffect * 0.75f * (0.75f + 0.25f * std::sin (animPhase * 1.4f)), 0.0f, 0.92f);

        if (activeView == 0)
        {
            if (playing)
            {
                repaint (arrangementBounds);
                if (activeDock == 0)
                    pianoRollView.setPlayheadBeat (playheadBeat);
            }
            trackHeader1.tickMeter (animPhase);
            trackHeader2.tickMeter (animPhase + 1.1f);
            if (activeDock == 2)
            {
                strip1.setAnimatedLevels (animPhase);
                strip2.setAnimatedLevels (animPhase + 1.1f);
                strip3.setAnimatedLevels (animPhase + 2.2f);
                strip4.setAnimatedLevels (animPhase + 0.5f);
            }
            else if (activeDock == 1)
            {
                rack0.repaint();
                rack1.repaint();
                rack2.repaint();
            }
        }
        else
        {
            pluginWindow.tickMeters();
            rack0.repaint();
            rack1.repaint();
            rack2.repaint();
        }
    }

    int activeView = 0; // 0 = DAW, 1 = Plugin Shell + Rack
    int activeDock = 2; // 0 = Clip (Piano Roll), 1 = Devices, 2 = Mixer Console
    bool playing = true;
    float playheadBeat = 3.2f;
    float animPhase = 0.0f;

    PluginState pluginState;
    PillButton tabDawView    { "Full DAW (Concept 1)", true, Palette::arcIceMid };
    PillButton tabPluginView { "Native Plugin Shell + Rack", true, Palette::signalCyan };

    TactileIconButton btnRewind    { icons::IconId::Rewind, false };
    TactileIconButton btnStop      { icons::IconId::Stop, false };
    TactileIconButton btnPlay      { icons::IconId::Play, true, Palette::emerald };
    TactileIconButton btnRec       { icons::IconId::Record, true, Palette::meterRed };
    TactileIconButton btnLoop      { icons::IconId::Loop, true, Palette::arcIceMid };
    TactileIconButton btnMetronome { icons::IconId::Metronome, true, Palette::arcIceMid };
    TactileIconButton btnProject   { icons::IconId::ProjectMenu, false };
    TactileIconButton btnSettings  { icons::IconId::Settings, false };

    ArrangementTrackHeader trackHeader1, trackHeader2;

    PillButton dockClipTab    { "CLIP", true, Palette::arcIceMid };
    PillButton dockDevicesTab { "DEVICES", true, Palette::signalCyan };
    PillButton dockMixerTab   { "MIXER CONSOLE", true, Palette::arcIceMid };

    RefactoredPluginWindow pluginWindow;
    RackDeviceCard rack0, rack1, rack2;
    MixerChannelCard strip1, strip2, strip3, strip4;
    PianoRollConceptView pianoRollView;

    juce::Rectangle<int> browserBounds, arrangementBounds, dockBodyBounds, dockTabRail;
};

class PrototypeWindow final : public juce::DocumentWindow
{
public:
    PrototypeWindow (int initialView, int initialDock)
        : juce::DocumentWindow ("MaXXXtudio — Tactile Anodized Precision Prototype",
                                Palette::bgCanvas,
                                juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        setResizeLimits (1024, 640, 1920, 1200);
        setContentOwned (new ConceptPrototypeContent (initialView, initialDock), true);
        centreWithSize (1280, 740);
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }
};

class PrototypeApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "MaXXXtudio Tactile Prototype"; }
    const juce::String getApplicationVersion() override { return "1.0"; }

    void initialise (const juce::String& commandLine) override
    {
        Fonts::initialise();
        const int initialView = commandLine.containsIgnoreCase ("--view=plugin") ? 1 : 0;
        const int initialDock = commandLine.containsIgnoreCase ("--dock=clip") ? 0
                              : commandLine.containsIgnoreCase ("--dock=devices") ? 1 : 2;

        if (commandLine.containsIgnoreCase ("--screenshot="))
        {
            const auto after = commandLine.fromFirstOccurrenceOf ("--screenshot=", false, true);
            const auto path = after.upToFirstOccurrenceOf (" ", false, false).unquoted();
            ConceptPrototypeContent content (initialView, initialDock);
            content.setSize (1280, 740);
            content.resized();
            const auto image = content.createComponentSnapshot (content.getLocalBounds(), true, 2.0f);
            juce::File outFile (path);
            outFile.getParentDirectory().createDirectory();
            outFile.deleteFile();
            juce::FileOutputStream stream (outFile);
            if (stream.openedOk())
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (image, stream);
            }
            quit();
            return;
        }

        window = std::make_unique<PrototypeWindow> (initialView, initialDock);
    }

    void shutdown() override { window.reset(); }

private:
    std::unique_ptr<PrototypeWindow> window;
};
}

START_JUCE_APPLICATION (proto::PrototypeApplication)
