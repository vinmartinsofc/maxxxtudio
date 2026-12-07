#include "MxKnob.h"

#include "Fonts.h"
#include "MxSkinManager.h"
#include <cmath>

namespace
{
constexpr int proportionSteps = 256;

juce::Point<float> pointOnCircle (juce::Point<float> centre, float radius, float angle)
{
    return { centre.x + std::sin (angle) * radius,
             centre.y - std::cos (angle) * radius };
}

float radiansForKnobAngle (float angle)
{
    return juce::degreesToRadians (angle);
}

float proportionForStep (int step)
{
    return static_cast<float> (step) / static_cast<float> (proportionSteps);
}
}

namespace mx
{
float knobAngle (float proportion) noexcept
{
    const auto boundedProportion = juce::jlimit (0.0f, 1.0f, proportion);
    return -135.0f + boundedProportion * 270.0f;
}

namespace detail
{
int quantizedKnobProportionStep (float proportion) noexcept
{
    const auto boundedProportion = juce::jlimit (0.0f, 1.0f, proportion);
    if (boundedProportion <= 0.0f)
        return 0;
    if (boundedProportion >= 1.0f
        || juce::roundToInt (boundedProportion * 100.0f) >= 100)
        return proportionSteps;

    return juce::jlimit (0, proportionSteps,
                         juce::roundToInt (boundedProportion * proportionSteps));
}

juce::Point<float> knobIndicatorPoint (juce::Point<float> centre, float radius,
                                       float proportion)
{
    return pointOnCircle (centre, radius,
                          radiansForKnobAngle (knobAngle (proportion)));
}

juce::Path knobValueArcPath (juce::Point<float> centre, float radius,
                             float proportion)
{
    const auto boundedProportion = juce::jlimit (0.0f, 1.0f, proportion);
    const auto startAngle = radiansForKnobAngle (knobAngle (0.0f));
    const auto endAngle = radiansForKnobAngle (knobAngle (boundedProportion));
    juce::Path arc;

    if (boundedProportion <= 0.0f)
        arc.startNewSubPath (pointOnCircle (centre, radius, startAngle));
    else
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                           startAngle, endAngle, true);

    return arc;
}
}

MxKnob::MxKnob (juce::AudioProcessorValueTreeState& state,
                const juce::String& parameterId, const juce::String& label,
                KnobSize knobSize, ValueFormat format)
    : MxKnob (state, parameterId, label, diameterFor (knobSize), format, false)
{
}

MxKnob::MxKnob (juce::AudioProcessorValueTreeState& state,
                const juce::String& parameterId, const juce::String& label,
                MxPluginKnobSize knobSize, ValueFormat format)
    : MxKnob (state, parameterId, label, MxLayoutTokens::knobDiameter (knobSize),
              format, true)
{
}

MxKnob::MxKnob (juce::AudioProcessorValueTreeState& state,
                const juce::String& parameterId, const juce::String& label,
                int knobDiameter, ValueFormat format, bool useStandardPluginStyle)
    : diameter (juce::jmax (1, knobDiameter)),
      standardPluginStyle (useStandardPluginStyle),
      valueFormat (format),
      skin (MxSkin::current (diameter, diameter))
{
    setName (parameterId);
    attachedParameterId = parameterId;
    slider.setName (parameterId);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (
        radiansForKnobAngle (knobAngle (0.0f) + 360.0f),
        radiansForKnobAngle (knobAngle (1.0f) + 360.0f), true);
    slider.setMouseDragSensitivity (400);
    slider.setVelocityBasedMode (false);
    slider.setLookAndFeel (&rotaryLookAndFeel);
    slider.setRange (0.0, 1.0);
    slider.setDoubleClickReturnValue (true, 0.5);
    slider.onValueChange = [this] { refreshValue(); };
    addAndMakeVisible (slider);

    labelField.setText (label.toUpperCase(), juce::dontSendNotification);
    labelField.setFont (Fonts::label (MxLayoutTokens::labelFontSize));
    labelField.setColour (juce::Label::textColourId, standardPluginStyle
        ? skin.textSecondary.interpolatedWith (skin.textPrimary, 0.20f)
        : skin.textSecondary.withAlpha (0.7f));
    labelField.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (labelField);

    valueField.setName (parameterId + "_value");
    valueField.setFont (Fonts::mono (standardPluginStyle
                                         ? MxLayoutTokens::valueFontSize
                                         : 11.0f));
    valueField.setColour (juce::Label::textColourId, skin.textPrimary.withAlpha (0.85f));
    valueField.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (valueField);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, parameterId, slider);
    MxSkinManager::getInstance().addChangeListener (this);
    refreshValue();
}

