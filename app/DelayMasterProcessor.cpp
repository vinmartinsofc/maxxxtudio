#include "DelayMasterProcessor.h"
#include "NativePluginUi.h"
#include "ThemeKnobSlider.h"
#include "Theme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr std::array<const char*, 13> divisions {
    "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
    "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16", "1/16 triplet", "1/32"
};
constexpr std::array<double, divisions.size()> divisionBeats {
    4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0,
    0.5, 0.75, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125
};

int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}

void addFloatParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                        const juce::String& id, const juce::String& name,
                        float minimum, float maximum, float initial,
                        juce::String label = {})
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (id, 1), name,
        juce::NormalisableRange<float> (minimum, maximum, 0.01f, 0.35f),
        initial, juce::AudioParameterFloatAttributes().withLabel (label)));
}

void addBoolParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                       const juce::String& id, const juce::String& name, bool initial = false)
{
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID (id, 1), name, initial));
}

juce::StringArray divisionNames()
{
    juce::StringArray result;
    for (const auto* name : divisions)
        result.add (name);
    return result;
}

juce::Font monoFont (float height)
{
    return juce::Font (juce::FontOptions (height).withName (
        juce::Font::getDefaultMonospacedFontName()));
}

class DelayMasterLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return monoFont (11.0f);
    }

    void drawRotarySlider (juce::Graphics& graphics, int x, int y, int width, int height,
                           float sliderPosition, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto size = static_cast<float> (std::min (width, height));
        if (size <= 0.0f)
            return;

        const auto centreX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const auto centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const auto radius = size * 0.46f;
        const auto valueAngle = rotaryStartAngle + sliderPosition * (rotaryEndAngle - rotaryStartAngle);
        const auto enabledAlpha = slider.isEnabled() ? 1.0f : 0.42f;
        const auto alert = slider.getName() == "feedback" && slider.getValue() > 100.0;
        const auto accent = alert ? juce::Colour (0xffef4444) : theme::accent();

        juce::Path track;
        track.addCentredArc (centreX, centreY, radius, radius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        graphics.setColour (juce::Colour (0xff35383e).withAlpha (enabledAlpha));
        graphics.strokePath (track, juce::PathStrokeType (2.5f));

        juce::Path progress;
        progress.addCentredArc (centreX, centreY, radius, radius, 0.0f,
                                rotaryStartAngle, valueAngle, true);
        graphics.setColour (accent.withAlpha (enabledAlpha));
        graphics.strokePath (progress, juce::PathStrokeType (3.0f));

        const auto bodyRadius = size * 0.325f;
        const juce::Rectangle<float> body (centreX - bodyRadius, centreY - bodyRadius,
                                           bodyRadius * 2.0f, bodyRadius * 2.0f);
        graphics.setGradientFill (juce::ColourGradient (
            juce::Colour (0xff555a61), body.getX(), body.getY(),
            juce::Colour (0xff202328), body.getRight(), body.getBottom(), false));
        graphics.fillEllipse (body);
        graphics.setColour (juce::Colour (0xff777d85).withAlpha (0.75f * enabledAlpha));
        graphics.drawEllipse (body.reduced (0.5f), 1.0f);

        const auto pointerInner = bodyRadius * 0.25f;
        const auto pointerOuter = bodyRadius * 0.78f;
        juce::Line<float> pointer (
            centreX + std::sin (valueAngle) * pointerInner,
            centreY - std::cos (valueAngle) * pointerInner,
            centreX + std::sin (valueAngle) * pointerOuter,
            centreY - std::cos (valueAngle) * pointerOuter);
        graphics.setColour (juce::Colour (0xfff5f2ea).withAlpha (enabledAlpha));
        graphics.drawLine (pointer, 2.2f);
        graphics.setColour (accent.withAlpha (enabledAlpha));
        graphics.fillEllipse (centreX - 2.0f, centreY - 2.0f, 4.0f, 4.0f);
    }

    void drawToggleButton (juce::Graphics& graphics, juce::ToggleButton& button,
                           bool highlighted, bool down) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        const auto active = button.getToggleState();
        const auto enabled = button.isEnabled();
        const auto face = theme::ThemeColors::buttonBackground (active);
        graphics.setColour (face.withAlpha (enabled ? 1.0f : 0.5f));
        graphics.fillRoundedRectangle (bounds, 7.0f);
        graphics.setColour (theme::ThemeColors::buttonBorder (active)
                                .withAlpha (highlighted || down ? 0.95f : 0.75f));
        graphics.drawRoundedRectangle (bounds, 7.0f, 1.0f);

        const auto led = juce::Rectangle<float> (bounds.getX() + 9.0f,
                                                 bounds.getCentreY() - 3.5f, 7.0f, 7.0f);
        graphics.setColour (active ? theme::accent() : theme::border());
        graphics.fillEllipse (led);
        if (active)
        {
            graphics.setColour (theme::accent().withAlpha (0.22f));
            graphics.fillEllipse (led.expanded (3.0f));
            graphics.setColour (theme::accent());
            graphics.fillEllipse (led);
        }

        graphics.setColour (theme::ThemeColors::buttonForeground (active)
                                .withAlpha (enabled ? 1.0f : 0.45f));
        graphics.setFont (monoFont (9.0f));
        graphics.drawText (button.getButtonText(),
                           bounds.withTrimmedLeft (23.0f).toNearestInt(),
                           juce::Justification::centredLeft, true);
    }

    void drawComboBox (juce::Graphics& graphics, int width, int height, bool down,
                       int, int, int, int, juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float> (0.5f, 0.5f,
                                                     static_cast<float> (width) - 1.0f,
                                                     static_cast<float> (height) - 1.0f);
        graphics.setColour (box.isEnabled() ? theme::control()
                                             : theme::control().withAlpha (0.5f));
        graphics.fillRoundedRectangle (bounds, 6.0f);
        graphics.setColour (down ? theme::accent() : theme::controlBorder());
        graphics.drawRoundedRectangle (bounds, 6.0f, 1.0f);
        juce::Path arrow;
        const auto cx = bounds.getRight() - 13.0f;
        const auto cy = bounds.getCentreY();
        arrow.startNewSubPath (cx - 3.0f, cy - 1.5f);
        arrow.lineTo (cx, cy + 1.5f);
        arrow.lineTo (cx + 3.0f, cy - 1.5f);
        graphics.setColour (juce::Colour (0xffb3b7bd));
        graphics.strokePath (arrow, juce::PathStrokeType (1.4f));
    }

    void drawButtonBackground (juce::Graphics& graphics, juce::Button& button,
                               const juce::Colour&, bool highlighted, bool down) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto face = button.getToggleState() ? theme::ThemeColors::buttonBackground (true)
                                            : theme::control();
        if (down)
            face = face.brighter (0.14f);
        else if (highlighted)
            face = face.brighter (0.08f);
        graphics.setColour (face);
        graphics.fillRoundedRectangle (bounds, 7.0f);
        graphics.setColour (highlighted || down ? theme::accent() : theme::border());
        graphics.drawRoundedRectangle (bounds, 7.0f, 1.0f);
    }

};

