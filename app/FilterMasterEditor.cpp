#include "FilterMasterEditor.h"

#include "FilterMasterProcessor.h"
#include "Fonts.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxLayoutTokens.h"
#include "MxLavaKnobControl.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxABStateHelper.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "Theme.h"
#include "NativePluginPresets.h"

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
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
constexpr std::array<const char*, 11> filterParameterSuffixes {
    "enabled", "type", "slope", "cutoff", "q", "drive", "gain",
    "lfo_cutoff_amount", "env_cutoff_amount", "lfo_q_amount", "env_q_amount"
};
constexpr std::array<const char*, 8> globalParameterIds {
    "routing", "mix", "output_gain_db", "lfo_sync", "lfo_rate_hz",
    "lfo_division", "env_attack_ms", "env_release_ms"
};
constexpr float filterGraphMinimumDb = -24.0f;
constexpr float filterGraphMaximumDb = 24.0f;
constexpr std::array<float, mx::MxLayoutTokens::filterGraphDbMarkCount> referenceDb {
    24.0f, 12.0f, 0.0f, -12.0f, -24.0f
};
constexpr std::array<float, mx::MxLayoutTokens::filterGraphFrequencyMarkCount> frequencyMarks {
    20.0f, 40.0f, 100.0f, 250.0f, 500.0f,
    1000.0f, 2500.0f, 5000.0f, 10000.0f, 20000.0f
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
    const auto proportion = std::log (
        juce::jlimit (20.0f, 20000.0f, frequency) / 20.0f) / std::log (1000.0f);
    return bounds.getX() + bounds.getWidth() * proportion;
}

float normalizeFilterDb (float db)
{
    return juce::jlimit (0.0f, 1.0f,
        (db - filterGraphMinimumDb) / (filterGraphMaximumDb - filterGraphMinimumDb));
}

juce::Rectangle<float> graphBoundsFor (juce::Rectangle<float> area)
{
    area = area.withTrimmedLeft (mx::MxLayoutTokens::filterGraphLeftInset)
               .withTrimmedRight (mx::MxLayoutTokens::filterGraphRightInset);
    area.removeFromTop (mx::MxLayoutTokens::filterGraphTopInset);
    area.removeFromBottom (mx::MxLayoutTokens::filterGraphBottomLabelInset);
    return area;
}

