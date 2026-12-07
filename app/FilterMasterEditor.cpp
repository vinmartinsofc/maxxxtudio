#include "FilterMasterEditor.h"

#include "FilterMasterProcessor.h"
#include "Fonts.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxLayoutTokens.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
#include "MxToggle.h"
#include "Theme.h"

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
constexpr std::array<const char*, 6> filterTypes {
    "Low Pass", "High Pass", "Band Pass", "Notch", "Low Shelf", "High Shelf"
};
constexpr std::array<const char*, 4> slopes {
    "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct"
};
constexpr std::array<const char*, 6> divisions {
    "1/1", "1/2", "1/4", "1/8", "1/16", "1/32"
};

juce::String filterId (int index, const juce::String& suffix)
{
    return "filter_" + juce::String (index + 1) + "_" + suffix;
}

juce::StringArray strings (const auto& source)
{
    juce::StringArray result;
    for (const auto* item : source)
        result.add (item);
    return result;
}

float frequencyForX (float x, juce::Rectangle<float> bounds)
{
    const auto proportion = juce::jlimit (0.0f, 1.0f,
        (x - bounds.getX()) / juce::jmax (1.0f, bounds.getWidth()));
    return 20.0f * std::pow (1000.0f, proportion);
}

float xForFrequency (float frequency, juce::Rectangle<float> bounds)
{
    const auto proportion = std::log (juce::jlimit (20.0f, 20000.0f, frequency) / 20.0f)
                          / std::log (1000.0f);
    return bounds.getX() + bounds.getWidth() * proportion;
}

float qForY (float y, juce::Rectangle<float> bounds)
{
    const auto proportion = 1.0f - juce::jlimit (0.0f, 1.0f,
        (y - bounds.getY()) / juce::jmax (1.0f, bounds.getHeight()));
    return 0.3f * std::pow (20.0f / 0.3f, proportion);
}

float yForQ (float q, juce::Rectangle<float> bounds)
{
    const auto proportion = std::log (juce::jlimit (0.3f, 20.0f, q) / 0.3f)
                          / std::log (20.0f / 0.3f);
    return bounds.getBottom() - bounds.getHeight() * proportion;
}