class StereoOutputMeter final : public juce::Component
{
public:
    void setLevels (std::array<float, 2> levelsDb, std::array<float, 2> heldDb)
    {
        levels = levelsDb;
        held = heldDb;
        repaint();
    }

    void paint (juce::Graphics& graphics) override
    {
        auto area = getLocalBounds().toFloat();
        graphics.setFont (monoFont (9.0f));
        const auto meterTop = 4.0f;
        const auto meterBottom = area.getBottom() - 16.0f;
        const auto meterHeight = meterBottom - meterTop;
        const auto yForDb = [=] (float db)
        {
            return meterBottom - juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * meterHeight;
        };

        for (const auto db : { -60, -36, -18, -12, -6, 0 })
        {
            const auto y = yForDb (static_cast<float> (db));
            graphics.setColour (theme::gridLine());
            graphics.drawHorizontalLine (static_cast<int> (y), 29.0f, area.getRight() - 3.0f);
            graphics.setColour (theme::textDim());
            graphics.drawText (juce::String (db),
                               0, static_cast<int> (y) - 6, 25, 12,
                               juce::Justification::centredRight);
        }

        const auto barWidth = juce::jmax (12.0f, (area.getWidth() - 49.0f) * 0.28f);
        const std::array<float, 2> barX { 36.0f, 36.0f + barWidth + 8.0f };
        for (std::size_t channel = 0; channel < levels.size(); ++channel)
        {
            const juce::Rectangle<float> lane (barX[channel], meterTop, barWidth, meterHeight);
            graphics.setColour (theme::background());
            graphics.fillRoundedRectangle (lane, 3.0f);

            const auto levelY = yForDb (levels[channel]);
            auto fill = juce::Rectangle<float> (lane.getX(), levelY, lane.getWidth(),
                                                 meterBottom - levelY);
            auto gradient = juce::ColourGradient (
                theme::meterColour (0.0f), fill.getX(), fill.getBottom(),
                theme::meterColour (1.0f), fill.getX(), fill.getY(), false);
            gradient.addColour (0.4, theme::meterColour (0.4f));
            gradient.addColour (0.8, theme::meterColour (0.8f));
            graphics.setGradientFill (gradient);
            graphics.fillRoundedRectangle (fill, 2.0f);

            const auto holdY = yForDb (held[channel]);
            graphics.setColour (held[channel] >= 0.0f ? theme::recording()
                                                       : theme::text());
            graphics.fillRect (lane.getX() - 1.0f, holdY - 1.0f, lane.getWidth() + 2.0f, 2.0f);
            graphics.setColour (theme::textDim());
            graphics.drawText (channel == 0 ? "L" : "R",
                               static_cast<int> (lane.getX()) - 1,
                               static_cast<int> (meterBottom) + 2,
                               static_cast<int> (lane.getWidth()) + 2, 12,
                               juce::Justification::centred);
        }
    }

private:
    std::array<float, 2> levels { -60.0f, -60.0f };
    std::array<float, 2> held { -60.0f, -60.0f };
};

