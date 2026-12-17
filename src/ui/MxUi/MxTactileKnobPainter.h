#pragma once

#include <juce_graphics/juce_graphics.h>
#include <algorithm>
#include <cmath>
#include <optional>

namespace mx
{
/**
 * Renders the recessed moat groove and continuous frosted anodized value arc
 * for MaXXXtudio Tactile Anodized Precision knobs.
 */
inline void drawTactileKnobArc (
    juce::Graphics& g,
    juce::Point<float> centre,
    float arcRadius,
    float diameter,
    float valueProportion,
    float originProportion,
    bool enabled = true,
    bool highlighted = false,
    std::optional<juce::Colour> accentOverride = std::nullopt)
{
    if (arcRadius <= 2.0f || diameter <= 4.0f)
        return;

    constexpr float startAngle = -juce::MathConstants<float>::pi * 0.75f;
    constexpr float endAngle = juce::MathConstants<float>::pi * 0.75f;
    const float clamped = std::clamp (valueProportion, 0.0f, 1.0f);
    const float clampedOrigin = std::clamp (originProportion, 0.0f, 1.0f);
    const float angle = startAngle + clamped * (endAngle - startAngle);
    const float originAngle = startAngle + clampedOrigin * (endAngle - startAngle);

    const float arcThickness = std::clamp (diameter * 0.072f, 1.8f, 3.8f);

    // Recessed moat groove
    {
        juce::Path moat;
        moat.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                            startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff0c0e12));
        g.strokePath (moat, juce::PathStrokeType (
            arcThickness + 1.3f, juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.045f));
        g.strokePath (moat, juce::PathStrokeType (
            0.7f, juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));
    }

    const float activeMin = std::min (originAngle, angle);
    const float activeMax = std::max (originAngle, angle);
    if (! enabled || std::abs (activeMax - activeMin) < 0.012f)
        return;

    juce::Path valueArc;
    valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                            activeMin, activeMax, true);

    const juce::Colour defaultIceDeep { 0xff5b8db8 };
    const juce::Colour defaultIceMid { 0xff8ec5f0 };
    const juce::Colour defaultIceBright { 0xffcbe7ff };

    const auto baseCol = accentOverride && accentOverride->getAlpha() > 0
        ? *accentOverride : defaultIceMid;
    const auto deepCol = accentOverride && accentOverride->getAlpha() > 0
        ? accentOverride->darker (0.28f) : defaultIceDeep;
    const auto brightCol = accentOverride && accentOverride->getAlpha() > 0
        ? accentOverride->interpolatedWith (juce::Colours::white, 0.45f)
        : defaultIceBright;

    g.setColour (baseCol.withAlpha (highlighted ? 0.24f : 0.14f));
    g.strokePath (valueArc, juce::PathStrokeType (
        arcThickness + 3.0f, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));

    juce::ColourGradient arcGrad (
        deepCol.interpolatedWith (baseCol, 0.50f),
        centre.x - arcRadius, centre.y + arcRadius * 0.4f,
        brightCol,
        centre.x + arcRadius * 0.5f, centre.y - arcRadius, false);
    g.setGradientFill (arcGrad);
    g.strokePath (valueArc, juce::PathStrokeType (
        arcThickness, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));

    g.setColour (brightCol.withAlpha (highlighted ? 0.65f : 0.42f));
    g.strokePath (valueArc, juce::PathStrokeType (
        std::max (0.8f, arcThickness * 0.34f),
        juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));
}

/**
 * Renders the machined bevel ring and brushed dark titanium cap for a Tactile Anodized knob.
 */
