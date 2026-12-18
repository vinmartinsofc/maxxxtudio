#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <limits>

class FineDragSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    bool fineDragUsed = false;
    bool restoreSnapToMouse = false;
    bool savedSnapToMouse = false;
    double fineDragProportion = 0.0;
    juce::Point<float> lastDragPos;
};

class ThemeKnobSlider : public FineDragSlider
{
public:
    using FineDragSlider::FineDragSlider;
    bool bipolar = false;
    double centreValue = std::numeric_limits<double>::quiet_NaN();
    double rotaryFullScaleValue = std::numeric_limits<double>::quiet_NaN();

    void setAccentColour (juce::Colour colour)
    {
        setColour (juce::Slider::rotarySliderFillColourId, colour);
    }
};

class KnobWithLabel : public ThemeKnobSlider, private juce::Slider::Listener
{
public:
    KnobWithLabel();
    ~KnobWithLabel() override;

    void setLabelText (juce::String);
    void setValueFormatter (std::function<juce::String (double)>);
    bool hasCaption() const noexcept { return caption.isVisible(); }
    bool hasValueDisplay() const noexcept { return valueLabel.isVisible(); }
    bool hasVisibleLabels() const noexcept { return hasCaption() || hasValueDisplay(); }
    void resized() override;

private:
    void sliderValueChanged (juce::Slider*) override;
    void updateValueLabel();

    juce::Label caption, valueLabel;
    std::function<juce::String (double)> valueFormatter;
};

class MixerFaderSlider final : public FineDragSlider
{
public:
    MixerFaderSlider();

    void setTrackColour (juce::Colour);
    juce::Colour getTrackColour() const noexcept { return trackColour; }
    float getCapHeight() const noexcept;
    void drawCachedScale (juce::Graphics&);
    static juce::NormalisableRange<double> decibelRange (double maximumDb);
    static double normalisedPositionForDecibels (double decibels);
    static double decibelsForNormalisedPosition (double position);

private:
    void updateScaleCache();

    juce::Colour trackColour;
    juce::Image scaleCache;
    juce::Colour cachedTrackColour, cachedSurfaceColour, cachedBorderColour;
    juce::Colour cachedBackgroundColour, cachedScaleTextColour, cachedScaleMutedColour;
};

class MixerPanSlider final : public FineDragSlider
{
public:
    void setTrackColour (juce::Colour colour);
    juce::Colour getTrackColour() const noexcept { return trackColour; }

private:
    juce::Colour trackColour;
};

class MaxxLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    MaxxLookAndFeel();
    void refreshThemeColors();

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    juce::Font getPopupMenuFont() override;
    juce::Font getMenuBarFont (juce::MenuBarComponent&, int itemIndex,
                               const juce::String& itemText) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    juce::Font getTabButtonFont (juce::TabBarButton&, float height) override;
    int getTabButtonBestWidth (juce::TabBarButton&, int tabDepth) override;
    juce::Font getSidePanelTitleFont (juce::SidePanel&) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int width, int height) override;

    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    juce::MouseCursor getMouseCursorFor (juce::Component&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&,
                         bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool highlighted, bool down) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&,
                        bool highlighted, bool down) override;
    void drawTabButtonText (juce::TabBarButton&, juce::Graphics&,
                            bool highlighted, bool down) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float width, float height,
                      bool ticked, bool enabled, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down,
                       int buttonX, int buttonY, int buttonWidth, int buttonHeight,
                       juce::ComboBox&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosition, float minSliderPosition, float maxSliderPosition,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height,
                                juce::TextEditor&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height,
                        bool vertical, int thumbStart, int thumbSize,
                        bool isMouseOver, bool isMouseDown) override;
    void drawTreeviewPlusMinusBox (juce::Graphics&, const juce::Rectangle<float>& area,
                                    juce::Colour backgroundColour, bool isOpen,
                                    bool isMouseOver) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosition, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
};
