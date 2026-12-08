#include "EchoMasterProcessor.h"
#include "EchoMasterEditor.h"
#include "NativePluginUi.h"
#include "Theme.h"
#include "ThemeKnobSlider.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <utility>

namespace
{
constexpr std::array<const char*, 31> styleNames {
    "Master Tape", "Studio Tape", "EchoPlex", "Space Echo", "Tube Tape", "Cheap Tape",
    "Memory Man", "DM-2", "TelRay", "Binsonette", "Analog Delay", "Digital Chorus",
    "Analog Chorus", "CE-1 Chorus", "Vibrato", "Saturated", "Fat", "Telephone", "AM Radio",
    "FM Radio", "Shortwave", "Transmitter", "Digital Delay", "Distressed", "Limited",
    "Distorted", "Queeked", "Ambient", "Diffused", "Splattered", "Verbed"
};
constexpr std::array<const char*, 13> divisionNames {
    "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted", "1/4 triplet",
    "1/8", "1/8 dotted", "1/8 triplet", "1/16", "1/16 dotted", "1/16 triplet", "1/32"
};
constexpr std::array<double, divisionNames.size()> divisionBeats {
    2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0,
    0.5, 0.75, 1.0 / 3.0, 0.25, 0.375, 1.0 / 6.0, 0.125
};
constexpr float pi = 3.14159265358979323846f;

int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}

double snapToPrimeSampleCount (double milliseconds, double rate)
{
    const auto candidate = std::max (2, static_cast<int> (std::round (milliseconds * rate / 1000.0)));
    auto prime = candidate;
    for (; prime < candidate + 128; ++prime)
    {
        bool isPrime = prime >= 2;
        for (int divisor = 2; isPrime && divisor * divisor <= prime; ++divisor)
            if (prime % divisor == 0)
                isPrime = false;
        if (isPrime)
            break;
    }
    return static_cast<double> (prime) * 1000.0 / rate;
}

void addFloat (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
               const juce::String& id, const juce::String& name, float minimum,
               float maximum, float initial, const juce::String& label = {})
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (id, 1), name,
        juce::NormalisableRange<float> (minimum, maximum, 0.01f, 0.5f),
        initial, juce::AudioParameterFloatAttributes().withLabel (label)));
}

void addChoice (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                const juce::String& id, const juce::String& name,
                juce::StringArray choices, int initial)
{
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID (id, 1), name, std::move (choices), initial));
}

template <std::size_t count>
juce::StringArray choiceArray (const std::array<const char*, count>& names)
{
    juce::StringArray result;
    for (const auto* name : names)
        result.add (name);
    return result;
}

struct StyleTone
{
    float drive;
    float highCut;
    float lowCut;
    float diffusion;
};

constexpr std::array<StyleTone, styleNames.size()> styleTones {{
    { 1.10f, 14500.0f, 35.0f, 0.00f }, { 1.22f, 10500.0f, 45.0f, 0.00f },
    { 1.30f, 9000.0f, 55.0f, 0.00f }, { 1.52f, 6500.0f, 70.0f, 0.02f },
    { 1.72f, 8200.0f, 60.0f, 0.00f }, { 1.88f, 7200.0f, 90.0f, 0.00f },
    { 1.30f, 5200.0f, 100.0f, 0.04f }, { 1.34f, 6200.0f, 85.0f, 0.00f },
    { 1.58f, 4800.0f, 110.0f, 0.02f }, { 1.48f, 5600.0f, 75.0f, 0.18f },
    { 1.24f, 10500.0f, 45.0f, 0.00f }, { 1.12f, 12000.0f, 45.0f, 0.08f },
    { 1.18f, 9000.0f, 55.0f, 0.10f }, { 1.23f, 7200.0f, 65.0f, 0.12f },
    { 1.08f, 14000.0f, 35.0f, 0.00f }, { 2.00f, 6200.0f, 60.0f, 0.00f },
    { 1.80f, 5800.0f, 45.0f, 0.04f }, { 1.52f, 3600.0f, 240.0f, 0.00f },
    { 1.55f, 5000.0f, 140.0f, 0.00f }, { 1.88f, 7600.0f, 90.0f, 0.00f },
    { 1.66f, 3000.0f, 320.0f, 0.00f }, { 1.60f, 4200.0f, 180.0f, 0.00f },
    { 1.03f, 18000.0f, 25.0f, 0.00f }, { 2.10f, 5800.0f, 120.0f, 0.00f },
    { 1.32f, 11500.0f, 35.0f, 0.00f }, { 2.25f, 7000.0f, 80.0f, 0.00f },
    { 1.80f, 6500.0f, 120.0f, 0.20f }, { 1.82f, 7200.0f, 80.0f, 0.45f },
    { 1.22f, 9500.0f, 40.0f, 0.42f }, { 1.38f, 8500.0f, 55.0f, 0.60f },
    { 1.28f, 8000.0f, 50.0f, 0.32f }
}};