class DelayMasterEditor final : public juce::AudioProcessorEditor,
                                private juce::Slider::Listener,
                                private juce::Timer
{
public:
    explicit DelayMasterEditor (DelayMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect), processor (effect), state (effect.getParameters())
    {
        setSize (1000, 620);
        setResizable (true, true);
        setResizeLimits (960, 600, 1440, 900);
        setBufferedToImage (true);
        setLookAndFeel (&lookAndFeel);

        addSlider ("delay_ms", "LEFT TIME", 26, 157, 112, 88);
        addSlider ("delay_right_ms", "RIGHT TIME", 150, 157, 112, 88);
        addSlider ("tempo_bpm", "TEMPO", 278, 128, 98, 110);
        addSlider ("feedback", "FEEDBACK", 480, 112, 126, 102);
        addSlider ("mod_depth", "DEPTH", 692, 120, 78, 105);
        addSlider ("mod_rate", "RATE", 778, 120, 78, 105);
        addSlider ("hp_hz", "HIGH PASS", 36, 363, 104, 112);
        addSlider ("lp_hz", "LOW PASS", 158, 363, 104, 112);
        addSlider ("mix", "WET / DRY", 500, 365, 108, 112);
        addSlider ("output_db", "OUTPUT", 628, 365, 108, 112);

        addCombo ("sync_mode", "TIME MODE", { "HOST", "BPM", "MILLISECONDS" },
                  26, 132, 156, 24);
        addCombo ("division_left", "LEFT GRID", divisionNames(), 26, 264, 150, 24);
        addCombo ("division_right", "RIGHT GRID", divisionNames(), 184, 264, 150, 24);
        addCombo ("mod_shape", "LFO", { "SINE", "TRIANGLE", "SQUARE" }, 694, 246, 160, 24);
        addCombo ("analog_mode", "COLOR", { "CLEAN", "WARM", "TAPE", "VALVE", "DUST" },
                  286, 400, 150, 26);

        addToggle ("dual", "DUAL TIME", 430, 220, 106, 25);
        addToggle ("ping_pong", "CROSS FEEDBACK", 538, 220, 116, 25);
        addToggle ("invert_left", "INVERT L", 430, 252, 98, 25);
        addToggle ("invert_right", "INVERT R", 534, 252, 102, 25);
        addToggle ("hp_enabled", "HP ACTIVE", 36, 484, 100, 25);
        addToggle ("lp_enabled", "LP ACTIVE", 158, 484, 100, 25);
        addToggle ("lofi", "LO-FI", 286, 472, 76, 25);
        addToggle ("filter_link", "LINK FILTERS", 366, 472, 100, 25);

        addAndMakeVisible (tapButton);
        tapButton.setButtonText ("TAP TEMPO");
        nativePluginUi::styleButton (tapButton);
        tapButton.onClick = [this] { tapTempo(); };
        addAndMakeVisible (preset);
        preset.addItem ("Init", 1);
        preset.addItem ("Short Room Slap", 2);
        preset.addItem ("Soft Tape", 3);
        preset.addItem ("Stereo Bounce", 4);
        preset.addItem ("Dark Dub", 5);
        preset.addItem ("Modulated Glass", 6);
        preset.addItem ("Long Bloom", 7);
        preset.setSelectedId (1, juce::dontSendNotification);
        nativePluginUi::styleComboBox (preset);
        preset.onChange = [this] { loadFactoryPreset (preset.getSelectedId() - 1); };
        addAndMakeVisible (resetButton);
        resetButton.setButtonText ("RESET");
        nativePluginUi::styleButton (resetButton);
        resetButton.onClick = [this] { loadFactoryPreset (0); };
        addAndMakeVisible (status);
        status.setColour (juce::Label::textColourId, nativePluginUi::subtitle);
        status.setFont (monoFont (10.0f));
        status.setJustificationType (juce::Justification::centredRight);
        outputMeter.setName ("output_meter");
        addAndMakeVisible (outputMeter);

        resized();
        updateSliderReadouts();
        startTimerHz (30);
    }

    ~DelayMasterEditor() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& graphics) override
    {
        graphics.setColour (theme::background());
        graphics.fillAll();
        graphics.setColour (theme::border());
        graphics.drawRect (getLocalBounds().toFloat().reduced (0.5f), 1.0f);
        const auto panels = getPanelBounds();
        for (const auto& panel : panels)
        {
            const auto area = panel.toFloat();
            graphics.setGradientFill (juce::ColourGradient (
                theme::panel().brighter (0.035f), area.getX(), area.getY(),
                theme::panel().darker (0.035f), area.getX(), area.getBottom(), false));
            graphics.fillRoundedRectangle (area, 10.0f);
            graphics.setColour (theme::border());
            graphics.drawRoundedRectangle (area.reduced (0.5f), 10.0f, 1.0f);
        }

        graphics.setColour (theme::accent());
        graphics.fillRoundedRectangle (juce::Rectangle<float> (20.0f, 21.0f, 3.0f, 24.0f), 1.5f);
        nativePluginUi::drawHeader (graphics, { 34, 13, 230, 38 },
                                    "DELAY MASTER", "STEREO ECHO ENGINE");

        constexpr std::array<const char*, 5> titles { "TIME", "REPEATS", "MOVEMENT", "TONE", "OUTPUT" };
        constexpr std::array<const char*, 5> details {
            "FREE, HOST OR TEMPO GRID", "FEEDBACK AND STEREO", "LFO MODULATION",
            "SHAPE THE ECHO RETURNS", "LEVEL AND STEREO METER"
        };
        for (std::size_t index = 0; index < panels.size(); ++index)
        {
            const auto heading = panels[index].reduced (12, 8).withHeight (36);
            graphics.setColour (theme::accent());
            graphics.fillRoundedRectangle (juce::Rectangle<float> (
                static_cast<float> (heading.getX()), static_cast<float> (heading.getY() + 4),
                3.0f, 20.0f), 1.5f);
            nativePluginUi::drawHeader (graphics, heading.withTrimmedLeft (10),
                                        titles[index], details[index]);
        }
    }

    void resized() override
    {
        const auto panels = getPanelBounds();
        const auto time = panels[0];
        const auto repeats = panels[1];
        const auto movement = panels[2];
        const auto tone = panels[3];
        const auto output = panels[4];

        preset.setBounds (getWidth() - 455, 20, 178, 28);
        tapButton.setBounds (getWidth() - 267, 20, 128, 28);
        resetButton.setBounds (getWidth() - 129, 20, 98, 28);
        status.setBounds (getWidth() - 455, 49, 420, 18);

        setSliderBounds ("delay_ms", { time.getX() + 12, time.getY() + 70, 108, 116 });
        setSliderBounds ("delay_right_ms", { time.getX() + 128, time.getY() + 70, 108, 116 });
        setSliderBounds ("tempo_bpm", { time.getRight() - 122, time.getY() + 70, 108, 116 });
        setComboBounds ("sync_mode", { time.getX() + 14, time.getY() + 43, 172, 25 });
        setComboBounds ("division_left", { time.getX() + 14, time.getY() + 215,
                                           (time.getWidth() - 40) / 2, 26 });
        setComboBounds ("division_right", { time.getX() + 26 + (time.getWidth() - 40) / 2,
                                            time.getY() + 215, (time.getWidth() - 40) / 2, 26 });

        setSliderBounds ("feedback", { repeats.getX() + 12, repeats.getY() + 56, 128, 132 });
        setToggleBounds ("dual", { repeats.getX() + 12, repeats.getY() + 190, 112, 27 });
        setToggleBounds ("ping_pong", { repeats.getX() + 130, repeats.getY() + 190,
                                        repeats.getWidth() - 142, 27 });
        setToggleBounds ("invert_left", { repeats.getX() + 12, repeats.getY() + 222,
                                          (repeats.getWidth() - 32) / 2, 27 });
        setToggleBounds ("invert_right", { repeats.getX() + 20 + (repeats.getWidth() - 32) / 2,
                                           repeats.getY() + 222, (repeats.getWidth() - 32) / 2, 27 });

        setSliderBounds ("mod_depth", { movement.getX() + 10, movement.getY() + 60, 98, 128 });
        setSliderBounds ("mod_rate", { movement.getX() + 116, movement.getY() + 60, 98, 128 });
        setComboBounds ("mod_shape", { movement.getX() + 12, movement.getY() + 215,
                                       movement.getWidth() - 24, 26 });

        setSliderBounds ("hp_hz", { tone.getX() + 10, tone.getY() + 52, 110, 128 });
        setSliderBounds ("lp_hz", { tone.getX() + 128, tone.getY() + 52, 110, 128 });
        setToggleBounds ("hp_enabled", { tone.getX() + 10, tone.getY() + 186, 110, 27 });
        setToggleBounds ("lp_enabled", { tone.getX() + 128, tone.getY() + 186, 110, 27 });
        setComboBounds ("analog_mode", { tone.getX() + 258, tone.getY() + 70,
                                         tone.getWidth() - 274, 27 });
        setToggleBounds ("lofi", { tone.getX() + 258, tone.getY() + 122, 104, 27 });
        setToggleBounds ("filter_link", { tone.getX() + 258, tone.getY() + 155,
                                          tone.getWidth() - 274, 27 });

        setSliderBounds ("mix", { output.getX() + 12, output.getY() + 54, 108, 132 });
        setSliderBounds ("output_db", { output.getX() + 128, output.getY() + 54, 108, 132 });
        outputMeter.setBounds (output.getX() + 255, output.getY() + 48,
                               output.getWidth() - 269, juce::jmax (150, output.getHeight() - 64));
    }