class FilterResponseView final : public juce::Component,
                                 private juce::ChangeListener
{
public:
    explicit FilterResponseView (FilterMasterProcessor& effect)
        : processor (effect), skin (mx::MxSkin::current()),
          combinedCurve (mx::MxLayoutTokens::filterGraphSampleCount + 1)
    {
        spectrumDb.fill (-72.0f);
        for (auto& curve : bandCurves)
            curve.resize (mx::MxLayoutTokens::filterGraphSampleCount + 1);

        addAndMakeVisible (glass);
        glass.setSkin (skin);
        glass.setInterceptsMouseClicks (false, false);
        glass.setContentPainter ([this] (juce::Graphics& graphics,
                                         juce::Rectangle<float> area)
        {
            drawResponse (graphics, area);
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
        if (dragFilter < 0)
            return;

        selectedFilter = dragFilter;
        dragStart = event.position;
        dragStartCutoff = processor.getParameterValue (
            filterId (dragFilter, "cutoff"));
        dragStartQ = processor.getParameterValue (filterId (dragFilter, "q"));
        if (filterSelectionChanged)
            filterSelectionChanged (dragFilter);
        repaint();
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
        glass.setSkin (skin);
        repaint();
    }

    juce::Rectangle<float> graphBounds() const
    {
        return graphBoundsFor (glass.getContentBounds());
    }

    juce::Point<float> nodePosition (int index, juce::Rectangle<float> graph) const
    {
        const auto cutoff = processor.getParameterValue (filterId (index, "cutoff"));
        const auto db = responseDb (cutoff);
        return {
            xForFrequency (cutoff, graph),
            graph.getBottom() - normalizeFilterDb (db) * graph.getHeight()
        };
    }

    int nearestFilter (juce::Point<float> position) const
    {
        const auto graph = graphBounds();
        int nearest = -1;
        auto distance = mx::MxLayoutTokens::filterGraphHitRadius;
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

    float bandResponseDb (int index, float frequency) const
    {
        const auto prefix = filterId (index, "");
        const auto type = static_cast<int> (std::round (
            processor.getParameterValue (prefix + "type")));
        const auto slope = static_cast<int> (std::round (
            processor.getParameterValue (prefix + "slope")));
        const auto gain = processor.getParameterValue (prefix + "gain");
        const auto q = processor.getParameterValue (prefix + "q");
        const auto cutoff = processor.getParameterValue (prefix + "cutoff");
        const auto ratio = frequency / juce::jmax (1.0f, cutoff);
        const auto normalizedFrequency = juce::jmax (0.0001f, ratio);
        constexpr std::array<float, 4> slopeFactors { 1.0f, 2.0f, 4.0f, 8.0f };
        const auto steepness = slopeFactors[static_cast<std::size_t> (
            juce::jlimit (0, 3, slope))]
            * std::sqrt (juce::jlimit (0.25f, 16.0f, q / 0.707f));

        switch (type)
        {
            case 0:
            case 1:
            {
                float magnitude = 0.0f;
                if (slope == 0)
                {
                    const auto denominator = std::sqrt (
                        1.0f + normalizedFrequency * normalizedFrequency);
                    magnitude = type == 0
                        ? 1.0f / denominator : normalizedFrequency / denominator;
                }
                else
                {
                    const auto squaredFrequency =
                        normalizedFrequency * normalizedFrequency;
                    const auto denominator = std::sqrt (
                        (1.0f - squaredFrequency) * (1.0f - squaredFrequency)
                        + squaredFrequency / (q * q));
                    const auto sectionMagnitude = type == 0
                        ? 1.0f / denominator
                        : squaredFrequency / denominator;
                    const auto sectionCount = slope == 2 ? 2 : slope == 3 ? 4 : 1;
                    magnitude = std::pow (sectionMagnitude,
                                          static_cast<float> (sectionCount));
                }
                return std::clamp (
                    20.0f * std::log10 (juce::jmax (0.0001f, magnitude)),
                    -72.0f, 12.0f);
            }
            case 2:
            {
                const auto distance = std::abs (
                    std::log2 (normalizedFrequency));
                return std::clamp (-distance * 12.0f / juce::jmax (0.3f, q),
                                   -72.0f, 0.0f);
            }
            case 3:
            {
                const auto distance = std::abs (
                    std::log2 (normalizedFrequency));
                return -std::max (0.0f, 18.0f - distance * 24.0f * q);
            }
            case 4:
                return gain / (1.0f + std::pow (ratio, 2.0f * steepness));
            case 5:
                return gain * (1.0f - 1.0f / (
                    1.0f + std::pow (ratio, 2.0f * steepness)));
            default:
                return 0.0f;
        }
    }

    float responseDb (float frequency) const
    {
        const auto routing = static_cast<int> (
            std::round (processor.getParameterValue ("routing")));
        float total = 0.0f;
        int active = 0;
        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            if (processor.getParameterValue (filterId (index, "enabled")) < 0.5f)
                continue;

            const auto band = bandResponseDb (index, frequency);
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

    void updateCurveSamples (juce::Rectangle<float> graph)
    {
        const auto sampleCount = mx::MxLayoutTokens::filterGraphSampleCount;
        for (int point = 0; point <= sampleCount; ++point)
        {
            const auto proportion = static_cast<float> (point)
                                  / static_cast<float> (sampleCount);
            const auto frequency = frequencyForX (
                graph.getX() + graph.getWidth() * proportion, graph);
            combinedCurve[static_cast<std::size_t> (point)] =
                normalizeFilterDb (responseDb (frequency));
            for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
                bandCurves[static_cast<std::size_t> (index)]
                          [static_cast<std::size_t> (point)] =
                    normalizeFilterDb (bandResponseDb (index, frequency));
        }
    }

    void drawGrid (juce::Graphics& graphics, juce::Rectangle<float> area,
                   juce::Rectangle<float> graph)
    {
        const auto labelFont = Fonts::mono (
            mx::MxLayoutTokens::filterGraphLabelFontSize);
        for (const auto db : referenceDb)
        {
            const auto y = graph.getBottom() - normalizeFilterDb (db) * graph.getHeight();
            graphics.setColour (skin.meterScale.withAlpha (
                db == 0.0f ? mx::MxLayoutTokens::filterGraphMajorGridOpacity
                           : mx::MxLayoutTokens::filterGraphMinorGridOpacity));
            graphics.drawHorizontalLine (
                juce::roundToInt (y), graph.getX(), graph.getRight());
        }

        for (std::size_t index = 0; index < frequencyMarks.size(); ++index)
        {
            const auto frequency = frequencyMarks[index];
            const auto x = xForFrequency (frequency, graph);
            const auto major = index == 0 || index == 5 || index + 1 == frequencyMarks.size();
            graphics.setColour (skin.meterScale.withAlpha (
                major ? mx::MxLayoutTokens::filterGraphMajorGridOpacity
                      : mx::MxLayoutTokens::filterGraphMinorGridOpacity));
            graphics.drawVerticalLine (juce::roundToInt (x), graph.getY(), graph.getBottom());
            graphics.setColour (skin.meterScale);
            graphics.setFont (labelFont);
            const auto label = frequency >= 1000.0f
                ? juce::String (frequency / 1000.0f,
                                frequency >= 10000.0f ? 0 : 1) + "k"
                : juce::String (juce::roundToInt (frequency));
            graphics.drawText (label,
                juce::roundToInt (x
                    - mx::MxLayoutTokens::filterGraphFrequencyLabelOffset),
                juce::roundToInt (graph.getBottom()
                    + mx::MxLayoutTokens::filterGraphLabelGap),
                mx::MxLayoutTokens::filterGraphFrequencyLabelWidth,
                mx::MxLayoutTokens::filterGraphLabelHeight,
                juce::Justification::centred, false);
        }

        juce::ignoreUnused (area);
    }

    void drawSpectrum (juce::Graphics& graphics, juce::Rectangle<float> graph)
    {
        juce::Path spectrum;
        const auto nyquist = static_cast<float> (processor.getSampleRate() * 0.5);
        for (int point = 0; point <= mx::MxLayoutTokens::filterGraphSampleCount; ++point)
        {
            const auto x = graph.getX() + graph.getWidth()
                * static_cast<float> (point)
                / static_cast<float> (mx::MxLayoutTokens::filterGraphSampleCount);
            const auto frequency = frequencyForX (x, graph);
            const auto bin = juce::jlimit (
                1, FilterMasterProcessor::spectrumBufferSize / 2 - 1,
                juce::roundToInt (frequency / juce::jmax (1.0f, nyquist)
                                  * (FilterMasterProcessor::spectrumBufferSize / 2)));
            const auto db = spectrumDb[static_cast<std::size_t> (bin)];
            const auto y = graph.getBottom() - normalizeFilterDb (db) * graph.getHeight();
            if (point == 0)
                spectrum.startNewSubPath (x, y);
            else
                spectrum.lineTo (x, y);
        }
        graphics.setColour (skin.meterScale.withAlpha (
            mx::MxLayoutTokens::filterGraphSpectrumOpacity));
        graphics.strokePath (spectrum, juce::PathStrokeType (
            mx::MxLayoutTokens::transferCurveReferenceStroke));
    }

    void drawNodes (juce::Graphics& graphics, juce::Rectangle<float> graph)
    {
        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            const auto prefix = filterId (index, "");
            if (processor.getParameterValue (prefix + "enabled") < 0.5f)
                continue;

            const auto node = nodePosition (index, graph);
            const auto lfoRange = std::abs (
                processor.getParameterValue (prefix + "lfo_cutoff_amount"));
            const auto envRange = std::abs (
                processor.getParameterValue (prefix + "env_cutoff_amount"));
            const auto rangeOctaves = std::min (
                mx::MxLayoutTokens::filterGraphMaxModulationOctaves,
                lfoRange + envRange);
            if (rangeOctaves > 0.02f)
            {
                const auto radius = graph.getWidth() * std::min (
                    mx::MxLayoutTokens::filterGraphMaxModulationWidth,
                    rangeOctaves
                        * mx::MxLayoutTokens::filterGraphModulationWidthPerOctave);
                graphics.setColour (skin.accentEnd.withAlpha (
                    mx::MxLayoutTokens::filterGraphModulationFillOpacity));
                graphics.fillEllipse (node.x - radius, node.y - radius,
                                      radius * 2.0f, radius * 2.0f);
                graphics.setColour (skin.accentEnd.withAlpha (
                    mx::MxLayoutTokens::filterGraphModulationOutlineOpacity));
                graphics.drawEllipse (node.x - radius, node.y - radius,
                                      radius * 2.0f, radius * 2.0f,
                                      mx::MxLayoutTokens::filterGraphNodeStroke);
            }

            const auto selected = index == selectedFilter;
            const auto radius = selected
                ? mx::MxLayoutTokens::filterGraphSelectedNodeRadius
                : mx::MxLayoutTokens::filterGraphNodeRadius;
            if (selected)
            {
                const auto glowRadius = mx::MxLayoutTokens::filterGraphNodeGlowRadius;
                graphics.setColour (skin.accentGlow.withAlpha (
                    mx::MxLayoutTokens::filterGraphSelectedGlowOpacity));
                graphics.fillEllipse (node.x - glowRadius, node.y - glowRadius,
                                      glowRadius * 2.0f, glowRadius * 2.0f);
            }
            graphics.setColour (skin.lavaAmberToken);
            graphics.fillEllipse (node.x - radius, node.y - radius,
                                  radius * 2.0f, radius * 2.0f);
            graphics.setColour (skin.pillActiveFg.withAlpha (
                mx::MxLayoutTokens::filterGraphNodeGlowOpacity));
            graphics.drawEllipse (node.x - radius, node.y - radius,
                                  radius * 2.0f, radius * 2.0f,
                                  mx::MxLayoutTokens::filterGraphNodeStroke);
            graphics.setColour (skin.meterWell);
            graphics.drawEllipse (
                node.x - mx::MxLayoutTokens::curveNodeRadius,
                node.y - mx::MxLayoutTokens::curveNodeRadius,
                mx::MxLayoutTokens::curveNodeRadius * 2.0f,
                mx::MxLayoutTokens::curveNodeRadius * 2.0f,
                mx::MxLayoutTokens::filterGraphNodeStroke);
            graphics.setColour (skin.textPrimary);
            graphics.setFont (Fonts::label (
                mx::MxLayoutTokens::filterGraphLabelFontSize));
            graphics.drawText (juce::String (index + 1),
                juce::roundToInt (node.x + mx::MxLayoutTokens::filterGraphNodeRadius * 2.0f),
                juce::roundToInt (node.y - mx::MxLayoutTokens::filterGraphLabelHeight * 0.5f),
                mx::MxLayoutTokens::filterGraphLabelHeight,
                mx::MxLayoutTokens::filterGraphLabelHeight,
                juce::Justification::centredLeft, false);
        }
    }

    void drawResponse (juce::Graphics& graphics, juce::Rectangle<float> area)
    {
        const auto graph = graphBoundsFor (area);
        if (graph.getWidth() < mx::MxLayoutTokens::filterGraphMinWidth
            || graph.getHeight() < mx::MxLayoutTokens::filterGraphMinHeight)
            return;

        drawGrid (graphics, area, graph);
        drawSpectrum (graphics, graph);
        updateCurveSamples (graph);
        mx::drawLavaCurveDisplay (graphics, graph, combinedCurve, skin, std::nullopt,
                                  mx::MxLayoutTokens::filterGraphCombinedCurveOpacity);

        auto activeFilters = 0;
        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
            activeFilters += processor.getParameterValue (
                filterId (index, "enabled")) >= 0.5f ? 1 : 0;

        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            if (activeFilters <= 1
                || processor.getParameterValue (filterId (index, "enabled")) < 0.5f)
                continue;
            const auto selected = index == selectedFilter;
            mx::drawLavaCurve (
                graphics, graph, bandCurves[static_cast<std::size_t> (index)], skin,
                mx::MxLayoutTokens::filterGraphCurveStroke,
                selected ? 1.0f : mx::MxLayoutTokens::filterGraphInactiveBandOpacity);
        }

        drawNodes (graphics, graph);
    }

    FilterMasterProcessor& processor;
    mx::MxSkin skin;
    mx::MxGlassDisplay glass;
    juce::dsp::FFT fft { 10 };
    std::array<float, FilterMasterProcessor::spectrumBufferSize * 2> fftData {};
    std::array<float, FilterMasterProcessor::spectrumBufferSize / 2> spectrumDb {};
    std::vector<float> combinedCurve;
    std::array<std::vector<float>, FilterMasterProcessor::filterCount> bandCurves;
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
        routeButton.setLavaModePillStyle (true);
        routeButton.setClickingTogglesState (true);
        routeButton.setPluginStandardStyle (true);
        routeButton.onClick = [this]
        {
            const auto current = processor.getParameterValue ("routing");
            processor.setParameterValue ("routing", current < 0.5f ? 1.0f : 0.0f);
            update();
        };
        addAndMakeVisible (display);
        addAndMakeVisible (routeButton);
        update();
    }

    void setSkin (mx::MxSkin newSkin)
    {
        routeButton.setSkin (std::move (newSkin));
    }

    void update()
    {
        const auto parallel = processor.getParameterValue ("routing") >= 0.5f;
        routeButton.setButtonText (parallel ? "PARALLEL" : "SERIAL");
        routeButton.setToggleState (parallel, juce::dontSendNotification);
        display.repaint();
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        routeButton.setBounds (bounds.removeFromRight (
            mx::MxLayoutTokens::filterRoutingControlWidth));
        bounds.removeFromRight (mx::MxLayoutTokens::filterRoutingDisplayGap);
        display.setBounds (bounds);
    }

private:
    void drawRouting (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        const auto skin = mx::MxSkin::current();
        bounds = bounds.reduced (
            static_cast<float> (mx::MxLayoutTokens::filterRoutingInsetX),
            static_cast<float> (mx::MxLayoutTokens::filterRoutingInsetY));
        const auto left = bounds.getX()
                        + mx::MxLayoutTokens::filterRoutingTerminalInset;
        const auto right = bounds.getRight()
                         - mx::MxLayoutTokens::filterRoutingTerminalInset;
        const auto centreY = bounds.getCentreY();
        const auto nodeRadius = mx::MxLayoutTokens::filterRoutingNodeRadius;
        const auto stroke = mx::MxLayoutTokens::filterRoutingStroke;
        graphics.setColour (skin.textSecondary.withAlpha (
            mx::MxLayoutTokens::filterRoutingLineOpacity));
        graphics.drawLine (
            left - mx::MxLayoutTokens::filterRoutingTerminalLength, centreY,
            left + mx::MxLayoutTokens::filterRoutingTerminalLength, centreY, stroke);
        graphics.drawLine (
            right - mx::MxLayoutTokens::filterRoutingTerminalLength, centreY,
            right + mx::MxLayoutTokens::filterRoutingTerminalLength, centreY, stroke);

        const auto parallel = processor.getParameterValue ("routing") >= 0.5f;
        if (parallel)
        {
            const auto inputBus = left + (right - left) * 0.25f;
            const auto outputBus = left + (right - left) * 0.75f;
            graphics.drawLine (left, centreY, inputBus, centreY, stroke);
            graphics.drawLine (outputBus, centreY, right, centreY, stroke);
            graphics.drawLine (
                inputBus, bounds.getY() + mx::MxLayoutTokens::filterRoutingBranchInset,
                inputBus, bounds.getBottom()
                    - mx::MxLayoutTokens::filterRoutingBranchInset, stroke);
            graphics.drawLine (
                outputBus, bounds.getY() + mx::MxLayoutTokens::filterRoutingBranchInset,
                outputBus, bounds.getBottom()
                    - mx::MxLayoutTokens::filterRoutingBranchInset, stroke);
            for (int branch = 0;
                 branch < mx::MxLayoutTokens::filterRoutingBranchCount; ++branch)
            {
                const auto proportion = static_cast<float> (branch)
                    / static_cast<float> (
                        mx::MxLayoutTokens::filterRoutingBranchCount - 1);
                const auto y = bounds.getY()
                    + mx::MxLayoutTokens::filterRoutingBranchInset
                    + (bounds.getHeight()
                       - 2.0f * mx::MxLayoutTokens::filterRoutingBranchInset)
                        * proportion;
                graphics.drawLine (inputBus, y, outputBus, y, stroke);
                graphics.setColour (skin.accent);
                graphics.fillEllipse (bounds.getCentreX() - nodeRadius,
                                      y - nodeRadius,
                                      nodeRadius * 2.0f, nodeRadius * 2.0f);
                graphics.setColour (skin.textSecondary.withAlpha (
                    mx::MxLayoutTokens::filterRoutingLineOpacity));
            }
        }
        else
        {
            const auto step = (right - left)
                / static_cast<float> (mx::MxLayoutTokens::filterRoutingBranchCount + 1);
            graphics.drawLine (left, centreY, right, centreY, stroke);
            for (int node = 0;
                 node < mx::MxLayoutTokens::filterRoutingBranchCount; ++node)
            {
                const auto x = left + step * static_cast<float> (node + 1);
                graphics.setColour (skin.accent);
                graphics.fillEllipse (x - nodeRadius, centreY - nodeRadius,
                                      nodeRadius * 2.0f, nodeRadius * 2.0f);
                graphics.setColour (skin.textSecondary.withAlpha (
                    mx::MxLayoutTokens::filterRoutingLineOpacity));
            }
        }
    }

    FilterMasterProcessor& processor;
    mx::MxGlassDisplay display;
    mx::MxButton routeButton { "SERIAL" };
};

class FilterMasterBody final : public juce::Component
{
public:
    explicit FilterMasterBody (FilterMasterProcessor& effect)
        : processor (effect), state (effect.getParameters()),
          bandsPanel ("BANDS"), mainFilterPanel ("FILTER"),
          modulationPanel ("MODULATION")
    {
        addAndMakeVisible (bandsPanel);
        addAndMakeVisible (mainFilterPanel);
        addAndMakeVisible (modulationPanel);

        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
        {
            auto tab = std::make_unique<mx::MxButton> (juce::String (index + 1));
            tab->setLavaModePillStyle (true);
            tab->setClickingTogglesState (true);
            tab->setRadioGroupId (4711);
            tab->onClick = [this, index] { selectFilter (index); };
            tab->setTooltip ("Select filter " + juce::String (index + 1));
            addAndMakeVisible (*tab);
            tabs.push_back (std::move (tab));

            auto toggle = std::make_unique<mx::MxToggle> (
                state, filterId (index, "enabled"), "ON");
            toggle->setPairLeftAligned (true);
            addAndMakeVisible (*toggle);
            enabledToggles.push_back (std::move (toggle));
        }

        tabs.front()->setToggleState (true, juce::dontSendNotification);
        configureSectionLabel (typeLabel, "TYPE");
        configureSectionLabel (slopeLabel, "SLOPE");
        configureSectionLabel (lfoLabel, "LFO");
        configureSectionLabel (divisionLabel, "DIVISION");
        configureSectionLabel (envelopeLabel, "ENVELOPE");
        addAndMakeVisible (typeLabel);
        addAndMakeVisible (slopeLabel);
        addAndMakeVisible (lfoLabel);
        addAndMakeVisible (divisionLabel);
        addAndMakeVisible (envelopeLabel);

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

        addFilterKnob ("cutoff", "CUTOFF", mx::MxPluginKnobSize::Hero,
                       mx::MxValuePill::Unit::hertz, 20.0, 20000.0);
        addFilterKnob ("q", "RESONANCE", mx::MxPluginKnobSize::Main,
                       mx::MxValuePill::Unit::number, 0.3, 20.0);
        addFilterKnob ("drive", "DRIVE", mx::MxPluginKnobSize::Main,
                       mx::MxValuePill::Unit::decibels, 0.0, 24.0);
        addFilterKnob ("gain", "SHELF GAIN", mx::MxPluginKnobSize::Main,
                       mx::MxValuePill::Unit::decibels, -18.0, 18.0);

        addModulationKnob ("lfo_cutoff_amount", "FREQ AMT",
                           mx::MxValuePill::Unit::number, -4.0, 4.0);
        addModulationKnob ("lfo_q_amount", "Q AMT",
                           mx::MxValuePill::Unit::number, -1.0, 1.0);
        addModulationKnob ("env_cutoff_amount", "FREQ AMT",
                           mx::MxValuePill::Unit::number, -4.0, 4.0);
        addModulationKnob ("env_q_amount", "Q AMT",
                           mx::MxValuePill::Unit::number, -1.0, 1.0);

        addGlobalKnob ("lfo_rate_hz", "RATE", mx::MxValuePill::Unit::hertz,
                       0.02, 20.0);
        addGlobalKnob ("env_attack_ms", "ATTACK",
                       mx::MxValuePill::Unit::milliseconds, 1.0, 500.0);
        addGlobalKnob ("env_release_ms", "RELEASE",
                       mx::MxValuePill::Unit::milliseconds, 10.0, 2000.0);
        addGlobalKnob ("mix", "MIX", mx::MxValuePill::Unit::percent, 0.0, 100.0);
        addGlobalKnob ("output_gain_db", "OUTPUT",
                       mx::MxValuePill::Unit::decibels, -24.0, 18.0);

        lfoSync = std::make_unique<mx::MxToggle> (state, "lfo_sync", "SYNC");
        addAndMakeVisible (*lfoSync);
        division.addItemList (strings (divisions), 1);
        division.attachTo (state, "lfo_division");
        addAndMakeVisible (division);

        routingDiagram = std::make_unique<FilterRoutingDiagram> (processor);
        addAndMakeVisible (*routingDiagram);
        selectFilter (0);
        updateSlopeChoices();
    }

    void setSelectionCallback (std::function<void (int)> callback)
    {
        selectionChanged = std::move (callback);
    }

    void setSkin (mx::MxSkin skin)
    {
        bandsPanel.setSkin (skin);
        mainFilterPanel.setSkin (skin);
        modulationPanel.setSkin (skin);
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
        routingDiagram->setSkin (skin);
        for (auto* label : { &typeLabel, &slopeLabel, &lfoLabel,
                             &divisionLabel, &envelopeLabel })
            label->setSkin (skin);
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

    void resetParameters()
    {
        for (int index = 0; index < FilterMasterProcessor::filterCount; ++index)
            for (const auto* suffix : filterParameterSuffixes)
                resetParameter (filterId (index, suffix));
        for (const auto* parameterId : globalParameterIds)
            resetParameter (parameterId);

        updateSlopeChoices();
        updateShelfGainVisibility();
        updateModulationRanges();
        routingDiagram->update();
    }

    void resized() override
    {
        const auto width = getWidth();
        const auto bandWidth = juce::roundToInt (
            width * mx::MxLayoutTokens::filterBandPanelWidthRatio);
        const auto mainWidth = juce::roundToInt (
            width * mx::MxLayoutTokens::filterMainPanelWidthRatio);
        const auto modulationWidth = juce::jmax (
            0, width - bandWidth - mainWidth
                - 2 * mx::MxLayoutTokens::filterPanelGap);

        bandsPanel.setBounds (0, 0, bandWidth, getHeight());
        mainFilterPanel.setBounds (
            bandWidth + mx::MxLayoutTokens::filterPanelGap, 0,
            mainWidth, getHeight());
        modulationPanel.setBounds (
            bandWidth + mainWidth + 2 * mx::MxLayoutTokens::filterPanelGap,
            0, modulationWidth, getHeight());

        layoutBandControls();
        layoutMainFilterControls();
        layoutModulationControls();
    }

private:
    void configureSectionLabel (mx::MxValueField& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setTextRole (mx::MxValueField::TextRole::Secondary);
        label.setFont (Fonts::strong (mx::MxLayoutTokens::labelFontSize));
        label.setJustificationType (juce::Justification::centredLeft);
    }

    void addFilterKnob (const juce::String& suffix, const juce::String& label,
                        mx::MxPluginKnobSize size, mx::MxValuePill::Unit unit,
                        double minimum, double maximum)
    {
        auto knob = std::make_unique<mx::MxLavaKnobControl> (
            state, filterId (0, suffix), label, size, unit, minimum, maximum);
        knob->setParameterAttachment (state, filterId (selectedFilter, suffix));
        addAndMakeVisible (*knob);
        filterKnobs.push_back (std::move (knob));
        filterKnobSuffixes.push_back (suffix);
    }

    void addModulationKnob (const juce::String& suffix, const juce::String& label,
                           mx::MxValuePill::Unit unit, double minimum, double maximum)
    {
        auto knob = std::make_unique<mx::MxLavaKnobControl> (
            state, filterId (0, suffix), label, mx::MxPluginKnobSize::Main,
            unit, minimum, maximum);
        knob->setParameterAttachment (state, filterId (selectedFilter, suffix));
        addAndMakeVisible (*knob);
        modulationKnobs.push_back (std::move (knob));
        modulationKnobSuffixes.push_back (suffix);
    }

    void addGlobalKnob (const juce::String& id, const juce::String& label,
                        mx::MxValuePill::Unit unit, double minimum, double maximum)
    {
        auto knob = std::make_unique<mx::MxLavaKnobControl> (
            state, id, label, mx::MxPluginKnobSize::Main,
            unit, minimum, maximum);
        addAndMakeVisible (*knob);
        globalKnobs.push_back (std::move (knob));
    }

    void resetParameter (const juce::String& parameterId)
    {
        if (auto* parameter = state.getParameter (parameterId))
            processor.setParameterValue (
                parameterId, parameter->convertFrom0to1 (parameter->getDefaultValue()));
    }

    void layoutBandControls()
    {
        auto content = bandsPanel.getContentBounds().translated (
            bandsPanel.getX(), bandsPanel.getY());
        const auto tabRowWidth = mx::MxLayoutTokens::filterBandTabWidth
                * FilterMasterProcessor::filterCount
            + mx::MxLayoutTokens::filterBandTabGap
                * (FilterMasterProcessor::filterCount - 1);
        auto tabX = content.getX()
            + juce::jmax (0, (content.getWidth() - tabRowWidth) / 2);
        auto y = content.getY();
        for (std::size_t index = 0; index < tabs.size(); ++index)
        {
            tabs[index]->setBounds (
                tabX, y, mx::MxLayoutTokens::filterBandTabWidth,
                mx::MxLayoutTokens::filterBandTabHeight);
            tabX += mx::MxLayoutTokens::filterBandTabWidth
                  + mx::MxLayoutTokens::filterBandTabGap;
        }
        y += mx::MxLayoutTokens::filterBandTabHeight
           + mx::MxLayoutTokens::filterControlRowGap;

        for (std::size_t index = 0; index < enabledToggles.size(); ++index)
            enabledToggles[index]->setBounds (
                content.getX(), y, mx::MxLayoutTokens::filterEnableToggleWidth,
                mx::MxLayoutTokens::controlHeight);
        y += mx::MxLayoutTokens::controlHeight
           + mx::MxLayoutTokens::filterControlRowGap;

        typeLabel.setBounds (
            content.getX(), y, content.getWidth(),
            mx::MxLayoutTokens::filterBandSectionLabelHeight);
        y += mx::MxLayoutTokens::filterBandSectionLabelHeight
           + mx::MxLayoutTokens::filterModulationControlGap;
        type.setBounds (content.getX(), y, content.getWidth(),
                        mx::MxLayoutTokens::controlHeight);
        y += mx::MxLayoutTokens::controlHeight
           + mx::MxLayoutTokens::filterControlRowGap;

        slopeLabel.setBounds (
            content.getX(), y, content.getWidth(),
            mx::MxLayoutTokens::filterBandSectionLabelHeight);
        y += mx::MxLayoutTokens::filterBandSectionLabelHeight
           + mx::MxLayoutTokens::filterModulationControlGap;
        slope.setBounds (content.getX(), y, content.getWidth(),
                         mx::MxLayoutTokens::controlHeight);
        y += mx::MxLayoutTokens::controlHeight
           + mx::MxLayoutTokens::filterControlRowGap;
        routingDiagram->setBounds (
            content.getX(), y, content.getWidth(),
            mx::MxLayoutTokens::filterRoutingControlHeight);
    }

    void layoutMainFilterControls()
    {
        auto content = mainFilterPanel.getContentBounds().translated (
            mainFilterPanel.getX(), mainFilterPanel.getY());
        const auto heroHeight = filterKnobs.front()->getPreferredHeight();
        const auto mainHeight = globalKnobs[3]->getPreferredHeight();
        const auto totalHeight = heroHeight + mx::MxLayoutTokens::filterControlRowGap
                               + mainHeight;
        auto y = content.getY() + juce::jmax (0, (content.getHeight() - totalHeight) / 2);
        const auto columnGap = mx::MxLayoutTokens::filterControlRowGap;
        const auto secondaryWidth = (content.getWidth()
            - mx::MxLayoutTokens::filterHeroKnobVisualWidth - 2 * columnGap) / 2;
        const std::array<int, 3> primaryWidths {
            mx::MxLayoutTokens::filterHeroKnobVisualWidth,
            secondaryWidth, content.getWidth()
                - mx::MxLayoutTokens::filterHeroKnobVisualWidth
                - 2 * columnGap - secondaryWidth
        };
        auto x = content.getX();
        for (std::size_t index = 0; index < filterKnobs.size() - 1; ++index)
        {
            auto& knob = *filterKnobs[index];
            const auto knobHeight = juce::jmin (heroHeight, knob.getPreferredHeight());
            knob.setBounds (
                x, y + (heroHeight - knobHeight) / 2,
                primaryWidths[index], knobHeight);
            x += primaryWidths[index] + columnGap;
        }
        y += heroHeight + mx::MxLayoutTokens::filterControlRowGap;
        const auto columnWidth = (content.getWidth() - 2 * columnGap) / 3;

        const auto shelfGainVisible = filterKnobs[3]->isVisible();
        if (shelfGainVisible)
        {
            const std::array<mx::MxLavaKnobControl*, 3> controls {
                filterKnobs[3].get(), globalKnobs[3].get(), globalKnobs[4].get()
            };
            for (std::size_t index = 0; index < controls.size(); ++index)
            {
                const auto knobHeight = juce::jmin (
                    mainHeight, controls[index]->getPreferredHeight());
                controls[index]->setBounds (
                    content.getX() + static_cast<int> (index)
                        * (columnWidth + columnGap),
                    y + (mainHeight - knobHeight) / 2,
                    columnWidth, knobHeight);
            }
        }
        else
        {
            const auto twoColumnWidth = (content.getWidth() - columnGap) / 2;
            const std::array<mx::MxLavaKnobControl*, 2> controls {
                globalKnobs[3].get(), globalKnobs[4].get()
            };
            for (std::size_t index = 0; index < controls.size(); ++index)
            {
                const auto knobHeight = juce::jmin (
                    mainHeight, controls[index]->getPreferredHeight());
                controls[index]->setBounds (
                    content.getX() + static_cast<int> (index)
                        * (twoColumnWidth + columnGap),
                    y + (mainHeight - knobHeight) / 2,
                    twoColumnWidth, knobHeight);
            }
        }
    }

    void layoutModulationControls()
    {
        auto content = modulationPanel.getContentBounds().translated (
            modulationPanel.getX(), modulationPanel.getY());
        auto y = content.getY();
        lfoLabel.setBounds (content.getX(), y, content.getWidth(),
                            mx::MxLayoutTokens::filterModulationLabelHeight);
        y += mx::MxLayoutTokens::filterModulationLabelHeight
           + mx::MxLayoutTokens::filterModulationControlGap;

        const auto lfoKnobHeight = std::max ({
            modulationKnobs[0]->getPreferredHeight(),
            modulationKnobs[1]->getPreferredHeight(),
            globalKnobs[0]->getPreferredHeight()
        });
        const auto lfoGap = mx::MxLayoutTokens::filterControlRowGap;
        const auto lfoCellWidth = (content.getWidth() - 2 * lfoGap) / 3;
        const std::array<mx::MxLavaKnobControl*, 3> lfoKnobs {
            modulationKnobs[0].get(), modulationKnobs[1].get(), globalKnobs[0].get()
        };
        for (std::size_t index = 0; index < lfoKnobs.size(); ++index)
        {
            const auto knobHeight = lfoKnobs[index]->getPreferredHeight();
            lfoKnobs[index]->setBounds (
                content.getX() + static_cast<int> (index) * (lfoCellWidth + lfoGap),
                y + (lfoKnobHeight - knobHeight) / 2,
                lfoCellWidth, knobHeight);
        }
        y += lfoKnobHeight + mx::MxLayoutTokens::filterModulationControlGap;

        const auto syncRowHeight = mx::MxLayoutTokens::filterDivisionLabelHeight
            + mx::MxLayoutTokens::filterModulationControlGap
            + mx::MxLayoutTokens::controlHeight;
        lfoSync->setBounds (
            content.getX(), y + mx::MxLayoutTokens::filterDivisionLabelHeight
                + mx::MxLayoutTokens::filterModulationControlGap,
            mx::MxLayoutTokens::filterModulationSyncWidth,
            mx::MxLayoutTokens::controlHeight);
        divisionLabel.setBounds (
            content.getX() + mx::MxLayoutTokens::filterModulationSyncWidth
                + mx::MxLayoutTokens::filterControlRowGap,
            y, mx::MxLayoutTokens::filterModulationDivisionWidth,
            mx::MxLayoutTokens::filterDivisionLabelHeight);
        division.setBounds (
            divisionLabel.getX(),
            y + mx::MxLayoutTokens::filterDivisionLabelHeight
                + mx::MxLayoutTokens::filterModulationControlGap,
            mx::MxLayoutTokens::filterModulationDivisionWidth,
            mx::MxLayoutTokens::controlHeight);
        y += syncRowHeight + mx::MxLayoutTokens::filterModulationSectionGap;

        envelopeLabel.setBounds (
            content.getX(), y, content.getWidth(),
            mx::MxLayoutTokens::filterModulationLabelHeight);
        y += mx::MxLayoutTokens::filterModulationLabelHeight
           + mx::MxLayoutTokens::filterModulationControlGap;

        const auto envelopeKnobHeight = std::max ({
            modulationKnobs[2]->getPreferredHeight(),
            modulationKnobs[3]->getPreferredHeight(),
            globalKnobs[1]->getPreferredHeight(),
            globalKnobs[2]->getPreferredHeight()
        });
        const auto envelopeGap = mx::MxLayoutTokens::filterEnvelopeKnobGap;
        const auto envelopeCellWidth = (content.getWidth() - 3 * envelopeGap) / 4;
        const std::array<mx::MxLavaKnobControl*, 4> envelopeKnobs {
            modulationKnobs[2].get(), modulationKnobs[3].get(),
            globalKnobs[1].get(), globalKnobs[2].get()
        };
        for (std::size_t index = 0; index < envelopeKnobs.size(); ++index)
        {
            const auto knobHeight = envelopeKnobs[index]->getPreferredHeight();
            envelopeKnobs[index]->setBounds (
                content.getX() + static_cast<int> (index)
                    * (envelopeCellWidth + envelopeGap),
                y + (envelopeKnobHeight - knobHeight) / 2,
                envelopeCellWidth, knobHeight);
        }
    }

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
        resized();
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
            filterKnobs[0]->getKnob().setModulationRange (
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
            filterKnobs[1]->getKnob().setModulationRange (
                qParameter->convertTo0to1 (juce::jlimit (
                    range.start, range.end, q - qRange)),
                qParameter->convertTo0to1 (juce::jlimit (
                    range.start, range.end, q + qRange)));
        }
    }

    void selectFilter (int index)
    {
        selectedFilter = juce::jlimit (0, FilterMasterProcessor::filterCount - 1, index);
        for (int filter = 0; filter < FilterMasterProcessor::filterCount; ++filter)
            tabs[static_cast<std::size_t> (filter)]->setToggleState (
                filter == selectedFilter, juce::dontSendNotification);
        for (int filter = 0; filter < FilterMasterProcessor::filterCount; ++filter)
            enabledToggles[static_cast<std::size_t> (filter)]->setVisible (
                filter == selectedFilter);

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
        if (selectionChanged)
            selectionChanged (selectedFilter);
    }

    FilterMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxPanel bandsPanel;
    mx::MxPanel mainFilterPanel;
    mx::MxPanel modulationPanel;
    std::vector<std::unique_ptr<mx::MxButton>> tabs;
    std::vector<std::unique_ptr<mx::MxToggle>> enabledToggles;
    mx::MxValueField typeLabel { "TYPE" };
    mx::MxValueField slopeLabel { "SLOPE" };
    mx::MxValueField lfoLabel { "LFO" };
    mx::MxValueField divisionLabel { "DIVISION" };
    mx::MxValueField envelopeLabel { "ENVELOPE" };
    mx::MxComboBox type { "filter_type" }, slope { "filter_slope" },
                   division { "lfo_division" };
    std::vector<std::unique_ptr<mx::MxLavaKnobControl>> filterKnobs;
    std::vector<std::unique_ptr<mx::MxLavaKnobControl>> modulationKnobs;
    std::vector<std::unique_ptr<mx::MxLavaKnobControl>> globalKnobs;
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
          shell ("Filter Master", "MULTI-FILTER / MODULATION"),
          display (effect),
          body (effect)
    {
        shell.setSkin (skin);
        shell.setDisplay (&display);
        shell.setBody (body);
        shell.setPresetControlsVisible (true);
        shell.setABControlVisible (true);
        abState.initialise (processor);
        shell.onABToggled = [this] (bool toB)
        {
            abState.swapTo (processor, toB);
            display.updateSpectrum();
            body.updateControls();
        };
        shell.setDisplayHeightOverride (
            displayHeightFor (mx::MxSizeClass::M, mx::MxLayoutTokens::filterSizeMHeight));
        shell.onResetRequested = [this] { body.resetParameters(); };
        body.setSkin (skin);
        body.setSelectionCallback (
            [this] (int index) { display.setSelectedFilter (index); });
        display.setFilterSelectionCallback (
            [this] (int index) { body.selectFilterFromDisplay (index); });
        auto* parameterState = &effect.getParameters();
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Init"));
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Subsonic Cut", {
            { "filter_1_enabled", "On" }, { "filter_1_type", "High Pass" },
            { "filter_1_cutoff", "30 Hz" }, { "filter_1_q", "0.707" },
            { "filter_1_slope", "12 dB/oct" }, { "mix", "100%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Warm Low Pass", {
            { "filter_1_enabled", "On" }, { "filter_1_type", "Low Pass" },
            { "filter_1_cutoff", "8500 Hz" }, { "filter_1_q", "0.8" },
            { "filter_1_drive", "3 dB" }, { "mix", "100%" },
            { "output_gain_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Vocal Presence", {
            { "filter_1_enabled", "On" }, { "filter_1_type", "High Pass" },
            { "filter_1_cutoff", "110 Hz" }, { "filter_1_q", "0.707" },
            { "filter_2_enabled", "On" }, { "filter_2_type", "High Shelf" },
            { "filter_2_cutoff", "4500 Hz" }, { "filter_2_gain", "2.5 dB" },
            { "filter_2_q", "0.707" }, { "mix", "100%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Resonant Sweep", {
            { "filter_1_enabled", "On" }, { "filter_1_type", "Low Pass" },
            { "filter_1_cutoff", "1600 Hz" }, { "filter_1_q", "4" },
            { "filter_1_drive", "2 dB" }, { "filter_1_lfo_cutoff_amount", "1.25 oct" },
            { "lfo_rate_hz", "0.35 Hz" }, { "mix", "80%" }
        }));
        presetManager = std::make_unique<mx::MxPresetManager> (
            effect, "Filter Master", std::move (presets),
            parameterState->state.getProperty ("presetName").toString().isEmpty()
                ? "Init" : parameterState->state.getProperty ("presetName").toString(),
            [parameterState] (const juce::String& name)
            {
                parameterState->state.setProperty ("presetName", name, nullptr);
            });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this]
        {
            display.updateSpectrum();
            body.updateControls();
        };
        shell.setResetControlVisible (true);
        shell.onResetRequested = [this]
        {
            juce::String error;
            if (! presetManager->loadPreset (0, error))
            {
                juce::Logger::writeToLog (error);
                return;
            }
            if (presetController->onPresetLoaded)
                presetController->onPresetLoaded();
            presetController->refresh();
        };
        addAndMakeVisible (shell);

        setResizable (false, false);
        const auto initial = sizeForClass (mx::MxSizeClass::M);
        setSize (initial.x, initial.y);
        startTimerHz (30);
    }

    ~FilterMasterEditor() override { stopTimer(); }

    void resized() override
    {
        const auto newSizeClass = sizeClassForWidth (getWidth());
        if (shell.getSizeClass() != newSizeClass)
            shell.setSizeClass (newSizeClass);
        shell.setDisplayHeightOverride (displayHeightFor (newSizeClass, getHeight()));
        shell.setBounds (getLocalBounds());
    }

private:
    static juce::Point<int> sizeForClass (mx::MxSizeClass sizeClass)
    {
        return { mx::MxLayoutTokens::filterWidth (sizeClass),
                 mx::MxLayoutTokens::filterHeight (sizeClass) };
    }

    static mx::MxSizeClass sizeClassForWidth (int width)
    {
        const auto smallThreshold = mx::MxLayoutTokens::filterSizeSWidth
            + (mx::MxLayoutTokens::filterSizeMWidth
               - mx::MxLayoutTokens::filterSizeSWidth) / 2;
        const auto mediumThreshold = mx::MxLayoutTokens::filterSizeMWidth
            + (mx::MxLayoutTokens::filterSizeLWidth
               - mx::MxLayoutTokens::filterSizeMWidth) / 2;
        if (width < smallThreshold)
            return mx::MxSizeClass::S;
        if (width < mediumThreshold)
            return mx::MxSizeClass::M;
        return mx::MxSizeClass::L;
    }

    static int displayHeightFor (mx::MxSizeClass sizeClass, int windowHeight)
    {
        const auto available = windowHeight
            - mx::MxLayoutTokens::filterShellVerticalChrome
            - mx::MxLayoutTokens::filterMinimumBodyHeight;
        return juce::jmax (
            mx::MxLayoutTokens::filterMinimumDisplayHeight,
            juce::jmin (
                mx::MxLayoutTokens::filterDisplayHeight (sizeClass), available));
    }

    void timerCallback() override
    {
        display.updateSpectrum();
        body.updateControls();
    }

    FilterMasterProcessor& processor;
    mx::MxSkin skin;
    mx::MxPluginShell shell;
    MxAudioProcessorABState abState;
    FilterResponseView display;
    FilterMasterBody body;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};
}

juce::AudioProcessorEditor* createFilterMasterEditor (FilterMasterProcessor& processor)
{
    return new FilterMasterEditor (processor);
}
