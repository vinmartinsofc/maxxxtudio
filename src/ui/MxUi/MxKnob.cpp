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
    return knobValueArcPath (centre, radius, 0.0f, proportion);
}

juce::Path knobValueArcPath (juce::Point<float> centre, float radius,
                             float startProportion, float endProportion)
{
    const auto start = juce::jlimit (0.0f, 1.0f, startProportion);
    const auto end = juce::jlimit (0.0f, 1.0f, endProportion);
    const auto startAngle = radiansForKnobAngle (knobAngle (start));
    const auto endAngle = radiansForKnobAngle (knobAngle (end));
    juce::Path arc;
    arc.startNewSubPath (pointOnCircle (centre, radius, startAngle));
    if (std::abs (end - start) >= 0.000001f)
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                           startAngle, endAngle, end > start);
    return arc;
}

void drawKnobValueArc (juce::Graphics& graphics, juce::Point<float> centre,
                       float radius, float proportion, const MxSkin& skin,
                       float knobDiameter, float startProportion,
                       std::optional<juce::Colour> accentOverride)
{
    const auto startValue = juce::jlimit (0.0f, 1.0f, startProportion);
    const auto endValue = juce::jlimit (0.0f, 1.0f, proportion);
    const auto track = knobValueArcPath (centre, radius, 1.0f);
    const auto thickness = skin.isLava
        ? lavaArcThicknessForDiameter (knobDiameter > 0.0f ? knobDiameter : radius * 2.0f)
        : 1.4f;
    graphics.setColour (skin.isLava ? skin.lavaTrackToken
                                   : skin.grooveDark);
    graphics.strokePath (track, juce::PathStrokeType (
        skin.isLava ? MxSkin::lavaArcTrackThickness : thickness,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto value = knobValueArcPath (centre, radius, startValue, endValue);
    const auto arcRange = startValue == 0.5f ? 0.5f : 1.0f;
    const auto activeProportion = juce::jlimit (
        0.0f, 1.0f, std::abs (endValue - startValue) / arcRange);
    if (skin.isLava)
    {
        const auto intensity = 0.25f + 0.75f * activeProportion;
        const auto start = knobIndicatorPoint (centre, radius, startValue);
        const auto end = knobIndicatorPoint (centre, radius, endValue);
        for (std::size_t layer = 0; layer < MxSkin::lavaArcGlowAlpha.size(); ++layer)
        {
            const auto glow = accentOverride.value_or (skin.lavaGlowToken);
            graphics.setColour (glow.withAlpha (
                MxSkin::lavaArcGlowAlpha[layer] * intensity));
            graphics.strokePath (value, juce::PathStrokeType (
                lavaArcGlowStrokeWidth (knobDiameter > 0.0f ? knobDiameter : radius * 2.0f,
                                        layer),
                juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        juce::ColourGradient heat (
            accentOverride ? accentOverride->darker (0.25f) : skin.lavaEmberToken,
            start.x, start.y,
            accentOverride ? accentOverride->brighter (0.15f) : skin.lavaAmberToken,
            end.x, end.y, false);
        heat.addColour (0.5, accentOverride.value_or (skin.lavaOrangeToken));
        graphics.setGradientFill (heat);
        graphics.strokePath (value, juce::PathStrokeType (
            thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        graphics.setColour (accentOverride
            ? accentOverride->brighter (0.20f) : skin.lavaCoreToken);
        graphics.strokePath (value, juce::PathStrokeType (
            thickness * 0.35f, juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));
    }
    else
    {
        const auto accent = accentOverride.value_or (skin.accent);
        const auto litDotColour = accent.interpolatedWith (juce::Colours::white, 0.35f);
        const auto activeMin = std::min (startValue, endValue);
        const auto activeMax = std::max (startValue, endValue);
        const auto effectiveDiameter = knobDiameter > 0.0f ? knobDiameter : radius * 2.4f;
        const auto dotScale = juce::jlimit (0.85f, 1.25f, effectiveDiameter / 48.0f);

        // 11-dot perimeter tick ring matching InlineKnob & Matte Studio Graphite Precision
        constexpr int dotCount = 11;
        const auto dotRingRadius = radius * 1.18f;
        for (int i = 0; i < dotCount; ++i)
        {
            const auto t = static_cast<float> (i) / static_cast<float> (dotCount - 1);
            const auto lit = t >= activeMin - 0.025f && t <= activeMax + 0.025f;
            const auto pt = knobIndicatorPoint (centre, dotRingRadius, t);
            const auto dotSize = ((i == 0 || i == 5 || i == 10) ? 2.4f : 1.85f) * dotScale;
            graphics.setColour (lit ? litDotColour.withAlpha (0.95f)
                                    : skin.metalKnobTickColour.withAlpha (0.55f));
            graphics.fillEllipse (pt.x - dotSize * 0.5f, pt.y - dotSize * 0.5f, dotSize, dotSize);
        }

        if (std::abs (endValue - startValue) >= 0.005f)
        {
            graphics.setColour (accent.withAlpha (0.18f));
            graphics.strokePath (value, juce::PathStrokeType (
                2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            graphics.setColour (accent.withAlpha (0.88f));
            graphics.strokePath (value, juce::PathStrokeType (
                1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

void drawKnobModulationRange (juce::Graphics& graphics, juce::Point<float> centre,
                             float radius, float lowerProportion,
                             float upperProportion, const MxSkin& skin)
{
    const auto lower = juce::jlimit (0.0f, 1.0f, lowerProportion);
    const auto upper = juce::jlimit (0.0f, 1.0f, upperProportion);
    if (upper <= lower)
        return;

    juce::Path range;
    range.addCentredArc (
        centre.x, centre.y, radius, radius, 0.0f,
        radiansForKnobAngle (knobAngle (lower)),
        radiansForKnobAngle (knobAngle (upper)), true);
    graphics.setColour (skin.accentGlow.withAlpha (0.18f));
    graphics.strokePath (range, juce::PathStrokeType (
        4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    graphics.setGradientFill (juce::ColourGradient (
        skin.accentGradientStart, centre.x - radius, centre.y,
        skin.accentGradientEnd, centre.x + radius, centre.y, false));
    graphics.strokePath (range, juce::PathStrokeType (
        2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
}

MxKnob::MxKnob (juce::AudioProcessorValueTreeState& state,
                const juce::String& parameterId, const juce::String& label,
                KnobSize knobSize, ValueFormat format)
    : MxKnob (&state, parameterId, label, diameterFor (knobSize), format, false)
{
}

MxKnob::MxKnob (juce::AudioProcessorValueTreeState& state,
                const juce::String& parameterId, const juce::String& label,
                MxPluginKnobSize knobSize, ValueFormat format)
    : MxKnob (&state, parameterId, label, MxLayoutTokens::knobDiameter (knobSize),
              format, true)
{
}

MxKnob::MxKnob (juce::AudioProcessorValueTreeState& state,
                const juce::String& parameterId, const juce::String& label,
                int knobDiameter, ValueFormat format)
    : MxKnob (&state, parameterId, label, knobDiameter, format, false)
{
}

MxKnob::MxKnob (const juce::String& parameterId, const juce::String& label,
                MxPluginKnobSize knobSize, ValueFormat format)
    : MxKnob (nullptr, parameterId, label, MxLayoutTokens::knobDiameter (knobSize),
              format, true)
{
}

MxKnob::MxKnob (const juce::String& parameterId, const juce::String& label,
                KnobSize knobSize, ValueFormat format)
    : MxKnob (nullptr, parameterId, label, diameterFor (knobSize), format, false)
{
}

MxKnob::MxKnob (juce::AudioProcessorValueTreeState* state,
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
        : skin.textSecondary);
    labelField.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (labelField);

    valueField.setName (parameterId + "_value");
    valueField.setFont (Fonts::mono (MxLayoutTokens::valueFontSize));
    valueField.setColour (juce::Label::textColourId, skin.textPrimary.withAlpha (0.85f));
    valueField.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (valueField);

    if (state != nullptr)
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            *state, parameterId, slider);
    MxSkinManager::getInstance().addChangeListener (this);
    refreshValue();
}

MxKnob::~MxKnob()
{
    MxSkinManager::getInstance().removeChangeListener (this);
    slider.setLookAndFeel (nullptr);
}

MxLavaKnob::MxLavaKnob (juce::AudioProcessorValueTreeState& state,
                         const juce::String& parameterId,
                         const juce::String& label, Role role,
                         ValueFormat format)
    : MxKnob (state, parameterId, label, diameterFor (role), format)
{
    setValueFieldVisible (false);
}

MxLavaKnob::MxLavaKnob (juce::AudioProcessorValueTreeState& state,
                         const juce::String& parameterId,
                         const juce::String& label, MxPluginKnobSize size,
                         ValueFormat format)
    : MxKnob (state, parameterId, label, diameterFor (size), format)
{
    setValueFieldVisible (false);
}

MxLavaKnob::MxLavaKnob (const juce::String& parameterId,
                         const juce::String& label, MxPluginKnobSize size,
                         ValueFormat format)
    : MxKnob (parameterId, label, size, format)
{
    setValueFieldVisible (false);
}

void MxKnob::setValueFieldVisible (bool shouldBeVisible)
{
    valueField.setVisible (shouldBeVisible);
    resized();
}

void MxKnob::setOriginMarkerVisible (bool shouldBeVisible)
{
    originMarkerVisible = shouldBeVisible;
    repaint();
}

void MxKnob::setBipolarValueArcVisible (bool shouldBeVisible)
{
    bipolarValueArcVisible = shouldBeVisible;
    repaint();
}

void MxKnob::setValueAccentColour (juce::Colour colour)
{
    if (valueAccentColour == colour)
        return;
    valueAccentColour = colour;
    repaint();
}

void MxKnob::clearValueAccentColour()
{
    if (! valueAccentColour)
        return;
    valueAccentColour.reset();
    repaint();
}

void MxKnob::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    labelField.setColour (juce::Label::textColourId, standardPluginStyle
        ? skin.textSecondary.interpolatedWith (skin.textPrimary, 0.20f)
        : (labelBelowKnob ? skin.textPrimary : skin.textSecondary));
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

void MxKnob::setKnobCentreY (int centreY)
{
    knobCentreY = juce::jmax (0, centreY);
    resized();
}

void MxKnob::setModulationRange (float lowerProportion, float upperProportion)
{
    const auto lower = juce::jlimit (0.0f, 1.0f, lowerProportion);
    const auto upper = juce::jlimit (0.0f, 1.0f, upperProportion);
    if (std::abs (modulationRangeLow - lower) < 0.0001f
        && std::abs (modulationRangeHigh - upper) < 0.0001f)
        return;

    modulationRangeLow = lower;
    modulationRangeHigh = upper;
    repaint();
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

void MxKnob::refreshValueDisplay()
{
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
    const auto labelHeight = standardPluginStyle
        ? MxLayoutTokens::pluginKnobLabelHeight : 18;
    const auto valueHeight = valueField.isVisible()
        ? standardPluginStyle ? MxLayoutTokens::pluginKnobValueHeight : 17
        : 0;
    const auto labelGap = standardPluginStyle ? 0 : 1;
    return labelHeight + knobExtent + valueHeight + labelGap;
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
}

void MxKnob::drawKnob (juce::Graphics& g, juce::Point<float> centre, float radius)
{
    if (shadowCache.isValid())
        g.drawImage (shadowCache, shadowBounds);

    if (staticCache.isValid())
        g.drawImage (staticCache, staticBounds);

    const auto proportion = proportionForStep (detail::quantizedKnobProportionStep (
        static_cast<float> (slider.valueToProportionOfLength (slider.getValue()))));
    const auto arcStart = bipolarValueArcVisible ? 0.5f : 0.0f;
    const auto arcRadius = skin.isLava
        ? lavaKnobArcRadius (static_cast<float> (diameter))
        : radius * 0.82f;
    detail::drawKnobValueArc (
        g, centre, arcRadius,
        proportion, skin, static_cast<float> (diameter), arcStart,
        valueAccentColour);
    if (originMarkerVisible && skin.isLava)
    {
        const auto origin = detail::knobIndicatorPoint (
            centre, lavaKnobArcRadius (static_cast<float> (diameter)), arcStart);
        const auto marker = juce::Rectangle<float> (
            origin.x - MxLayoutTokens::knobOriginMarkerRadius,
            origin.y - MxLayoutTokens::knobOriginMarkerRadius,
            MxLayoutTokens::knobOriginMarkerRadius * 2.0f,
            MxLayoutTokens::knobOriginMarkerRadius * 2.0f);
        g.setColour (skin.lavaGlowToken.withAlpha (0.22f));
        g.fillEllipse (marker.expanded (MxLayoutTokens::knobOriginMarkerGlowRadius
                                        - MxLayoutTokens::knobOriginMarkerRadius));
        g.setColour (skin.lavaCoreToken);
        g.fillEllipse (marker);
    }
    if (modulationRangeHigh > modulationRangeLow)
        detail::drawKnobModulationRange (
            g, centre, radius * 0.86f,
            modulationRangeLow, modulationRangeHigh, skin);
    if (slider.hasKeyboardFocus (true))
    {
        const auto focusBounds = juce::Rectangle<float> (
            centre.x - radius + 1.0f, centre.y - radius + 1.0f,
            radius * 2.0f - 2.0f, radius * 2.0f - 2.0f);
        g.setColour (skin.accent.withAlpha (0.22f));
        g.drawEllipse (focusBounds.expanded (2.0f), 3.0f);
        g.setColour (skin.accent);
        g.drawEllipse (focusBounds, 1.0f);
    }
    const auto capRadius = skin.isLava
        ? lavaKnobCapRadius (static_cast<float> (diameter)) : radius * 0.70f;
    const auto indicatorStart = detail::knobIndicatorPoint (
        centre, skin.isLava ? capRadius * 0.62f : capRadius * 0.24f, proportion);
    const auto indicatorEnd = detail::knobIndicatorPoint (
        centre, skin.isLava ? capRadius * 0.96f : capRadius - 2.2f, proportion);
    juce::Path indicator;
    indicator.startNewSubPath (indicatorStart);
    indicator.lineTo (indicatorEnd);
    if (skin.isLava)
    {
        g.setColour (MxSkin::lavaAmber.withAlpha (0.6f));
        auto indicatorHighlight = indicator;
        indicatorHighlight.applyTransform (juce::AffineTransform::translation (0.7f, 0.7f));
        g.strokePath (indicatorHighlight, juce::PathStrokeType (2.1f));
    }
    g.setColour (valueAccentColour.value_or (skin.metalKnobIndicatorColour));
    g.strokePath (indicator, juce::PathStrokeType (
        1.75f, juce::PathStrokeType::curved,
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

    if (skin.isLava)
    {
        const auto backplateAsset = diameter <= 36 ? Asset::lavaKnobBackplate36
            : diameter <= 48 ? Asset::lavaKnobBackplate48
                             : Asset::lavaKnobBackplate72;
        const auto capAsset = diameter <= 36 ? Asset::lavaKnobCap36
            : diameter <= 48 ? Asset::lavaKnobCap48
                             : Asset::lavaKnobCap72;
        skin.lavaKnobBackplateImage = MxAssets::getImage (
            backplateAsset, diameter, diameter, scale);
        skin.capImage = MxAssets::getImage (capAsset, diameter, diameter, scale);
    }
    else
    {
        skin.capImage = MxAssets::getImage (Asset::knobCapDark, diameter, diameter, scale);
        skin.lavaKnobBackplateImage = {};
    }

    juce::Graphics graphics (staticCache);
    graphics.addTransform (juce::AffineTransform::scale (scale));
    const auto bounds = juce::Rectangle<float> (
        0.0f, 0.0f, static_cast<float> (diameter), static_cast<float> (diameter));
    const auto centre = bounds.getCentre();
    const auto radius = bounds.getWidth() * 0.5f;

    const auto hasLavaBackplate = skin.isLava && skin.lavaKnobBackplateImage.isValid();
    const auto bodyInset = skin.isLava ? 0.5f : 0.0f;
    const auto bodyRadius = radius - bodyInset;
    const juce::Rectangle<float> outerBounds (
        centre.x - bodyRadius, centre.y - bodyRadius,
        bodyRadius * 2.0f, bodyRadius * 2.0f);
    if (hasLavaBackplate)
    {
        graphics.drawImage (skin.lavaKnobBackplateImage, bounds);
    }
    else if (skin.isLava)
    {
        const auto rimHighlight = MxSkin::lavaEmber.withAlpha (0.32f);
        graphics.setGradientFill (juce::ColourGradient (
            rimHighlight, centre.x, outerBounds.getY(),
            skin.rimDark, centre.x, outerBounds.getBottom(), false));
        graphics.fillEllipse (outerBounds);
        graphics.setColour (skin.grooveDark);
        graphics.drawEllipse (outerBounds.reduced (0.5f), 1.0f);
    }

    if (skin.isLava && ! hasLavaBackplate)
    {
        const auto arcRadius = lavaKnobArcRadius (static_cast<float> (diameter));
        const auto channelPath = detail::knobValueArcPath (centre, arcRadius, 1.0f);
        const auto arcThickness = lavaArcThicknessForDiameter (
            static_cast<float> (diameter));
        const auto sizeScale = static_cast<float> (diameter) / 72.0f;
        const auto channelWidth = arcThickness + 3.0f * sizeScale;
        graphics.setColour (juce::Colours::black.withAlpha (0.84f));
        graphics.strokePath (channelPath, juce::PathStrokeType (
            channelWidth + 1.2f, juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));
        graphics.setColour (skin.lavaTrackToken);
        graphics.strokePath (channelPath, juce::PathStrokeType (
            channelWidth, juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));

        for (const auto radiusOffset : { -channelWidth * 0.5f - 0.65f,
                                         channelWidth * 0.5f + 0.65f })
        {
            const auto bezel = detail::knobValueArcPath (
                centre, arcRadius + radiusOffset, 1.0f);
            graphics.setColour (radiusOffset < 0.0f
                ? MxSkin::lavaCore.withAlpha (0.26f)
                : skin.grooveDark.withAlpha (0.90f));
            graphics.strokePath (bezel, juce::PathStrokeType (
                0.8f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }

    }

    if (skin.isLava)
    {
        const auto arcRadius = lavaKnobArcRadius (static_cast<float> (diameter));
        for (const auto proportion : { 0.0f, 1.0f })
        {
            const auto angle = radiansForKnobAngle (knobAngle (proportion));
            const auto markerExtent = 4.0f * static_cast<float> (diameter) / 72.0f;
            const auto inner = pointOnCircle (centre, arcRadius - markerExtent, angle);
            const auto outer = pointOnCircle (centre, arcRadius + markerExtent, angle);
            graphics.setColour (proportion == 0.0f
                ? MxSkin::lavaCore.withAlpha (0.88f)
                : MxSkin::lavaOrange.withAlpha (0.82f));
            graphics.drawLine (inner.x, inner.y, outer.x, outer.y,
                               juce::jmax (0.55f, 1.1f
                                   * static_cast<float> (diameter) / 72.0f));
        }
    }

    const auto capRadius = skin.isLava
        ? lavaKnobCapRadius (static_cast<float> (diameter))
        : bodyRadius * 0.70f;
    const juce::Rectangle<float> capBounds (
        centre.x - capRadius, centre.y - capRadius,
        capRadius * 2.0f, capRadius * 2.0f);
    if (skin.capImage.isValid() && hasLavaBackplate)
    {
        graphics.drawImage (skin.capImage, bounds);
    }
    else if (! skin.isLava)
    {
        const auto capTop = juce::Colour (0xff272b33).interpolatedWith (skin.capTint, 0.15f);
        const auto capBottom = juce::Colour (0xff15171c).interpolatedWith (skin.capTint, 0.15f);
        graphics.setGradientFill (juce::ColourGradient (
            capTop, centre.x, capBounds.getY(),
            capBottom, centre.x, capBounds.getBottom(), false));
        graphics.fillEllipse (capBounds);
        graphics.setColour (skin.panelBorder.brighter (0.45f));
        graphics.drawEllipse (capBounds.reduced (0.5f), 1.0f);
        juce::Path topHighlight;
        topHighlight.addCentredArc (
            centre.x, centre.y, capRadius - 1.5f, capRadius - 1.5f, 0.0f,
            -juce::MathConstants<float>::pi * 0.42f,
            juce::MathConstants<float>::pi * 0.42f, true);
        graphics.setColour (juce::Colours::white.withAlpha (0.14f));
        graphics.strokePath (topHighlight, juce::PathStrokeType (1.0f));
        return;
    }
    else if (skin.capImage.isValid())
    {
        juce::Path capClip;
        capClip.addEllipse (capBounds);
        juce::Graphics::ScopedSaveState saveState (graphics);
        graphics.reduceClipRegion (capClip);
        graphics.drawImage (skin.capImage, capBounds);
        const auto capHighlight = skin.isLava
            ? MxSkin::lavaOrange.withAlpha (0.05f)
            : juce::Colours::white.withAlpha (0.16f);
        const auto capLowlight = skin.isLava
            ? MxSkin::lavaEmber.withAlpha (0.025f)
            : juce::Colours::white.withAlpha (0.10f);
        graphics.setGradientFill (juce::ColourGradient (
            capHighlight, capBounds.getX(), capBounds.getY(),
            juce::Colours::transparentBlack, capBounds.getRight(),
            capBounds.getBottom(), false));
        graphics.fillEllipse (capBounds);
        graphics.setGradientFill (juce::ColourGradient (
            capLowlight, capBounds.getRight(),
            capBounds.getBottom(), juce::Colours::transparentBlack,
            capBounds.getX(), capBounds.getY(), false));
        graphics.fillEllipse (capBounds);
        if (skin.isLava)
        {
            graphics.setColour (juce::Colours::black.withAlpha (0.42f));
            graphics.fillEllipse (capBounds);
        }
    }

    if (skin.isLava && diameter >= 48 && ! hasLavaBackplate)
    {
        constexpr int knurlCount = 48;
        for (int tooth = 0; tooth < knurlCount; ++tooth)
        {
            const auto angle = juce::MathConstants<float>::twoPi
                             * static_cast<float> (tooth) / knurlCount;
            const auto outer = pointOnCircle (centre, capRadius - 0.45f, angle);
            const auto inner = pointOnCircle (centre, capRadius - 1.7f, angle);
            graphics.setColour (tooth % 2 == 0
                ? MxSkin::lavaCore.withAlpha (0.24f)
                : MxSkin::lavaEmber.withAlpha (0.35f));
            graphics.drawLine (inner.x, inner.y, outer.x, outer.y, 0.45f);
        }
    }

    if (! hasLavaBackplate)
    {
        graphics.setColour (skin.isLava ? MxSkin::lavaEmber.withAlpha (0.55f)
                                        : skin.grooveLight.withAlpha (0.72f));
        graphics.drawEllipse (capBounds.reduced (0.5f), 1.0f);
    }

    for (int groove = 0; groove < 3 && ! hasLavaBackplate; ++groove)
    {
        const auto inset = 2.0f + static_cast<float> (groove) * 1.8f;
        graphics.setColour (skin.grooveDark.withAlpha (0.24f));
        graphics.drawEllipse (capBounds.reduced (inset), 0.55f);
        graphics.setColour (skin.isLava ? MxSkin::lavaOrange.withAlpha (0.12f)
                                        : skin.grooveLight.withAlpha (0.42f));
        graphics.drawEllipse (capBounds.reduced (inset + 0.8f), 0.45f);
    }

    if (! skin.isLava)
        return;
    const auto tickCount = diameter <= 40 ? 12 : 24;
    const auto tickCentreRadius = radius * 0.90f;
    {
        for (int tick = 0; tick <= tickCount; ++tick)
        {
            const auto proportion = static_cast<float> (tick) / tickCount;
            const auto angle = radiansForKnobAngle (knobAngle (proportion));
            const auto major = tick % (diameter <= 40 ? 3 : 6) == 0;
            const auto outer = pointOnCircle (centre, tickCentreRadius, angle);
            const auto inner = pointOnCircle (
                centre, tickCentreRadius - (major ? radius * 0.085f : radius * 0.045f),
                angle);
            graphics.setColour (
                skin.metalKnobTickColour.withAlpha (major ? 0.96f : 0.72f));
            graphics.drawLine (inner.x, inner.y, outer.x, outer.y,
                               major ? 1.2f : 0.8f);
        }
    }

}

void MxKnob::resized()
{
    const auto knobExtent = juce::roundToInt (static_cast<float> (diameter)
        * (standardPluginStyle ? MxLayoutTokens::pluginKnobVisualScale : 1.22f));
    const auto labelHeight = standardPluginStyle
        ? MxLayoutTokens::pluginKnobLabelHeight : 18;
    const auto valueHeight = valueField.isVisible()
        ? standardPluginStyle ? MxLayoutTokens::pluginKnobValueHeight : 17
        : 0;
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
        const auto sliderY = knobCentreY >= 0
            ? knobCentreY - knobExtent / 2 : labelHeight + labelGap;
        slider.setBounds ((getWidth() - knobExtent) / 2, sliderY,
                          knobExtent, knobExtent);
        valueField.setBounds (0, sliderY + knobExtent,
                              getWidth(), valueHeight);
    }
    rebuildShadowCache();
    rebuildStaticCache();
}

void MxKnob::rebuildShadowCache()
{
    const auto radius = static_cast<float> (diameter) * 0.5f
                      * (skin.isLava ? 1.0f : 0.70f);
    const auto blur = juce::jmax (1.0f, radius * 0.16f);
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