private:
    std::array<juce::Rectangle<int>, 5> getPanelBounds() const
    {
        constexpr int margin = 14;
        constexpr int gap = 12;
        const auto contentWidth = getWidth() - margin * 2 - gap * 2;
        const auto timeWidth = static_cast<int> (std::round (contentWidth * 0.44));
        const auto repeatsWidth = static_cast<int> (std::round (contentWidth * 0.30));
        const auto movementWidth = contentWidth - timeWidth - repeatsWidth;
        const auto topY = 76;
        const auto topHeight = 270;
        const auto bottomY = topY + topHeight + gap;
        const auto bottomWidth = getWidth() - margin * 2 - gap;
        const auto toneWidth = static_cast<int> (std::round (bottomWidth * 0.54));
        const auto outputWidth = bottomWidth - toneWidth;
        const auto bottomHeight = getHeight() - bottomY - margin;
        return {
            juce::Rectangle<int> (margin, topY, timeWidth, topHeight),
            juce::Rectangle<int> (margin + timeWidth + gap, topY, repeatsWidth, topHeight),
            juce::Rectangle<int> (margin + timeWidth + gap + repeatsWidth + gap, topY,
                                  movementWidth, topHeight),
            juce::Rectangle<int> (margin, bottomY, toneWidth, bottomHeight),
            juce::Rectangle<int> (margin + toneWidth + gap, bottomY, outputWidth, bottomHeight)
        };
    }

    void setSliderBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        const auto found = std::find_if (sliders.begin(), sliders.end(), [&id] (const auto& item)
        {
            return item.id == id;
        });
        if (found == sliders.end())
            return;

        found->bounds = bounds;
        auto contents = bounds;
        found->valueLabel->setBounds (contents.removeFromBottom (18));
        found->label->setBounds (contents.removeFromTop (17));
        found->slider->setBounds (contents);
    }

    void setComboBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        const auto found = std::find_if (combos.begin(), combos.end(), [&id] (const auto& item)
        {
            return item.id == id;
        });
        if (found == combos.end())
            return;

        found->bounds = bounds;
        found->label->setVisible (id != "sync_mode");
        found->label->setBounds (bounds.getX(), bounds.getY() - 15, bounds.getWidth(), 13);
        found->combo->setBounds (bounds);
    }

    void setToggleBounds (const juce::String& id, juce::Rectangle<int> bounds)
    {
        const auto found = std::find_if (toggleButtons.begin(), toggleButtons.end(), [&id] (const auto& item)
        {
            return item->getName() == id;
        });
        if (found != toggleButtons.end())
            (*found)->setBounds (bounds);
    }

    struct SliderControl
    {
        juce::String id;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Label> valueLabel;
        std::unique_ptr<juce::Slider> slider;
        juce::Rectangle<int> bounds;
    };

    struct ComboControl
    {
        juce::String id;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::ComboBox> combo;
        juce::Rectangle<int> bounds;
    };

    void addSlider (const juce::String& id, const juce::String& caption,
                    int x, int y, int width, int height)
    {
        SliderControl control;
        control.id = id;
        control.bounds = { x, y, width, height };
        control.label = std::make_unique<juce::Label>();
        control.label->setText (caption, juce::dontSendNotification);
        nativePluginUi::styleParameterLabel (*control.label);
        addAndMakeVisible (*control.label);
        control.valueLabel = std::make_unique<juce::Label>();
        control.valueLabel->setName (id + "_value");
        nativePluginUi::styleParameterValue (*control.valueLabel);
        control.valueLabel->setFont (monoFont (11.0f));
        addAndMakeVisible (*control.valueLabel);
        control.slider = std::make_unique<ThemeKnobSlider>();
        control.slider->setName (id);
        control.slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        nativePluginUi::styleRotarySlider (*control.slider);
        control.slider->setColour (juce::Slider::rotarySliderFillColourId, theme::accent());
        control.slider->addListener (this);
        addAndMakeVisible (*control.slider);
        sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            state, id, *control.slider));
        control.slider->textFromValueFunction = [id] (double value)
        {
            if (id == "delay_ms" || id == "delay_right_ms" || id == "mod_depth")
                return juce::String (value, 1) + " ms";
            if (id == "tempo_bpm")
                return juce::String (value, 0) + " BPM";
            if (id == "feedback" || id == "mix")
                return juce::String (value, 0) + "%";
            if (id == "mod_rate")
                return juce::String (value, 2) + " Hz";
            if (id == "hp_hz" || id == "lp_hz")
                return value >= 1000.0 ? juce::String (value / 1000.0, 1) + " kHz"
                                       : juce::String (value, 0) + " Hz";
            return juce::String (value, 1) + " dB";
        };
        sliders.push_back (std::move (control));
    }

    void addCombo (const juce::String& id, const juce::String& caption,
                   const juce::StringArray& choices, int x, int y, int width, int height)
    {
        ComboControl control;
        control.id = id;
        control.bounds = { x, y, width, height };
        control.label = std::make_unique<juce::Label>();
        control.label->setText (caption, juce::dontSendNotification);
        nativePluginUi::styleParameterLabel (*control.label);
        control.combo = std::make_unique<juce::ComboBox>();
        control.combo->setName (id);
        for (int i = 0; i < choices.size(); ++i)
            control.combo->addItem (choices[i], i + 1);
        nativePluginUi::styleComboBox (*control.combo);
        control.combo->setTooltip (id == "division_right"
            ? "Choosing a right grid turns on Dual Time automatically."
            : caption);
        if (id == "division_right")
            control.combo->onChange = [this]
            {
                processor.setParameterValue ("dual", 1.0f);
                status.setText ("Dual Time enabled: right grid is now active",
                                juce::dontSendNotification);
            };
        addAndMakeVisible (*control.label);
        addAndMakeVisible (*control.combo);
        comboAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            state, id, *control.combo));
        combos.push_back (std::move (control));
    }

    void addToggle (const juce::String& id, const juce::String& caption,
                    int x, int y, int width, int height)
    {
        auto button = std::make_unique<juce::ToggleButton> (caption);
        button->setName (id);
        nativePluginUi::styleToggle (*button);
        if (id == "dual")
        {
            button->setTooltip ("Separately control the right delay time and grid.");
            button->onClick = [this, toggle = button.get()]
            {
                status.setText (toggle->getToggleState()
                    ? "Dual Time enabled: right delay controls are independent"
                    : "Enable Dual Time to edit the right grid",
                    juce::dontSendNotification);
            };
        }
        button->setBounds (x, y, width, height);
        addAndMakeVisible (*button);
        buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            state, id, *button));
        toggleButtons.push_back (std::move (button));
    }

    void tapTempo()
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (lastTapTime > 0.0)
        {
            const auto interval = now - lastTapTime;
            if (interval >= 200.0 && interval <= 2000.0)
            {
                processor.applyTap (interval);
                status.setText ("Tap tempo updated", juce::dontSendNotification);
            }
        }
        lastTapTime = now;
    }

    void loadFactoryPreset (int index)
    {
        if (index < 0 || index >= 7)
            return;

        processor.resetParametersToDefaults();

        using Setting = std::pair<const char*, float>;
        const std::array<std::vector<Setting>, 7> presets {{
            { { "delay_ms", 375.0f }, { "delay_right_ms", 500.0f }, { "feedback", 35.0f },
              { "mod_depth", 0.0f }, { "mod_rate", 0.35f }, { "hp_hz", 80.0f },
              { "lp_hz", 16000.0f }, { "mix", 35.0f }, { "output_db", 0.0f } },
            { { "delay_ms", 95.0f }, { "delay_right_ms", 145.0f }, { "feedback", 18.0f },
              { "mod_depth", 0.4f }, { "mod_rate", 0.2f }, { "hp_hz", 120.0f },
              { "lp_hz", 12000.0f }, { "mix", 24.0f }, { "output_db", 0.0f } },
            { { "delay_ms", 430.0f }, { "delay_right_ms", 560.0f }, { "feedback", 52.0f },
              { "mod_depth", 1.8f }, { "mod_rate", 0.22f }, { "hp_hz", 90.0f },
              { "lp_hz", 8200.0f }, { "mix", 38.0f }, { "output_db", -1.0f } },
            { { "delay_ms", 375.0f }, { "delay_right_ms", 560.0f }, { "feedback", 46.0f },
              { "mod_depth", 0.0f }, { "mod_rate", 0.3f }, { "hp_hz", 100.0f },
              { "lp_hz", 14500.0f }, { "mix", 42.0f }, { "output_db", -1.5f },
              { "ping_pong", 1.0f }, { "dual", 1.0f } },
            { { "delay_ms", 480.0f }, { "delay_right_ms", 620.0f }, { "feedback", 48.0f },
              { "mod_depth", 2.0f }, { "mod_rate", 0.16f }, { "hp_hz", 220.0f },
              { "lp_hz", 4800.0f }, { "mix", 48.0f }, { "output_db", -2.0f },
              { "analog_mode", 2.0f } },
            { { "delay_ms", 250.0f }, { "delay_right_ms", 380.0f }, { "feedback", 30.0f },
              { "mod_depth", 7.0f }, { "mod_rate", 0.45f }, { "hp_hz", 160.0f },
              { "lp_hz", 11000.0f }, { "mix", 32.0f }, { "output_db", 0.0f },
              { "mod_shape", 1.0f }, { "lofi", 1.0f } },
            { { "delay_ms", 960.0f }, { "delay_right_ms", 1200.0f }, { "feedback", 87.0f },
              { "mod_depth", 3.0f }, { "mod_rate", 0.12f }, { "hp_hz", 100.0f },
              { "lp_hz", 6500.0f }, { "mix", 43.0f }, { "output_db", -2.5f },
              { "dual", 1.0f }, { "analog_mode", 3.0f } }
        }};

        for (const auto& [id, value] : presets[static_cast<std::size_t> (index)])
            processor.setParameterValue (id, value);

        const auto syncMode = index == 3 ? 1.0f : index == 6 ? 0.0f : 2.0f;
        processor.setParameterValue ("sync_mode", syncMode);
        processor.setParameterValue ("division_left", index == 3 ? 4.0f : index == 6 ? 0.0f : 7.0f);
        processor.setParameterValue ("division_right", index == 3 ? 7.0f : index == 6 ? 1.0f : 10.0f);
        processor.setParameterValue ("ping_pong", index == 3 ? 1.0f : 0.0f);
        processor.setParameterValue ("dual", index == 3 || index == 6 ? 1.0f : 0.0f);
        processor.setParameterValue ("lofi", index == 5 ? 1.0f : 0.0f);
        preset.setSelectedId (index + 1, juce::dontSendNotification);
        status.setText (preset.getText() + " loaded", juce::dontSendNotification);
    }

    void timerCallback() override
    {
        const auto mode = selectedIndex (state.getRawParameterValue ("sync_mode")->load(), 3);
        for (auto& control : sliders)
        {
            if (control.id == "delay_ms")
                control.slider->setEnabled (mode == 2);
            else if (control.id == "delay_right_ms")
                control.slider->setEnabled (mode == 2);
            else if (control.id == "tempo_bpm")
                control.slider->setEnabled (mode == 1);
        }
        for (auto& control : combos)
        {
            if (control.id == "division_left")
                control.combo->setEnabled (mode != 2);
            else if (control.id == "division_right")
                control.combo->setEnabled (mode != 2);
        }
        lastHighPass = static_cast<float> (sliderFor ("hp_hz")->getValue());
        lastLowPass = static_cast<float> (sliderFor ("lp_hz")->getValue());
        updateSliderReadouts();

        const std::array<float, 2> outputLevels {
            processor.getOutputPeakLeft(), processor.getOutputPeakRight()
        };
        std::array<float, 2> levelsDb {};
        for (std::size_t channel = 0; channel < outputLevels.size(); ++channel)
        {
            levelsDb[channel] = juce::jlimit (-60.0f, 0.0f,
                outputLevels[channel] <= 0.000001f
                    ? -60.0f : juce::Decibels::gainToDecibels (outputLevels[channel]));
            if (levelsDb[channel] >= peakHoldDb[channel])
            {
                peakHoldDb[channel] = levelsDb[channel];
                peakHoldTicks[channel] = 24;
            }
            else if (peakHoldTicks[channel] > 0)
            {
                --peakHoldTicks[channel];
            }
            else
            {
                peakHoldDb[channel] = juce::jmax (-60.0f, peakHoldDb[channel] - 1.5f);
            }
        }
        outputMeter.setLevels (levelsDb, peakHoldDb);
    }

    void sliderValueChanged (juce::Slider* changedSlider) override
    {
        if (auto* valueLabel = valueLabelFor (changedSlider))
            valueLabel->setText (changedSlider->getTextFromValue (changedSlider->getValue()),
                                 juce::dontSendNotification);

        if (changedSlider->getName() == "delay_right_ms"
            && state.getRawParameterValue ("dual")->load() < 0.5f)
        {
            processor.setParameterValue ("dual", 1.0f);
            status.setText ("Dual Time enabled: right delay is now active",
                            juce::dontSendNotification);
        }

        if (linkingFilters || state.getRawParameterValue ("filter_link")->load() < 0.5f)
            return;

        const auto value = static_cast<float> (changedSlider->getValue());
        const bool changedHighPass = changedSlider->getName() == "hp_hz";
        const auto otherId = changedHighPass ? "lp_hz" : "hp_hz";
        const auto otherSlider = std::find_if (sliders.begin(), sliders.end(), [otherId] (const auto& item)
        {
            return item.id == otherId;
        });
        if (otherSlider == sliders.end())
            return;

        const auto previous = changedHighPass ? lastHighPass : lastLowPass;
        const auto otherValue = static_cast<float> (otherSlider->slider->getValue());
        const auto ratio = changedHighPass ? otherValue / std::max (previous, 20.0f)
                                           : previous / std::max (otherValue, 20.0f);
        const auto linkedValue = changedHighPass ? value * ratio : value / std::max (ratio, 0.01f);
        linkingFilters = true;
        otherSlider->slider->setValue (juce::jlimit (20.0, 20000.0, static_cast<double> (linkedValue)));
        processor.setParameterValue (otherId, static_cast<float> (otherSlider->slider->getValue()));
        linkingFilters = false;
        lastHighPass = static_cast<float> (sliderFor ("hp_hz")->getValue());
        lastLowPass = static_cast<float> (sliderFor ("lp_hz")->getValue());
    }

    juce::Slider* sliderFor (const juce::String& id)
    {
        const auto found = std::find_if (sliders.begin(), sliders.end(), [&id] (const auto& item)
        {
            return item.id == id;
        });
        return found == sliders.end() ? nullptr : found->slider.get();
    }

    juce::Label* valueLabelFor (const juce::Slider* slider)
    {
        const auto found = std::find_if (sliders.begin(), sliders.end(), [slider] (const auto& item)
        {
            return item.slider.get() == slider;
        });
        return found == sliders.end() ? nullptr : found->valueLabel.get();
    }

    void updateSliderReadouts()
    {
        for (auto& control : sliders)
            control.valueLabel->setText (
                control.slider->getTextFromValue (control.slider->getValue()),
                juce::dontSendNotification);
    }

    DelayMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    DelayMasterLookAndFeel lookAndFeel;
    StereoOutputMeter outputMeter;
    std::vector<SliderControl> sliders;
    std::vector<ComboControl> combos;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggleButtons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    juce::TextButton tapButton, resetButton;
    juce::ComboBox preset;
    juce::Label status;
    double lastTapTime = 0.0;
    float lastHighPass = 80.0f, lastLowPass = 16000.0f;
    std::array<float, 2> peakHoldDb { -60.0f, -60.0f };
    std::array<int, 2> peakHoldTicks {};
    bool linkingFilters = false;
};
}