class FilterResponseView final : public juce::Component,
                                 private juce::ChangeListener
{
public:
    explicit FilterResponseView (FilterMasterProcessor& effect)
        : processor (effect), skin (mx::MxSkin::current())
    {
        spectrumDb.fill (-72.0f);
        addAndMakeVisible (glass);
        glass.setInterceptsMouseClicks (false, false);
        glass.setContentPainter ([this] (juce::Graphics& g, juce::Rectangle<float> area)
        {
            drawResponse (g, area);
        });
        mx::MxSkinManager::getInstance().addChangeListener (this);
    }

    ~FilterResponseView() override
    {
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void setSelectedFilter (int index)
    {
        selectedFilter = juce::jlimit (0, FilterMasterProcessor::filterCount - 1, index);
        repaint();
    }

    void updateSpectrum()
    {
        if (! processor.copySpectrumSnapshot (fftData.data(),
                                              FilterMasterProcessor::spectrumBufferSize))
            return;

        std::fill (fftData.begin() + FilterMasterProcessor::spectrumBufferSize,
                   fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        const auto binCount = FilterMasterProcessor::spectrumBufferSize / 2;
        for (int bin = 1; bin < binCount; ++bin)
        {
            const auto magnitude = fftData[static_cast<std::size_t> (bin)]
                                 / static_cast<float> (FilterMasterProcessor::spectrumBufferSize);
            const auto target = juce::jlimit (-72.0f, 0.0f,
                juce::Decibels::gainToDecibels (magnitude, -72.0f));
            auto& current = spectrumDb[static_cast<std::size_t> (bin)];
            current = target > current ? target : current * 0.82f + target * 0.18f;
        }
        repaint();
    }

    void resized() override { glass.setBounds (getLocalBounds()); }

    void paint (juce::Graphics&) override {}

    void mouseDown (const juce::MouseEvent& event) override
    {
        dragFilter = nearestFilter (event.position);
        if (dragFilter >= 0)
            drag (event.position);
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (dragFilter >= 0)
            drag (event.position);
    }

    void mouseUp (const juce::MouseEvent&) override { dragFilter = -1; }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        skin = mx::MxSkin::current (juce::jmax (1, getWidth()),
                                    juce::jmax (1, getHeight()),
                                    getDesktopScaleFactor());
        repaint();
    }

    juce::Rectangle<float> graphBounds() const
    {
        return getLocalBounds().toFloat().reduced (30.0f, 26.0f);
    }

    juce::Point<float> nodePosition (int index, juce::Rectangle<float> graph) const
    {
        return {
            xForFrequency (processor.getParameterValue (filterId (index, "cutoff")), graph),
            yForQ (processor.getParameterValue (filterId (index, "q")), graph)
        };
    }

    int nearestFilter (juce::Point<float> position) const
    {
        const auto graph = graphBounds();
        int nearest = -1;
        float distance = 15.0f;
        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            const auto delta = nodePosition (index, graph).getDistanceFrom (position);
            if (delta < distance)
            {
                nearest = index;
                distance = delta;
            }
        }
        return nearest;
    }

    void drag (juce::Point<float> position)
    {
        const auto graph = graphBounds();
        processor.setParameterValue (filterId (dragFilter, "cutoff"),
                                     frequencyForX (position.x, graph));
        processor.setParameterValue (filterId (dragFilter, "q"), qForY (position.y, graph));
        repaint();
    }

    float responseDb (float frequency) const
    {
        auto responseFor = [frequency] (float cutoff, float q, int type, float gain, int slope)
        {
            const auto ratio = frequency / juce::jmax (1.0f, cutoff);
            constexpr std::array<float, 4> slopeFactors { 1.0f, 2.0f, 4.0f, 8.0f };
            const auto steepness = slopeFactors[static_cast<std::size_t> (
                juce::jlimit (0, 3, slope))]
                * std::sqrt (juce::jlimit (0.25f, 16.0f, q / 0.707f));
            switch (type)
            {
                case 0: return std::clamp (-20.0f * steepness
                    * std::log10 (juce::jmax (1.0f, ratio)), -72.0f, 12.0f);
                case 1: return std::clamp (20.0f * steepness
                    * std::log10 (juce::jmax (1.0f, 1.0f / ratio)), -72.0f, 12.0f);
                case 2:
                {
                    const auto distance = std::abs (std::log2 (juce::jmax (0.001f, ratio)));
                    return std::clamp (-distance * 12.0f / juce::jmax (0.3f, q),
                                       -72.0f, 0.0f);
                }
                case 3:
                {
                    const auto distance = std::abs (std::log2 (juce::jmax (0.001f, ratio)));
                    return -std::max (0.0f, 18.0f - distance * 24.0f * q);
                }
                case 4:
                    return gain / (1.0f + std::pow (ratio, 2.0f * steepness));
                case 5:
                    return gain * (1.0f - 1.0f / (1.0f
                        + std::pow (ratio, 2.0f * steepness)));
                default: return 0.0f;
            }
        };

        const auto routing = static_cast<int> (std::round (processor.getParameterValue ("routing")));
        float total = 0.0f;
        int active = 0;
        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            const auto prefix = filterId (index, "");
            if (processor.getParameterValue (prefix + "enabled") < 0.5f)
                continue;
            const auto type = static_cast<int> (std::round (
                processor.getParameterValue (prefix + "type")));
            const auto slope = static_cast<int> (std::round (
                processor.getParameterValue (prefix + "slope")));
            const auto gain = processor.getParameterValue (prefix + "gain");
            const auto q = processor.getParameterValue (prefix + "q");
            const auto cutoff = processor.getParameterValue (prefix + "cutoff");
            const auto band = responseFor (cutoff, q, type, gain, slope);
            if (routing == 0)
                total += band;
            else
                total += std::pow (10.0f, band / 20.0f);
            ++active;
        }
        if (active == 0)
            return 0.0f;
        if (routing != 0)
            total = 20.0f * std::log10 (juce::jmax (0.0001f, total / active));
        return std::clamp (total, -72.0f, 12.0f);
    }

    void drawResponse (juce::Graphics& g, juce::Rectangle<float> area)
    {
        auto graph = area.reduced (18.0f, 14.0f);
        graph.removeFromTop (4.0f);
        if (graph.getWidth() < 30.0f || graph.getHeight() < 25.0f)
            return;

        constexpr std::array<float, 5> referenceDb { 0.0f, -18.0f, -36.0f, -54.0f, -72.0f };
        for (const auto db : referenceDb)
        {
            const auto y = graph.getBottom() - (db + 72.0f) / 84.0f * graph.getHeight();
            g.setColour (skin.meterScale.withAlpha (db == 0.0f ? 0.22f : 0.12f));
            g.drawHorizontalLine (juce::roundToInt (y), graph.getX(), graph.getRight());
            g.setColour (skin.meterScale.withAlpha (0.76f));
            g.setFont (Fonts::mono (8.0f));
            g.drawText (juce::String (juce::roundToInt (db)), 0,
                        juce::roundToInt (y - 5.0f), juce::roundToInt (graph.getX() - 3.0f),
                        10, juce::Justification::centredRight, false);
        }

        constexpr std::array<float, 10> frequencyMarks {
            20.0f, 40.0f, 100.0f, 250.0f, 500.0f,
            1000.0f, 2500.0f, 5000.0f, 10000.0f, 20000.0f
        };
        for (const auto frequency : frequencyMarks)
        {
            const auto x = xForFrequency (frequency, graph);
            g.setColour (skin.meterScale.withAlpha (0.12f));
            g.drawVerticalLine (juce::roundToInt (x), graph.getY(), graph.getBottom());
            g.setColour (skin.meterScale.withAlpha (0.76f));
            g.setFont (Fonts::mono (8.0f));
            const auto label = frequency >= 1000.0f
                ? juce::String (frequency / 1000.0f, frequency >= 10000.0f ? 0 : 1) + "k"
                : juce::String (juce::roundToInt (frequency));
            g.drawText (label, juce::roundToInt (x - 18.0f),
                        juce::roundToInt (graph.getBottom() + 2.0f), 36, 12,
                        juce::Justification::centred, false);
        }

        juce::Path spectrum;
        const auto nyquist = static_cast<float> (processor.getSampleRate() * 0.5);
        constexpr int points = 180;
        for (int point = 0; point <= points; ++point)
        {
            const auto x = graph.getX() + graph.getWidth()
                * static_cast<float> (point) / static_cast<float> (points);
            const auto frequency = frequencyForX (x, graph);
            const auto bin = juce::jlimit (1, FilterMasterProcessor::spectrumBufferSize / 2 - 1,
                juce::roundToInt (frequency / juce::jmax (1.0f, nyquist)
                                  * (FilterMasterProcessor::spectrumBufferSize / 2)));
            const auto db = spectrumDb[static_cast<std::size_t> (bin)];
            const auto y = graph.getBottom() - (db + 72.0f) / 72.0f * graph.getHeight();
            if (point == 0)
                spectrum.startNewSubPath (x, y);
            else
                spectrum.lineTo (x, y);
        }
        g.setColour (skin.meterScale.withAlpha (0.34f));
        g.strokePath (spectrum, juce::PathStrokeType (1.0f));

        juce::Path response;
        for (int point = 0; point <= points; ++point)
        {
            const auto x = graph.getX() + graph.getWidth()
                * static_cast<float> (point) / static_cast<float> (points);
            const auto db = responseDb (frequencyForX (x, graph));
            const auto y = graph.getBottom() - (db + 72.0f) / 84.0f * graph.getHeight();
            if (point == 0)
                response.startNewSubPath (x, y);
            else
                response.lineTo (x, y);
        }
        g.setColour (skin.accentGlow.withAlpha (0.18f));
        g.strokePath (response, juce::PathStrokeType (6.0f));
        g.setColour (skin.accentStart.withAlpha (0.94f));
        g.strokePath (response, juce::PathStrokeType (2.0f));

        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            const auto prefix = filterId (index, "");
            const bool enabled = processor.getParameterValue (prefix + "enabled") >= 0.5f;
            const auto node = nodePosition (index, graph);
            const auto lfoRange = std::abs (processor.getParameterValue (prefix + "lfo_cutoff_amount"));
            const auto envRange = std::abs (processor.getParameterValue (prefix + "env_cutoff_amount"));
            const auto rangeOctaves = std::min (8.0f, lfoRange + envRange);
            if (enabled && rangeOctaves > 0.02f)
            {
                const auto radius = graph.getWidth() * std::min (0.16f, rangeOctaves * 0.035f);
                g.setColour (skin.accentEnd.withAlpha (0.12f));
                g.fillEllipse (node.x - radius, node.y - radius, radius * 2.0f, radius * 2.0f);
                g.setColour (skin.accentEnd.withAlpha (0.6f));
                g.drawEllipse (node.x - radius, node.y - radius,
                               radius * 2.0f, radius * 2.0f, 1.0f);
            }
            const auto selected = index == selectedFilter;
            g.setColour (selected ? skin.accentEnd
                                  : enabled ? skin.rimLight
                                            : skin.meterScale.withAlpha (0.65f));
            g.fillEllipse (node.x - (selected ? 6.0f : 4.5f),
                           node.y - (selected ? 6.0f : 4.5f),
                           selected ? 12.0f : 9.0f, selected ? 12.0f : 9.0f);
            g.setColour (skin.meterWell);
            g.drawEllipse (node.x - 3.0f, node.y - 3.0f, 6.0f, 6.0f, 1.0f);
            g.setColour (enabled ? skin.textPrimary : skin.textSecondary);
            g.setFont (Fonts::label (9.0f));
            g.drawText (juce::String (index + 1),
                        juce::roundToInt (node.x + 7.0f),
                        juce::roundToInt (node.y - 12.0f), 14, 14,
                        juce::Justification::centredLeft, false);
        }
    }

    FilterMasterProcessor& processor;
    mx::MxSkin skin;
    mx::MxGlassDisplay glass;
    juce::dsp::FFT fft { 10 };
    std::array<float, FilterMasterProcessor::spectrumBufferSize * 2> fftData {};
    std::array<float, FilterMasterProcessor::spectrumBufferSize / 2> spectrumDb {};
    int selectedFilter = 0;
    int dragFilter = -1;
};

