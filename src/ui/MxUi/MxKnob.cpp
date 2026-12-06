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
    : size (knobSize),
      valueFormat (format),
    skin (MxSkin::current (diameterFor (knobSize), diameterFor (knobSize)))
{
    setName (parameterId);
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
    labelField.setFont (Fonts::label (11.0f));
    labelField.setColour (juce::Label::textColourId, skin.textSecondary.withAlpha (0.7f));
    labelField.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (labelField);

    valueField.setName (parameterId + "_value");
    valueField.setFont (Fonts::mono (11.0f));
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
    labelField.setColour (juce::Label::textColourId,
                          skin.textSecondary.withAlpha (0.7f));
    valueField.setColour (juce::Label::textColourId,
                          skin.textPrimary.withAlpha (0.85f));
    rebuildShadowCache();
    rebuildValueArcGlowCache();
    repaint();
}

void MxKnob::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto diameter = diameterFor (size);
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
    valueField.setText (formatValue (static_cast<float> (slider.getValue()), valueFormat),
                        juce::dontSendNotification);
    rebuildValueArcGlowCache();
    repaint();
}

void MxKnob::paint (juce::Graphics& g)
{
    const auto diameter = static_cast<float> (diameterFor (size));
    const auto radius = diameter * 0.5f;
    const auto centre = slider.getBounds().toFloat().getCentre();
    drawKnob (g, centre, radius);
}

void MxKnob::drawKnob (juce::Graphics& g, juce::Point<float> centre, float radius)
{
    if (shadowCache.isValid())
        g.drawImage (shadowCache, shadowBounds);

    const auto capRadius = radius * 0.58f;
    const auto capBounds = juce::Rectangle<float> (
        centre.x - capRadius, centre.y - capRadius,
        capRadius * 2.0f, capRadius * 2.0f);
    if (skin.capImage.isValid())
        g.drawImage (skin.capImage, capBounds);

    const auto ringBounds = juce::Rectangle<float> (
        centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
    if (skin.bezelImage.isValid())
    {
        juce::Graphics::ScopedSaveState saveState (g);
        juce::Path bezelClip;
        bezelClip.addEllipse (ringBounds);
        g.reduceClipRegion (bezelClip);
        g.drawImage (skin.bezelImage, ringBounds);
    }

    const auto proportion = proportionForStep (detail::quantizedKnobProportionStep (
        static_cast<float> (slider.valueToProportionOfLength (slider.getValue()))));

    const auto arcRadius = radius * 1.035f;
    const juce::Rectangle<float> valueTrackBounds (
        centre.x - arcRadius, centre.y - arcRadius, arcRadius * 2.0f, arcRadius * 2.0f);
    const auto arcWidth = juce::jmax (1.5f, radius * 0.035f);
    g.setColour (skin.trackDim.withAlpha (0.48f));
    g.drawEllipse (valueTrackBounds, arcWidth);

    if (valueArcGlowCache.isValid())
        g.drawImage (valueArcGlowCache, valueArcGlowBounds);

    if (proportion > 0.0f)
    {
        const auto valueArc = detail::knobValueArcPath (centre, arcRadius, proportion);
        g.setColour (skin.accentStart);
        g.strokePath (valueArc, juce::PathStrokeType (
            juce::jmax (1.5f, radius * 0.035f),
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const auto indicatorStart = detail::knobIndicatorPoint (
        centre, radius * 0.10f, proportion);
    const auto indicatorEnd = detail::knobIndicatorPoint (
        centre, radius * 0.72f, proportion);
    const auto indicatorWidth = size == KnobSize::L ? 2.5f
                                : (size == KnobSize::S ? 2.0f : 2.0f);
    g.setColour (skin.indicatorColour);
    juce::Path indicator;
    indicator.startNewSubPath (indicatorStart);
    indicator.lineTo (indicatorEnd);
    g.strokePath (indicator, juce::PathStrokeType (
        indicatorWidth, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));

    const int tickCount = size == KnobSize::S ? 5 : 11;
    for (int tick = 0; tick < tickCount; ++tick)
    {
        const auto proportionAlongArc = static_cast<float> (tick)
                                      / static_cast<float> (tickCount - 1);
        const auto inner = detail::knobIndicatorPoint (
            centre, radius * 1.08f, proportionAlongArc);
        const auto outer = detail::knobIndicatorPoint (
            centre, radius * 1.22f, proportionAlongArc);
        g.setColour (skin.tickColour);
        g.drawLine (inner.x, inner.y, outer.x, outer.y, 1.5f);
    }
}

void MxKnob::resized()
{
    const auto diameter = static_cast<float> (diameterFor (size));
    const auto knobExtent = juce::roundToInt (diameter * 1.22f);
    labelField.setBounds (0, 0, getWidth(), 18);
    slider.setBounds ((getWidth() - knobExtent) / 2, 19, knobExtent, knobExtent);
    valueField.setBounds (0, 20 + knobExtent, getWidth(), 17);
    rebuildShadowCache();
    rebuildValueArcGlowCache();
}

void MxKnob::rebuildShadowCache()
{
    const auto radius = static_cast<float> (diameterFor (size)) * 0.5f;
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
    const auto pixelWidth = juce::jmax (1, juce::roundToInt (bounds.getWidth() * scale));
    const auto pixelHeight = juce::jmax (1, juce::roundToInt (bounds.getHeight() * scale));
    const auto proportionStep = detail::quantizedKnobProportionStep (static_cast<float> (
        slider.valueToProportionOfLength (slider.getValue())));
    const auto newCacheKey = ValueArcGlowCacheKey {
        proportionStep, size, scale, pixelWidth, pixelHeight, skin.accentGlow.getARGB()
    };
    valueArcGlowBounds = bounds.toFloat();
    if (valueArcGlowCache.isValid() && valueArcGlowCacheKey == newCacheKey)
        return;

    valueArcGlowCache = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
    valueArcGlowCacheKey = newCacheKey;

    const auto proportion = proportionForStep (proportionStep);
    if (proportion <= 0.0f)
        return;

    juce::Graphics g (valueArcGlowCache);
    g.addTransform (juce::AffineTransform::scale (scale));
    const juce::Point<float> centre (bounds.getWidth() * 0.5f,
                                     bounds.getHeight() * 0.5f);
    const auto radius = static_cast<float> (diameterFor (size)) * 0.5f;
    const auto arc = detail::knobValueArcPath (centre, radius * 1.035f, proportion);
    juce::Path glowShape;
    juce::PathStrokeType (juce::jmax (2.0f, radius * 0.035f),
                          juce::PathStrokeType::curved,
                          juce::PathStrokeType::rounded)
        .createStrokedPath (glowShape, arc);
    juce::DropShadow (skin.accentGlow.withAlpha (0.25f),
                      juce::jmax (1, juce::roundToInt (radius * 0.08f)),
                      { 0, 0 }).drawForPath (g, glowShape);
}
}