class RhythmTapEditor final : public juce::Component
{
public:
    explicit RhythmTapEditor (EchoMasterProcessor& p) : processor (p) { setName ("rhythm_editor"); }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour (theme::background());
        g.fillRoundedRectangle (bounds, 7.0f);
        g.setColour (theme::controlBorder());
        g.drawRoundedRectangle (bounds.reduced (0.5f), 7.0f, 1.0f);
        const auto inset = bounds.reduced (12.0f, 12.0f);
        const auto length = juce::jmax (1.0f, value ("pattern_length_beats"));
        const auto grid = gridSize();
        const int lines = juce::jlimit (1, 128, static_cast<int> (std::ceil (length / grid)));
        g.setColour (theme::gridLine());
        for (int line = 0; line <= lines; ++line)
        {
            const auto x = inset.getX() + inset.getWidth() * static_cast<float> (line) / lines;
            g.drawVerticalLine (static_cast<int> (x), inset.getY(), inset.getBottom());
        }
        g.setColour (theme::textDim());
        g.drawHorizontalLine (static_cast<int> (inset.getBottom()), inset.getX(), inset.getRight());
        const int count = juce::jlimit (1, EchoMasterProcessor::tapCount,
            static_cast<int> (std::lround (value ("repeat_count"))));
        for (int i = 0; i < count; ++i)
        {
            const auto time = value ("tap_time_" + juce::String (i));
            const auto level = value ("tap_level_" + juce::String (i));
            if (time < 0.0f || time > length)
                continue;
            const auto x = inset.getX() + inset.getWidth() * time / length;
            const auto top = inset.getBottom() - inset.getHeight() * juce::jlimit (0.0f, 1.0f, level);
            g.setColour (i == 0 && std::abs (time) < 0.0001f
                             ? juce::Colour (0xffffc857) : theme::accent());
            g.fillRoundedRectangle (x - 3.0f, top, 6.0f, inset.getBottom() - top, 2.0f);
        }
        g.setColour (theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        g.drawText ("DRAG TAP TIME / LEVEL - " + juce::String (count) + " TAPS",
                    getLocalBounds().reduced (8).removeFromTop (15),
                    juce::Justification::centredLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        selectedTap = nearestTap (e.position);
        const int count = juce::jlimit (1, EchoMasterProcessor::tapCount,
            static_cast<int> (std::lround (value ("repeat_count"))));
        if (e.mods.isAltDown() && selectedTap >= 0)
        {
            for (int tap = selectedTap; tap < count - 1; ++tap)
            {
                setValue ("tap_time_" + juce::String (tap),
                          value ("tap_time_" + juce::String (tap + 1)));
                setValue ("tap_level_" + juce::String (tap),
                          value ("tap_level_" + juce::String (tap + 1)));
            }
            setValue ("tap_time_" + juce::String (count - 1), 0.0f);
            setValue ("tap_level_" + juce::String (count - 1), 0.0f);
            setValue ("repeat_count", static_cast<float> (std::max (1, count - 1)));
            selectedTap = -1;
            repaint();
            return;
        }
        if (e.mods.isAltDown())
            return;
        if (selectedTap < 0)
        {
            if (count < EchoMasterProcessor::tapCount)
            {
                const auto time = positionFor (e.position.x);
                if (! hasTapAt (time, count))
                {
                    selectedTap = count;
                    setValue ("repeat_count", static_cast<float> (count + 1));
                    setValue ("tap_level_" + juce::String (selectedTap), 0.75f);
                    setValue ("tap_time_" + juce::String (selectedTap), time);
                }
            }
        }
        drag (e.position);
    }

    void mouseDrag (const juce::MouseEvent& e) override { drag (e.position); }

private:
    float value (const juce::String& id) const
    {
        const auto* raw = processor.getParameters().getRawParameterValue (id);
        return raw != nullptr ? raw->load (std::memory_order_relaxed) : 0.0f;
    }

    float gridSize() const
    {
        constexpr std::array<float, 5> sizes { 1.0f, 0.5f, 0.25f, 0.125f, 0.0625f };
        const auto index = selectedIndex (value ("grid_beats"), static_cast<int> (sizes.size()));
        return sizes[static_cast<std::size_t> (index)];
    }

    void setValue (const juce::String& id, float newValue)
    {
        processor.setParameterValue (id, newValue);
    }

    juce::Point<float> tapPoint (int index) const
    {
        const auto bounds = getLocalBounds().toFloat().reduced (12.0f, 12.0f);
        const auto length = juce::jmax (1.0f, value ("pattern_length_beats"));
        const auto time = value ("tap_time_" + juce::String (index));
        const auto level = value ("tap_level_" + juce::String (index));
        return { bounds.getX() + bounds.getWidth() * time / length,
                 bounds.getBottom() - bounds.getHeight() * level };
    }

    int nearestTap (juce::Point<float> position) const
    {
        const int count = juce::jlimit (1, EchoMasterProcessor::tapCount,
            static_cast<int> (std::lround (value ("repeat_count"))));
        int nearest = -1;
        float distance = 15.0f;
        for (int i = 0; i < count; ++i)
        {
            const auto point = tapPoint (i);
            const auto candidate = point.getDistanceFrom (position);
            if (candidate < distance)
            {
                nearest = i;
                distance = candidate;
            }
        }
        return nearest;
    }

    bool hasTapAt (float time, int count) const
    {
        for (int tap = 0; tap < count; ++tap)
            if (std::abs (value ("tap_time_" + juce::String (tap)) - time) < 0.0001f)
                return true;
        return false;
    }

    float positionFor (float x) const
    {
        const auto bounds = getLocalBounds().toFloat().reduced (12.0f, 12.0f);
        const auto length = juce::jmax (1.0f, value ("pattern_length_beats"));
        const auto grid = gridSize();
        auto position = juce::jlimit (0.0f, length, (x - bounds.getX()) / bounds.getWidth() * length);
        if (! juce::ModifierKeys::getCurrentModifiers().isShiftDown())
            position = std::round (position / grid) * grid;
        return juce::jlimit (0.0f, length, position);
    }

    void drag (juce::Point<float> position)
    {
        if (selectedTap < 0)
            return;
        const auto bounds = getLocalBounds().toFloat().reduced (12.0f, 12.0f);
        const auto level = juce::jlimit (0.0f, 1.0f,
            (bounds.getBottom() - position.y) / bounds.getHeight());
        const int count = juce::jlimit (1, EchoMasterProcessor::tapCount,
            static_cast<int> (std::lround (value ("repeat_count"))));
        const auto time = positionFor (position.x);
        if (hasTapAt (time, count) && std::abs (value ("tap_time_" + juce::String (selectedTap))
                                                - time) > 0.0001f)
            return;
        setValue ("tap_time_" + juce::String (selectedTap), time);
        setValue ("tap_level_" + juce::String (selectedTap), level);
        repaint();
    }

    EchoMasterProcessor& processor;
    int selectedTap = -1;
};

class EchoMasterEditor final : public juce::AudioProcessorEditor
{
public:
    explicit EchoMasterEditor (EchoMasterProcessor& p)
        : juce::AudioProcessorEditor (p), processor (p), state (p.getParameters())
    {
        setResizable (false, false);
        setBufferedToImage (true);

        addCombo ("mode", "MODE", { "Single Echo", "Dual Echo", "Ping Pong", "Rhythm Echo" },
                  14, 62, 126, 24);
        addCombo ("style", "STYLE", choiceArray (styleNames), 150, 62, 158, 24);
        addCombo ("sync_mode", "TIME SYNC", { "Host", "BPM", "Milliseconds" }, 318, 62, 112, 24);
        addSlider ("tempo_bpm", "TEMPO", 815, 73, 73, 82);
        addButton (tapButton, "TAP TEMPO", 790, 18, 88, 25);
        tapButton.onClick = [this] { tapTempo(); };

        rhythmPreset.setName ("rhythm_preset");
        rhythmPreset.setTextWhenNothingSelected ("SAVED PATTERNS");
        nativePluginUi::styleComboBox (rhythmPreset);
        addAndMakeVisible (rhythmPreset);
        rhythmPreset.onChange = [this]
        {
            if (rhythmPreset.getSelectedId() > 0)
            {
                processor.loadRhythmPattern (rhythmPreset.getText());
                updateMode();
            }
        };
        savePatternButton.setName ("save_pattern");
        addButton (savePatternButton, "SAVE PATTERN", 0, 0, 92, 24);
        savePatternButton.onClick = [this] { showSavePatternDialog(); };

        status.setColour (juce::Label::textColourId, nativePluginUi::subtitle);
        status.setFont (theme::fontOptions (10.0f));
        status.setJustificationType (juce::Justification::centredRight);
        status.setName ("output_status");
        addAndMakeVisible (status);

        addSlider ("delay_ms", "ECHO 1 (ms)", 14, 73, 73, 82);
        addSlider ("delay_right_ms", "ECHO 2 (ms)", 87, 73, 73, 82);
        addCombo ("division_left", "ECHO 1 GRID", choiceArray (divisionNames), 160, 90, 73, 24);
        addCombo ("division_right", "ECHO 2 GRID", choiceArray (divisionNames), 233, 90, 73, 24);
        addSlider ("feedback", "FEEDBACK", 306, 73, 73, 82);
        addSlider ("mix", "MIX", 379, 73, 73, 82);
        addSlider ("saturation", "SATURATION", 452, 73, 73, 82);
        addSlider ("input_gain_db", "INPUT", 525, 73, 73, 82);
        addSlider ("output_gain_db", "OUTPUT", 598, 73, 73, 82);
        addSlider ("low_cut_hz", "LOW CUT", 671, 73, 73, 82);
        addSlider ("high_cut_hz", "HIGH CUT", 744, 73, 73, 82);
        addSlider ("width", "WIDTH", 14, 180, 90, 68);
        addSlider ("offset_ms", "L/R OFFSET", 104, 180, 90, 68);
        addSlider ("accent", "ACCENT", 194, 180, 90, 68);
        addSlider ("balance", "BALANCE", 284, 180, 90, 68);
        addSlider ("feedback_mix", "FB MIX", 374, 180, 90, 68);
        addSlider ("feedback_balance", "FB BALANCE", 464, 180, 90, 68);
        addToggle ("prime_numbers", "PRIME NUMBERS", 568, 198, 150, 26);

        addSlider ("repeat_count", "REPEATS", 14, 278, 86, 68);
        addSlider ("pattern_length_beats", "PATTERN", 100, 278, 86, 68);
        addSlider ("warp", "GROOVE", 186, 278, 86, 68);
        addCombo ("grid_beats", "GRID", { "1/4", "1/8", "1/16", "1/32", "1/64" },
                  282, 300, 82, 24);
        addCombo ("rhythm_shape", "SHAPE", { "Decay", "Reverse", "Swell", "Fade", "NonLin" },
                  374, 300, 108, 24);
        addCombo ("pan_shape", "PAN", { "Center", "Alternate", "Wide", "Sweep" },
                  492, 300, 88, 24);
        rhythmEditor = std::make_unique<RhythmTapEditor> (processor);
        addAndMakeVisible (*rhythmEditor);

        addSlider ("low_eq_gain", "LOW GAIN", 14, 470, 86, 82);
        addSlider ("low_eq_decay", "LOW DECAY", 100, 470, 86, 82);
        addSlider ("mid_eq_gain", "MID GAIN", 186, 470, 86, 82);
        addSlider ("mid_eq_decay", "MID DECAY", 272, 470, 86, 82);
        addSlider ("high_eq_gain", "HIGH GAIN", 358, 470, 86, 82);
        addSlider ("high_eq_decay", "HIGH DECAY", 444, 470, 86, 82);
        addSlider ("diffusion_amount", "DIFFUSION", 530, 470, 86, 82);
        addSlider ("diffusion_size_ms", "SIZE", 616, 470, 86, 82);
        addSlider ("wobble_depth_ms", "WOBBLE", 702, 470, 86, 82);
        addSlider ("wobble_rate_hz", "RATE", 788, 470, 86, 82);
        addCombo ("wobble_shape", "WOBBLE SHAPE",
                  { "Sine", "Triangle", "Square", "Random Walk", "Random S/H" }, 14, 574, 160, 24);

        refreshRhythmPatternList();
        setSize (900, 620);
        updateMode();
    }