inline void drawTactileKnobCap (
    juce::Graphics& g,
    juce::Point<float> centre,
    float capRadius,
    float diameter,
    bool highlighted = false,
    juce::Colour capTint = juce::Colours::transparentBlack)
{
    if (capRadius <= 2.0f)
        return;

    const juce::Rectangle<float> capRect (
        centre.x - capRadius, centre.y - capRadius,
        capRadius * 2.0f, capRadius * 2.0f);

    g.setColour (juce::Colours::black.withAlpha (0.62f));
    g.fillEllipse (capRect.expanded (1.1f).translated (0.0f, 1.3f));

    // Machined outer bevel rim
    const auto bevelTop = juce::Colour (highlighted ? 0xff49505e : 0xff3b404c)
                              .interpolatedWith (capTint, 0.12f);
    const auto bevelBottom = juce::Colour (0xff101216);
    g.setGradientFill (juce::ColourGradient (
        bevelTop, capRect.getX(), capRect.getY(),
        bevelBottom, capRect.getX(), capRect.getBottom(), false));
    g.fillEllipse (capRect);

    // Recessed inner brushed anodized cap face
    const float innerRadius = std::max (3.0f, capRadius - std::max (1.3f, diameter * 0.055f));
    const juce::Rectangle<float> innerRect (
        centre.x - innerRadius, centre.y - innerRadius,
        innerRadius * 2.0f, innerRadius * 2.0f);

    const auto faceHighlight = juce::Colour (highlighted ? 0xff323742 : 0xff282c35)
                                   .interpolatedWith (capTint, 0.15f);
    const auto faceDeep = juce::Colour (0xff14161b).interpolatedWith (capTint, 0.12f);
    g.setGradientFill (juce::ColourGradient (
        faceHighlight,
        centre.x - innerRadius * 0.35f, centre.y - innerRadius * 0.65f,
        faceDeep,
        centre.x + innerRadius * 0.4f, centre.y + innerRadius * 0.85f, true));
    g.fillEllipse (innerRect);

    g.setGradientFill (juce::ColourGradient (
        juce::Colours::white.withAlpha (0.09f), innerRect.getX(), innerRect.getY(),
        juce::Colours::transparentBlack, innerRect.getRight(), innerRect.getBottom(), false));
    g.fillEllipse (innerRect);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (innerRect, 0.9f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawEllipse (innerRect.reduced (0.8f), 0.7f);

    juce::Path topRim;
    topRim.addCentredArc (centre.x, centre.y, capRadius - 0.6f, capRadius - 0.6f, 0.0f,
                          -juce::MathConstants<float>::pi * 0.38f,
                          juce::MathConstants<float>::pi * 0.38f, true);
    g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.32f : 0.20f));
    g.strokePath (topRim, juce::PathStrokeType (0.9f));
}

/**
 * Renders the high-contrast radial pointer notch on a Tactile Anodized knob cap.
 */
inline void drawTactileKnobPointer (
    juce::Graphics& g,
    juce::Point<float> centre,
    float capRadius,
    float diameter,
    float valueProportion,
    bool enabled = true,
    std::optional<juce::Colour> pointerOverride = std::nullopt)
{
    if (capRadius <= 2.0f)
        return;

    constexpr float startAngle = -juce::MathConstants<float>::pi * 0.75f;
    constexpr float endAngle = juce::MathConstants<float>::pi * 0.75f;
    const float clamped = std::clamp (valueProportion, 0.0f, 1.0f);
    const float angle = startAngle + clamped * (endAngle - startAngle);

    const float innerRadius = std::max (2.0f, capRadius - std::max (1.3f, diameter * 0.055f));
    const float ptrInner = innerRadius * 0.28f;
    const float ptrOuter = capRadius - 1.5f;
    const float ix = centre.x + std::sin (angle) * ptrInner;
    const float iy = centre.y - std::cos (angle) * ptrInner;
    const float ox = centre.x + std::sin (angle) * ptrOuter;
    const float oy = centre.y - std::cos (angle) * ptrOuter;

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine (ix, iy + 0.8f, ox, oy + 0.8f, std::clamp (diameter * 0.050f, 1.4f, 2.2f));
    const auto colour = enabled
        ? pointerOverride.value_or (juce::Colour (0xfff4f7fb))
        : juce::Colour (0xff5a6170);
    g.setColour (colour);
    g.drawLine (ix, iy, ox, oy, std::clamp (diameter * 0.046f, 1.3f, 2.0f));
}

/**
 * Draws a complete Tactile Anodized Precision rotary knob inside the given bounds.
 */
inline void drawTactileAnodizedKnob (
    juce::Graphics& g,
    juce::Rectangle<float> bounds,
    float valueProportion,
    float originProportion,
    bool enabled = true,
    bool highlighted = false,
    std::optional<juce::Colour> accentOverride = std::nullopt,
    juce::Colour capTint = juce::Colours::transparentBlack)
{
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight());
    if (diameter < 10.0f)
        return;

    const auto centre = bounds.getCentre();
    const float radius = diameter * 0.5f;
    const float arcThickness = std::clamp (diameter * 0.072f, 1.8f, 3.8f);
    const float arcRadius = radius - arcThickness * 0.55f - 1.0f;
    const float capRadius = std::max (4.0f, arcRadius - arcThickness * 0.75f
                                           - std::max (1.6f, diameter * 0.045f));

    drawTactileKnobArc (g, centre, arcRadius, diameter,
                        valueProportion, originProportion,
                        enabled, highlighted, accentOverride);
    drawTactileKnobCap (g, centre, capRadius, diameter, highlighted, capTint);
    drawTactileKnobPointer (g, centre, capRadius, diameter, valueProportion, enabled);
}
}
