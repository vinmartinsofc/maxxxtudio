#include "MxKnob.h"

#include "Fonts.h"
#include "MxTheme.h"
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

void drawKnobValueArc (juce::Graphics& graphics, juce::Point<float> centre,
                       float radius, float proportion, const MxSkin& skin)
{
    const auto track = knobValueArcPath (centre, radius, 1.0f);
    graphics.setColour (skin.grooveDark);
    graphics.strokePath (track, juce::PathStrokeType (
        1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto value = knobValueArcPath (centre, radius, proportion);
    graphics.setColour (skin.accentStart);
    graphics.strokePath (value, juce::PathStrokeType (
        1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
    labelField.setColour (juce::Label::textColourId, skin.isSilver
        ? juce::Colours::transparentBlack
        : standardPluginStyle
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
    labelField.setColour (juce::Label::textColourId, skin.isSilver
        ? juce::Colours::transparentBlack
        : standardPluginStyle
            ? skin.textSecondary.interpolatedWith (skin.textPrimary, 0.20f)
            : (labelBelowKnob ? skin.textPrimary : skin.textSecondary.withAlpha (0.7f)));
    valueField.setColour (juce::Label::textColourId, labelBelowKnob
        ? skin.textSecondary : skin.textPrimary.withAlpha (0.85f));
    rebuildShadowCache();
    rebuildStaticCache();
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
    repaint();
}

void MxKnob::paint (juce::Graphics& g)
{
    const auto knobRadius = static_cast<float> (diameter) * 0.5f;
    const auto radius = knobRadius;
    const auto centre = slider.getBounds().toFloat().getCentre();
    drawKnob (g, centre, radius);
    if (skin.isSilver)
        drawEmbossedLabel (g, labelField.getText(), labelField.getBounds().toFloat(),
                           Fonts::label (MxLayoutTokens::labelFontSize),
                           skin.labelText, skin.grooveLight,
                           juce::Justification::centred, 0.07f);
}

void MxKnob::drawKnob (juce::Graphics& g, juce::Point<float> centre, float radius)
{
    if (shadowCache.isValid())
        g.drawImage (shadowCache, shadowBounds);

    if (staticCache.isValid())
        g.drawImage (staticCache, staticBounds);

    const auto proportion = proportionForStep (detail::quantizedKnobProportionStep (
        static_cast<float> (slider.valueToProportionOfLength (slider.getValue()))));
    detail::drawKnobValueArc (g, centre, radius * 0.975f, proportion, skin);
    const auto indicatorStart = detail::knobIndicatorPoint (
        centre, radius * 0.39f, proportion);
    const auto indicatorEnd = detail::knobIndicatorPoint (
        centre, radius * 0.70f, proportion);
    juce::Path indicator;
    indicator.startNewSubPath (indicatorStart);
    indicator.lineTo (indicatorEnd);
    g.setColour (skin.rimLight.withAlpha (0.72f));
    auto indicatorHighlight = indicator;
    indicatorHighlight.applyTransform (juce::AffineTransform::translation (0.7f, 0.7f));
    g.strokePath (indicatorHighlight, juce::PathStrokeType (2.1f));
    g.setColour (skin.metalKnobIndicatorColour);
    g.strokePath (indicator, juce::PathStrokeType (
        1.35f, juce::PathStrokeType::curved,
        juce::PathStrokeType::rounded));
}

void MxKnob::rebuildStaticCache()
{
    const auto scale = juce::jmax (1.0f, getDesktopScaleFactor());
    const auto pixelSize = juce::jmax (1, juce::roundToInt (
        static_cast<float> (diameter) * scale));
    staticBounds = {
        slider.getBounds().getCentreX() - diameter * 0.5f,
        slider.getBounds().getCentreY() - diameter * 0.5f,
        static_cast<float> (diameter), static_cast<float> (diameter)
    };
    staticCache = juce::Image (juce::Image::ARGB, pixelSize, pixelSize, true);

    skin.capImage = MxAssets::getImage (
        Asset::knobFaceSilver, diameter, diameter, scale);
    skin.bezelImage = MxAssets::getImage (
        Asset::knobBezelSilver, diameter, diameter, scale);

    juce::Graphics graphics (staticCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));
    const auto bounds = juce::Rectangle<float> (
        0.0f, 0.0f, static_cast<float> (diameter), static_cast<float> (diameter));
    const auto centre = bounds.getCentre();
    const auto radius = bounds.getWidth() * 0.5f;

    const juce::Rectangle<float> outerBounds (
        centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
    graphics.setGradientFill (juce::ColourGradient (
        skin.rimLight.withAlpha (0.34f), centre.x, outerBounds.getY(),
        skin.rimDark, centre.x, outerBounds.getBottom(), false));
    graphics.fillEllipse (outerBounds);
    graphics.setColour (skin.grooveDark);
    graphics.drawEllipse (outerBounds.reduced (0.5f), 1.0f);

    if (skin.bezelImage.isValid())
        graphics.drawImage (skin.bezelImage, outerBounds);

    const auto capRadius = radius * 0.76f;
    const juce::Rectangle<float> capBounds (
        centre.x - capRadius, centre.y - capRadius,
        capRadius * 2.0f, capRadius * 2.0f);
    if (skin.capImage.isValid())
    {
        juce::Path capClip;
        capClip.addEllipse (capBounds);
        juce::Graphics::ScopedSaveState saveState (graphics);
        graphics.reduceClipRegion (capClip);
        graphics.drawImage (skin.capImage, capBounds);
        graphics.setGradientFill (juce::ColourGradient (
            juce::Colours::white.withAlpha (0.16f), capBounds.getX(), capBounds.getY(),
            juce::Colours::transparentBlack, capBounds.getRight(),
            capBounds.getBottom(), false));
        graphics.fillEllipse (capBounds);
        graphics.setGradientFill (juce::ColourGradient (
            juce::Colours::white.withAlpha (0.10f), capBounds.getRight(),
            capBounds.getBottom(), juce::Colours::transparentBlack,
            capBounds.getX(), capBounds.getY(), false));
        graphics.fillEllipse (capBounds);
    }

    graphics.setColour (skin.grooveLight.withAlpha (0.72f));
    graphics.drawEllipse (capBounds.reduced (0.5f), 1.0f);

    for (int groove = 0; groove < 3; ++groove)
    {
        const auto inset = 2.0f + static_cast<float> (groove) * 1.8f;
        graphics.setColour (skin.grooveDark.withAlpha (0.24f));
        graphics.drawEllipse (capBounds.reduced (inset), 0.55f);
        graphics.setColour (skin.grooveLight.withAlpha (0.42f));
        graphics.drawEllipse (capBounds.reduced (inset + 0.8f), 0.45f);
    }

    const auto tickCount = diameter <= 40 ? 12 : 24;
    const auto tickCentreRadius = radius * 0.90f;
    for (int tick = 0; tick <= tickCount; ++tick)
    {
        const auto proportion = static_cast<float> (tick) / tickCount;
        const auto angle = radiansForKnobAngle (knobAngle (proportion));
        const auto major = tick % (diameter <= 40 ? 3 : 6) == 0;
        const auto outer = pointOnCircle (centre, tickCentreRadius, angle);
        const auto inner = pointOnCircle (
            centre, tickCentreRadius - (major ? radius * 0.085f : radius * 0.045f), angle);
        graphics.setColour (
            skin.metalKnobTickColour.withAlpha (major ? 0.96f : 0.72f));
        graphics.drawLine (inner.x, inner.y, outer.x, outer.y, major ? 1.2f : 0.8f);
    }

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
    rebuildStaticCache();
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

}