DelayMasterProcessor::DelayMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "DelayMasterState", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout DelayMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addFloatParameter (layout, "delay_ms", "Left time", 1.0f, 3500.0f, 375.0f, "ms");
    addFloatParameter (layout, "delay_right_ms", "Right time", 1.0f, 3500.0f, 500.0f, "ms");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("sync_mode", 1), "Time mode",
        juce::StringArray { "Host", "BPM", "Milliseconds" }, 0));
    addFloatParameter (layout, "tempo_bpm", "Tempo", 40.0f, 300.0f, 120.0f, "BPM");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("division_left", 1), "Left grid", divisionNames(), 7));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("division_right", 1), "Right grid", divisionNames(), 10));
    addBoolParameter (layout, "dual", "Dual time");
    addBoolParameter (layout, "ping_pong", "Cross feedback");
    addFloatParameter (layout, "feedback", "Feedback", 0.0f, 200.0f, 38.0f, "%");
    addFloatParameter (layout, "mod_depth", "Modulation depth", 0.0f, 25.0f, 0.0f, "ms");
    addFloatParameter (layout, "mod_rate", "Modulation rate", 0.05f, 8.0f, 0.35f, "Hz");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("mod_shape", 1), "LFO shape",
        juce::StringArray { "Sine", "Triangle", "Square" }, 1));
    addBoolParameter (layout, "hp_enabled", "High-pass enabled");
    addFloatParameter (layout, "hp_hz", "High-pass", 20.0f, 20000.0f, 80.0f, "Hz");
    addBoolParameter (layout, "lp_enabled", "Low-pass enabled");
    addFloatParameter (layout, "lp_hz", "Low-pass", 20.0f, 20000.0f, 16000.0f, "Hz");
    addBoolParameter (layout, "filter_link", "Link filters");
    addBoolParameter (layout, "lofi", "Lo-fi");
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("analog_mode", 1), "Analog color",
        juce::StringArray { "Clean", "Warm", "Tape", "Valve", "Dust" }, 0));
    addBoolParameter (layout, "invert_left", "Invert left");
    addBoolParameter (layout, "invert_right", "Invert right");
    addFloatParameter (layout, "mix", "Wet / dry", 0.0f, 100.0f, 35.0f, "%");
    addFloatParameter (layout, "output_db", "Output", -18.0f, 18.0f, 0.0f, "dB");
    return layout;
}