MxKnob::~MxKnob()
{
    MxSkinManager::getInstance().removeChangeListener (this);
    slider.setLookAndFeel (nullptr);
}

void MxKnob::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    labelField.setColour (juce::Label::textColourId, standardPluginStyle
        ? skin.textSecondary.interpolatedWith (skin.textPrimary, 0.20f)
        : (labelBelowKnob ? skin.textPrimary : skin.textSecondary.withAlpha (0.7f)));
    valueField.setColour (juce::Label::textColourId, labelBelowKnob
        ? skin.textSecondary : skin.textPrimary.withAlpha (0.85f));
    rebuildShadowCache();
    rebuildValueArcGlowCache();
    repaint();
}

void MxKnob::setLabelBelowKnob (bool shouldPlaceBelow)
{
    labelBelowKnob = shouldPlaceBelow;
    setSkin (skin);
    resized();
}

void MxKnob::setParameterAttachment (
    juce::AudioProcessorValueTreeState& state, const juce::String& parameterId)
{
    if (attachedParameterId == parameterId)
        return;

    attachment.reset();
    attachedParameterId = parameterId;
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, parameterId, slider);
    refreshValue();
}

void MxKnob::setValueTextOverride (std::function<juce::String()> overrideText)
{
    valueTextOverride = std::move (overrideText);
    refreshValue();
}

void MxKnob::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (diameter, diameter, getDesktopScaleFactor()));
}

int MxKnob::diameterFor (KnobSize knobSize) noexcept
{
    switch (knobSize)
    {
        case KnobSize::S: return 40;
        case KnobSize::M: return 80;
        case KnobSize::L: return 120;
    }

    return 80;
}

int MxKnob::getPreferredHeight() const noexcept
{
    const auto knobExtent = juce::roundToInt (
        static_cast<float> (diameter) * (standardPluginStyle
                                             ? MxLayoutTokens::pluginKnobVisualScale
                                             : 1.22f));
    if (standardPluginStyle)
        return MxLayoutTokens::pluginKnobLabelHeight + knobExtent
             + MxLayoutTokens::pluginKnobValueHeight;

    return knobExtent + 36;
}

juce::String MxKnob::formatValue (float value, ValueFormat format)
{
    switch (format)
    {
        case ValueFormat::percent:     return juce::String (juce::roundToInt (value)) + "%";
        case ValueFormat::normalizedPercent:
            return juce::String (juce::roundToInt (value * 100.0f)) + "%";
        case ValueFormat::decibels:    return juce::String (value, 1) + " dB";
        case ValueFormat::milliseconds:return juce::String (value, 1) + " ms";
        case ValueFormat::hertz:
            if (std::abs (value) >= 1000.0f)
                return juce::String (value / 1000.0f, 1) + " kHz";
            if (std::abs (value) >= 10.0f)
                return juce::String (juce::roundToInt (value)) + " Hz";
            return juce::String (value, 2) + " Hz";
        case ValueFormat::bpm:         return juce::String (juce::roundToInt (value)) + " BPM";
        case ValueFormat::number:      return juce::String (value, 2);
    }

    return {};
}

void MxKnob::refreshValue()
{
    const auto overrideText = valueTextOverride ? valueTextOverride() : juce::String();
    valueField.setText (overrideText.isNotEmpty()
                            ? overrideText
                            : formatValue (static_cast<float> (slider.getValue()), valueFormat),
                        juce::dontSendNotification);
    rebuildValueArcGlowCache();
    repaint();
}

void MxKnob::paint (juce::Graphics& g)
{
    const auto knobRadius = static_cast<float> (diameter) * 0.5f;
    const auto radius = knobRadius;
    const auto centre = slider.getBounds().toFloat().getCentre();
    drawKnob (g, centre, radius);
}