class FilterMasterBody final : public juce::Component
{
public:
    explicit FilterMasterBody (FilterMasterProcessor& effect)
        : processor (effect), state (effect.getParameters())
    {
        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            auto tab = std::make_unique<mx::MxButton> ("FILTER " + juce::String (index + 1));
            tab->setRectangularStyle (true);
            tab->setClickingTogglesState (true);
            tab->setRadioGroupId (4711);
            tab->onClick = [this, index] { selectFilter (index); };
            addAndMakeVisible (*tab);
            tabs.push_back (std::move (tab));
            auto toggle = std::make_unique<mx::MxToggle> (
                state, filterId (index, "enabled"), "ENABLED");
            addAndMakeVisible (*toggle);
            enabledToggles.push_back (std::move (toggle));
        }
        tabs.front()->setToggleState (true, juce::dontSendNotification);

        type.addItemList (strings (filterTypes), 1);
        slope.addItemList (strings (slopes), 1);
        routing.addItemList ({ "Serial", "Parallel" }, 1);
        type.attachTo (state, filterId (0, "type"));
        slope.attachTo (state, filterId (0, "slope"));
        routing.attachTo (state, "routing");
        type.getComboBox().onChange = [this] { updateSlopeChoices(); };
        addAndMakeVisible (type);
        addAndMakeVisible (slope);
        addAndMakeVisible (routing);