float DelayMasterProcessor::getParameter (const char* id) const
{
    const auto* value = parameters.getRawParameterValue (id);
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

void DelayMasterProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void DelayMasterProcessor::resetParametersToDefaults()
{
    for (auto* parameter : juce::AudioProcessor::getParameters())
        if (parameter != nullptr)
            parameter->setValueNotifyingHost (parameter->getDefaultValue());
}

void DelayMasterProcessor::applyTap (double intervalMilliseconds)
{
    if (! std::isfinite (intervalMilliseconds) || intervalMilliseconds < 200.0
        || intervalMilliseconds > 2000.0)
        return;

    const auto mode = selectedIndex (getParameter ("sync_mode"), 3);
    if (mode == 2)
    {
        setParameterValue ("delay_ms", static_cast<float> (intervalMilliseconds));
        setParameterValue ("delay_right_ms", static_cast<float> (intervalMilliseconds));
        return;
    }

    const auto bpm = juce::jlimit (40.0, 300.0, 60000.0 / intervalMilliseconds);
    setParameterValue ("tempo_bpm", static_cast<float> (bpm));
    if (mode == 0)
    {
        const auto hostTempo = std::max (getTempoForBlock(), 1.0);
        const auto targetBeats = intervalMilliseconds * hostTempo / 60000.0;
        const auto closest = std::min_element (divisionBeats.begin(), divisionBeats.end(),
            [targetBeats] (double first, double second)
            {
                return std::abs (first - targetBeats) < std::abs (second - targetBeats);
            });
        setParameterValue ("division_left",
                           static_cast<float> (std::distance (divisionBeats.begin(), closest)));
    }
}

double DelayMasterProcessor::getTempoForBlock() const
{
    if (getParameter ("sync_mode") != 0.0f)
        return getParameter ("tempo_bpm");

    if (auto* currentPlayHead = getPlayHead())
        if (const auto position = currentPlayHead->getPosition())
            if (const auto bpm = position->getBpm())
                return juce::jlimit (40.0, 300.0, *bpm);

    return getParameter ("tempo_bpm");
}

double DelayMasterProcessor::getTailLengthSeconds() const
{
    double delaySeconds = 0.0;
    if (getParameter ("sync_mode") == 2.0f)
    {
        delaySeconds = std::max (getParameter ("delay_ms"), getParameter ("delay_right_ms")) / 1000.0;
    }
    else
    {
        const auto bpm = std::max (getTempoForBlock(), 1.0);
        const auto left = selectedIndex (getParameter ("division_left"),
                                         static_cast<int> (divisionBeats.size()));
        const auto right = selectedIndex (getParameter ("division_right"),
                                          static_cast<int> (divisionBeats.size()));
        delaySeconds = 60.0 / bpm
                     * std::max (divisionBeats[static_cast<std::size_t> (left)],
                                 divisionBeats[static_cast<std::size_t> (right)]);
    }

    const auto feedback = juce::jlimit (0.0f, 2.0f, getParameter ("feedback") / 100.0f);
    if (feedback <= 0.0f)
        return delaySeconds;
    if (feedback >= 1.0f)
        return 60.0;

    const auto repeats = std::ceil (std::log (0.001) / std::log (feedback));
    return std::min (60.0, delaySeconds * repeats);
}

void DelayMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    const auto capacity = static_cast<std::size_t> (std::ceil (sampleRate * 4.0)) + 2;
    for (auto& line : delayLines)
        line.assign (capacity, 0.0f);
    writeIndex = 0;
    modulationPhase = 0.0;
    lofiPhase = 0.0;
    silentInputSamples = 0;
    lowPassState.fill (0.0f);
    highPassInput.fill (0.0f);
    highPassState.fill (0.0f);
    lofiHeld.fill (0.0f);
    const auto delay = static_cast<double> (getParameter ("delay_ms")) * sampleRate / 1000.0;
    currentDelaySamples.fill (std::max (delay, 1.0));
}