    ~EchoMasterEditor() override
    {
        for (auto& control : sliders)
            control.slider->setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::background());
        g.setColour (theme::border());
        g.drawRect (getLocalBounds().toFloat().reduced (0.5f), 1.0f);
        const auto header = juce::Rectangle<float> (8.0f, 8.0f, 884.0f, 40.0f);
        g.setColour (nativePluginUi::chassis);
        g.fillRoundedRectangle (header, 7.0f);
        g.setColour (nativePluginUi::chassisBorder);
        g.drawRoundedRectangle (header, 7.0f, 1.0f);
        g.setColour (theme::accent());
        g.fillRoundedRectangle (juce::Rectangle<float> (14.0f, 15.0f, 3.0f, 22.0f), 1.5f);
        nativePluginUi::drawHeader (g, { 24, 11, 150, 34 }, "ECHO MASTER",
                                    "STEREO ECHO");
        const std::array<juce::Rectangle<float>, 4> panels {{
            { 8.0f, 52.0f, 884.0f, 104.0f },
            { 8.0f, 162.0f, 884.0f, 88.0f },
            { 8.0f, 256.0f, 884.0f, 186.0f },
            { 8.0f, 448.0f, 884.0f, 164.0f }
        }};
        for (const auto& panel : panels)
        {
            g.setGradientFill (juce::ColourGradient (
                theme::panel().brighter (0.035f), panel.getX(), panel.getY(),
                theme::panel().darker (0.035f), panel.getX(), panel.getBottom(), false));
            g.fillRoundedRectangle (panel, 8.0f);
            g.setColour (theme::border());
            g.drawRoundedRectangle (panel.reduced (0.5f), 8.0f, 1.0f);
        }
        g.setColour (theme::textDim());
        g.setFont (theme::fontOptions (9.0f, juce::Font::bold));
        g.drawText ("ECHO", 14, 53, 80, 14, juce::Justification::centredLeft);
        g.drawText ("TWEAK", 14, 163, 80, 14, juce::Justification::centredLeft);
        g.drawText ("RHYTHM ECHO", 14, 257, 110, 14, juce::Justification::centredLeft);
        g.drawText ("STYLE EDITOR", 14, 449, 110, 14, juce::Justification::centredLeft);
    }

private:
    struct SliderControl
    {
        juce::String id;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Label> value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct ComboControl
    {
        juce::String id;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void addSlider (const juce::String& id, const juce::String& caption,
                    int x, int y, int width, int height)
    {
        SliderControl control;
        control.id = id;
        control.slider = std::make_unique<juce::Slider>();
        control.slider->setName (id);
        control.slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        control.slider->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        nativePluginUi::styleRotarySlider (*control.slider);
        control.slider->setLookAndFeel (&lookAndFeel);
        addAndMakeVisible (*control.slider);
        control.label = std::make_unique<juce::Label>();
        control.label->setText (caption, juce::dontSendNotification);
        nativePluginUi::styleParameterLabel (*control.label);
        control.label->setFont (theme::fontOptions (10.0f, juce::Font::bold));
        addAndMakeVisible (*control.label);
        control.value = std::make_unique<juce::Label>();
        control.value->setName (id + "_value");
        nativePluginUi::styleParameterValue (*control.value);
        addAndMakeVisible (*control.value);
        control.slider->onValueChange = [slider = control.slider.get(), id, label = control.value.get()]
        {
            const auto v = static_cast<float> (slider->getValue());
            label->setText (formatValue (id, v), juce::dontSendNotification);
        };
        control.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            state, id, *control.slider);
        control.value->setText (formatValue (id, static_cast<float> (control.slider->getValue())),
                                juce::dontSendNotification);
        control.slider->setBounds (x, y + 15, width, height - 31);
        control.label->setBounds (x, y, width, 14);
        control.value->setBounds (x, y + height - 16, width, 14);
        slidersById[id] = control.slider.get();
        sliders.push_back (std::move (control));
    }

    static juce::String formatValue (const juce::String& id, float value)
    {
        if (id == "repeat_count")
            return juce::String (static_cast<int> (std::round (value)));
        if (id == "pattern_length_beats")
            return juce::String (value, 1) + " beats";
        if (id.endsWith ("_hz") || id == "wobble_rate_hz")
            return juce::String (static_cast<int> (std::round (value))) + " Hz";
        if (id.endsWith ("_ms"))
            return juce::String (value, 1) + " ms";
        if (id.endsWith ("_gain") || id.endsWith ("_decay")
            || id == "input_gain_db" || id == "output_gain_db")
            return juce::String (value, 1) + " dB";
        if (id == "feedback" || id == "mix" || id == "saturation"
            || id == "width" || id == "accent" || id == "feedback_mix"
            || id == "diffusion_amount")
            return juce::String (static_cast<int> (std::round (value))) + "%";
        return juce::String (value, 2);
    }

    void addCombo (const juce::String& id, const juce::String& caption,
                   juce::StringArray options, int x, int y, int width, int height)
    {
        ComboControl control;
        control.id = id;
        control.combo = std::make_unique<juce::ComboBox>();
        control.combo->setName (id);
        for (int i = 0; i < options.size(); ++i)
            control.combo->addItem (options[i], i + 1);
        nativePluginUi::styleComboBox (*control.combo);
        control.label = std::make_unique<juce::Label>();
        control.label->setText (caption, juce::dontSendNotification);
        control.label->setColour (juce::Label::textColourId, theme::textDim());
        control.label->setFont (Fonts::label (Fonts::TextTokens::controlLabel));
        control.label->setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (*control.label);
        addAndMakeVisible (*control.combo);
        control.label->setBounds (x, y - 14, width, 13);
        control.combo->setBounds (x, y, width, height);
        control.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            state, id, *control.combo);
        combosById[id] = control.combo.get();
        combos.push_back (std::move (control));
    }

