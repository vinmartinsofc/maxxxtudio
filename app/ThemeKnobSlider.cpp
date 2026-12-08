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
    return std::max (1.0f, std::min (16.0f, static_cast<float> (getHeight()) * 0.08f));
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
    const float scale = std::max (0.5f, juce::Component::getApproximateScaleFactorForComponent (this));
    const int imageWidth = std::max (1, juce::roundToInt (static_cast<float> (getWidth()) * scale));
    const int imageHeight = std::max (1, juce::roundToInt (static_cast<float> (getHeight()) * scale));

    if (scaleCache.isValid() && scaleCache.getWidth() == imageWidth
        && scaleCache.getHeight() == imageHeight && cachedTrackColour == trackColour
        && cachedSurfaceColour == surfaceColour && cachedBorderColour == borderColour)
        return;

    scaleCache = juce::Image (juce::Image::ARGB, imageWidth, imageHeight, true);
    juce::Graphics cacheGraphics (scaleCache);
    cacheGraphics.addTransform (juce::AffineTransform::scale (scale));

    const float width = static_cast<float> (getWidth());
    const float height = static_cast<float> (getHeight());
    const float capHeight = getCapHeight();
    const float centreX = width * 0.68f;
    const float railWidth = std::min (6.0f, std::max (4.0f, width * 0.085f));
    const float top = capHeight * 0.5f;
    const float bottom = height - top;
    const juce::Rectangle<float> rail (centreX - railWidth * 0.5f, top,
                                       railWidth, std::max (0.0f, bottom - top));

    cacheGraphics.setColour (surfaceColour);
    cacheGraphics.fillRoundedRectangle (rail, railWidth * 0.5f);
    cacheGraphics.setColour (borderColour);
    cacheGraphics.drawRoundedRectangle (rail, railWidth * 0.5f, 0.8f);

    constexpr std::array<double, 5> tickValues { -48.0, -24.0, -12.0, -6.0, 0.0 };
    const float tickStart = centreX - railWidth * 0.5f - 6.0f;
    const float tickEnd = centreX - railWidth * 0.5f - 1.5f;
    for (const double decibels : tickValues)
    {
        if (decibels > getMaximum())
            continue;

        const double position = normalisedPositionForDecibels (decibels);
        const float y = bottom - static_cast<float> (position) * (bottom - top);
        cacheGraphics.setColour (borderColour.brighter (0.18f));
        cacheGraphics.drawHorizontalLine (juce::roundToInt (y), tickStart, tickEnd);
    }

    cachedTrackColour = trackColour;
    cachedSurfaceColour = surfaceColour;
    cachedBorderColour = borderColour;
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
    setColour (juce::BubbleComponent::backgroundColourId, theme::panel());
    setColour (juce::BubbleComponent::outlineColourId, theme::ThemeColors::transparent);
    setColour (juce::TextButton::buttonColourId, theme::ThemeColors::pill_inactive_bg);
    setColour (juce::TextButton::buttonOnColourId, theme::ThemeColors::pill_active_bg);
    setColour (juce::TextButton::textColourOffId, theme::ThemeColors::pill_inactive_fg);
    setColour (juce::TextButton::textColourOnId, theme::ThemeColors::pill_active_fg);
    setColour (juce::TooltipWindow::backgroundColourId, theme::panel());
    setColour (juce::TooltipWindow::textColourId, theme::text());
    setColour (juce::TooltipWindow::outlineColourId, theme::ThemeColors::transparent);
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
    const auto height = juce::LookAndFeel_V4::getSliderPopupFont (slider).getHeight();
    return juce::Font (withDefaultMetrics (Fonts::mono (height)));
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

    if (auto* fader = dynamic_cast<MixerFaderSlider*> (&slider))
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
                                            const juce::Colour&, bool, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool active = button.getToggleState() || down;
    const bool soloButton = button.getComponentID() == "track-solo";
    const bool muteButton = button.getComponentID() == "track-mute";
    const bool semanticActive = button.getToggleState() && (soloButton || muteButton);
    auto fill = theme::ThemeColors::buttonBackground (active);
    if (semanticActive)
        fill = button.findColour (juce::TextButton::buttonOnColourId, true);
    if (! button.isEnabled())
        fill = theme::ThemeColors::pill_inactive_bg.withAlpha (0.4f);
    const float radius = theme::controlRadius;
    g.setColour (fill);
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (theme::ThemeColors::buttonBorder (active));
    g.drawRoundedRectangle (bounds, radius, 1.0f);
}

void MaxxLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                      bool, bool down)
{
    const bool active = button.getToggleState() || down;
    const auto foreground = theme::ThemeColors::buttonForeground (active)
        .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f);
    const auto font = getTextButtonFont (button, button.getHeight());
    g.setFont (font);
    g.setColour (foreground);

    const int yIndent = std::min (4, button.proportionOfHeight (0.3f));
    const int cornerSize = std::min (button.getHeight(), button.getWidth()) / 2;
    const int fontHeight = juce::roundToInt (font.getHeight() * 0.6f);
    const int leftIndent = std::min (fontHeight,
        2 + cornerSize / (button.isConnectedOnLeft() ? 4 : 2));
    const int rightIndent = std::min (fontHeight,
        2 + cornerSize / (button.isConnectedOnRight() ? 4 : 2));
    const int textWidth = button.getWidth() - leftIndent - rightIndent;

    if (textWidth > 0)
        g.drawFittedText (button.getButtonText(), leftIndent, yIndent, textWidth,
                          button.getHeight() - yIndent * 2, juce::Justification::centred, 2);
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
    theme::drawChromeSurface (g, bounds, 4.0f, down ? theme::pressed() : theme::control());
    const bool highlighted = box.isMouseOverOrDragging();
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
    if (auto* fader = dynamic_cast<MixerFaderSlider*> (&slider))
    {
        fader->drawCachedScale (g);
        const float capHeight = fader->getCapHeight();
        const float capWidth = std::min (static_cast<float> (fader->getWidth()) * 0.42f,
                                         capHeight * 1.9f);
        const float centreX = static_cast<float> (fader->getWidth()) * 0.68f;
        const float railWidth = std::min (6.0f, std::max (4.0f,
            static_cast<float> (fader->getWidth()) * 0.085f));
        const float bottom = static_cast<float> (fader->getHeight()) - 1.0f;
        const float fillTop = juce::jlimit (static_cast<float> (y), bottom, sliderPosition);
        const juce::Rectangle<float> rail (centreX - railWidth * 0.5f, fillTop,
                                           railWidth, std::max (0.0f, bottom - fillTop));
        g.setColour (fader->getTrackColour().withAlpha (0.52f));
        g.fillRoundedRectangle (rail, railWidth * 0.5f);

        const juce::Rectangle<float> cap (centreX - capWidth * 0.5f,
                                          sliderPosition - capHeight * 0.5f,
                                          capWidth, capHeight);
        g.setColour (theme::background().withAlpha (0.4f));
        g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 3.0f);

        const bool highlighted = slider.isMouseOverOrDragging();
        const auto capFill = highlighted ? theme::ThemeColors::text_primary.brighter (0.04f)
                                         : theme::ThemeColors::text_secondary;
        juce::ColourGradient capGradient (capFill.brighter (0.08f), cap.getX(), cap.getY(),
                                          capFill.darker (0.16f), cap.getX(), cap.getBottom(), false);
        g.setGradientFill (capGradient);
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (theme::ThemeColors::text_primary.withAlpha (0.09f));
        g.drawRoundedRectangle (cap, 3.0f, 0.7f);

        g.setColour (theme::ThemeColors::bg_surface_active.withAlpha (0.55f));
        g.fillRoundedRectangle (cap.reduced (capWidth * 0.12f, capHeight * 0.28f),
                                1.0f);
        g.setColour (theme::ThemeColors::text_primary.withAlpha (0.68f));
        g.fillRect (cap.getX() + capWidth * 0.12f, cap.getCentreY() - 0.55f,
                    capWidth * 0.76f, 1.1f);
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
    juce::ignoreUnused (g, width, height, editor);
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
                                  : slider.findColour (juce::Slider::textBoxBackgroundColourId));
    label->setColour (juce::Label::outlineColourId,
                      slider.findColour (juce::Slider::textBoxOutlineColourId));
    label->setColour (juce::TextEditor::textColourId,
                      slider.findColour (juce::Slider::textBoxTextColourId));
    label->setColour (juce::TextEditor::backgroundColourId,
                      slider.findColour (juce::Slider::textBoxBackgroundColourId)
                          .withAlpha (isLinearBar ? 0.7f : 1.0f));
    label->setColour (juce::TextEditor::outlineColourId,
                      slider.findColour (juce::Slider::textBoxOutlineColourId));
    label->setColour (juce::TextEditor::highlightColourId,
                      slider.findColour (juce::Slider::textBoxHighlightColourId));
    return label;
}

void MaxxLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y,
                                             int width, int height, float,
                                             float, float, juce::Slider& slider)
{
    if (auto* pan = dynamic_cast<MixerPanSlider*> (&slider))
    {
        drawThemeKnob (g, { static_cast<float> (x), static_cast<float> (y),
                            static_cast<float> (width), static_cast<float> (height) },
                       pan->getMinimum(), pan->getMaximum(), pan->getValue(), 0.0,
                       true, slider.isEnabled(), slider.isMouseOverOrDragging(),
                       pan->getTrackColour(), std::numeric_limits<double>::quiet_NaN());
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