        addKnob ("cutoff", "CUTOFF", mx::ValueFormat::hertz);
        addKnob ("q", "RESONANCE", mx::ValueFormat::number);
        addKnob ("drive", "DRIVE", mx::ValueFormat::decibels);
        addKnob ("gain", "SHELF GAIN", mx::ValueFormat::decibels);
        addKnob ("lfo_cutoff_amount", "LFO -> FREQ", mx::ValueFormat::number);
        addKnob ("env_cutoff_amount", "ENV -> FREQ", mx::ValueFormat::number);
        addKnob ("lfo_q_amount", "LFO -> Q", mx::ValueFormat::number);
        addKnob ("env_q_amount", "ENV -> Q", mx::ValueFormat::number);

        addGlobalKnob ("mix", "MIX", mx::ValueFormat::percent);
        addGlobalKnob ("output_gain_db", "OUTPUT", mx::ValueFormat::decibels);
        addGlobalKnob ("lfo_rate_hz", "LFO RATE", mx::ValueFormat::hertz);
        addGlobalKnob ("env_attack_ms", "ENV ATTACK", mx::ValueFormat::milliseconds);
        addGlobalKnob ("env_release_ms", "ENV RELEASE", mx::ValueFormat::milliseconds);
        lfoSync = std::make_unique<mx::MxToggle> (state, "lfo_sync", "TEMPO SYNC");
        addAndMakeVisible (*lfoSync);
        division.addItemList (strings (divisions), 1);
        division.attachTo (state, "lfo_division");
        addAndMakeVisible (division);
        setSelected (0);
        updateSlopeChoices();
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto& tab : tabs)
            tab->setSkin (skin);
        for (auto& toggle : enabledToggles)
            toggle->setSkin (skin);
        for (auto& knob : filterKnobs)
            knob->setSkin (skin);
        for (auto& knob : globalKnobs)
            knob->setSkin (skin);
        lfoSync->setSkin (skin);
        type.setSkin (skin);
        slope.setSkin (skin);
        routing.setSkin (skin);
        division.setSkin (skin);
    }

    void setSelectionCallback (std::function<void (int)> callback)
    {
        selectionChanged = std::move (callback);
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        auto top = bounds.removeFromTop (30);
        int x = top.getX();
        for (auto& tab : tabs)
        {
            tab->setBounds (x, top.getY(), 70, top.getHeight());
            x += 74;
        }
        enabledToggles[static_cast<std::size_t> (selectedFilter)]->setBounds (
            x, top.getY(), 92, top.getHeight());
        x += 96;
        type.setBounds (x, top.getY(), 100, top.getHeight());
        x += 104;
        slope.setBounds (x, top.getY(), 88, top.getHeight());
        x += 92;
        routing.setBounds (x, top.getY(), 90, top.getHeight());

        bounds.removeFromTop (4);
        const int rowHeight = 104;
        auto controls = bounds.removeFromTop (rowHeight);
        const auto cellWidth = controls.getWidth() / static_cast<int> (filterKnobs.size());
        for (std::size_t index = 0; index < filterKnobs.size(); ++index)
            filterKnobs[index]->setBounds (
                controls.getX() + static_cast<int> (index) * cellWidth,
                controls.getY(), cellWidth, controls.getHeight());

        bounds.removeFromTop (4);
        const auto globalCellWidth = bounds.getWidth() / 7;
        for (std::size_t index = 0; index < globalKnobs.size(); ++index)
            globalKnobs[index]->setBounds (
                bounds.getX() + static_cast<int> (index) * globalCellWidth,
                bounds.getY(), globalCellWidth, bounds.getHeight());
        lfoSync->setBounds (
            bounds.getX() + static_cast<int> (globalKnobs.size()) * globalCellWidth,
            bounds.getY() + 12, globalCellWidth, 32);
        division.setBounds (
            bounds.getX() + static_cast<int> (globalKnobs.size() + 1) * globalCellWidth,
            bounds.getY() + 12, globalCellWidth, 28);
    }