    void addToggle (const juce::String& id, const juce::String& caption, int x, int y, int w, int h)
    {
        auto button = std::make_unique<juce::ToggleButton> (caption);
        button->setName (id);
        nativePluginUi::styleToggle (*button);
        addAndMakeVisible (*button);
        auto attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            state, id, *button);
        button->setBounds (x, y, w, h);
        toggles.push_back (std::move (button));
        toggleAttachments.push_back (std::move (attachment));
    }

    void addButton (juce::TextButton& button, const juce::String& text,
                    int x, int y, int w, int h)
    {
        button.setButtonText (text);
        nativePluginUi::styleButton (button);
        button.setBounds (x, y, w, h);
        addAndMakeVisible (button);
    }

    void updateMode()
    {
        resized();
        repaint();
    }

    void resized() override
    {
        setComboBounds ("mode", 170, 22, 126, 22);
        setComboBounds ("style", 304, 22, 152, 22);
        setComboBounds ("sync_mode", 464, 22, 116, 22);
        status.setBounds (590, 18, 188, 20);
        tapButton.setBounds (790, 18, 88, 25);

        const std::array<std::pair<const char*, int>, 10> echoSliders {{
            { "delay_ms", 14 }, { "delay_right_ms", 87 }, { "feedback", 306 },
            { "mix", 379 }, { "saturation", 452 }, { "input_gain_db", 525 },
            { "output_gain_db", 598 }, { "low_cut_hz", 671 }, { "high_cut_hz", 744 },
            { "tempo_bpm", 815 }
        }};
        for (const auto& [id, x] : echoSliders)
            setSliderBounds (id, x, 72, 73, 82);
        setComboBounds ("division_left", 160, 90, 73, 24);
        setComboBounds ("division_right", 233, 90, 73, 24);

        const std::array<const char*, 6> tweakSliders {
            "width", "offset_ms", "accent", "balance", "feedback_mix", "feedback_balance"
        };
        for (std::size_t i = 0; i < tweakSliders.size(); ++i)
            setSliderBounds (tweakSliders[i], 14 + static_cast<int> (i) * 90,
                             178, 86, 66);
        toggles.front()->setBounds (568, 194, 150, 26);

        const std::array<const char*, 3> rhythmSliders {
            "repeat_count", "pattern_length_beats", "warp"
        };
        for (std::size_t i = 0; i < rhythmSliders.size(); ++i)
            setSliderBounds (rhythmSliders[i], 14 + static_cast<int> (i) * 86,
                             276, 82, 66);
        setComboBounds ("grid_beats", 282, 300, 82, 24);
        setComboBounds ("rhythm_shape", 374, 300, 108, 24);
        setComboBounds ("pan_shape", 492, 300, 88, 24);
        rhythmPreset.setBounds (588, 300, 200, 24);
        savePatternButton.setBounds (796, 300, 82, 24);
        rhythmEditor->setBounds (14, 346, 872, 90);

        const std::array<const char*, 10> styleSliders {
            "low_eq_gain", "low_eq_decay", "mid_eq_gain", "mid_eq_decay", "high_eq_gain",
            "high_eq_decay", "diffusion_amount", "diffusion_size_ms", "wobble_depth_ms",
            "wobble_rate_hz"
        };
        for (std::size_t i = 0; i < styleSliders.size(); ++i)
            setSliderBounds (styleSliders[i], 14 + static_cast<int> (i) * 86,
                             468, 82, 82);
        setComboBounds ("wobble_shape", 14, 574, 160, 24);
    }

    void setSliderBounds (const juce::String& id, int x, int y, int width, int height)
    {
        const auto found = std::find_if (sliders.begin(), sliders.end(), [&] (const auto& item)
        { return item.id == id; });
        if (found == sliders.end())
            return;
        found->label->setBounds (x, y, width, 14);
        found->slider->setBounds (x + 5, y + 14, width - 10, height - 31);
        found->value->setBounds (x, y + height - 15, width, 14);
    }

    void setComboBounds (const juce::String& id, int x, int y, int w, int h)
    {
        const auto found = std::find_if (combos.begin(), combos.end(), [&] (const auto& c)
        { return c.id == id; });
        if (found != combos.end())
        {
            found->combo->setBounds (x, y, w, h);
            found->label->setBounds (x, y - 14, w, 13);
        }
    }

    void refreshRhythmPatternList()
    {
        rhythmPreset.clear (juce::dontSendNotification);
        const auto names = processor.getSavedRhythmPatternNames();
        for (int i = 0; i < names.size(); ++i)
            rhythmPreset.addItem (names[i], i + 1);
    }

    void showSavePatternDialog()
    {
        auto* dialog = new juce::AlertWindow ("Save Rhythm Pattern",
                                               "Enter a name for this pattern.",
                                               juce::MessageBoxIconType::NoIcon);
        dialog->addTextEditor ("pattern_name", {}, "Pattern name");
        dialog->addButton ("Save", 1);
        dialog->addButton ("Cancel", 0);
        juce::Component::SafePointer<EchoMasterEditor> safeThis (this);
        dialog->enterModalState (true,
            juce::ModalCallbackFunction::create ([safeThis, dialog] (int result)
            {
                if (safeThis == nullptr || result != 1)
                    return;
                const auto name = dialog->getTextEditorContents ("pattern_name").trim();
                if (! safeThis->processor.saveRhythmPattern (name))
                {
                    safeThis->status.setText ("Enter a pattern name", juce::dontSendNotification);
                    return;
                }
                safeThis->refreshRhythmPatternList();
                for (int i = 0; i < safeThis->rhythmPreset.getNumItems(); ++i)
                    if (safeThis->rhythmPreset.getItemText (i).equalsIgnoreCase (name))
                        safeThis->rhythmPreset.setSelectedId (safeThis->rhythmPreset.getItemId (i),
                                                               juce::dontSendNotification);
                safeThis->status.setText ("Pattern saved", juce::dontSendNotification);
            }), true);
    }

    void tapTempo()
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (lastTapTime > 0.0)
            processor.applyTap (now - lastTapTime);
        lastTapTime = now;
    }

    EchoMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    MaxxLookAndFeel lookAndFeel;
    std::vector<SliderControl> sliders;
    std::vector<ComboControl> combos;
    std::map<juce::String, juce::Slider*> slidersById;
    std::map<juce::String, juce::ComboBox*> combosById;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> toggleAttachments;
    std::unique_ptr<RhythmTapEditor> rhythmEditor;
    juce::TextButton tapButton, savePatternButton;
    juce::ComboBox rhythmPreset;
    juce::Label status;
    double lastTapTime = 0.0;
};
}

