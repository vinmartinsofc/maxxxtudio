#include "FilterMasterEditor.h"

#include "FilterMasterProcessor.h"
#include "Fonts.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxLayoutTokens.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "Theme.h"

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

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

    void setFilterSelectionCallback (std::function<void (int)> callback)
    {
        filterSelectionChanged = std::move (callback);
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
        {
            selectedFilter = dragFilter;
            dragStart = event.position;
            dragStartCutoff = processor.getParameterValue (
                filterId (dragFilter, "cutoff"));
            dragStartQ = processor.getParameterValue (filterId (dragFilter, "q"));
            if (filterSelectionChanged)
                filterSelectionChanged (dragFilter);
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (dragFilter >= 0)
            drag (event.position, event.mods.isShiftDown());
    }

    void mouseUp (const juce::MouseEvent&) override { dragFilter = -1; }

    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override
    {
        const auto filter = nearestFilter (event.position);
        if (filter < 0 || wheel.deltaY == 0.0f)
            return;

        selectedFilter = filter;
        if (filterSelectionChanged)
            filterSelectionChanged (filter);
        const auto octavesPerWheel = event.mods.isShiftDown() ? 0.02f : 0.2f;
        const auto factor = std::pow (2.0f, wheel.deltaY * octavesPerWheel);
        const auto cutoff = processor.getParameterValue (filterId (filter, "cutoff"));
        processor.setParameterValue (filterId (filter, "cutoff"), cutoff * factor);
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& event) override
    {
        auto filter = nearestFilter (event.position);
        if (filter < 0)
            filter = selectedFilter;
        selectedFilter = filter;
        if (filterSelectionChanged)
            filterSelectionChanged (filter);
        resetParameter (filterId (filter, "cutoff"));
        resetParameter (filterId (filter, "q"));
        repaint();
    }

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
        auto area = glass.getContentBounds();
        auto graph = area.withTrimmedLeft (30.0f).withTrimmedRight (18.0f)
                         .reduced (0.0f, 14.0f);
        graph.removeFromTop (4.0f);
        return graph;
    }

    juce::Point<float> nodePosition (int index, juce::Rectangle<float> graph) const
    {
        const auto cutoff = processor.getParameterValue (filterId (index, "cutoff"));
        const auto db = responseDb (cutoff);
        return {
            xForFrequency (cutoff, graph),
            graph.getBottom() - (db + 72.0f) / 84.0f * graph.getHeight()
        };
    }

    int nearestFilter (juce::Point<float> position) const
    {
        const auto graph = graphBounds();
        int nearest = -1;
        float distance = 18.0f;
        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            if (processor.getParameterValue (filterId (index, "enabled")) < 0.5f)
                continue;
            const auto delta = nodePosition (index, graph).getDistanceFrom (position);
            if (delta < distance)
            {
                nearest = index;
                distance = delta;
            }
        }
        return nearest;
    }

    void drag (juce::Point<float> position, bool fine)
    {
        const auto graph = graphBounds();
        const auto sensitivity = fine ? 0.1f : 1.0f;
        const auto octaveDelta = (position.x - dragStart.x) / graph.getWidth()
            * std::log2 (20000.0f / 20.0f) * sensitivity;
        const auto qOctaveDelta = -(position.y - dragStart.y) / graph.getHeight()
            * std::log2 (20.0f / 0.3f) * sensitivity;
        processor.setParameterValue (filterId (dragFilter, "cutoff"),
                                     dragStartCutoff * std::exp2 (octaveDelta));
        processor.setParameterValue (filterId (dragFilter, "q"),
                                     dragStartQ * std::exp2 (qOctaveDelta));
        repaint();
    }

    void resetParameter (const juce::String& parameterId)
    {
        if (auto* parameter = processor.getParameters().getParameter (parameterId))
            processor.setParameterValue (
                parameterId, parameter->getNormalisableRange().convertFrom0to1 (
                    parameter->getDefaultValue()));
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
        auto graph = area.withTrimmedLeft (30.0f).withTrimmedRight (18.0f)
                         .reduced (0.0f, 14.0f);
        graph.removeFromTop (4.0f);
        if (graph.getWidth() < 30.0f || graph.getHeight() < 25.0f)
            return;

        constexpr std::array<float, 5> referenceDb { 0.0f, -18.0f, -36.0f, -54.0f, -72.0f };
        for (const auto db : referenceDb)
        {
            const auto y = graph.getBottom() - (db + 72.0f) / 84.0f * graph.getHeight();
            g.setColour (skin.meterScale.withAlpha (db == 0.0f ? 0.22f : 0.12f));
            g.drawHorizontalLine (juce::roundToInt (y), graph.getX(), graph.getRight());
            g.setColour (skin.meterScale);
            g.setFont (Fonts::mono (Fonts::TextTokens::valueText));
            g.drawText (juce::String (juce::roundToInt (db)), 0,
                        juce::roundToInt (y - 6.0f), juce::roundToInt (graph.getX() - 3.0f),
                        12, juce::Justification::centredRight, false);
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
            g.setColour (skin.meterScale);
            g.setFont (Fonts::mono (Fonts::TextTokens::valueText));
            const auto label = frequency >= 1000.0f
                ? juce::String (frequency / 1000.0f, frequency >= 10000.0f ? 0 : 1) + "k"
                : juce::String (juce::roundToInt (frequency));
            g.drawText (label, juce::roundToInt (x - 18.0f),
                        juce::roundToInt (graph.getBottom() + 2.0f), 36, 14,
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
        if (skin.isLava)
        {
            for (const auto& layer : std::array<std::pair<float, float>, 3> {{
                     { 10.0f, 0.10f }, { 6.0f, 0.18f }, { 3.0f, 0.30f } }})
            {
                g.setColour (skin.accentGlow.withAlpha (layer.second));
                g.strokePath (response, juce::PathStrokeType (layer.first));
            }
            juce::ColourGradient heatGradient (
                skin.lavaEmberToken, graph.getX(), graph.getCentreY(),
                skin.lavaAmberToken, graph.getRight(), graph.getCentreY(), false);
            heatGradient.addColour (0.5, skin.lavaOrangeToken);
            g.setGradientFill (heatGradient);
            g.strokePath (response, juce::PathStrokeType (2.4f));
        }
        else
        {
            g.setColour (skin.accentGlow.withAlpha (0.16f));
            g.strokePath (response, juce::PathStrokeType (6.0f));
            g.setColour (skin.accent);
            g.strokePath (response, juce::PathStrokeType (2.0f));
        }

        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            const auto prefix = filterId (index, "");
            const bool enabled = processor.getParameterValue (prefix + "enabled") >= 0.5f;
            if (! enabled)
                continue;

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
            if (selected)
            {
                g.setColour (skin.accentGlow.withAlpha (0.24f));
                g.fillEllipse (node.x - 12.0f, node.y - 12.0f, 24.0f, 24.0f);
            }
            if (skin.isLava)
            {
                g.setColour (skin.lavaAmberToken);
                g.fillEllipse (node.x - (selected ? 6.0f : 4.5f),
                               node.y - (selected ? 6.0f : 4.5f),
                               selected ? 12.0f : 9.0f, selected ? 12.0f : 9.0f);
                g.setColour (skin.pillActiveFg.withAlpha (0.90f));
                g.drawEllipse (node.x - (selected ? 6.0f : 4.5f),
                               node.y - (selected ? 6.0f : 4.5f),
                               selected ? 12.0f : 9.0f, selected ? 12.0f : 9.0f,
                               1.0f);
                g.setColour (skin.lavaOrangeToken.withAlpha (0.24f));
                g.drawEllipse (node.x - (selected ? 10.0f : 8.0f),
                               node.y - (selected ? 10.0f : 8.0f),
                               selected ? 20.0f : 16.0f, selected ? 20.0f : 16.0f,
                               2.0f);
            }
            else
            {
                g.setColour (selected ? skin.accent : skin.accent.withAlpha (0.72f));
                g.fillEllipse (node.x - (selected ? 6.0f : 4.5f),
                               node.y - (selected ? 6.0f : 4.5f),
                               selected ? 12.0f : 9.0f, selected ? 12.0f : 9.0f);
            }
            g.setColour (skin.meterWell);
            g.drawEllipse (node.x - 3.0f, node.y - 3.0f, 6.0f, 6.0f, 1.0f);
            g.setColour (enabled ? skin.textPrimary : skin.textSecondary);
            g.setFont (Fonts::label (Fonts::TextTokens::secondaryText));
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
    juce::Point<float> dragStart;
    float dragStartCutoff = 1000.0f;
    float dragStartQ = 0.707f;
    std::function<void (int)> filterSelectionChanged;
};

class FilterRoutingDiagram final : public juce::Component
{
public:
    explicit FilterRoutingDiagram (FilterMasterProcessor& effect)
        : processor (effect)
    {
        display.setContentPainter ([this] (juce::Graphics& graphics,
                                           juce::Rectangle<float> bounds)
        {
            drawRouting (graphics, bounds);
        });
        addAndMakeVisible (display);
        routeButton.setPluginStandardStyle (true);
        routeButton.onClick = [this]
        {
            const auto current = processor.getParameterValue ("routing");
            processor.setParameterValue ("routing", current < 0.5f ? 1.0f : 0.0f);
            update();
        };
        addAndMakeVisible (routeButton);
        update();
    }

    void update()
    {
        const auto parallel = processor.getParameterValue ("routing") >= 0.5f;
        const auto text = parallel ? "PARALLEL" : "SERIAL";
        if (routeButton.getButtonText() != text)
        {
            routeButton.setButtonText (text);
            display.repaint();
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        routeButton.setBounds (bounds.removeFromBottom (28));
        display.setBounds (bounds);
    }

private:
    void drawRouting (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        const auto skin = mx::MxSkin::current();
        bounds = bounds.reduced (8.0f, 4.0f);
        const auto left = bounds.getX() + 4.0f;
        const auto right = bounds.getRight() - 4.0f;
        const auto centreY = bounds.getCentreY();
        const auto nodeRadius = 4.0f;
        graphics.setColour (skin.textSecondary.withAlpha (0.7f));
        graphics.drawLine (left - 4.0f, centreY, left + 4.0f, centreY, 1.2f);
        graphics.drawLine (right - 4.0f, centreY, right + 4.0f, centreY, 1.2f);
        const auto parallel = processor.getParameterValue ("routing") >= 0.5f;
        if (parallel)
        {
            const auto inputBus = left + (right - left) * 0.25f;
            const auto outputBus = left + (right - left) * 0.75f;
            graphics.drawLine (left - 4.0f, centreY, inputBus, centreY, 1.2f);
            graphics.drawLine (outputBus, centreY, right + 4.0f, centreY, 1.2f);
            graphics.drawLine (inputBus, bounds.getY() + 4.0f, inputBus,
                               bounds.getBottom() - 4.0f, 1.2f);
            graphics.drawLine (outputBus, bounds.getY() + 4.0f, outputBus,
                               bounds.getBottom() - 4.0f, 1.2f);
            for (int branch = 0; branch < 4; ++branch)
            {
                const auto y = bounds.getY() + 4.0f
                    + (bounds.getHeight() - 8.0f) * static_cast<float> (branch) / 3.0f;
                graphics.drawLine (inputBus, y, outputBus, y, 1.2f);
                graphics.setColour (skin.accent);
                graphics.fillEllipse (bounds.getCentreX() - nodeRadius, y - nodeRadius,
                                      nodeRadius * 2.0f, nodeRadius * 2.0f);
            }
        }
        else
        {
            const auto step = (right - left) / 5.0f;
            graphics.drawLine (left + 4.0f, centreY, right - 4.0f, centreY, 1.2f);
            for (int node = 0; node < 4; ++node)
            {
                const auto x = left + step * static_cast<float> (node + 1);
                graphics.setColour (skin.accent);
                graphics.fillEllipse (x - nodeRadius, centreY - nodeRadius,
                                      nodeRadius * 2.0f, nodeRadius * 2.0f);
            }
        }
    }

    FilterMasterProcessor& processor;
    mx::MxGlassDisplay display;
    mx::MxButton routeButton { "SERIAL" };
};

class FilterMasterStatusBar final : public juce::Component
{
public:
    explicit FilterMasterStatusBar (FilterMasterProcessor& effect)
        : processor (effect)
    {
        mixField.setEditable (true, true, true);
        outputField.setEditable (true, true, true);
        mixField.setTooltip ("Double-click to edit mix");
        outputField.setTooltip ("Double-click to edit output gain");
        mixField.onTextChange = [this] { commitValue (mixField, "mix"); };
        outputField.onTextChange = [this] { commitValue (outputField, "output_gain_db"); };
        addAndMakeVisible (mixField);
        addAndMakeVisible (outputField);
        update();
    }

    void update()
    {
        const auto mixText = "MIX " + juce::String (
            juce::roundToInt (processor.getParameterValue ("mix"))) + "%";
        if (! mixField.isBeingEdited() && mixField.getText() != mixText)
            mixField.setText (mixText, juce::dontSendNotification);

        const auto outputText = "OUTPUT " + juce::String (
            processor.getParameterValue ("output_gain_db"), 1) + " dB";
        if (! outputField.isBeingEdited() && outputField.getText() != outputText)
            outputField.setText (outputText, juce::dontSendNotification);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced (0, 2);
        outputField.setBounds (bounds.removeFromRight (128));
        bounds.removeFromRight (8);
        mixField.setBounds (bounds.removeFromRight (96));
    }

private:
    void commitValue (mx::MxValueField& field, const juce::String& parameterId)
    {
        const auto valueText = field.getText().fromFirstOccurrenceOf (" ", false, false)
                                   .retainCharacters ("0123456789.-");
        if (valueText.isNotEmpty())
            processor.setParameterValue (parameterId, valueText.getFloatValue());
    }

    FilterMasterProcessor& processor;
    mx::MxValueField mixField { "MIX 100%" };
    mx::MxValueField outputField { "OUTPUT 0.0 dB" };
};

class FilterMasterBody final : public juce::Component
{
public:
    explicit FilterMasterBody (FilterMasterProcessor& effect)
        : processor (effect), state (effect.getParameters()),
          lfoPanel ("LFO"), envelopePanel ("ENVELOPE")
    {
        addAndMakeVisible (controlPanel);
        addAndMakeVisible (lfoPanel);
        addAndMakeVisible (envelopePanel);

        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            auto tab = std::make_unique<mx::MxButton> (juce::String (index + 1));
            tab->setRectangularStyle (true);
            tab->setClickingTogglesState (true);
            tab->setRadioGroupId (4711);
            tab->onClick = [this, index] { selectFilter (index); };
            tab->setTooltip ("Select filter " + juce::String (index + 1));
            addAndMakeVisible (*tab);
            tabs.push_back (std::move (tab));
            auto toggle = std::make_unique<mx::MxToggle> (
                state, filterId (index, "enabled"), "");
            toggle->setPairLeftAligned (true);
            addAndMakeVisible (*toggle);
            enabledToggles.push_back (std::move (toggle));
        }
        tabs.front()->setToggleState (true, juce::dontSendNotification);

        type.addItemList (strings (filterTypes), 1);
        slope.addItemList (strings (slopes), 1);
        type.attachTo (state, filterId (0, "type"));
        slope.attachTo (state, filterId (0, "slope"));
        type.getComboBox().onChange = [this]
        {
            updateSlopeChoices();
            updateShelfGainVisibility();
        };
        addAndMakeVisible (type);
        addAndMakeVisible (slope);

        addKnob ("cutoff", "CUTOFF", mx::ValueFormat::hertz);
        addKnob ("q", "RESONANCE", mx::ValueFormat::number);
        addKnob ("drive", "DRIVE", mx::ValueFormat::decibels);
        addKnob ("gain", "SHELF GAIN", mx::ValueFormat::decibels);
        addModulationKnob ("lfo_cutoff_amount", "FREQ AMT");
        addModulationKnob ("lfo_q_amount", "Q AMT");
        addModulationKnob ("env_cutoff_amount", "FREQ AMT");
        addModulationKnob ("env_q_amount", "Q AMT");
        addGlobalKnob ("lfo_rate_hz", "LFO RATE", mx::ValueFormat::hertz);
        addGlobalKnob ("env_attack_ms", "ENV ATTACK", mx::ValueFormat::milliseconds);
        addGlobalKnob ("env_release_ms", "ENV RELEASE", mx::ValueFormat::milliseconds);
        lfoSync = std::make_unique<mx::MxToggle> (state, "lfo_sync", "SYNC");
        addAndMakeVisible (*lfoSync);
        division.addItemList (strings (divisions), 1);
        division.attachTo (state, "lfo_division");
        addAndMakeVisible (division);

        routingDiagram = std::make_unique<FilterRoutingDiagram> (processor);
        addAndMakeVisible (*routingDiagram);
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
        for (auto& knob : modulationKnobs)
            knob->setSkin (skin);
        lfoSync->setSkin (skin);
        type.setSkin (skin);
        slope.setSkin (skin);
        division.setSkin (skin);
    }

    void setSelectionCallback (std::function<void (int)> callback)
    {
        selectionChanged = std::move (callback);
    }

    void selectFilterFromDisplay (int index)
    {
        selectFilter (index);
    }

    void updateControls()
    {
        routingDiagram->update();
        const auto synchronized = processor.getParameterValue ("lfo_sync") >= 0.5f;
        if (globalKnobs.front()->getSlider().isEnabled() == synchronized)
            globalKnobs.front()->getSlider().setEnabled (! synchronized);
        updateModulationRanges();
    }

    void resized() override
    {
        constexpr int controlAreaHeight = 164;
        constexpr int modulationAreaY = 172;
        controlPanel.setBounds (0, 0, getWidth(), controlAreaHeight);
        const auto modulationHeight = juce::jmax (0, getHeight() - modulationAreaY);
        const auto cardWidth = (getWidth() - mx::MxLayoutTokens::gap) / 2;
        lfoPanel.setBounds (0, modulationAreaY, cardWidth, modulationHeight);
        envelopePanel.setBounds (cardWidth + mx::MxLayoutTokens::gap,
                                 modulationAreaY,
                                 getWidth() - cardWidth - mx::MxLayoutTokens::gap,
                                 modulationHeight);

        auto controls = controlPanel.getContentBounds();
        const auto controlY = controls.getY();
        const auto controlHeight = controls.getHeight();
        auto x = controls.getX();
        routingDiagram->setBounds (x, controlY + 8, 76, controlHeight - 16);
        x += 84;

        enabledToggles[static_cast<std::size_t> (selectedFilter)]->setBounds (
            x, controlY + 4, 34, 30);
        for (std::size_t index = 0; index < tabs.size(); ++index)
            tabs[index]->setBounds (x + static_cast<int> (index) * 28,
                                    controlY + 56, 25, 28);
        x += 120;

        type.setBounds (x, controlY + 20, 108, 30);
        slope.setBounds (x, controlY + 62, 108, 30);
        x += 116;

        const auto setKnobBounds = [controlY, controlHeight] (
            mx::MxKnob& knob, int knobX, int width)
        {
            const auto height = juce::jmin (controlHeight, knob.getPreferredHeight());
            knob.setBounds (knobX, controlY + (controlHeight - height) / 2,
                            width, height);
        };
        setKnobBounds (*filterKnobs[0], x, 96);
        x += 104;
        setKnobBounds (*filterKnobs[1], x, 72);
        x += 80;
        setKnobBounds (*filterKnobs[2], x, 72);
        x += 80;
        setKnobBounds (*filterKnobs[3], x, 78);

        auto lfoContent = lfoPanel.getContentBounds();
        lfoContent.translate (lfoPanel.getX(), lfoPanel.getY());
        const std::array<int, 5> lfoWidths { 60, 60, 60, 78, 60 };
        int lfoX = lfoContent.getX();
        for (std::size_t index = 0; index < 3; ++index)
        {
            auto& knob = index < 2
                ? *modulationKnobs[index] : *globalKnobs[0];
            const auto knobHeight = juce::jmin (
                lfoContent.getHeight(), knob.getPreferredHeight());
            knob.setBounds (lfoX, lfoContent.getY()
                    + (lfoContent.getHeight() - knobHeight) / 2,
                lfoWidths[index], knobHeight);
            lfoX += lfoWidths[index] + 3;
        }
        lfoSync->setBounds (lfoX, lfoContent.getCentreY() - 15,
                            lfoWidths[3], 30);
        lfoX += lfoWidths[3] + 3;
        division.setBounds (lfoX, lfoContent.getCentreY() - 14,
                            lfoWidths[4], 28);

        auto envelopeContent = envelopePanel.getContentBounds();
        envelopeContent.translate (envelopePanel.getX(), envelopePanel.getY());
        constexpr int envelopeGap = 4;
        const auto envelopeCellWidth =
            (envelopeContent.getWidth() - envelopeGap * 3) / 4;
        const std::array<std::size_t, 4> envelopeKnobIndices { 2, 3, 1, 2 };
        for (std::size_t index = 0; index < envelopeKnobIndices.size(); ++index)
        {
            auto& knob = index < 2
                ? *modulationKnobs[envelopeKnobIndices[index]]
                : *globalKnobs[envelopeKnobIndices[index]];
            const auto knobHeight = juce::jmin (
                envelopeContent.getHeight(), knob.getPreferredHeight());
            knob.setBounds (envelopeContent.getX()
                    + static_cast<int> (index) * (envelopeCellWidth + envelopeGap),
                envelopeContent.getY()
                    + (envelopeContent.getHeight() - knobHeight) / 2,
                envelopeCellWidth, knobHeight);
        }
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

    void updateShelfGainVisibility()
    {
        const auto typeIndex = static_cast<int> (std::round (
            processor.getParameterValue (filterId (selectedFilter, "type"))));
        filterKnobs[3]->setVisible (typeIndex == 4 || typeIndex == 5);
    }

    void updateModulationRanges()
    {
        const auto cutoffId = filterId (selectedFilter, "cutoff");
        const auto qId = filterId (selectedFilter, "q");
        auto* cutoffParameter = state.getParameter (cutoffId);
        auto* qParameter = state.getParameter (qId);
        if (cutoffParameter != nullptr)
        {
            const auto cutoff = processor.getParameterValue (cutoffId);
            const auto octaves = std::abs (processor.getParameterValue (
                filterId (selectedFilter, "lfo_cutoff_amount")))
                + std::abs (processor.getParameterValue (
                    filterId (selectedFilter, "env_cutoff_amount")));
            const auto& range = cutoffParameter->getNormalisableRange();
            const auto minimum = range.start;
            const auto maximum = range.end;
            filterKnobs[0]->setModulationRange (
                cutoffParameter->convertTo0to1 (juce::jlimit (
                    minimum, maximum, cutoff * std::exp2 (-octaves))),
                cutoffParameter->convertTo0to1 (juce::jlimit (
                    minimum, maximum, cutoff * std::exp2 (octaves))));
        }
        if (qParameter != nullptr)
        {
            const auto q = processor.getParameterValue (qId);
            const auto qRange = 10.0f * (
                std::abs (processor.getParameterValue (
                    filterId (selectedFilter, "lfo_q_amount")))
                + std::abs (processor.getParameterValue (
                    filterId (selectedFilter, "env_q_amount"))));
            const auto& range = qParameter->getNormalisableRange();
            filterKnobs[1]->setModulationRange (
                qParameter->convertTo0to1 (juce::jlimit (
                    range.start, range.end, q - qRange)),
                qParameter->convertTo0to1 (juce::jlimit (
                    range.start, range.end, q + qRange)));
        }
    }

    void addKnob (const juce::String& suffix, const juce::String& label,
                  mx::ValueFormat format)
    {
        auto knob = std::make_unique<mx::MxKnob> (
            state, filterId (0, suffix), label,
            suffix == "cutoff" ? mx::KnobSize::M : mx::KnobSize::S, format);
        knob->setParameterAttachment (state, filterId (selectedFilter, suffix));
        addAndMakeVisible (*knob);
        filterKnobs.push_back (std::move (knob));
        filterKnobSuffixes.push_back (suffix);
    }

    void addModulationKnob (const juce::String& suffix, const juce::String& label)
    {
        auto knob = std::make_unique<mx::MxKnob> (
            state, filterId (0, suffix), label, mx::KnobSize::S);
        knob->setParameterAttachment (state, filterId (selectedFilter, suffix));
        addAndMakeVisible (*knob);
        modulationKnobs.push_back (std::move (knob));
        modulationKnobSuffixes.push_back (suffix);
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
        for (std::size_t knob = 0; knob < modulationKnobs.size(); ++knob)
            modulationKnobs[knob]->setParameterAttachment (
                state, filterId (selectedFilter, modulationKnobSuffixes[knob]));
        type.attachTo (state, filterId (selectedFilter, "type"));
        slope.attachTo (state, filterId (selectedFilter, "slope"));
        updateSlopeChoices();
        updateShelfGainVisibility();
        updateModulationRanges();
        resized();
    }

    FilterMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxPanel controlPanel { juce::String() };
    mx::MxPanel lfoPanel;
    mx::MxPanel envelopePanel;
    std::vector<std::unique_ptr<mx::MxButton>> tabs;
    std::vector<std::unique_ptr<mx::MxToggle>> enabledToggles;
    mx::MxComboBox type { "filter_type" }, slope { "filter_slope" },
                   division { "lfo_division" };
    std::vector<std::unique_ptr<mx::MxKnob>> filterKnobs, modulationKnobs, globalKnobs;
    std::vector<juce::String> filterKnobSuffixes, modulationKnobSuffixes;
    std::unique_ptr<mx::MxToggle> lfoSync;
    std::unique_ptr<FilterRoutingDiagram> routingDiagram;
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
          body (effect),
          statusBar (effect)
    {
        shell.setPresetControlsVisible (false);
        shell.setSizeClass (mx::MxSizeClass::L);
        shell.setDisplayHeightOverride (500);
        shell.setSkin (skin);
        body.setSkin (skin);
        body.setSelectionCallback ([this] (int index) { display.setSelectedFilter (index); });
        display.setFilterSelectionCallback (
            [this] (int index) { body.selectFilterFromDisplay (index); });
        shell.setDisplay (&display);
        shell.setBody (body);
        shell.setFooter (&statusBar);
        addAndMakeVisible (shell);
        setSize (mx::MxPluginShell::sizeForClass (mx::MxSizeClass::L).x, 920);
        setResizable (false, false);
        startTimerHz (30);
    }

    void resized() override { shell.setBounds (getLocalBounds()); }

private:
    void timerCallback() override
    {
        display.updateSpectrum();
        display.repaint();
        body.updateControls();
        statusBar.update();
    }

    FilterMasterProcessor& processor;
    mx::MxSkin skin;
    mx::MxPluginShell shell;
    FilterResponseView display;
    FilterMasterBody body;
    FilterMasterStatusBar statusBar;
};
}

juce::AudioProcessorEditor* createFilterMasterEditor (FilterMasterProcessor& processor)
{
    return new FilterMasterEditor (processor);
}