void DelayMasterProcessor::releaseResources()
{
    for (auto& line : delayLines)
        line.clear();
}

void DelayMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto channels = std::min (2, buffer.getNumChannels());
    if (channels == 0 || delayLines[0].empty())
        return;
    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());

    const auto syncMode = selectedIndex (getParameter ("sync_mode"), 3);
    const auto bpm = getTempoForBlock();
    const auto leftDivision = selectedIndex (getParameter ("division_left"),
                                              static_cast<int> (divisionBeats.size()));
    const auto rightDivision = selectedIndex (getParameter ("division_right"),
                                               static_cast<int> (divisionBeats.size()));
    auto leftDelayMs = static_cast<double> (getParameter ("delay_ms"));
    auto rightDelayMs = static_cast<double> (getParameter ("delay_right_ms"));
    if (syncMode != 2)
    {
        const auto beatMilliseconds = 60000.0 / std::max (bpm, 1.0);
        leftDelayMs = beatMilliseconds * divisionBeats[static_cast<std::size_t> (leftDivision)];
        rightDelayMs = beatMilliseconds * divisionBeats[static_cast<std::size_t> (rightDivision)];
    }
    if (getParameter ("dual") < 0.5f || getParameter ("ping_pong") >= 0.5f)
        rightDelayMs = leftDelayMs;

    const std::array<double, 2> targetDelaySamples {
        juce::jlimit (1.0, sampleRate * 3.8, leftDelayMs * sampleRate / 1000.0),
        juce::jlimit (1.0, sampleRate * 3.8, rightDelayMs * sampleRate / 1000.0)
    };
    const auto feedback = juce::jlimit (0.0f, 2.0f, getParameter ("feedback") / 100.0f);
    const auto depthSamples = getParameter ("mod_depth") * static_cast<float> (sampleRate / 1000.0);
    const auto rate = getParameter ("mod_rate");
    const auto modShape = selectedIndex (getParameter ("mod_shape"), 3);
    const auto pingPong = getParameter ("ping_pong") >= 0.5f;
    const auto invertLeft = getParameter ("invert_left") >= 0.5f ? -1.0f : 1.0f;
    const auto invertRight = getParameter ("invert_right") >= 0.5f ? -1.0f : 1.0f;
    const auto highPassEnabled = getParameter ("hp_enabled") >= 0.5f;
    const auto lowPassEnabled = getParameter ("lp_enabled") >= 0.5f;
    const auto hpCutoff = juce::jlimit (20.0, sampleRate * 0.49,
                                         static_cast<double> (getParameter ("hp_hz")));
    const auto lpCutoff = juce::jlimit (20.0, sampleRate * 0.49,
                                         static_cast<double> (getParameter ("lp_hz")));
    const auto hpCoefficient = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi
                                                              * hpCutoff / sampleRate));
    const auto lpCoefficient = static_cast<float> (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                                                   * lpCutoff / sampleRate));
    const auto loFiEnabled = getParameter ("lofi") >= 0.5f;
    const auto analogMode = selectedIndex (getParameter ("analog_mode"), 5);
    const auto mix = getParameter ("mix") / 100.0f;
    const auto outputGain = juce::Decibels::decibelsToGain (getParameter ("output_db"));
    const auto smoothing = 1.0 - std::exp (-1.0 / (0.02 * sampleRate));
    const auto lofiStep = sampleRate / 12000.0;
    const auto feedbackReleaseSamples = static_cast<std::uint64_t> (sampleRate * 0.25);
    std::array<float, 2> peaks {};

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto phase = static_cast<float> (modulationPhase);
        const auto triangle = 1.0f - 4.0f * std::abs (phase - std::floor (phase + 0.5f));
        const auto modulation = modShape == 0 ? std::sin (2.0f * pi * phase)
                             : modShape == 1 ? triangle
                                             : (phase < 0.5f ? 1.0f : -1.0f);
        modulationPhase += static_cast<double> (rate) / sampleRate;
        modulationPhase -= std::floor (modulationPhase);

        std::array<float, 2> dry {};
        std::array<float, 2> delayed {};
        for (int channel = 0; channel < 2; ++channel)
        {
            dry[static_cast<std::size_t> (channel)] =
                channel < channels ? buffer.getSample (channel, sample) : 0.0f;
            const auto modulationOffset = static_cast<double> (depthSamples * modulation)
                                         * (channel == 0 ? 1.0 : -1.0);
            currentDelaySamples[static_cast<std::size_t> (channel)] +=
                (targetDelaySamples[static_cast<std::size_t> (channel)]
                 - currentDelaySamples[static_cast<std::size_t> (channel)]) * smoothing;
            const auto delaySamples = juce::jlimit (
                1.0, static_cast<double> (delayLines[static_cast<std::size_t> (channel)].size() - 2),
                currentDelaySamples[static_cast<std::size_t> (channel)] + modulationOffset);
            const auto size = static_cast<double> (delayLines[static_cast<std::size_t> (channel)].size());
            auto readPosition = static_cast<double> (writeIndex) - delaySamples;
            if (readPosition < 0.0)
                readPosition += size;
            const auto index0 = static_cast<std::size_t> (readPosition);
            const auto index1 = (index0 + 1) % delayLines[static_cast<std::size_t> (channel)].size();
            const auto fraction = static_cast<float> (readPosition - static_cast<double> (index0));
            const auto& line = delayLines[static_cast<std::size_t> (channel)];
            delayed[static_cast<std::size_t> (channel)] =
                line[index0] + (line[index1] - line[index0]) * fraction;
        }

        if (std::max (std::abs (dry[0]), std::abs (dry[1])) > 0.0001f)
            silentInputSamples = 0;
        else if (silentInputSamples < feedbackReleaseSamples)
            ++silentInputSamples;
        const auto feedbackForSample = feedback > 1.0f
                                    && silentInputSamples >= feedbackReleaseSamples
            ? 0.65f : feedback;

        if (loFiEnabled)
        {
            lofiPhase += 1.0;
            if (lofiPhase >= lofiStep)
            {
                lofiPhase = std::fmod (lofiPhase, lofiStep);
                for (int channel = 0; channel < 2; ++channel)
                {
                    const auto value = delayed[static_cast<std::size_t> (channel)];
                    lofiHeld[static_cast<std::size_t> (channel)] =
                        std::round (value * 511.0f) / 511.0f;
                }
            }
            delayed = lofiHeld;
        }
        else
        {
            lofiPhase = 0.0;
        }

        const auto drive = 1.0f + static_cast<float> (analogMode) * 0.55f;
        if (analogMode > 0)
        {
            const auto normalization = std::tanh (drive);
            for (auto& value : delayed)
                value = std::tanh (value * drive) / normalization;
        }

        std::array<float, 2> feedbackSignal {
            pingPong ? delayed[1] : delayed[0],
            pingPong ? delayed[0] : delayed[1]
        };
        for (int channel = 0; channel < 2; ++channel)
        {
            auto& filtered = feedbackSignal[static_cast<std::size_t> (channel)];
            if (highPassEnabled)
            {
                const auto output = hpCoefficient
                    * (highPassState[static_cast<std::size_t> (channel)] + filtered
                       - highPassInput[static_cast<std::size_t> (channel)]);
                highPassInput[static_cast<std::size_t> (channel)] = filtered;
                highPassState[static_cast<std::size_t> (channel)] = output;
                filtered = output;
            }
            if (lowPassEnabled)
            {
                auto& state = lowPassState[static_cast<std::size_t> (channel)];
                state += lpCoefficient * (filtered - state);
                filtered = state;
            }
        }

        const auto feedbackSignLeft = feedbackSignal[0] * invertLeft;
        const auto feedbackSignRight = feedbackSignal[1] * invertRight;
        auto writeLeft = dry[0] + feedbackSignLeft * feedbackForSample;
        auto writeRight = dry[1] + feedbackSignRight * feedbackForSample;
        if (feedbackForSample > 1.0f)
        {
            writeLeft = std::tanh (writeLeft * 1.5f) / std::tanh (1.5f);
            writeRight = std::tanh (writeRight * 1.5f) / std::tanh (1.5f);
        }
        delayLines[0][writeIndex] = writeLeft;
        delayLines[1][writeIndex] = writeRight;

        for (int channel = 0; channel < channels; ++channel)
        {
            const auto sign = channel == 0 ? invertLeft : invertRight;
            const auto output = (dry[static_cast<std::size_t> (channel)] * (1.0f - mix)
                               + delayed[static_cast<std::size_t> (channel)] * sign * mix) * outputGain;
            buffer.setSample (channel, sample, output);
            peaks[static_cast<std::size_t> (channel)] =
                std::max (peaks[static_cast<std::size_t> (channel)], std::abs (output));
        }
        writeIndex = (writeIndex + 1) % delayLines[0].size();
    }

    for (std::size_t channel = 0; channel < peaks.size(); ++channel)
        outputPeaks[channel].store (peaks[channel], std::memory_order_relaxed);
}

juce::AudioProcessorEditor* DelayMasterProcessor::createEditor()
{
    return new DelayMasterEditor (*this);
}

void DelayMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void DelayMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        const auto restored = juce::ValueTree::fromXml (*xml);
        if (restored.isValid() && restored.getType() == parameters.state.getType())
            parameters.replaceState (restored);
    }
}