EchoMasterProcessor::EchoMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "EchoMasterState", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout EchoMasterProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addChoice (layout, "mode", "Echo mode",
               { "Single Echo", "Dual Echo", "Ping Pong", "Rhythm Echo" }, 0);
    addChoice (layout, "style", "Echo style", choiceArray (styleNames), 0);
    addChoice (layout, "sync_mode", "Time sync", { "Host", "BPM", "Milliseconds" }, 0);
    addFloat (layout, "tempo_bpm", "Tempo", 40.0f, 300.0f, 120.0f, "BPM");
    addFloat (layout, "delay_ms", "Echo 1 time", 1.0f, 3500.0f, 375.0f, "ms");
    addFloat (layout, "delay_right_ms", "Echo 2 time", 1.0f, 3500.0f, 500.0f, "ms");
    addChoice (layout, "division_left", "Echo 1 note", choiceArray (divisionNames), 6);
    addChoice (layout, "division_right", "Echo 2 note", choiceArray (divisionNames), 8);
    addFloat (layout, "feedback", "Feedback", 0.0f, 100.0f, 38.0f, "%");
    addFloat (layout, "mix", "Mix", 0.0f, 100.0f, 35.0f, "%");
    addFloat (layout, "saturation", "Saturation", 0.0f, 100.0f, 12.0f, "%");
    addFloat (layout, "input_gain_db", "Input gain", -24.0f, 18.0f, 0.0f, "dB");
    addFloat (layout, "output_gain_db", "Output gain", -24.0f, 18.0f, 0.0f, "dB");
    addFloat (layout, "low_cut_hz", "Low cut", 20.0f, 2000.0f, 30.0f, "Hz");
    addFloat (layout, "high_cut_hz", "High cut", 1000.0f, 20000.0f, 18000.0f, "Hz");
    addFloat (layout, "width", "Width", 0.0f, 200.0f, 50.0f, "%");
    addFloat (layout, "offset_ms", "L/R offset", -50.0f, 50.0f, 0.0f, "ms");
    addFloat (layout, "accent", "Accent", -100.0f, 100.0f, 0.0f, "%");
    addFloat (layout, "balance", "Balance", -100.0f, 100.0f, 0.0f, "%");
    addFloat (layout, "feedback_mix", "Feedback mix", 0.0f, 100.0f, 0.0f, "%");
    addFloat (layout, "feedback_balance", "Feedback balance", -100.0f, 100.0f, 0.0f, "%");
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("prime_numbers", 1), "Prime-number spacing", false));
    addFloat (layout, "repeat_count", "Rhythm tap count", 1.0f, 16.0f, 4.0f, "taps");
    addFloat (layout, "pattern_length_beats", "Pattern length", 1.0f, 8.0f, 4.0f, "beats");
    addFloat (layout, "warp", "Rhythm warp", -100.0f, 100.0f, 0.0f, "%");
    addChoice (layout, "grid_beats", "Rhythm grid",
               { "1/4", "1/8", "1/16", "1/32", "1/64" }, 2);
    addChoice (layout, "rhythm_shape", "Tap shape",
               { "Decay", "Reverse", "Swell", "Fade", "NonLin" }, 0);
    addChoice (layout, "pan_shape", "Pan shape",
               { "Center", "Alternate", "Wide", "Sweep" }, 1);
    addFloat (layout, "diffusion_amount", "Diffusion amount", 0.0f, 100.0f, 0.0f, "%");
    addFloat (layout, "diffusion_size_ms", "Diffusion size", 1.0f, 80.0f, 18.0f, "ms");
    addFloat (layout, "wobble_depth_ms", "Wobble depth", 0.0f, 20.0f, 0.0f, "ms");
    addFloat (layout, "wobble_rate_hz", "Wobble rate", 0.05f, 8.0f, 0.35f, "Hz");
    addChoice (layout, "wobble_shape", "Wobble shape",
               { "Sine", "Triangle", "Square", "Random Walk", "Random S/H" }, 0);
    for (const auto* band : { "low", "mid", "high" })
    {
        addFloat (layout, juce::String (band) + "_eq_gain",
                  juce::String (band).toUpperCase() + " EQ gain", -18.0f, 18.0f, 0.0f, "dB");
        addFloat (layout, juce::String (band) + "_eq_decay",
                  juce::String (band).toUpperCase() + " EQ decay", -12.0f, 12.0f, 0.0f, "dB");
    }
    for (int i = 0; i < tapCount; ++i)
    {
        const auto suffix = juce::String (i);
        addFloat (layout, "tap_time_" + suffix, "Tap " + juce::String (i + 1) + " time",
                  0.0f, 8.0f, static_cast<float> (i) * 0.5f, "beats");
        addFloat (layout, "tap_level_" + suffix, "Tap " + juce::String (i + 1) + " level",
                  0.0f, 1.0f, i < 4 ? 0.9f - 0.15f * i : 0.0f, "");
    }
    return layout;
}

