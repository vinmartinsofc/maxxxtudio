#include "ThemeKnobSlider.h"
#include "Theme.h"
#include "Icons.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr std::array<std::pair<double, double>, 7> mixerFaderCurve {{
    { 0.00, -60.0 }, { 0.08, -48.0 }, { 0.25, -24.0 }, { 0.45, -12.0 },
    { 0.60, -6.0 }, { 0.75, 0.0 }, { 1.00, 6.0 }
}};

enum class MixerFaderOrientation { Vertical, Horizontal };
enum class MixerFaderState { Normal, Hover, Drag };

constexpr float mixerVerticalCapWidth = 22.0f;
constexpr float mixerVerticalCapHeight = 26.0f;
constexpr float mixerHorizontalCapWidth = 12.0f;
constexpr float mixerHorizontalCapHeight = 16.0f;
constexpr float mixerVerticalSlotWidth = 8.0f;
constexpr float mixerHorizontalSlotHeight = 6.0f;
constexpr int mixerVerticalRidgeCount = 5;
constexpr int mixerHorizontalRidgeCount = 3;

void drawMixerFaderSlot (juce::Graphics& g, juce::Rectangle<float> slot)
{
    if (slot.isEmpty())
        return;

    const float radius = std::min (slot.getWidth(), slot.getHeight()) * 0.5f;
    g.setColour (theme::background().darker (0.58f));
    g.fillRoundedRectangle (slot, radius);
    g.setColour (theme::border().darker (0.5f));
    g.drawRoundedRectangle (slot.reduced (0.5f), std::max (0.5f, radius - 0.5f), 1.0f);
    g.setColour (theme::border().darker (0.65f));
    g.drawVerticalLine (juce::roundToInt (slot.getX()),
                        slot.getY() + radius, slot.getBottom() - radius);
    g.drawHorizontalLine (juce::roundToInt (slot.getY()),
                          slot.getX() + radius, slot.getRight() - radius);
    g.setColour (theme::border().brighter (0.35f));
    g.drawVerticalLine (juce::roundToInt (slot.getRight() - 1.0f),
                        slot.getY() + radius, slot.getBottom() - radius);
    g.drawHorizontalLine (juce::roundToInt (slot.getBottom() - 1.0f),
                          slot.getX() + radius, slot.getRight() - radius);
}

void drawMixerFaderCap (juce::Graphics& g, float centreX, float centreY,
                        MixerFaderOrientation orientation, MixerFaderState state)
{
    const bool vertical = orientation == MixerFaderOrientation::Vertical;
    const float capWidth = vertical ? mixerVerticalCapWidth : mixerHorizontalCapWidth;
    const float capHeight = vertical ? mixerVerticalCapHeight : mixerHorizontalCapHeight;
    const auto snap = [] (float value) { return std::round (value); };
    const juce::Rectangle<float> cap (
        snap (centreX - capWidth * 0.5f), snap (centreY - capHeight * 0.5f),
        capWidth, capHeight);
    const float brightness = state == MixerFaderState::Drag ? 0.12f
                           : state == MixerFaderState::Hover ? 0.08f : 0.0f;

    juce::DropShadow (theme::background().darker (0.8f).withAlpha (0.5f),
                      2, { 0, 2 }).drawForRectangle (g, cap.toNearestInt());

    const auto metalMid = theme::ThemeColors::text_secondary;
    juce::ColourGradient body (
        metalMid.brighter (0.36f + brightness), cap.getX(), cap.getY(),
        metalMid.darker (0.30f).brighter (brightness),
        cap.getX(), cap.getBottom(), false);
    body.addColour (0.5, metalMid.brighter (brightness));
    g.setGradientFill (body);
    g.fillRoundedRectangle (cap, 3.0f);

    const auto ridgeBright = metalMid.brighter (0.72f).withAlpha (0.46f);
    const auto ridgeDark = theme::border().darker (0.42f).withAlpha (0.72f);
    if (vertical)
    {
        const float left = snap (cap.getX() + 2.0f);
        const float right = snap (cap.getRight() - 2.0f);
        const float ridgeWidth = std::max (1.0f, right - left);
        const float bandHeight = (cap.getHeight() - 6.0f)
                               / static_cast<float> (mixerVerticalRidgeCount);
        for (int ridge = 0; ridge < mixerVerticalRidgeCount; ++ridge)
        {
            const float ridgeY = snap (cap.getY() + 3.0f
                + static_cast<float> (ridge) * bandHeight);
            const float separatorY = snap (ridgeY + bandHeight - 1.0f);
            g.setColour (ridgeBright.withAlpha (ridge % 2 == 0 ? 0.48f : 0.34f));
            g.fillRect (left, ridgeY, ridgeWidth, 1.0f);
            g.setColour (theme::background().withAlpha (0.16f));
            g.fillRect (left, ridgeY + 1.0f, ridgeWidth,
                        std::max (0.0f, bandHeight - 2.0f));
            g.setColour (ridgeDark);
            g.fillRect (left, separatorY, ridgeWidth, 1.0f);
        }

        g.setColour (metalMid.brighter (0.72f));
        g.fillRect (left, snap (cap.getCentreY()), ridgeWidth, 1.0f);
    }
    else
    {
        const float top = snap (cap.getY() + 2.0f);
        const float bottom = snap (cap.getBottom() - 2.0f);
        const float ridgeHeight = std::max (1.0f, bottom - top);
        const float bandWidth = (cap.getWidth() - 4.0f)
                              / static_cast<float> (mixerHorizontalRidgeCount);
        for (int ridge = 0; ridge < mixerHorizontalRidgeCount; ++ridge)
        {
            const float ridgeX = snap (cap.getX() + 2.0f
                + static_cast<float> (ridge) * bandWidth);
            const float separatorX = snap (ridgeX + bandWidth - 1.0f);
            g.setColour (ridgeBright.withAlpha (ridge % 2 == 0 ? 0.48f : 0.34f));
            g.fillRect (ridgeX, top, 1.0f, ridgeHeight);
            g.setColour (ridgeDark);
            g.fillRect (separatorX, top, 1.0f, ridgeHeight);
        }

        g.setColour (metalMid.brighter (0.72f));
        g.fillRect (snap (cap.getCentreX()), top, 1.0f, ridgeHeight);
    }

    g.setColour (theme::border().darker (0.5f));
    g.drawRoundedRectangle (cap.reduced (0.5f), 3.0f, 1.0f);
}

double faderPositionForDecibels (double decibels)
{
    decibels = std::clamp (decibels, mixerFaderCurve.front().second,
                           mixerFaderCurve.back().second);
    for (std::size_t i = 1; i < mixerFaderCurve.size(); ++i)
    {
        const auto [rightPosition, rightDb] = mixerFaderCurve[i];
        if (decibels <= rightDb)
        {
            const auto [leftPosition, leftDb] = mixerFaderCurve[i - 1];
            const double proportion = (decibels - leftDb) / (rightDb - leftDb);
            return leftPosition + proportion * (rightPosition - leftPosition);
        }
    }

    return 1.0;
}

double decibelsForFaderPosition (double position)
{
    position = std::clamp (position, mixerFaderCurve.front().first,
                           mixerFaderCurve.back().first);
    for (std::size_t i = 1; i < mixerFaderCurve.size(); ++i)
    {
        const auto [rightPosition, rightDb] = mixerFaderCurve[i];
        if (position <= rightPosition)
        {
            const auto [leftPosition, leftDb] = mixerFaderCurve[i - 1];
            const double proportion = (position - leftPosition)
                                    / (rightPosition - leftPosition);
            return leftDb + proportion * (rightDb - leftDb);
        }
    }

    return 6.0;
}

class SelectAllSliderLabel final : public juce::Label
{
public:
    SelectAllSliderLabel() : juce::Label ({}, {}) {}

protected:
    void editorShown (juce::TextEditor* textEditor) override
    {
        if (textEditor != nullptr)
        {
            textEditor->setSelectAllWhenFocused (true);
            textEditor->selectAll();
            juce::Component::SafePointer<juce::TextEditor> safeEditor (textEditor);
            juce::MessageManager::callAsync ([safeEditor]
            {
                if (safeEditor != nullptr)
                    safeEditor->selectAll();
            });
        }
    }
};