private:
    void updateSlopeChoices()
    {
        const auto typeIndex = static_cast<int> (std::round (
            processor.getParameterValue (filterId (selectedFilter, "type"))));
        const bool restricted = typeIndex == 2 || typeIndex == 3;
        const auto selectedSlope = processor.getParameterValue (
            filterId (selectedFilter, "slope"));
        slope.clear();
        if (restricted)
            slope.addItemList ({ "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 2);
        else
            slope.addItemList (strings (slopes), 1);
        if (restricted && selectedSlope < 0.5f)
            processor.setParameterValue (filterId (selectedFilter, "slope"), 1.0f);
    }

    void addKnob (const juce::String& suffix, const juce::String& label,
                  mx::ValueFormat format)
    {
        auto knob = std::make_unique<mx::MxKnob> (
            state, filterId (0, suffix), label, mx::KnobSize::S, format);
        knob->setParameterAttachment (state, filterId (selectedFilter, suffix));
        addAndMakeVisible (*knob);
        filterKnobs.push_back (std::move (knob));
        filterKnobSuffixes.push_back (suffix);
    }

    void addGlobalKnob (const juce::String& id, const juce::String& label,
                        mx::ValueFormat format)
    {
        auto knob = std::make_unique<mx::MxKnob> (
            state, id, label, mx::KnobSize::S, format);
        addAndMakeVisible (*knob);
        globalKnobs.push_back (std::move (knob));
    }

    void selectFilter (int index)
    {
        setSelected (index);
        if (selectionChanged)
            selectionChanged (selectedFilter);
    }

    void setSelected (int index)
    {
        selectedFilter = juce::jlimit (0, FilterMasterProcessor::filterCount - 1, index);
        for (int filter = 0; filter < FilterMasterProcessor::filterCount; ++filter)
            tabs[static_cast<std::size_t> (filter)]->setToggleState (
                filter == selectedFilter, juce::dontSendNotification);
        for (int filter = 0; filter < FilterMasterProcessor::filterCount; ++filter)
            enabledToggles[static_cast<std::size_t> (filter)]->setVisible (filter == selectedFilter);
        for (std::size_t knob = 0; knob < filterKnobs.size(); ++knob)
            filterKnobs[knob]->setParameterAttachment (
                state, filterId (selectedFilter, filterKnobSuffixes[knob]));
        type.attachTo (state, filterId (selectedFilter, "type"));
        slope.attachTo (state, filterId (selectedFilter, "slope"));
        updateSlopeChoices();
        resized();
    }

    FilterMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    std::vector<std::unique_ptr<mx::MxButton>> tabs;
    std::vector<std::unique_ptr<mx::MxToggle>> enabledToggles;
    mx::MxComboBox type { "filter_type" }, slope { "filter_slope" },
                   routing { "filter_routing" }, division { "lfo_division" };
    std::vector<std::unique_ptr<mx::MxKnob>> filterKnobs, globalKnobs;
    std::vector<juce::String> filterKnobSuffixes;
    std::unique_ptr<mx::MxToggle> lfoSync;
    std::function<void (int)> selectionChanged;
    int selectedFilter = 0;
};

class FilterMasterEditor final : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit FilterMasterEditor (FilterMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          skin (mx::MxSkin::current()),
          shell ("FILTER MASTER", "FOUR-BAND MODULATED FILTER"),
          display (effect),
          body (effect)
    {
        shell.setPresetControlsVisible (false);
        shell.setDisplayHeightOverride (170);
        shell.setSkin (skin);
        body.setSkin (skin);
        body.setSelectionCallback ([this] (int index) { display.setSelectedFilter (index); });
        shell.setDisplay (&display);
        shell.setBody (body);
        addAndMakeVisible (shell);
        setSize (mx::MxPluginShell::sizeForClass (mx::MxSizeClass::L).x, 520);
        setResizable (false, false);
        startTimerHz (30);
    }

    void resized() override { shell.setBounds (getLocalBounds()); }

private:
    void timerCallback() override
    {
        display.updateSpectrum();
        display.repaint();
    }

    FilterMasterProcessor& processor;
    mx::MxSkin skin;
    mx::MxPluginShell shell;
    FilterResponseView display;
    FilterMasterBody body;
};
}

juce::AudioProcessorEditor* createFilterMasterEditor (FilterMasterProcessor& processor)
{
    return new FilterMasterEditor (processor);
}