float EchoMasterProcessor::getParameter (const juce::String& id) const
{
    const auto* value = parameters.getRawParameterValue (id);
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

float EchoMasterProcessor::getRealtimeParameter (RealtimeParameter index) const noexcept
{
    const auto* value = realtimeParameters[static_cast<std::size_t> (index)];
    return value != nullptr ? value->load (std::memory_order_relaxed) : 0.0f;
}

void EchoMasterProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

juce::StringArray EchoMasterProcessor::getSavedRhythmPatternNames()
{
    juce::StringArray names;
    const auto state = parameters.copyState();
    const auto patterns = state.getChildWithName ("RhythmPatterns");
    for (int i = 0; i < patterns.getNumChildren(); ++i)
        names.add (patterns.getChild (i).getProperty ("name").toString());
    return names;
}

bool EchoMasterProcessor::saveRhythmPattern (const juce::String& name)
{
    const auto trimmedName = name.trim();
    if (trimmedName.isEmpty())
        return false;

    auto state = parameters.copyState();
    auto patterns = state.getChildWithName ("RhythmPatterns");
    if (! patterns.isValid())
    {
        patterns = juce::ValueTree ("RhythmPatterns");
        state.addChild (patterns, -1, nullptr);
    }

    for (int i = patterns.getNumChildren(); --i >= 0;)
        if (patterns.getChild (i).getProperty ("name").toString().equalsIgnoreCase (trimmedName))
            patterns.removeChild (i, nullptr);

    juce::ValueTree pattern ("Pattern");
    pattern.setProperty ("name", trimmedName, nullptr);
    for (const auto* id : { "sync_mode", "tempo_bpm", "delay_ms", "division_left",
                            "repeat_count", "pattern_length_beats", "warp", "grid_beats",
                            "rhythm_shape", "pan_shape", "offset_ms", "accent", "width" })
        pattern.setProperty (id, getParameter (id), nullptr);
    for (int tap = 0; tap < tapCount; ++tap)
    {
        const auto suffix = juce::String (tap);
        pattern.setProperty ("tap_time_" + suffix,
                             getParameter ("tap_time_" + suffix), nullptr);
        pattern.setProperty ("tap_level_" + suffix,
                             getParameter ("tap_level_" + suffix), nullptr);
    }
    patterns.addChild (pattern, -1, nullptr);
    parameters.replaceState (state);
    return true;
}

bool EchoMasterProcessor::loadRhythmPattern (const juce::String& name)
{
    const auto state = parameters.copyState();
    const auto patterns = state.getChildWithName ("RhythmPatterns");
    for (int i = 0; i < patterns.getNumChildren(); ++i)
    {
        const auto pattern = patterns.getChild (i);
        if (! pattern.getProperty ("name").toString().equalsIgnoreCase (name.trim()))
            continue;

        setParameterValue ("mode", 3.0f);
        for (const auto* id : { "sync_mode", "tempo_bpm", "delay_ms", "division_left",
                                "repeat_count", "pattern_length_beats", "warp", "grid_beats",
                                "rhythm_shape", "pan_shape", "offset_ms", "accent", "width" })
            setParameterValue (id, static_cast<float> (pattern.getProperty (id)));
        for (int tap = 0; tap < tapCount; ++tap)
        {
            const auto suffix = juce::String (tap);
            setParameterValue ("tap_time_" + suffix,
                               static_cast<float> (pattern.getProperty ("tap_time_" + suffix)));
            setParameterValue ("tap_level_" + suffix,
                               static_cast<float> (pattern.getProperty ("tap_level_" + suffix)));
        }
        return true;
    }
    return false;
}

void EchoMasterProcessor::applyTap (double intervalMilliseconds)
{
    if (! std::isfinite (intervalMilliseconds) || intervalMilliseconds < 200.0
        || intervalMilliseconds > 2000.0)
        return;
    const auto mode = selectedIndex (getParameter ("sync_mode"), 3);
    if (mode == 2)
    {
        setParameterValue ("delay_ms", static_cast<float> (intervalMilliseconds));
        setParameterValue ("delay_right_ms", static_cast<float> (intervalMilliseconds));
    }
    else
    {
        const auto bpm = juce::jlimit (40.0, 300.0, 60000.0 / intervalMilliseconds);
        setParameterValue ("tempo_bpm", static_cast<float> (bpm));
        if (mode == 0)
        {
            const auto hostTempo = std::max (getTempoForBlock(), 1.0);
            const auto targetBeats = intervalMilliseconds * hostTempo / 60000.0;
            const auto closest = std::min_element (divisionBeats.begin(), divisionBeats.end(),
                [targetBeats] (double a, double b) { return std::abs (a - targetBeats) < std::abs (b - targetBeats); });
            setParameterValue ("division_left", static_cast<float> (
                std::distance (divisionBeats.begin(), closest)));
        }
    }
}

double EchoMasterProcessor::getTempoForBlock() const
{
    if (getParameter ("sync_mode") != 0.0f)
        return getParameter ("tempo_bpm");
    if (auto* currentPlayHead = getPlayHead())
        if (const auto position = currentPlayHead->getPosition())
            if (const auto bpm = position->getBpm())
                return juce::jlimit (40.0, 300.0, *bpm);
    return getParameter ("tempo_bpm");
}

double EchoMasterProcessor::getTailLengthSeconds() const
{
    const auto bpm = std::max (40.0, getTempoForBlock());
    const auto mode = selectedIndex (getParameter ("mode"), 4);
    const auto sync = selectedIndex (getParameter ("sync_mode"), 3);
    auto leftDelay = getParameter ("delay_ms") / 1000.0;
    auto rightDelay = getParameter ("delay_right_ms") / 1000.0;
    if (sync != 2)
    {
        leftDelay = 60.0 / bpm * divisionBeats[static_cast<std::size_t> (
            selectedIndex (getParameter ("division_left"), static_cast<int> (divisionBeats.size())))];
        rightDelay = 60.0 / bpm * divisionBeats[static_cast<std::size_t> (
            selectedIndex (getParameter ("division_right"), static_cast<int> (divisionBeats.size())))];
    }
    double delay = leftDelay;
    if (mode == 3)
        delay = (sync == 2 ? getParameter ("delay_ms") / 1000.0 : 60.0 / bpm)
              * getParameter ("pattern_length_beats");
    else if (mode == 1)
        delay = std::max (leftDelay, rightDelay);
    else if (mode == 2)
        delay = leftDelay + rightDelay;
    const auto feedback = juce::jlimit (0.0f, 0.97f, getParameter ("feedback") / 100.0f);
    if (feedback <= 0.0f)
        return delay;
    return std::min (60.0, delay * std::ceil (std::log (0.001) / std::log (feedback)));
}

void EchoMasterProcessor::prepareToPlay (double rate, int)
{
    sampleRate = std::max (1.0, rate);
    static constexpr std::array<const char*, realtimeParameterCount> parameterIds {
        "mode", "style", "sync_mode", "tempo_bpm", "delay_ms", "delay_right_ms",
        "division_left", "division_right", "feedback", "mix", "saturation",
        "input_gain_db", "output_gain_db", "low_cut_hz", "high_cut_hz", "width",
        "offset_ms", "accent", "balance", "feedback_mix", "feedback_balance",
        "prime_numbers", "repeat_count", "pattern_length_beats", "warp", "grid_beats",
        "rhythm_shape", "pan_shape", "diffusion_amount", "diffusion_size_ms",
        "wobble_depth_ms", "wobble_rate_hz", "wobble_shape",
        "low_eq_gain", "low_eq_decay", "mid_eq_gain", "mid_eq_decay",
        "high_eq_gain", "high_eq_decay"
    };
    for (std::size_t i = 0; i < parameterIds.size(); ++i)
        realtimeParameters[i] = parameters.getRawParameterValue (parameterIds[i]);
    for (int i = 0; i < tapCount; ++i)
    {
        const auto suffix = juce::String (i);
        tapTimeParameters[static_cast<std::size_t> (i)] =
            parameters.getRawParameterValue ("tap_time_" + suffix);
        tapLevelParameters[static_cast<std::size_t> (i)] =
            parameters.getRawParameterValue ("tap_level_" + suffix);
    }
    const auto capacity = static_cast<std::size_t> (std::ceil (sampleRate * 8.0)) + 4;
    for (auto& line : delayLines)
        line.assign (capacity, 0.0f);
    for (auto& channel : diffusionLines)
        for (auto& line : channel)
            line.assign (static_cast<std::size_t> (std::ceil (sampleRate * 0.081)) + 4, 0.0f);
    writeIndex = 0;
    processedSamples = 0;
    for (auto& channel : diffusionIndices)
        channel.fill (0);
    lowCutState.fill (0.0f);
    highCutInput.fill (0.0f);
    highCutState.fill (0.0f);
    lowBandState.fill (0.0f);
    midBandState.fill (0.0f);
    wobblePhase = 0.0;
    randomState = 0x6d2b79f5u;
    randomCurrent = 0.0f;
    inputPeaks[0].store (0.0f, std::memory_order_relaxed);
    inputPeaks[1].store (0.0f, std::memory_order_relaxed);
    outputPeaks[0].store (0.0f, std::memory_order_relaxed);
    outputPeaks[1].store (0.0f, std::memory_order_relaxed);
}

void EchoMasterProcessor::releaseResources()
{
    for (auto& line : delayLines)
        line.clear();
    for (auto& channel : diffusionLines)
        for (auto& line : channel)
            line.clear();
}

float EchoMasterProcessor::readDelay (int channel, double delaySamples) const noexcept
{
    const auto& line = delayLines[static_cast<std::size_t> (channel)];
    if (line.empty())
        return 0.0f;
    delaySamples = juce::jlimit (1.0, static_cast<double> (line.size() - 2), delaySamples);
    auto position = static_cast<double> (writeIndex) - delaySamples;
    if (position < 0.0)
        position += static_cast<double> (line.size());
    const auto index0 = static_cast<std::size_t> (position);
    const auto index1 = (index0 + 1) % line.size();
    const auto fraction = static_cast<float> (position - static_cast<double> (index0));
    return line[index0] + (line[index1] - line[index0]) * fraction;
}

float EchoMasterProcessor::applyDiffusion (int channel, float input) noexcept
{
    const auto style = styleTones[static_cast<std::size_t> (
        selectedIndex (getRealtimeParameter (styleParam), 31))];
    const auto amount = std::max (getRealtimeParameter (diffusionAmountParam) / 100.0f,
                                  style.diffusion);
    if (amount <= 0.0001f)
        return input;
    const auto size = getRealtimeParameter (diffusionSizeParam);
    constexpr std::array<float, 4> ratios { 0.71f, 0.89f, 1.13f, 1.41f };
    auto value = input;
    for (std::size_t stage = 0; stage < ratios.size(); ++stage)
    {
        auto& line = diffusionLines[static_cast<std::size_t> (channel)][stage];
        if (line.empty())
            continue;
        const auto length = juce::jlimit<std::size_t> (1, line.size() - 1,
            static_cast<std::size_t> (std::max (1.0, sampleRate * size * ratios[stage] / 1000.0)));
        auto& index = diffusionIndices[static_cast<std::size_t> (channel)][stage];
        const auto read = (index + line.size() - length) % line.size();
        const auto delayed = line[read];
        constexpr float coefficient = 0.58f;
        const auto output = -coefficient * value + delayed;
        line[index] = value + coefficient * output;
        index = (index + 1) % line.size();
        value = output;
    }
    return input * (1.0f - amount) + value * amount;
}

float EchoMasterProcessor::applyTone (int channel, float input, float repeatDecay) noexcept
{
    const auto index = static_cast<std::size_t> (channel);
    const auto style = styleTones[static_cast<std::size_t> (
        selectedIndex (getRealtimeParameter (styleParam), 31))];
    const auto lowCut = std::max (style.lowCut, getRealtimeParameter (lowCutParam));
    const auto highCut = std::min (style.highCut, getRealtimeParameter (highCutParam));
    const auto hp = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi
                                               * juce::jlimit (20.0, sampleRate * 0.45,
                                                               static_cast<double> (lowCut)) / sampleRate));
    const auto lp = static_cast<float> (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                               * juce::jlimit (20.0, sampleRate * 0.45,
                                                               static_cast<double> (highCut)) / sampleRate));
    const auto highPassed = hp * (highCutState[index] + input - highCutInput[index]);
    highCutInput[index] = input;
    highCutState[index] = highPassed;
    lowCutState[index] += lp * (highPassed - lowCutState[index]);
    const auto low = lowCutState[index];

    const auto lowCoeff = static_cast<float> (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                                               * 220.0 / sampleRate));
    const auto midCoeff = static_cast<float> (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                                               * 1800.0 / sampleRate));
    auto& lowBand = lowBandState[index];
    auto& midBand = midBandState[index];
    lowBand += lowCoeff * (low - lowBand);
    midBand += midCoeff * (low - midBand);
    const auto lowMid = lowBand;
    const auto mid = midBand - lowBand;
    const auto high = low - midBand;
    const auto lowGain = juce::Decibels::decibelsToGain (
        getRealtimeParameter (lowEqGainParam) + repeatDecay * getRealtimeParameter (lowEqDecayParam));
    const auto midGain = juce::Decibels::decibelsToGain (
        getRealtimeParameter (midEqGainParam) + repeatDecay * getRealtimeParameter (midEqDecayParam));
    const auto highGain = juce::Decibels::decibelsToGain (
        getRealtimeParameter (highEqGainParam) + repeatDecay * getRealtimeParameter (highEqDecayParam));
    return lowMid * lowGain + mid * midGain + high * highGain;
}

void EchoMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = std::min (2, buffer.getNumChannels());
    if (channels == 0 || delayLines[0].empty())
        return;
    for (int channel = 0; channel < channels; ++channel)
        inputPeaks[static_cast<std::size_t> (channel)].store (
            buffer.getMagnitude (channel, 0, buffer.getNumSamples()),
            std::memory_order_relaxed);
    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());

    const int mode = selectedIndex (getRealtimeParameter (modeParam), 4);
    const int sync = selectedIndex (getRealtimeParameter (syncParam), 3);
    auto bpm = static_cast<double> (getRealtimeParameter (tempoParam));
    if (sync == 0)
        if (auto* currentPlayHead = getPlayHead())
            if (const auto position = currentPlayHead->getPosition())
                if (const auto hostBpm = position->getBpm())
                    bpm = juce::jlimit (40.0, 300.0, *hostBpm);
    bpm = std::max (40.0, bpm);
    const auto beatMs = 60000.0 / bpm;
    const auto baseLeft = sync == 2 ? static_cast<double> (getRealtimeParameter (delayParam))
        : beatMs * divisionBeats[static_cast<std::size_t> (
            selectedIndex (getRealtimeParameter (divisionParam), static_cast<int> (divisionBeats.size())))];
    const auto baseRight = sync == 2 ? static_cast<double> (getRealtimeParameter (delayRightParam))
        : beatMs * divisionBeats[static_cast<std::size_t> (
            selectedIndex (getRealtimeParameter (divisionRightParam), static_cast<int> (divisionBeats.size())))];
    auto echo1Ms = baseLeft;
    auto echo2Ms = baseRight;
    if (getRealtimeParameter (primeParam) >= 0.5f && mode != 3)
    {
        echo1Ms = snapToPrimeSampleCount (echo1Ms, sampleRate);
        echo2Ms = snapToPrimeSampleCount (echo2Ms, sampleRate);
    }
    const auto offset = static_cast<double> (getRealtimeParameter (offsetParam));
    const auto width = getRealtimeParameter (widthParam) / 100.0f;
    const auto feedback = juce::jlimit (0.0f, 0.97f, getRealtimeParameter (feedbackParam) / 100.0f);
    const auto feedbackMix = getRealtimeParameter (feedbackMixParam) / 100.0f;
    const auto feedbackBalance = getRealtimeParameter (feedbackBalanceParam) / 100.0f;
    const auto balance = getRealtimeParameter (balanceParam) / 100.0f;
    const auto wet = getRealtimeParameter (mixParam) / 100.0f;
    const auto inputGain = juce::Decibels::decibelsToGain (getRealtimeParameter (inputGainParam));
    const auto outputGain = juce::Decibels::decibelsToGain (getRealtimeParameter (outputGainParam));
    const auto patternLength = static_cast<double> (getRealtimeParameter (patternLengthParam));
    const auto patternMs = sync == 2 ? static_cast<double> (getRealtimeParameter (delayParam)) * patternLength
                                    : beatMs * patternLength;
    const int taps = juce::jlimit (1, tapCount,
        static_cast<int> (std::lround (getRealtimeParameter (repeatCountParam))));
    const int shape = selectedIndex (getRealtimeParameter (rhythmShapeParam), 5);
    const int panShape = selectedIndex (getRealtimeParameter (panShapeParam), 4);
    const int wobbleShape = selectedIndex (getRealtimeParameter (wobbleShapeParam), 5);
    const auto styleIndex = selectedIndex (getRealtimeParameter (styleParam), static_cast<int> (styleTones.size()));
    const auto profile = styleTones[static_cast<std::size_t> (styleIndex)];
    const auto sat = getRealtimeParameter (saturationParam) / 100.0f;
    const auto wobbleDepth = getRealtimeParameter (wobbleDepthParam);
    const auto wobbleRate = getRealtimeParameter (wobbleRateParam);
    std::array<float, 2> peaks {};

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        std::array<float, 2> dry {
            channels > 0 ? buffer.getSample (0, sample) : 0.0f,
            channels > 1 ? buffer.getSample (1, sample) : 0.0f
        };
        const auto mono = channels == 1 ? dry[0] : (dry[0] + dry[1]) * 0.5f;
        auto phase = static_cast<float> (wobblePhase);
        float wobble = std::sin (2.0f * pi * phase);
        if (wobbleShape == 1)
            wobble = 1.0f - 4.0f * std::abs (phase - std::floor (phase + 0.5f));
        else if (wobbleShape == 2)
            wobble = phase < 0.5f ? 1.0f : -1.0f;
        else if (wobbleShape >= 3)
        {
            randomState ^= randomState << 13;
            randomState ^= randomState >> 17;
            randomState ^= randomState << 5;
            const auto random = static_cast<float> (randomState & 0xffffu) / 32767.5f - 1.0f;
            if (wobbleShape == 3)
                randomCurrent += (random - randomCurrent) * 0.002f;
            else if (phase < static_cast<float> (wobbleRate / sampleRate))
                randomCurrent = random;
            wobble = randomCurrent;
        }
        wobblePhase += wobbleRate / sampleRate;
        wobblePhase -= std::floor (wobblePhase);
        const auto wobbleSamples = static_cast<double> (wobble * wobbleDepth * sampleRate / 1000.0);
        std::array<float, 2> echoes {};
        std::array<float, 2> nextFeedback {};
        std::array<float, 2> delayMs { static_cast<float> (baseLeft), static_cast<float> (baseRight) };

        if (mode == 0)
        {
            delayMs[0] = static_cast<float> (echo1Ms + offset * 0.5);
            delayMs[1] = static_cast<float> (echo1Ms - offset * 0.5);
        }
        if (mode == 1)
        {
            delayMs[0] = static_cast<float> (echo1Ms);
            delayMs[1] = static_cast<float> (echo2Ms);
        }
        if (mode == 2)
        {
            delayMs[0] = static_cast<float> (echo1Ms);
            delayMs[1] = static_cast<float> (echo2Ms);
        }

        if (mode == 3)
        {
            std::array<float, 2> tapSums {};
            for (int tap = 0; tap < taps; ++tap)
            {
                const auto* rawTapTime = tapTimeParameters[static_cast<std::size_t> (tap)];
                auto position = rawTapTime != nullptr ? static_cast<double> (
                    rawTapTime->load (std::memory_order_relaxed)) : 0.0;
                const auto warp = getRealtimeParameter (warpParam) / 100.0;
                const auto normalized = patternLength > 0.0 ? position / patternLength : 0.0;
                position = std::clamp (position + warp * (normalized - 0.5) * patternLength, 0.0, patternLength);
                if (getRealtimeParameter (primeParam) >= 0.5f)
                    position = snapToPrimeSampleCount (
                        position * (patternMs / patternLength), sampleRate)
                        / (patternMs / patternLength);
                const auto delaySamples = std::max (1.0, position * (patternMs / patternLength)
                                                      * sampleRate / 1000.0 + wobbleSamples);
                const auto offsetSamples = offset * sampleRate / 2000.0;
                const auto* rawTapLevel = tapLevelParameters[static_cast<std::size_t> (tap)];
                auto level = rawTapLevel != nullptr
                    ? rawTapLevel->load (std::memory_order_relaxed) : 0.0f;
                const auto progress = taps > 1 ? static_cast<float> (tap) / static_cast<float> (taps - 1) : 0.0f;
                if (shape == 0) level *= 1.0f - 0.65f * progress;
                else if (shape == 1) level *= 0.35f + 0.65f * progress;
                else if (shape == 2) level *= 0.25f + 0.75f * std::sin (pi * progress);
                else if (shape == 3) level *= 1.0f - 0.65f * std::sin (pi * progress);
                else level *= (tap % 3 == 1 ? 0.45f : (tap % 4 == 2 ? 0.78f : 1.0f));
                const auto accent = getRealtimeParameter (accentParam) / 100.0f;
                level *= juce::jlimit (0.0f, 2.0f, 1.0f + accent * (tap % 2 == 0 ? 1.0f : -1.0f));
                auto left = readDelay (0, delaySamples + offsetSamples);
                auto right = readDelay (1, delaySamples - offsetSamples);
                float pan = 0.0f;
                if (panShape == 1) pan = tap % 2 == 0 ? -0.75f : 0.75f;
                else if (panShape == 2) pan = tap % 2 == 0 ? -1.0f : 1.0f;
                else if (panShape == 3) pan = taps > 1 ? -1.0f + 2.0f * progress : 0.0f;
                const auto center = (left + right) * 0.5f;
                left = center * (1.0f - pan);
                right = center * (1.0f + pan);
                tapSums[0] += left * level;
                tapSums[1] += right * level;
            }
            const auto normalization = 1.0f / std::sqrt (static_cast<float> (std::max (1, taps)));
            echoes[0] = tapSums[0] * normalization;
            echoes[1] = tapSums[1] * normalization;
            nextFeedback = echoes;
        }
        else if (mode == 2)
        {
            const auto ping = readDelay (0, std::max (1.0, delayMs[0] * sampleRate / 1000.0 + wobbleSamples));
            const auto pong = readDelay (1, std::max (1.0, delayMs[1] * sampleRate / 1000.0 + wobbleSamples));
            echoes = { ping, pong };
            nextFeedback = { pong, ping };
        }
        else
        {
            const auto widthOffset = mode == 0 ? static_cast<double> (width * baseLeft * 0.12f) : 0.0;
            const auto firstDelay = std::max (1.0, delayMs[0] * sampleRate / 1000.0 + wobbleSamples + widthOffset);
            const auto secondDelay = std::max (1.0, delayMs[1] * sampleRate / 1000.0 - wobbleSamples - widthOffset);
            echoes[0] = readDelay (0, firstDelay);
            echoes[1] = readDelay (1, secondDelay);
            const auto cross = feedbackMix;
            nextFeedback[0] = echoes[0] * (1.0f - cross) + echoes[1] * cross;
            nextFeedback[1] = echoes[1] * (1.0f - cross) + echoes[0] * cross;
        }

        const auto inputScale = inputGain * profile.drive;
        for (int channel = 0; channel < 2; ++channel)
        {
            echoes[static_cast<std::size_t> (channel)] =
                applyTone (channel, echoes[static_cast<std::size_t> (channel)], 1.0f);
            if (sat > 0.0f || profile.drive > 1.01f)
            {
                const auto drive = 1.0f + sat * 6.0f + (profile.drive - 1.0f) * 2.0f;
                echoes[static_cast<std::size_t> (channel)] =
                    std::tanh (echoes[static_cast<std::size_t> (channel)] * drive) / drive;
            }
            echoes[static_cast<std::size_t> (channel)] =
                applyDiffusion (channel, echoes[static_cast<std::size_t> (channel)]);
        }
        if (mode != 3)
        {
            const auto accent = getRealtimeParameter (accentParam) / 100.0f;
            for (int channel = 0; channel < 2; ++channel)
            {
                const auto delaySamples = std::max (1.0,
                    static_cast<double> (delayMs[static_cast<std::size_t> (channel)])
                    * sampleRate / 1000.0);
                auto repeat = static_cast<std::uint64_t> (
                    static_cast<double> (processedSamples) / delaySamples);
                if (repeat > 0)
                    --repeat;
                const auto emphasis = (repeat % 2 == 0 ? 1.0f : -1.0f) * accent;
                echoes[static_cast<std::size_t> (channel)] *= juce::jlimit (0.0f, 2.0f, 1.0f + emphasis);
            }
        }
        nextFeedback = echoes;

        const auto fbScale = juce::jlimit (0.0f, 0.97f, feedback);
        if (mode == 2)
        {
            const auto monoInput = mono * inputScale;
            nextFeedback[0] = monoInput + echoes[1] * fbScale;
            nextFeedback[1] = echoes[0] * fbScale;
        }
        else if (mode == 1)
        {
            const auto leftFb = juce::jlimit (0.0f, 0.97f,
                fbScale * juce::jlimit (0.0f, 2.0f, 1.0f - feedbackBalance));
            const auto rightFb = juce::jlimit (0.0f, 0.97f,
                fbScale * juce::jlimit (0.0f, 2.0f, 1.0f + feedbackBalance));
            const auto leftCross = nextFeedback[0] * (1.0f - feedbackMix)
                                 + nextFeedback[1] * feedbackMix;
            const auto rightCross = nextFeedback[1] * (1.0f - feedbackMix)
                                  + nextFeedback[0] * feedbackMix;
            nextFeedback[0] = dry[0] * inputScale + leftCross * leftFb;
            nextFeedback[1] = dry[1] * inputScale + rightCross * rightFb;
        }
        else
        {
            nextFeedback[0] = (mode == 3 ? mono : dry[0]) * inputScale + nextFeedback[0] * fbScale;
            nextFeedback[1] = (mode == 3 ? mono : dry[1]) * inputScale + nextFeedback[1] * fbScale;
        }

        for (int channel = 0; channel < 2; ++channel)
        {
            auto write = std::tanh (nextFeedback[static_cast<std::size_t> (channel)] * 1.2f) / 1.2f;
            delayLines[static_cast<std::size_t> (channel)][writeIndex] = write;
        }
        if (mode == 2 && channels == 1)
            echoes[0] += echoes[1];

        std::array<float, 2> output {
            dry[0] * (1.0f - wet) + echoes[0] * wet,
            dry[1] * (1.0f - wet) + echoes[1] * wet
        };
        if (mode == 1 || mode == 2)
        {
            const auto leftGain = std::sqrt (juce::jlimit (0.0f, 2.0f, 1.0f - balance));
            const auto rightGain = std::sqrt (juce::jlimit (0.0f, 2.0f, 1.0f + balance));
            output[0] = dry[0] * (1.0f - wet) + echoes[0] * wet * leftGain;
            output[1] = dry[1] * (1.0f - wet) + echoes[1] * wet * rightGain;
        }
        if ((mode == 0 || mode == 2) && channels == 2)
        {
            const auto mid = (echoes[0] + echoes[1]) * 0.5f;
            const auto side = (echoes[0] - echoes[1]) * 0.5f * width;
            auto left = mid + side;
            auto right = mid - side;
            if (mode == 2)
            {
                left *= std::sqrt (juce::jlimit (0.0f, 2.0f, 1.0f - balance));
                right *= std::sqrt (juce::jlimit (0.0f, 2.0f, 1.0f + balance));
            }
            output[0] = dry[0] * (1.0f - wet) + left * wet;
            output[1] = dry[1] * (1.0f - wet) + right * wet;
        }
        for (int channel = 0; channel < channels; ++channel)
        {
            const auto dryContribution = dry[static_cast<std::size_t> (channel)] * (1.0f - wet);
            const auto wetContribution = (output[static_cast<std::size_t> (channel)] - dryContribution)
                                       * outputGain;
            const auto value = dryContribution + wetContribution;
            buffer.setSample (channel, sample, value);
            peaks[static_cast<std::size_t> (channel)] =
                std::max (peaks[static_cast<std::size_t> (channel)], std::abs (value));
        }
        writeIndex = (writeIndex + 1) % delayLines[0].size();
        ++processedSamples;
    }
    outputPeaks[0].store (peaks[0], std::memory_order_relaxed);
    outputPeaks[1].store (peaks[1], std::memory_order_relaxed);
}

juce::AudioProcessorEditor* EchoMasterProcessor::createEditor()
{
    return createEchoMasterEditor (*this);
}

void EchoMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void EchoMasterProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        const auto restored = juce::ValueTree::fromXml (*xml);
        if (restored.isValid() && restored.getType() == parameters.state.getType())
            parameters.replaceState (restored);
    }
}