void drawThemeKnob (juce::Graphics& g, juce::Rectangle<float> bounds,
                    double minimum, double maximum, double value,
                    double centreValue, bool bipolar, bool enabled, bool highlighted,
                    juce::Colour accentColour, double fullScaleValue)
{
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight()) - 1.0f;
    if (diameter <= 0.0f || maximum <= minimum)
        return;

    const float radius = diameter * 0.5f;
    const juce::Point<float> centre (bounds.getCentreX(), bounds.getCentreY());
    constexpr float radiansPerDegree = juce::MathConstants<float>::pi / 180.0f;
    constexpr float startAngle = -135.0f * radiansPerDegree;
    constexpr float rotaryRange = 270.0f * radiansPerDegree;
    const float bodyRadius = radius * 0.70f;
    const float rimRadius = bodyRadius * 1.08f;
    juce::ColourGradient rimGradient (theme::ThemeColors::bg_surface_active, centre,
                                      theme::ThemeColors::bg_canvas,
                                      { centre.x, centre.y + rimRadius }, true);
    g.setGradientFill (rimGradient);
    g.fillEllipse (centre.x - rimRadius, centre.y - rimRadius,
                   rimRadius * 2.0f, rimRadius * 2.0f);
    g.setColour (theme::ThemeColors::text_primary.withAlpha (0.055f));
    g.drawEllipse (centre.x - rimRadius, centre.y - rimRadius,
                   rimRadius * 2.0f, rimRadius * 2.0f, 0.8f);

    juce::ColourGradient bodyGradient (theme::ThemeColors::bg_surface_active, centre,
                                       theme::ThemeColors::bg_surface,
                                       { centre.x, centre.y + bodyRadius }, true);
    g.setGradientFill (bodyGradient);
    g.fillEllipse (centre.x - bodyRadius, centre.y - bodyRadius,
                   bodyRadius * 2.0f, bodyRadius * 2.0f);
    g.setColour (theme::ThemeColors::text_primary.withAlpha (0.08f));
    g.drawEllipse (centre.x - bodyRadius, centre.y - bodyRadius,
                   bodyRadius * 2.0f, bodyRadius * 2.0f, 0.8f);

    constexpr int knurlCount = 32;
    for (int index = 0; index < knurlCount; ++index)
    {
        const float angle = juce::MathConstants<float>::twoPi
                          * static_cast<float> (index) / static_cast<float> (knurlCount);
        const float innerRadius = rimRadius * 0.88f;
        const float outerRadius = rimRadius * 0.97f;
        const auto colour = theme::ThemeColors::text_primary.withAlpha (index % 2 == 0 ? 0.075f : 0.025f);
        g.setColour (colour);
        g.drawLine (centre.x + std::sin (angle) * innerRadius,
                    centre.y - std::cos (angle) * innerRadius,
                    centre.x + std::sin (angle) * outerRadius,
                    centre.y - std::cos (angle) * outerRadius, 0.7f);
    }

    value = std::clamp (value, minimum, maximum);
    centreValue = std::clamp (centreValue, minimum, maximum);
    double proportion = bipolar
        ? value <= centreValue
            ? 0.5 * (value - minimum) / std::max (1.0e-9, centreValue - minimum)
            : 0.5 + 0.5 * (value - centreValue) / std::max (1.0e-9, maximum - centreValue)
        : (value - minimum) / (maximum - minimum);
    bool overFullScale = false;
    if (std::isfinite (fullScaleValue) && fullScaleValue > minimum)
    {
        overFullScale = value > fullScaleValue;
        proportion = std::clamp ((value - minimum) / (fullScaleValue - minimum), 0.0, 1.0);
    }
    const float topAngle = startAngle + static_cast<float> (proportion) * rotaryRange;
    const float arcRadius = radius * 0.86f;
    const float trackThickness = std::max (2.0f, diameter * 0.052f);
    const float activeThickness = std::max (2.2f, diameter * 0.058f)
                                * (highlighted && enabled ? 1.3f : 1.0f);
    const juce::Colour activeColour = enabled && overFullScale
        ? theme::ThemeColors::transport_record
        : enabled
        ? highlighted ? accentColour.brighter (0.12f) : accentColour
        : theme::textTertiary();

    const auto drawArcSegments = [&g, &centre] (float fromAngle, float toAngle,
                                                float arcRadius, float thickness,
                                                juce::Colour colour)
    {
        const float span = toAngle - fromAngle;
        const int segmentCount = std::max (12, juce::roundToInt (
            std::abs (span) * arcRadius / 0.8f));
        juce::Path arc;
        for (int segment = 0; segment <= segmentCount; ++segment)
        {
            const float angle = fromAngle + span * static_cast<float> (segment)
                                           / static_cast<float> (segmentCount);
            const juce::Point<float> point (centre.x + std::sin (angle) * arcRadius,
                                            centre.y - std::cos (angle) * arcRadius);
            if (segment == 0)
                arc.startNewSubPath (point);
            else
                arc.lineTo (point);
        }
        g.setColour (colour);
        g.strokePath (arc, juce::PathStrokeType (thickness,
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    drawArcSegments (startAngle, startAngle + rotaryRange, arcRadius, trackThickness,
                     theme::ThemeColors::pill_inactive_bg);

    const float centreProportion = static_cast<float> (
        (centreValue - minimum) / (maximum - minimum));
    const float activeStart = bipolar
        ? startAngle + centreProportion * rotaryRange : startAngle;
    if (std::abs (topAngle - activeStart) > 0.001f)
    {
        drawArcSegments (std::min (activeStart, topAngle),
                         std::max (activeStart, topAngle), arcRadius, activeThickness,
                         activeColour.withAlpha (highlighted && enabled ? 0.96f : 0.82f));
    }

    const float indicatorStart = bodyRadius * 0.35f;
    const float indicatorEnd = bodyRadius * 0.78f;
    g.setColour (enabled ? theme::text().withAlpha (0.88f)
                         : theme::textTertiary().withAlpha (0.75f));
    juce::Path indicator;
    indicator.startNewSubPath (centre.x + std::sin (topAngle) * indicatorStart,
                               centre.y - std::cos (topAngle) * indicatorStart);
    indicator.lineTo (centre.x + std::sin (topAngle) * indicatorEnd,
                      centre.y - std::cos (topAngle) * indicatorEnd);
    g.strokePath (indicator, juce::PathStrokeType (
        std::max (1.5f, diameter * 0.04f),
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.fillEllipse (centre.x - 1.5f, centre.y - 1.5f, 3.0f, 3.0f);
}

void drawPrecisionMixerKnob (juce::Graphics& g, juce::Rectangle<float> bounds,
                             float proportion, float originProportion,
                             bool bipolar, bool enabled, bool highlighted,
                             juce::Colour accentColour)
{
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight()) - 1.0f;
    if (diameter <= 4.0f)
        return;

    const float radius = diameter * 0.5f;
    const auto centre = bounds.getCentre();
    constexpr float startAngle = -juce::MathConstants<float>::pi * 0.75f;
    constexpr float endAngle = juce::MathConstants<float>::pi * 0.75f;
    const float clamped = std::clamp (proportion, 0.0f, 1.0f);
    const float clampedOrigin = std::clamp (originProportion, 0.0f, 1.0f);
    const float angle = startAngle + clamped * (endAngle - startAngle);
    const float originAngle = startAngle + clampedOrigin * (endAngle - startAngle);

    const float tickRadius = radius * 0.94f;
    const float arcRadius = radius * 0.78f;
    const float capRadius = std::max (4.5f, radius * 0.66f);

    // Subtle recessed halo groove
    juce::Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                            startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff121418));
    g.strokePath (trackArc, juce::PathStrokeType (
        1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto precisionBlue = accentColour.getAlpha() > 0
        ? accentColour : juce::Colour (0xff38bdf8);
    const float activeMin = bipolar ? std::min (originAngle, angle) : startAngle;
    const float activeMax = bipolar ? std::max (originAngle, angle) : angle;
    const float minProp = bipolar ? std::min (clampedOrigin, clamped) : 0.0f;
    const float maxProp = bipolar ? std::max (clampedOrigin, clamped) : clamped;

    if (enabled && std::abs (activeMax - activeMin) >= 0.02f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                activeMin, activeMax, true);
        g.setColour (precisionBlue.withAlpha (highlighted ? 0.96f : 0.85f));
        g.strokePath (valueArc, juce::PathStrokeType (
            1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 11-dot perimeter tick ring matching Matte Studio Graphite Precision
    constexpr int tickCount = 11;
    const auto litDotColour = precisionBlue.interpolatedWith (juce::Colours::white, 0.35f);
    for (int i = 0; i < tickCount; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (tickCount - 1);
        const bool lit = enabled && t >= minProp - 0.025f && t <= maxProp + 0.025f;
        const float tickAngle = startAngle + t * (endAngle - startAngle);
        const float tx = centre.x + std::sin (tickAngle) * tickRadius;
        const float ty = centre.y - std::cos (tickAngle) * tickRadius;
        const float dotSize = (i == 0 || i == 5 || i == 10)
            ? std::clamp (diameter * 0.056f, 1.8f, 2.5f)
            : std::clamp (diameter * 0.044f, 1.4f, 1.9f);
        g.setColour (lit ? litDotColour.withAlpha (highlighted ? 1.0f : 0.95f)
                         : theme::textDim().withAlpha (0.55f));
        g.fillEllipse (tx - dotSize * 0.5f, ty - dotSize * 0.5f, dotSize, dotSize);
    }

    // Matte satin dark graphite knob cap
    const juce::Rectangle<float> capRect (
        centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (capRect.translated (0.0f, 1.0f));
    juce::ColourGradient capGrad (
        juce::Colour (highlighted ? 0xff2d323b : 0xff272b33), capRect.getX(), capRect.getY(),
        juce::Colour (0xff15171c), capRect.getX(), capRect.getBottom(), false);
    g.setGradientFill (capGrad);
    g.fillEllipse (capRect);
    g.setColour (highlighted ? precisionBlue.withAlpha (0.85f)
                             : theme::ThemeColors::border_subtle.brighter (0.42f));
    g.drawEllipse (capRect, 1.0f);

    juce::Path topHighlight;
    topHighlight.addCentredArc (centre.x, centre.y, capRadius - 1.2f, capRadius - 1.2f, 0.0f,
                                -juce::MathConstants<float>::pi * 0.42f,
                                juce::MathConstants<float>::pi * 0.42f, true);
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.strokePath (topHighlight, juce::PathStrokeType (0.9f));

    // White pointer line
    const float px = centre.x + std::sin (angle) * (capRadius - 2.0f);
    const float py = centre.y - std::cos (angle) * (capRadius - 2.0f);
    const float ix = centre.x + std::sin (angle) * (capRadius * 0.24f);
    const float iy = centre.y - std::cos (angle) * (capRadius * 0.24f);
    g.setColour (enabled ? juce::Colour (0xfff1f5f9) : theme::textDim());
    g.drawLine (ix, iy, px, py, std::clamp (diameter * 0.042f, 1.3f, 1.8f));
}

void drawAppTickBox (juce::Graphics& g, juce::Rectangle<float> bounds,
                     bool ticked, bool enabled, bool highlighted, bool down)
{
    juce::ignoreUnused (highlighted);
    const bool active = ticked || down;
    g.setColour (theme::ThemeColors::buttonBackground (active)
                     .withMultipliedAlpha (enabled ? 1.0f : 0.4f));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (theme::ThemeColors::buttonBorder (active));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    if (ticked)
    {
        juce::Path check;
        check.startNewSubPath (bounds.getX() + bounds.getWidth() * 0.20f,
                               bounds.getY() + bounds.getHeight() * 0.52f);
        check.lineTo (bounds.getX() + bounds.getWidth() * 0.43f,
                      bounds.getY() + bounds.getHeight() * 0.74f);
        check.lineTo (bounds.getX() + bounds.getWidth() * 0.82f,
                      bounds.getY() + bounds.getHeight() * 0.25f);
        g.setColour (theme::ThemeColors::buttonForeground (active)
                         .withMultipliedAlpha (enabled ? 1.0f : 0.4f));
        g.strokePath (check, juce::PathStrokeType (1.8f,
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}
}

MixerFaderSlider::MixerFaderSlider()
    : trackColour (theme::accent())
{
    setSliderStyle (juce::Slider::LinearVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setScrollWheelEnabled (true);
}

void MixerPanSlider::setTrackColour (juce::Colour colour)
{
    if (trackColour == colour)
        return;

    trackColour = colour;
    setColour (juce::Slider::rotarySliderFillColourId, colour);
    repaint();
}

KnobWithLabel::KnobWithLabel()
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setDoubleClickReturnValue (true, 0.0);
    setScrollWheelEnabled (true);

    caption.setJustificationType (juce::Justification::centred);
    caption.setColour (juce::Label::textColourId, theme::textTertiary());
    caption.setFont (Fonts::label (Fonts::TextTokens::controlLabel));
    caption.setInterceptsMouseClicks (false, false);
    caption.setVisible (false);
    addAndMakeVisible (caption);

    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setColour (juce::Label::textColourId, theme::text());
    valueLabel.setColour (juce::Label::backgroundColourId, theme::ThemeColors::bg_surface);
    valueLabel.setColour (juce::Label::outlineColourId, theme::ThemeColors::transparent);
    valueLabel.setFont (Fonts::mono (Fonts::TextTokens::valueText));
    valueLabel.setEditable (true, true, false);
    valueLabel.setVisible (false);
    valueLabel.onEditorHide = [this]
    {
        const double enteredValue = valueLabel.getText().getDoubleValue();
        if (std::isfinite (enteredValue))
            setValue (enteredValue, juce::sendNotificationSync);
        updateValueLabel();
    };
    addAndMakeVisible (valueLabel);
    addListener (this);
}

KnobWithLabel::~KnobWithLabel()
{
    removeListener (this);
}

void KnobWithLabel::setLabelText (juce::String label)
{
    caption.setText (label, juce::dontSendNotification);
    caption.setVisible (label.isNotEmpty());
    resized();
}

void KnobWithLabel::setValueFormatter (std::function<juce::String (double)> formatter)
{
    valueFormatter = std::move (formatter);
    valueLabel.setVisible (static_cast<bool> (valueFormatter));
    updateValueLabel();
    resized();
}

void KnobWithLabel::resized()
{
    const int captionHeight = caption.isVisible() ? 14 : 0;
    const int valueHeight = valueLabel.isVisible() ? 16 : 0;
    caption.setBounds (getLocalBounds().removeFromTop (captionHeight));
    valueLabel.setBounds (getLocalBounds().removeFromBottom (valueHeight));
}

void KnobWithLabel::sliderValueChanged (juce::Slider*)
{
    updateValueLabel();
}

void KnobWithLabel::updateValueLabel()
{
    if (valueFormatter)
        valueLabel.setText (valueFormatter (getValue()), juce::dontSendNotification);
}

void MixerFaderSlider::setTrackColour (juce::Colour colour)
{
    if (trackColour == colour)
        return;

    trackColour = colour;
    scaleCache = {};
    repaint();
}

float MixerFaderSlider::getCapHeight() const noexcept
{
    return std::max (1.0f, std::min (mixerVerticalCapHeight,
                                    static_cast<float> (getHeight()) * 0.25f));
}

double MixerFaderSlider::normalisedPositionForDecibels (double decibels)
{
    return faderPositionForDecibels (decibels);
}

double MixerFaderSlider::decibelsForNormalisedPosition (double position)
{
    return decibelsForFaderPosition (position);
}

juce::NormalisableRange<double> MixerFaderSlider::decibelRange (double maximumDb)
{
    maximumDb = std::clamp (maximumDb, -59.9, 6.0);
    // Keep each channel's existing gain limit; channels below +6 dB simply stop before the scale's top.
    return {
        -60.0, maximumDb,
        [] (double, double, double position)
        {
            return decibelsForNormalisedPosition (position);
        },
        [] (double, double, double decibels)
        {
            return normalisedPositionForDecibels (decibels);
        },
        [] (double minimum, double maximum, double decibels)
        {
            return juce::jlimit (minimum, maximum, std::round (decibels * 10.0) / 10.0);
        }
    };
}

void MixerFaderSlider::drawCachedScale (juce::Graphics& g)
{
    updateScaleCache();
    g.drawImageWithin (scaleCache, 0, 0, getWidth(), getHeight(),
                       juce::RectanglePlacement::stretchToFit);
}

void MixerFaderSlider::updateScaleCache()
{
    const auto surfaceColour = theme::control();
    const auto borderColour = theme::border();
    const auto backgroundColour = theme::background();
    const auto scaleTextColour = theme::text();
    const auto scaleMutedColour = theme::textDim();
    const float scale = std::max (0.5f, juce::Component::getApproximateScaleFactorForComponent (this));
    const int imageWidth = std::max (1, juce::roundToInt (static_cast<float> (getWidth()) * scale));
    const int imageHeight = std::max (1, juce::roundToInt (static_cast<float> (getHeight()) * scale));

    if (scaleCache.isValid() && scaleCache.getWidth() == imageWidth
        && scaleCache.getHeight() == imageHeight && cachedTrackColour == trackColour
        && cachedSurfaceColour == surfaceColour && cachedBorderColour == borderColour
        && cachedBackgroundColour == backgroundColour
        && cachedScaleTextColour == scaleTextColour
        && cachedScaleMutedColour == scaleMutedColour)
        return;

    scaleCache = juce::Image (juce::Image::ARGB, imageWidth, imageHeight, true);
    juce::Graphics cacheGraphics (scaleCache);
    cacheGraphics.addTransform (juce::AffineTransform::scale (scale));

    const float width = static_cast<float> (getWidth());
    const float height = static_cast<float> (getHeight());
    const float capHeight = getCapHeight();
    const float centreX = width * 0.68f;
    constexpr float railWidth = mixerVerticalSlotWidth;
    const float top = capHeight * 0.5f;
    const float bottom = height - top;
    const float railX = std::round (centreX - railWidth * 0.5f);
    const float railTop = std::round (top);
    const float railBottom = std::round (bottom);
    const juce::Rectangle<float> rail (railX, railTop, railWidth,
                                       std::max (0.0f, railBottom - railTop));
    drawMixerFaderSlot (cacheGraphics, rail);

    constexpr std::array<double, 13> tickValues {
        -60.0, -48.0, -36.0, -30.0, -24.0, -18.0, -12.0,
        -9.0, -6.0, -3.0, 0.0, 3.0, 6.0
    };
    constexpr std::array<double, 7> labelledValues {
        -60.0, -36.0, -24.0, -12.0, -6.0, 0.0, 6.0
    };
    const std::array<double, 9> labelCandidates {
        getMaximum(), 6.0, 0.0, -6.0, -12.0, -24.0, -36.0, -60.0, getMinimum()
    };
    std::array<double, 9> shownLabels {};
    std::array<int, 9> shownLabelYs {};
    int shownLabelCount = 0;
    const auto positionY = [bottom, top, this] (double decibels)
    {
        return juce::roundToInt (bottom - static_cast<float> (
            normalisedPositionForDecibels (decibels)) * (bottom - top));
    };
    const auto addLabel = [&] (double decibels)
    {
        if (decibels < getMinimum() || decibels > getMaximum())
            return;
        for (int i = 0; i < shownLabelCount; ++i)
            if (shownLabels[static_cast<std::size_t> (i)] == decibels)
                return;
        shownLabels[static_cast<std::size_t> (shownLabelCount)] = decibels;
        shownLabelYs[static_cast<std::size_t> (shownLabelCount)] = positionY (decibels);
        ++shownLabelCount;
    };
    for (const double decibels : labelCandidates)
        if (decibels == 0.0 || decibels == getMinimum()
            || (decibels == 6.0 && getMaximum() >= 6.0))
            addLabel (decibels);

    for (const double decibels : labelCandidates)
    {
        if (decibels < getMinimum() || decibels > getMaximum())
            continue;
        bool alreadyShown = false;
        for (int i = 0; i < shownLabelCount; ++i)
            alreadyShown = alreadyShown
                || shownLabels[static_cast<std::size_t> (i)] == decibels;
        if (alreadyShown)
            continue;

        const int y = positionY (decibels);
        bool spaced = true;
        for (int i = 0; i < shownLabelCount; ++i)
            spaced = spaced && std::abs (y - shownLabelYs[static_cast<std::size_t> (i)]) >= 14;
        if (spaced)
            addLabel (decibels);
    }

    const float tickStart = rail.getX() - 10.0f;
    const float tickEnd = rail.getX() - 2.0f;
    const int labelRight = juce::roundToInt (tickStart - 3.0f);
    std::array<int, 13> drawnTickYs {};
    int drawnTickCount = 0;
    for (const double decibels : tickValues)
    {
        if (decibels < getMinimum() || decibels > getMaximum())
            continue;
        if (std::find (labelledValues.begin(), labelledValues.end(), decibels)
            == labelledValues.end())
            continue;
        drawnTickYs[static_cast<std::size_t> (drawnTickCount++)] = positionY (decibels);
    }

    for (const double decibels : tickValues)
    {
        if (decibels < getMinimum() || decibels > getMaximum())
            continue;

        const int y = positionY (decibels);
        const bool major = std::find (labelledValues.begin(), labelledValues.end(),
                                      decibels) != labelledValues.end()
                        || decibels == getMaximum();
        if (! major)
        {
            bool spaced = true;
            for (int i = 0; i < drawnTickCount; ++i)
                spaced = spaced
                    && std::abs (y - drawnTickYs[static_cast<std::size_t> (i)]) >= 5;
            if (! spaced)
                continue;
            drawnTickYs[static_cast<std::size_t> (drawnTickCount++)] = y;
        }
        const bool zero = decibels == 0.0;
        const float length = zero ? 10.0f : major ? 8.0f : 4.0f;
        cacheGraphics.setColour (zero ? scaleTextColour
                                      : scaleMutedColour.withAlpha (major ? 0.78f : 0.42f));
        cacheGraphics.fillRect (tickEnd - length, static_cast<float> (y),
                                length, 1.0f);

        bool showLabel = false;
        for (int i = 0; i < shownLabelCount; ++i)
            showLabel = showLabel
                || shownLabels[static_cast<std::size_t> (i)] == decibels;
        if (showLabel)
        {
            const auto label = (decibels > 0.0 ? "+" : "")
                             + juce::String (static_cast<int> (decibels));
            cacheGraphics.setColour (zero ? scaleTextColour : scaleMutedColour);
            cacheGraphics.setFont (Fonts::mono (11.0f));
            cacheGraphics.drawFittedText (label,
                juce::Rectangle<int> (0, y - 6, labelRight, 12),
                juce::Justification::centredRight, 1);
        }
    }

    cachedTrackColour = trackColour;
    cachedSurfaceColour = surfaceColour;
    cachedBorderColour = borderColour;
    cachedBackgroundColour = backgroundColour;
    cachedScaleTextColour = scaleTextColour;
    cachedScaleMutedColour = scaleMutedColour;
}

MaxxLookAndFeel::MaxxLookAndFeel()
{
    const auto bodyTypeface = Fonts::body (14.0f).getTypeface();
    if (bodyTypeface != nullptr)
        setDefaultSansSerifTypeface (bodyTypeface);

    refreshThemeColors();
}

void MaxxLookAndFeel::refreshThemeColors()
{
    setColourScheme ({ theme::background(), theme::panel(), theme::panel(),
                       theme::border(), theme::text(), theme::control(),
                       theme::text(), theme::accent(), theme::text() });
    setColour (juce::ResizableWindow::backgroundColourId, theme::background());
    setColour (juce::BubbleComponent::backgroundColourId, theme::background().darker (0.55f));
    setColour (juce::BubbleComponent::outlineColourId, theme::border());
    setColour (juce::TextButton::buttonColourId, theme::ThemeColors::pill_inactive_bg);
    setColour (juce::TextButton::buttonOnColourId, theme::ThemeColors::pill_active_bg);
    setColour (juce::TextButton::textColourOffId, theme::ThemeColors::pill_inactive_fg);
    setColour (juce::TextButton::textColourOnId, theme::ThemeColors::pill_active_fg);
    setColour (juce::TooltipWindow::backgroundColourId, theme::background().darker (0.55f));
    setColour (juce::TooltipWindow::textColourId, theme::text());
    setColour (juce::TooltipWindow::outlineColourId, theme::border());
    setColour (juce::AlertWindow::backgroundColourId, theme::panel());
    setColour (juce::AlertWindow::textColourId, theme::text());
    setColour (juce::AlertWindow::outlineColourId, theme::ThemeColors::transparent);
    setColour (juce::ComboBox::backgroundColourId, theme::ThemeColors::pill_inactive_bg);
    setColour (juce::ComboBox::textColourId, theme::text());
    setColour (juce::ComboBox::outlineColourId, theme::ThemeColors::transparent);
    setColour (juce::TextEditor::backgroundColourId, theme::control());
    setColour (juce::TextEditor::textColourId, theme::text());
    setColour (juce::TextEditor::outlineColourId, theme::ThemeColors::transparent);
    setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
    setColour (juce::TextEditor::highlightColourId, theme::accent().withAlpha (0.35f));
    setColour (juce::PopupMenu::backgroundColourId, theme::panel());
    setColour (juce::PopupMenu::textColourId, theme::text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::hover());
    setColour (juce::PopupMenu::highlightedTextColourId, theme::text());
    setColour (juce::Slider::thumbColourId, theme::accent());
    setColour (juce::Slider::trackColourId, theme::accent());
    setColour (juce::Slider::rotarySliderOutlineColourId, theme::controlBorder());
}

juce::Font MaxxLookAndFeel::getTextButtonFont (juce::TextButton& button, int buttonHeight)
{
    const auto height = juce::LookAndFeel_V4::getTextButtonFont (button, buttonHeight).getHeight();
    return juce::Font (withDefaultMetrics (Fonts::label (height)));
}

juce::Font MaxxLookAndFeel::getAlertWindowTitleFont()
{
    const auto height = juce::LookAndFeel_V4::getAlertWindowTitleFont().getHeight();
    return juce::Font (withDefaultMetrics (Fonts::heading (height)));
}

juce::Font MaxxLookAndFeel::getAlertWindowMessageFont()
{
    const auto height = juce::LookAndFeel_V4::getAlertWindowMessageFont().getHeight();
    return juce::Font (withDefaultMetrics (Fonts::body (height)));
}

juce::Font MaxxLookAndFeel::getAlertWindowFont()
{
    const auto height = juce::LookAndFeel_V4::getAlertWindowFont().getHeight();
    return juce::Font (withDefaultMetrics (Fonts::body (height)));
}

juce::Font MaxxLookAndFeel::getPopupMenuFont()
{
    const auto height = juce::LookAndFeel_V4::getPopupMenuFont().getHeight();
    return juce::Font (withDefaultMetrics (Fonts::body (height)));
}

juce::Font MaxxLookAndFeel::getMenuBarFont (juce::MenuBarComponent& menuBar, int itemIndex,
                                            const juce::String& itemText)
{
    const auto height = juce::LookAndFeel_V4::getMenuBarFont (menuBar, itemIndex, itemText).getHeight();
    return juce::Font (withDefaultMetrics (Fonts::label (height)));
}

juce::Font MaxxLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    const auto height = juce::LookAndFeel_V4::getComboBoxFont (box).getHeight();
    return juce::Font (withDefaultMetrics (Fonts::label (height)));
}

int MaxxLookAndFeel::getTabButtonBestWidth (juce::TabBarButton& button, int tabDepth)
{
    return juce::LookAndFeel_V4::getTabButtonBestWidth (button, tabDepth) + 12;
}

juce::Font MaxxLookAndFeel::getLabelFont (juce::Label& label)
{
    const auto currentFont = label.getFont();
    const auto size = currentFont.getHeight();
    const auto monoTypeface = Fonts::mono (size).getTypeface();
    if (monoTypeface != nullptr && currentFont.getTypefacePtr() == monoTypeface)
        return size >= Fonts::TextTokens::valueText
            ? currentFont : juce::Font (Fonts::mono (Fonts::TextTokens::valueText));

    const auto style = currentFont.getStyleFlags();
    const auto options = (style & juce::Font::bold) != 0
        ? Fonts::strong (size) : Fonts::label (size);
    return juce::Font (withDefaultMetrics (options));
}

juce::Font MaxxLookAndFeel::getSliderPopupFont (juce::Slider& slider)
{
    juce::ignoreUnused (slider);
    return juce::Font (withDefaultMetrics (Fonts::mono (11.0f)));
}

void MaxxLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text,
                                   int width, int height)
{
    const auto bounds = juce::Rectangle<float> (0.5f, 0.5f,
        static_cast<float> (width) - 1.0f, static_cast<float> (height) - 1.0f);
    g.setColour (theme::background().darker (0.55f));
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (theme::border());
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    g.setColour (theme::text());
    g.setFont (juce::Font (withDefaultMetrics (Fonts::body (11.0f))));
    g.drawFittedText (text, 8, 3, width - 16, height - 6,
                      juce::Justification::centredLeft, 2);
}

juce::Font MaxxLookAndFeel::getTabButtonFont (juce::TabBarButton& button, float height)
{
    const auto fontHeight = juce::LookAndFeel_V4::getTabButtonFont (button, height).getHeight();
    return juce::Font (withDefaultMetrics (Fonts::label (fontHeight)));
}

juce::Font MaxxLookAndFeel::getSidePanelTitleFont (juce::SidePanel& panel)
{
    const auto height = juce::LookAndFeel_V4::getSidePanelTitleFont (panel).getHeight();
    return juce::Font (withDefaultMetrics (Fonts::heading (height)));
}

juce::Slider::SliderLayout MaxxLookAndFeel::getSliderLayout (juce::Slider& slider)
{
    auto layout = juce::LookAndFeel_V4::getSliderLayout (slider);
    if (auto* knob = dynamic_cast<KnobWithLabel*> (&slider);
        knob != nullptr && knob->hasVisibleLabels())
    {
        layout.sliderBounds = layout.sliderBounds
            .withTrimmedTop (knob->hasCaption() ? 14 : 0)
            .withTrimmedBottom (knob->hasValueDisplay() ? 16 : 0);
    }

    if (auto* fader = dynamic_cast<MixerFaderSlider*> (&slider);
        fader != nullptr && fader->getSliderStyle() == juce::Slider::LinearVertical)
    {
        const int inset = std::min (layout.sliderBounds.getHeight() / 2,
                                    juce::roundToInt (fader->getCapHeight() * 0.5f));
        layout.sliderBounds = layout.sliderBounds.withTrimmedTop (inset)
                                                   .withTrimmedBottom (inset);
    }
    return layout;
}

juce::MouseCursor MaxxLookAndFeel::getMouseCursorFor (juce::Component& component)
{
    if (dynamic_cast<juce::Button*> (&component) != nullptr
        || dynamic_cast<juce::ComboBox*> (&component) != nullptr)
        return juce::MouseCursor::PointingHandCursor;

    if (auto* slider = dynamic_cast<juce::Slider*> (&component))
    {
        switch (slider->getSliderStyle())
        {
            case juce::Slider::Rotary:
            case juce::Slider::RotaryHorizontalDrag:
            case juce::Slider::RotaryVerticalDrag:
            case juce::Slider::RotaryHorizontalVerticalDrag:
                return juce::MouseCursor::DraggingHandCursor;
            case juce::Slider::LinearVertical:
            case juce::Slider::LinearBarVertical:
                return juce::MouseCursor::UpDownResizeCursor;
            case juce::Slider::LinearHorizontal:
            case juce::Slider::LinearBar:
                return juce::MouseCursor::LeftRightResizeCursor;
            default:
                break;
        }
    }

    if (dynamic_cast<juce::TextEditor*> (&component) != nullptr)
        return juce::MouseCursor::IBeamCursor;

    if (dynamic_cast<juce::ScrollBar*> (&component) != nullptr)
        return juce::MouseCursor::DraggingHandCursor;

    return juce::LookAndFeel_V4::getMouseCursorFor (component);
}

void MaxxLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                            const juce::Colour&, bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const auto componentId = button.getComponentID();
    const bool isMuteButton = componentId == "mixer-track-mute" || componentId == "track-mute";
    const bool isSoloButton = componentId == "mixer-track-solo" || componentId == "track-solo";
    if (isMuteButton || isSoloButton)
    {
        const bool active = button.getToggleState();
        const auto semanticBase = isMuteButton ? theme::ThemeColors::mute
                                               : theme::ThemeColors::solo;
        juce::Colour top, bottom, border;
        if (active)
        {
            const float hoverBoost = highlighted ? 0.08f : 0.0f;
            top = semanticBase.brighter (0.14f + hoverBoost);
            bottom = semanticBase.darker (0.14f);
            border = semanticBase.brighter (0.28f);
        }
        else
        {
            top = theme::ThemeColors::pill_inactive_bg.brighter (highlighted ? 0.12f : 0.05f);
            bottom = down ? theme::ThemeColors::pill_active_bg
                          : theme::ThemeColors::pill_inactive_bg.darker (0.10f);
            border = highlighted ? theme::ThemeColors::pill_active_border
                                 : theme::ThemeColors::pill_inactive_border;
        }

        juce::ColourGradient face (top, bounds.getX(), bounds.getY(),
                                   bottom, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill (face);
        g.fillRoundedRectangle (bounds, 4.0f);
        g.setColour (border);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
        g.setColour ((active ? juce::Colours::white : theme::text()).withAlpha (active ? 0.22f : 0.08f));
        g.drawHorizontalLine (juce::roundToInt (bounds.getY() + 1.0f),
                              bounds.getX() + 3.0f, bounds.getRight() - 3.0f);
        return;
    }

    const bool active = button.getToggleState() || down;
    const bool isWorkspaceTab = componentId == "workspace-tab";
    const bool isInspectorToggle = componentId == "inspector-toggle";
    auto fill = theme::ThemeColors::buttonBackground (active);
    if (isWorkspaceTab && ! active)
        fill = theme::panel();
    if (! button.isEnabled())
        fill = theme::ThemeColors::pill_inactive_bg.withAlpha (0.4f);

    const float radius = isWorkspaceTab ? 5.0f : theme::controlRadius;
    const auto top = fill.brighter (highlighted && button.isEnabled() ? 0.10f : 0.04f);
    const auto bottom = fill.darker (down ? 0.02f : 0.07f);
    juce::ColourGradient face (top, bounds.getX(), bounds.getY(),
                               bottom, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (face);
    g.fillRoundedRectangle (bounds, radius);

    const auto borderColour = isInspectorToggle && active
        ? theme::accent().withAlpha (0.80f)
        : (highlighted && button.isEnabled()
            ? theme::ThemeColors::buttonBorder (active).brighter (0.18f)
            : theme::ThemeColors::buttonBorder (active));
    g.setColour (borderColour);
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    if (button.isEnabled())
    {
        g.setColour (theme::text().withAlpha (active ? 0.14f : 0.06f));
        g.drawHorizontalLine (juce::roundToInt (bounds.getY() + 1.0f),
                              bounds.getX() + 3.0f, bounds.getRight() - 3.0f);
    }

    if (isWorkspaceTab && button.getToggleState())
    {
        g.setColour (theme::accent().withAlpha (0.95f));
        g.fillRoundedRectangle (bounds.getX() + 5.0f, bounds.getBottom() - 2.5f,
                                std::max (4.0f, bounds.getWidth() - 10.0f), 2.5f, 1.25f);
    }
    else if (isInspectorToggle)
    {
        const float ledSize = 6.5f;
        const auto led = juce::Rectangle<float> (
            bounds.getX() + 7.0f, bounds.getCentreY() - ledSize * 0.5f, ledSize, ledSize);
        if (button.getToggleState() && button.isEnabled())
        {
            g.setColour (theme::accent().withAlpha (0.35f));
            g.fillEllipse (led.expanded (2.2f));
            g.setColour (theme::accent());
            g.fillEllipse (led);
        }
        else
        {
            g.setColour (theme::background().darker (0.25f));
            g.fillEllipse (led);
            g.setColour (theme::border());
            g.drawEllipse (led, 0.8f);
        }
    }
}

void MaxxLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                      bool highlighted, bool down)
{
    const auto componentId = button.getComponentID();
    const bool isMuteOrSolo = componentId == "mixer-track-mute"
        || componentId == "mixer-track-solo"
        || componentId == "track-mute"
        || componentId == "track-solo";
    if (isMuteOrSolo)
    {
        const bool active = button.getToggleState();
        const auto foreground = active
            ? juce::Colour (0xff0c0c0e)
            : (highlighted || down ? theme::text() : theme::textDim());
        const auto fontHeight = std::clamp (static_cast<float> (button.getHeight()) * 0.56f, 10.0f, 12.5f);
        g.setFont (Fonts::strong (fontHeight));
        g.setColour (foreground.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
        g.drawText (button.getButtonText(), button.getLocalBounds(),
                    juce::Justification::centred, true);
        return;
    }

    const bool active = button.getToggleState() || down;
    const auto foreground = theme::ThemeColors::buttonForeground (active);
    const auto font = getTextButtonFont (button, button.getHeight());
    g.setFont (font);
    g.setColour (foreground.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));

    const int yIndent = std::min (4, button.proportionOfHeight (0.3f));
    const int cornerSize = std::min (button.getHeight(), button.getWidth()) / 2;
    const int fontHeight = juce::roundToInt (font.getHeight() * 0.6f);
    const bool isInspectorToggle = componentId == "inspector-toggle";
    const int leftIndent = isInspectorToggle
        ? 16
        : std::min (fontHeight, 2 + cornerSize / (button.isConnectedOnLeft() ? 4 : 2));
    const int rightIndent = isInspectorToggle
        ? 6
        : std::min (fontHeight, 2 + cornerSize / (button.isConnectedOnRight() ? 4 : 2));
    const int textWidth = button.getWidth() - leftIndent - rightIndent;

    if (textWidth > 0)
        g.drawFittedText (button.getButtonText(), leftIndent, yIndent, textWidth,
                          button.getHeight() - yIndent * 2,
                          isInspectorToggle ? juce::Justification::centredLeft : juce::Justification::centred,
                          2);
}

void MaxxLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                        bool highlighted, bool down)
{
    const float boxSize = std::min (15.0f, static_cast<float> (button.getHeight() - 4));
    if (boxSize <= 0.0f)
        return;
    const auto box = juce::Rectangle<float> (1.0f,
        (static_cast<float> (button.getHeight()) - boxSize) * 0.5f, boxSize, boxSize);
    drawAppTickBox (g, box, button.getToggleState(), button.isEnabled(), highlighted, down);
    g.setColour (theme::ThemeColors::buttonForeground (
        button.getToggleState() || down).withMultipliedAlpha (
            button.isEnabled() ? 1.0f : 0.4f));
    g.setFont (theme::fontOptions (13.0f));
    g.drawFittedText (button.getButtonText(),
        juce::Rectangle<int> (static_cast<int> (box.getRight() + 7.0f), 0,
                              std::max (0, button.getWidth() - static_cast<int> (box.getRight()) - 9),
                              button.getHeight()),
        juce::Justification::centredLeft, 1);
}

void MaxxLookAndFeel::drawTabButton (juce::TabBarButton& button, juce::Graphics& g,
                                     bool, bool isMouseDown)
{
    const bool active = button.getToggleState() || isMouseDown;
    const auto bounds = button.getActiveArea().toFloat().reduced (0.5f);
    g.setColour (theme::ThemeColors::buttonBackground (active));
    g.fillRoundedRectangle (bounds, theme::controlRadius);
    g.setColour (theme::ThemeColors::buttonBorder (active));
    g.drawRoundedRectangle (bounds, theme::controlRadius, 1.0f);
    drawTabButtonText (button, g, false, isMouseDown);
}

void MaxxLookAndFeel::drawTabButtonText (juce::TabBarButton& button, juce::Graphics& g,
                                         bool, bool isMouseDown)
{
    const bool active = button.getToggleState() || isMouseDown;
    const auto area = button.getTextArea().toFloat();
    const auto orientation = button.getTabbedButtonBar().getOrientation();
    auto length = area.getWidth();
    auto depth = area.getHeight();
    if (button.getTabbedButtonBar().isVertical())
        std::swap (length, depth);

    g.setColour (theme::ThemeColors::buttonForeground (active)
                     .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
    g.setFont (getTabButtonFont (button, depth));
    auto transform = juce::AffineTransform();
    switch (orientation)
    {
        case juce::TabbedButtonBar::TabsAtLeft:
            transform = transform.rotated (-juce::MathConstants<float>::halfPi)
                                  .translated (area.getX(), area.getBottom());
            break;
        case juce::TabbedButtonBar::TabsAtRight:
            transform = transform.rotated (juce::MathConstants<float>::halfPi)
                                  .translated (area.getRight(), area.getY());
            break;
        case juce::TabbedButtonBar::TabsAtTop:
        case juce::TabbedButtonBar::TabsAtBottom:
            transform = transform.translated (area.getX(), area.getY());
            break;
        default:
            jassertfalse;
            break;
    }

    juce::Graphics::ScopedSaveState savedState (g);
    g.addTransform (transform);
    g.drawFittedText (button.getButtonText(),
        juce::Rectangle<int> (0, 0, juce::roundToInt (length), juce::roundToInt (depth)),
        juce::Justification::centred, 2);
}

void MaxxLookAndFeel::drawTickBox (juce::Graphics& g, juce::Component& component,
                                       float x, float y, float width, float height,
                                       bool ticked, bool enabled, bool highlighted, bool down)
{
    drawAppTickBox (g, { x, y, width, height }, ticked, enabled && component.isEnabled(),
                    highlighted, down);
}

void MaxxLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool down,
                                        int buttonX, int buttonY, int buttonWidth, int buttonHeight,
                                        juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.5f, 0.5f,
        static_cast<float> (width) - 1.0f, static_cast<float> (height) - 1.0f);
    const bool highlighted = box.isMouseOverOrDragging();
    theme::drawChromeSurface (g, bounds, 4.0f,
        down ? theme::pressed() : (highlighted ? theme::hover() : theme::control()));
    g.setColour (highlighted || down || box.hasKeyboardFocus (true)
        ? theme::border().brighter (0.28f)
        : theme::ThemeColors::border_subtle);
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    const auto chevronColour = ! box.isEnabled() ? theme::textTertiary()
        : highlighted || down || box.hasKeyboardFocus (true) ? theme::text()
                                                              : theme::textDim();
    icons::draw (g, icons::IconId::ChevronDown,
        juce::Rectangle<float> (static_cast<float> (buttonX) + static_cast<float> (buttonWidth) * 0.5f - 6.0f,
                                static_cast<float> (buttonY) + static_cast<float> (buttonHeight) * 0.5f - 6.0f,
                                12.0f, 12.0f),
        chevronColour, theme::accent(), false);
}

void MaxxLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPosition, float minSliderPosition,
                                            float maxSliderPosition,
                                            juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const auto faderState = slider.isMouseButtonDown() ? MixerFaderState::Drag
        : slider.isMouseOver() ? MixerFaderState::Hover : MixerFaderState::Normal;
    auto* fader = dynamic_cast<MixerFaderSlider*> (&slider);
    if (fader != nullptr && style == juce::Slider::LinearVertical)
    {
        fader->drawCachedScale (g);
        const float centreX = static_cast<float> (x) + static_cast<float> (width) * 0.68f;
        drawMixerFaderCap (g, centreX, sliderPosition,
                           MixerFaderOrientation::Vertical, faderState);
        return;
    }

    auto* pan = dynamic_cast<MixerPanSlider*> (&slider);
    const auto componentId = slider.getComponentID();
    const bool headerVolume = componentId == "header-fader-volume"
                           || (fader != nullptr && style == juce::Slider::LinearHorizontal);
    const bool headerPan = componentId == "header-fader-pan"
                        || (pan != nullptr && style == juce::Slider::LinearHorizontal);
    const bool headerSend = componentId == "header-fader-send";
    if (style == juce::Slider::LinearHorizontal
        && (headerVolume || headerPan || headerSend))
    {
        const float centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float trackLeft = static_cast<float> (x) + mixerHorizontalCapWidth * 0.5f;
        const float trackRight = static_cast<float> (x + width) - mixerHorizontalCapWidth * 0.5f;
        const juce::Rectangle<float> slot (
            trackLeft, centreY - mixerHorizontalSlotHeight * 0.5f,
            std::max (0.0f, trackRight - trackLeft), mixerHorizontalSlotHeight);
        drawMixerFaderSlot (g, slot);

        const auto activeFill = fader != nullptr ? fader->getTrackColour()
                              : pan != nullptr   ? pan->getTrackColour()
                                                 : slider.findColour (juce::Slider::trackColourId);
        if (activeFill.getAlpha() > 0 && slot.getWidth() > 2.0f)
        {
            const float fillLeft = headerPan
                ? std::min ((trackLeft + trackRight) * 0.5f, sliderPosition)
                : trackLeft + 1.0f;
            const float fillRight = headerPan
                ? std::max ((trackLeft + trackRight) * 0.5f, sliderPosition)
                : std::clamp (sliderPosition, trackLeft + 1.0f, trackRight - 1.0f);
            if (fillRight > fillLeft)
            {
                g.setColour (activeFill.withAlpha (slider.isEnabled() ? 0.62f : 0.25f));
                g.fillRoundedRectangle (fillLeft, slot.getY() + 1.5f,
                                        fillRight - fillLeft,
                                        std::max (1.0f, slot.getHeight() - 3.0f), 1.5f);
            }
        }

        const double range = slider.getMaximum() - slider.getMinimum();
        if (range > 0.0)
        {
            double referenceValue = 0.0;
            if (headerVolume && slider.getMinimum() >= 0.0)
                referenceValue = 1.0;
            const double proportion = std::clamp (
                slider.valueToProportionOfLength (referenceValue), 0.0, 1.0);
            const float markerX = headerPan
                ? (trackLeft + trackRight) * 0.5f
                : trackLeft + static_cast<float> (proportion) * (trackRight - trackLeft);
            g.setColour (theme::textDim().withAlpha (0.78f));
            g.drawVerticalLine (juce::roundToInt (markerX),
                                centreY - 5.0f, centreY + 5.0f);
        }

        drawMixerFaderCap (g, sliderPosition, centreY,
                           MixerFaderOrientation::Horizontal, faderState);
        return;
    }

    const bool vertical = style == juce::Slider::LinearVertical
                       || style == juce::Slider::LinearBarVertical;
    const bool bar = style == juce::Slider::LinearBar
                  || style == juce::Slider::LinearBarVertical;
    if (style != juce::Slider::LinearHorizontal && ! vertical
        && style != juce::Slider::LinearBar)
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPosition,
                                                 minSliderPosition, maxSliderPosition, style, slider);
        return;
    }

    const float thickness = bar ? 4.0f : vertical ? 4.0f : 2.5f;
    juce::Rectangle<float> track;
    juce::Rectangle<float> active;
    if (vertical)
    {
        const float centreX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float top = static_cast<float> (y) + (bar ? 1.0f : 5.0f);
        const float bottom = static_cast<float> (y + height) - (bar ? 1.0f : 5.0f);
        track = { centreX - thickness * 0.5f, top, thickness, std::max (0.0f, bottom - top) };
        active = { track.getX(), sliderPosition, thickness,
                   std::max (0.0f, bottom - sliderPosition) };
    }
    else
    {
        const float left = static_cast<float> (x) + (bar ? 1.0f : 5.0f);
        const float right = static_cast<float> (x + width) - (bar ? 1.0f : 5.0f);
        const float centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        track = { left, centreY - thickness * 0.5f, std::max (0.0f, right - left), thickness };
        active = { left, centreY - thickness * 0.5f,
                   std::clamp (sliderPosition - left, 0.0f, track.getWidth()), thickness };
    }

    const bool highlighted = slider.isMouseOverOrDragging();
    g.setColour (theme::border());
    g.fillRoundedRectangle (vertical ? track.expanded (1.5f, 0.0f) : track,
                            thickness * 0.5f);
    if (vertical && ! bar)
    {
        for (int tick = 0; tick <= 10; ++tick)
        {
            const float tickY = track.getY() + track.getHeight() * static_cast<float> (tick) / 10.0f;
            const float tickWidth = tick % 5 == 0 ? 4.0f : 2.0f;
            g.setColour (theme::textDim().withAlpha (tick % 5 == 0 ? 0.55f : 0.28f));
            g.drawHorizontalLine (juce::roundToInt (tickY),
                                  track.getCentreX() - tickWidth - 3.0f,
                                  track.getCentreX() - 3.0f);
        }
    }

    const auto activeColour = slider.isEnabled()
        ? slider.findColour (juce::Slider::thumbColourId) : theme::textDim();
    g.setColour (activeColour);
    g.fillRoundedRectangle (active, thickness * 0.5f);
    if (! bar)
    {
        if (vertical)
        {
            const float thumbWidth = std::max (
                1.0f, std::min (24.0f, static_cast<float> (width) - 2.0f));
            const auto thumb = juce::Rectangle<float> (
                track.getCentreX() - thumbWidth * 0.5f, sliderPosition - 4.0f,
                thumbWidth, 8.0f);
            if (highlighted && slider.isEnabled())
            {
                g.setColour (activeColour.withAlpha (0.08f));
                g.fillRoundedRectangle (thumb.expanded (5.0f, 4.0f), 5.0f);
                g.setColour (activeColour.withAlpha (0.18f));
                g.drawRoundedRectangle (thumb.expanded (2.0f, 1.5f), 4.0f, 2.0f);
            }
            theme::drawChromeSurface (g, thumb, 3.0f,
                                      slider.isEnabled() ? theme::panelLight() : theme::control());
            g.setColour (highlighted ? activeColour.brighter (0.18f) : activeColour);
            g.drawRoundedRectangle (thumb, 3.0f, 1.2f);
            g.setColour (theme::text().withAlpha (0.8f));
            g.drawHorizontalLine (juce::roundToInt (thumb.getCentreY()),
                                  thumb.getX() + 4.0f, thumb.getRight() - 4.0f);
        }
        else
        {
            const float thumbSize = 9.0f;
            const auto thumb = juce::Rectangle<float> (
                sliderPosition - thumbSize * 0.5f, track.getCentreY() - thumbSize * 0.5f,
                thumbSize, thumbSize);
            theme::drawChromeSurface (g, thumb, thumbSize * 0.5f,
                                      slider.isEnabled() ? theme::panelLight() : theme::control());
            g.setColour (highlighted ? activeColour.brighter (0.18f) : activeColour);
            g.drawEllipse (thumb, 1.0f);
        }
    }
}

void MaxxLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height,
                                             juce::TextEditor& editor)
{
    const auto bounds = juce::Rectangle<float> (0.5f, 0.5f,
        static_cast<float> (width) - 1.0f, static_cast<float> (height) - 1.0f);
    const auto outline = editor.hasKeyboardFocus (true)
        ? editor.findColour (juce::TextEditor::focusedOutlineColourId)
        : editor.findColour (juce::TextEditor::outlineColourId);
    g.setColour (outline);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);
}

void MaxxLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&,
                                         int x, int y, int width, int height, bool vertical,
                                         int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown)
{
    const float thickness = isMouseOver || isMouseDown ? 7.0f : 5.0f;
    const auto thumb = vertical
        ? juce::Rectangle<float> (static_cast<float> (x) + (static_cast<float> (width) - thickness) * 0.5f,
                                  static_cast<float> (thumbStart), thickness,
                                  static_cast<float> (thumbSize))
        : juce::Rectangle<float> (static_cast<float> (thumbStart),
                                  static_cast<float> (y) + (static_cast<float> (height) - thickness) * 0.5f,
                                  static_cast<float> (thumbSize), thickness);
    g.setColour ((isMouseOver || isMouseDown ? theme::accent() : theme::controlBorder())
                     .withAlpha (isMouseDown ? 1.0f : isMouseOver ? 0.85f : 0.75f));
    g.fillRoundedRectangle (thumb, thickness * 0.5f);
}

juce::Label* MaxxLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = new SelectAllSliderLabel();
    label->setJustificationType (juce::Justification::centred);
    label->setKeyboardType (juce::TextInputTarget::decimalKeyboard);
    label->setFont (juce::Font (withDefaultMetrics (Fonts::mono (label->getFont().getHeight()))));

    const bool isLinearBar = slider.getSliderStyle() == juce::Slider::LinearBar
                          || slider.getSliderStyle() == juce::Slider::LinearBarVertical;
    label->setColour (juce::Label::textColourId,
                      slider.findColour (juce::Slider::textBoxTextColourId));
    label->setColour (juce::Label::backgroundColourId,
                      isLinearBar ? theme::ThemeColors::transparent
                                  : theme::background().darker (0.55f));
    label->setColour (juce::Label::outlineColourId,
                      theme::border());
    label->setColour (juce::TextEditor::textColourId,
                      slider.findColour (juce::Slider::textBoxTextColourId));
    label->setColour (juce::TextEditor::backgroundColourId,
                      theme::background().darker (0.55f)
                          .withAlpha (isLinearBar ? 0.7f : 1.0f));
    label->setColour (juce::TextEditor::outlineColourId,
                      theme::border());
    label->setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
    label->setColour (juce::TextEditor::highlightColourId,
                      theme::accent().withAlpha (0.35f));
    label->setColour (juce::TextEditor::highlightedTextColourId, theme::text());
    label->setColour (juce::CaretComponent::caretColourId, theme::text());
    return label;
}

void MaxxLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y,
                                             int width, int height, float,
                                             float, float, juce::Slider& slider)
{
    const juce::Rectangle<float> knobBounds (
        static_cast<float> (x), static_cast<float> (y),
        static_cast<float> (width), static_cast<float> (height));

    if (auto* fader = dynamic_cast<MixerFaderSlider*> (&slider))
    {
        const auto prop = static_cast<float> (
            fader->valueToProportionOfLength (fader->getValue()));
        drawPrecisionMixerKnob (g, knobBounds, prop, 0.0f, false,
                                slider.isEnabled(), slider.isMouseOverOrDragging(),
                                fader->getTrackColour());
        return;
    }

    if (auto* pan = dynamic_cast<MixerPanSlider*> (&slider))
    {
        const auto prop = static_cast<float> (
            pan->valueToProportionOfLength (pan->getValue()));
        drawPrecisionMixerKnob (g, knobBounds, prop, 0.5f, true,
                                slider.isEnabled(), slider.isMouseOverOrDragging(),
                                pan->getTrackColour());
        return;
    }

    if (slider.getComponentID() == "mixer-send-knob")
    {
        const auto prop = static_cast<float> (
            slider.valueToProportionOfLength (slider.getValue()));
        drawPrecisionMixerKnob (g, knobBounds, prop, 0.0f, false,
                                slider.isEnabled(), slider.isMouseOverOrDragging(),
                                slider.findColour (juce::Slider::rotarySliderFillColourId));
        return;
    }

    const double minimum = slider.getMinimum();
    const double maximum = slider.getMaximum();
    double centreValue = minimum + (maximum - minimum) * 0.5;
    bool bipolar = minimum < 0.0 && maximum > 0.0;
    double fullScaleValue = std::numeric_limits<double>::quiet_NaN();
    if (const auto* themed = dynamic_cast<const ThemeKnobSlider*> (&slider))
    {
        bipolar = themed->bipolar;
        fullScaleValue = themed->rotaryFullScaleValue;
        if (std::isfinite (themed->centreValue))
            centreValue = themed->centreValue;
        else if (bipolar)
            centreValue = 0.0;
    }

    drawThemeKnob (g, juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                              static_cast<float> (width), static_cast<float> (height)),
                   minimum, maximum, slider.getValue(), centreValue, bipolar,
                   slider.isEnabled(), slider.isMouseOverOrDragging(),
                   slider.findColour (juce::Slider::rotarySliderFillColourId),
                   fullScaleValue);
}