void MxKnob::drawKnob (juce::Graphics& g, juce::Point<float> centre, float radius)
{
    if (shadowCache.isValid())
        g.drawImage (shadowCache, shadowBounds);

    const auto ringBounds = juce::Rectangle<float> (
        centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
    juce::Path ring;
    ring.addEllipse (ringBounds);
    ring.addEllipse (ringBounds.reduced (radius * 0.15f));
    ring.setUsingNonZeroWinding (false);
    g.setGradientFill (juce::ColourGradient (
        skin.ringTop, centre.x, ringBounds.getY(),
        skin.ringBottom, centre.x, ringBounds.getBottom(), false));
    g.fillPath (ring);
    g.setColour (skin.ringOuterTop);
    g.strokePath (ring, juce::PathStrokeType (1.0f));

    const auto capRadius = radius * 0.82f;
    const auto capBounds = juce::Rectangle<float> (
        centre.x - capRadius, centre.y - capRadius,
        capRadius * 2.0f, capRadius * 2.0f);
    if (skin.capImage.isValid())
    {
        juce::Graphics::ScopedSaveState saveState (g);
        juce::Path capClip;
        capClip.addEllipse (capBounds);
        g.reduceClipRegion (capClip);
        g.drawImage (skin.capImage, capBounds);
    }
    if (skin.capTint.getAlpha() > 0)
    {
        g.setColour (skin.capTint);
        g.fillEllipse (capBounds);
    }
    g.setGradientFill (juce::ColourGradient (
        skin.capRimTop, centre.x, capBounds.getY(),
        skin.capRimBottom, centre.x, capBounds.getBottom(), false));
    g.drawEllipse (capBounds, 1.2f);

    const auto proportion = proportionForStep (detail::quantizedKnobProportionStep (
        static_cast<float> (slider.valueToProportionOfLength (slider.getValue()))));

    const auto arcRadius = radius * 1.035f;
    const juce::Rectangle<float> valueTrackBounds (
        centre.x - arcRadius, centre.y - arcRadius, arcRadius * 2.0f, arcRadius * 2.0f);
    const auto arcWidth = juce::jmax (2.0f, radius * 0.055f);
    g.setColour (skin.pillInactiveBg);
    g.drawEllipse (valueTrackBounds, arcWidth);

    if (valueArcGlowCache.isValid())
        g.drawImage (valueArcGlowCache, valueArcGlowBounds);

    if (proportion > 0.0f)
    {
        const auto valueArc = detail::knobValueArcPath (centre, arcRadius, proportion);
        const auto arcStart = detail::knobIndicatorPoint (centre, arcRadius, 0.0f);
        const auto arcEnd = detail::knobIndicatorPoint (centre, arcRadius, proportion);
        g.setGradientFill (juce::ColourGradient (
            skin.accentStart, arcStart, skin.accentEnd, arcEnd, false));
        g.strokePath (valueArc, juce::PathStrokeType (
            arcWidth,
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const auto indicatorStart = detail::knobIndicatorPoint (
        centre, radius * 0.50f, proportion);
    const auto indicatorEnd = detail::knobIndicatorPoint (
        centre, radius * 0.80f, proportion);
    g.setColour (skin.indicatorColour);
    juce::Path indicator;
    indicator.startNewSubPath (indicatorStart);
    indicator.lineTo (indicatorEnd);
    g.strokePath (indicator, juce::PathStrokeType (
        2.5f, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));
}

void MxKnob::resized()
{
    const auto knobExtent = juce::roundToInt (static_cast<float> (diameter)
        * (standardPluginStyle ? MxLayoutTokens::pluginKnobVisualScale : 1.22f));
    const auto labelHeight = standardPluginStyle
        ? MxLayoutTokens::pluginKnobLabelHeight : 18;
    const auto valueHeight = standardPluginStyle
        ? MxLayoutTokens::pluginKnobValueHeight : 17;
    const auto labelGap = standardPluginStyle ? 0 : 1;
    if (labelBelowKnob)
    {
        slider.setBounds ((getWidth() - knobExtent) / 2, 0, knobExtent, knobExtent);
        labelField.setBounds (0, knobExtent + labelGap, getWidth(), labelHeight);
        valueField.setBounds (0, knobExtent + labelGap + labelHeight,
                              getWidth(), valueHeight);
    }
    else
    {
        labelField.setBounds (0, 0, getWidth(), labelHeight);
        slider.setBounds ((getWidth() - knobExtent) / 2, labelHeight + labelGap,
                          knobExtent, knobExtent);
        valueField.setBounds (0, labelHeight + labelGap + knobExtent,
                              getWidth(), valueHeight);
    }
    rebuildShadowCache();
    rebuildValueArcGlowCache();
}

void MxKnob::rebuildShadowCache()
{
    const auto radius = static_cast<float> (diameter) * 0.5f;
    const auto blur = juce::jmax (1.0f, radius * 0.12f);
    const auto offset = radius * 0.04f;
    const auto padding = std::ceil (blur + offset + 2.0f);
    const auto logicalSize = radius * 2.0f + padding * 2.0f;
    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelSize = juce::jmax (1, juce::roundToInt (logicalSize * scale));
    shadowCache = juce::Image (juce::Image::ARGB, pixelSize, pixelSize, true);
    shadowBounds = { slider.getBounds().getCentreX() - radius - padding,
                     slider.getBounds().getCentreY() - radius - padding,
                     logicalSize, logicalSize };

    juce::Graphics g (shadowCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    juce::Path circle;
    circle.addEllipse (padding, padding, radius * 2.0f, radius * 2.0f);
    juce::DropShadow (skin.shadowColour, juce::roundToInt (blur),
                      { 0, juce::roundToInt (offset) }).drawForPath (g, circle);
}

void MxKnob::rebuildValueArcGlowCache()
{
    const auto bounds = slider.getBounds();
    if (bounds.isEmpty())
    {
        valueArcGlowCache = {};
        valueArcGlowBounds = {};
        valueArcGlowCacheKey = {};
        return;
    }

    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    constexpr float cachePadding = 14.0f;
    const auto cacheBounds = bounds.toFloat().expanded (cachePadding);
    const auto pixelWidth = juce::jmax (1, juce::roundToInt (cacheBounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (cacheBounds.getHeight() * scale));
    const auto proportionStep = detail::quantizedKnobProportionStep (static_cast<float> (
        slider.valueToProportionOfLength (slider.getValue())));
    const auto newCacheKey = ValueArcGlowCacheKey {
        proportionStep, diameter, scale, pixelWidth, pixelHeight, skin.accentGlow.getARGB()
    };
    valueArcGlowBounds = cacheBounds;
    if (valueArcGlowCache.isValid() && valueArcGlowCacheKey == newCacheKey)
        return;

    valueArcGlowCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    valueArcGlowCacheKey = newCacheKey;

    juce::Graphics g (valueArcGlowCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    const auto proportion = proportionForStep (proportionStep);
    const juce::Point<float> centre (cachePadding + bounds.getWidth() * 0.5f,
                                     cachePadding + bounds.getHeight() * 0.5f);
    const auto radius = static_cast<float> (diameter) * 0.5f;
    const auto drawGlow = [&] (const juce::Path& path, float coreWidth)
    {
        const auto drawGlowStroke = [&] (float width, float alpha)
        {
            g.setColour (skin.accentGlow.withAlpha (alpha));
            g.strokePath (path, juce::PathStrokeType (
                width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        drawGlowStroke (coreWidth + 10.0f, 0.06f);
        drawGlowStroke (coreWidth + 7.0f, 0.10f);
        drawGlowStroke (coreWidth + 4.0f, 0.18f);
        drawGlowStroke (coreWidth + 2.0f, 0.30f);
    };

    if (proportion > 0.0f)
    {
        const auto arc = detail::knobValueArcPath (centre, radius * 1.035f, proportion);
        drawGlow (arc, juce::jmax (2.0f, radius * 0.055f));
    }

    juce::Path indicator;
    indicator.startNewSubPath (detail::knobIndicatorPoint (centre, radius * 0.50f, proportion));
    indicator.lineTo (detail::knobIndicatorPoint (centre, radius * 0.80f, proportion));
    drawGlow (indicator, 2.5f);
}
}
