#include "FilterMasterEditor.h"

#include "FilterMasterProcessor.h"
#include "Fonts.h"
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
#include "NativePluginPresets.h"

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
constexpr std::array<const char*, 8> parameterIds {
    "type", "slope", "cutoff", "q", "gain", "mix", "output_gain_db", "bypass"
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
          curvePoints (mx::MxLayoutTokens::filterGraphSampleCount + 1)
    {
        spectrumDb.fill (-72.0f);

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
        const auto graph = graphBounds();
        if (! graph.expanded (8.0f).contains (event.position))
            return;
        dragging = true;
        dragStart = event.position;
        dragStartCutoff = processor.getParameterValue ("cutoff");
        dragStartQ = processor.getParameterValue ("q");

        if (nodePosition (graph).getDistanceFrom (event.position)
            > mx::MxLayoutTokens::filterGraphHitRadius * 2.0f)
        {
            const float clickedHz = frequencyForX (event.position.x, graph);
            processor.setParameterValue ("cutoff", clickedHz);
            dragStartCutoff = processor.getParameterValue ("cutoff");
            dragStart = nodePosition (graph);
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (! dragging)
            return;
        const auto graph = graphBounds();
        const float sensitivity = event.mods.isShiftDown() ? 0.1f : 1.0f;
        const float octaveDelta = (event.position.x - dragStart.x) / juce::jmax (1.0f, graph.getWidth())
            * std::log2 (20000.0f / 20.0f) * sensitivity;
        const float qOctaveDelta = -(event.position.y - dragStart.y) / juce::jmax (1.0f, graph.getHeight())
            * std::log2 (20.0f / 0.3f) * sensitivity;
        processor.setParameterValue ("cutoff", dragStartCutoff * std::exp2 (octaveDelta));
        processor.setParameterValue ("q", dragStartQ * std::exp2 (qOctaveDelta));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override
    {
        if (wheel.deltaY == 0.0f)
            return;
        const float octavesPerWheel = event.mods.isShiftDown() ? 0.02f : 0.2f;
        const float factor = std::pow (2.0f, wheel.deltaY * octavesPerWheel);
        processor.setParameterValue ("cutoff", processor.getParameterValue ("cutoff") * factor);
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        resetParameter ("cutoff");
        resetParameter ("q");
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

    juce::Point<float> nodePosition (juce::Rectangle<float> graph) const
    {
        const float cutoff = processor.getParameterValue ("cutoff");
        const float db = responseDb (cutoff);
        return {
            xForFrequency (cutoff, graph),
            graph.getBottom() - normalizeFilterDb (db) * graph.getHeight()
        };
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
        if (processor.getParameterValue ("bypass") >= 0.5f)
            return 0.0f;

        const int type = static_cast<int> (std::round (processor.getParameterValue ("type")));
        const int slope = static_cast<int> (std::round (processor.getParameterValue ("slope")));
        const float gain = processor.getParameterValue ("gain");
        const float q = processor.getParameterValue ("q");
        const float cutoff = processor.getParameterValue ("cutoff");
        const float mix = std::clamp (processor.getParameterValue ("mix") * 0.01f, 0.0f, 1.0f);
        const float ratio = frequency / juce::jmax (1.0f, cutoff);
        const float normalizedFrequency = juce::jmax (0.0001f, ratio);
        constexpr std::array<float, 4> slopeFactors { 1.0f, 2.0f, 4.0f, 8.0f };
        const float steepness = slopeFactors[static_cast<std::size_t> (juce::jlimit (0, 3, slope))]
            * std::sqrt (juce::jlimit (0.25f, 16.0f, q / 0.707f));

        float wetDb = 0.0f;
        switch (type)
        {
            case 0:
            case 1:
            {
                float magnitude = 0.0f;
                if (slope == 0)
                {
                    const float denominator = std::sqrt (
                        1.0f + normalizedFrequency * normalizedFrequency);
                    magnitude = type == 0
                        ? 1.0f / denominator : normalizedFrequency / denominator;
                }
                else
                {
                    const float squaredFrequency = normalizedFrequency * normalizedFrequency;
                    const float denominator = std::sqrt (
                        (1.0f - squaredFrequency) * (1.0f - squaredFrequency)
                        + squaredFrequency / (q * q));
                    const float sectionMagnitude = type == 0
                        ? 1.0f / denominator
                        : squaredFrequency / denominator;
                    const int sectionCount = slope == 2 ? 2 : slope == 3 ? 4 : 1;
                    magnitude = std::pow (sectionMagnitude, static_cast<float> (sectionCount));
                }
                wetDb = std::clamp (20.0f * std::log10 (juce::jmax (0.0001f, magnitude)), -72.0f, 18.0f);
                break;
            }
            case 2:
            {
                const float distance = std::abs (std::log2 (normalizedFrequency));
                wetDb = std::clamp (-distance * 12.0f / juce::jmax (0.3f, q), -72.0f, 0.0f);
                break;
            }
            case 3:
            {
                const float distance = std::abs (std::log2 (normalizedFrequency));
                wetDb = -std::max (0.0f, 18.0f - distance * 24.0f * q);
                break;
            }
            case 4:
                wetDb = gain / (1.0f + std::pow (ratio, 2.0f * steepness));
                break;
            case 5:
                wetDb = gain * (1.0f - 1.0f / (1.0f + std::pow (ratio, 2.0f * steepness)));
                break;
            default:
                wetDb = 0.0f;
                break;
        }
        return std::clamp (wetDb * mix, -72.0f, 18.0f);
    }

    void updateCurveSamples (juce::Rectangle<float> graph)
    {
        const int sampleCount = mx::MxLayoutTokens::filterGraphSampleCount;
        for (int point = 0; point <= sampleCount; ++point)
        {
            const float proportion = static_cast<float> (point) / static_cast<float> (sampleCount);
            const float frequency = frequencyForX (
                graph.getX() + graph.getWidth() * proportion, graph);
            curvePoints[static_cast<std::size_t> (point)] = normalizeFilterDb (responseDb (frequency));
        }
    }

    void drawGrid (juce::Graphics& graphics, juce::Rectangle<float> graph)
    {
        const auto labelFont = Fonts::mono (mx::MxLayoutTokens::filterGraphLabelFontSize);
        for (const float db : referenceDb)
        {
            const float y = graph.getBottom() - normalizeFilterDb (db) * graph.getHeight();
            graphics.setColour (skin.meterScale.withAlpha (
                db == 0.0f ? mx::MxLayoutTokens::filterGraphMajorGridOpacity
                           : mx::MxLayoutTokens::filterGraphMinorGridOpacity));
            graphics.drawHorizontalLine (juce::roundToInt (y), graph.getX(), graph.getRight());
        }

        for (std::size_t index = 0; index < frequencyMarks.size(); ++index)
        {
            const float frequency = frequencyMarks[index];
            const float x = xForFrequency (frequency, graph);
            const bool major = index == 0 || index == 5 || index + 1 == frequencyMarks.size();
            graphics.setColour (skin.meterScale.withAlpha (
                major ? mx::MxLayoutTokens::filterGraphMajorGridOpacity
                      : mx::MxLayoutTokens::filterGraphMinorGridOpacity));
            graphics.drawVerticalLine (juce::roundToInt (x), graph.getY(), graph.getBottom());
            graphics.setColour (skin.meterScale);
            graphics.setFont (labelFont);
            const auto label = frequency >= 1000.0f
                ? juce::String (frequency / 1000.0f, frequency >= 10000.0f ? 0 : 1) + "k"
                : juce::String (juce::roundToInt (frequency));
            graphics.drawText (label,
                juce::roundToInt (x - mx::MxLayoutTokens::filterGraphFrequencyLabelOffset),
                juce::roundToInt (graph.getBottom() + mx::MxLayoutTokens::filterGraphLabelGap),
                mx::MxLayoutTokens::filterGraphFrequencyLabelWidth,
                mx::MxLayoutTokens::filterGraphLabelHeight,
                juce::Justification::centred, false);
        }
    }

    void drawSpectrum (juce::Graphics& graphics, juce::Rectangle<float> graph)
    {
        juce::Path spectrum;
        const float nyquist = static_cast<float> (processor.getSampleRate() * 0.5);
        for (int point = 0; point <= mx::MxLayoutTokens::filterGraphSampleCount; ++point)
        {
            const float x = graph.getX() + graph.getWidth()
                * static_cast<float> (point) / static_cast<float> (mx::MxLayoutTokens::filterGraphSampleCount);
            const float frequency = frequencyForX (x, graph);
            const int bin = juce::jlimit (
                1, FilterMasterProcessor::spectrumBufferSize / 2 - 1,
                juce::roundToInt (frequency / juce::jmax (1.0f, nyquist)
                                  * (FilterMasterProcessor::spectrumBufferSize / 2)));
            const float db = spectrumDb[static_cast<std::size_t> (bin)];
            const float y = graph.getBottom() - normalizeFilterDb (db) * graph.getHeight();
            if (point == 0)
                spectrum.startNewSubPath (x, y);
            else
                spectrum.lineTo (x, y);
        }
        graphics.setColour (skin.meterScale.withAlpha (mx::MxLayoutTokens::filterGraphSpectrumOpacity));
        graphics.strokePath (spectrum, juce::PathStrokeType (
            mx::MxLayoutTokens::transferCurveReferenceStroke));
    }

    void drawNode (juce::Graphics& graphics, juce::Rectangle<float> graph)
    {
        const auto node = nodePosition (graph);
        const float glowRadius = mx::MxLayoutTokens::filterGraphNodeGlowRadius;
        graphics.setColour (skin.accentGlow.withAlpha (mx::MxLayoutTokens::filterGraphSelectedGlowOpacity));
        graphics.fillEllipse (node.x - glowRadius, node.y - glowRadius,
                              glowRadius * 2.0f, glowRadius * 2.0f);

        const float radius = mx::MxLayoutTokens::filterGraphSelectedNodeRadius;
        graphics.setColour (skin.accent);
        graphics.fillEllipse (node.x - radius, node.y - radius, radius * 2.0f, radius * 2.0f);
        graphics.setColour (skin.pillActiveFg.withAlpha (mx::MxLayoutTokens::filterGraphNodeGlowOpacity));
        graphics.drawEllipse (node.x - radius, node.y - radius, radius * 2.0f, radius * 2.0f,
                              mx::MxLayoutTokens::filterGraphNodeStroke);
        graphics.setColour (skin.meterWell);
        graphics.drawEllipse (
            node.x - mx::MxLayoutTokens::curveNodeRadius,
            node.y - mx::MxLayoutTokens::curveNodeRadius,
            mx::MxLayoutTokens::curveNodeRadius * 2.0f,
            mx::MxLayoutTokens::curveNodeRadius * 2.0f,
            mx::MxLayoutTokens::filterGraphNodeStroke);
    }

    void drawResponse (juce::Graphics& graphics, juce::Rectangle<float> area)
    {
        const auto graph = graphBoundsFor (area);
        if (graph.getWidth() < mx::MxLayoutTokens::filterGraphMinWidth
            || graph.getHeight() < mx::MxLayoutTokens::filterGraphMinHeight)
            return;

        drawGrid (graphics, graph);
        drawSpectrum (graphics, graph);
        updateCurveSamples (graph);

        const bool bypassed = processor.getParameterValue ("bypass") >= 0.5f;
        mx::drawLavaCurveDisplay (graphics, graph, curvePoints, skin, std::nullopt,
                                  bypassed ? 0.35f : 0.92f);
        if (! bypassed)
            drawNode (graphics, graph);
    }

    FilterMasterProcessor& processor;
    mx::MxSkin skin;
    mx::MxGlassDisplay glass;
    juce::dsp::FFT fft { 10 };
    std::array<float, FilterMasterProcessor::spectrumBufferSize * 2> fftData {};
    std::array<float, FilterMasterProcessor::spectrumBufferSize / 2> spectrumDb {};
    std::vector<float> curvePoints;
    bool dragging = false;
    juce::Point<float> dragStart;
    float dragStartCutoff = 1000.0f;
    float dragStartQ = 0.707f;
};

class FilterMasterBody final : public juce::Component
{
public:
    explicit FilterMasterBody (FilterMasterProcessor& effect)
        : processor (effect), state (effect.getParameters()),
          modePanel ("FILTER"), knobsPanel ("CONTROLS"),
          cutoffKnob (state, "cutoff", "CUTOFF", mx::MxPluginKnobSize::Hero,
                      mx::MxValuePill::Unit::hertz, 20.0, 20000.0),
          qKnob (state, "q", "RESONANCE", mx::MxPluginKnobSize::Main,
                 mx::MxValuePill::Unit::number, 0.3, 20.0),
          gainKnob (state, "gain", "SHELF GAIN", mx::MxPluginKnobSize::Main,
                    mx::MxValuePill::Unit::decibels, -18.0, 18.0),
          mixKnob (state, "mix", "MIX", mx::MxPluginKnobSize::Main,
                   mx::MxValuePill::Unit::percent, 0.0, 100.0),
          outputKnob (state, "output_gain_db", "OUTPUT", mx::MxPluginKnobSize::Main,
                      mx::MxValuePill::Unit::decibels, -24.0, 18.0),
          bypass (state, "bypass", "BYPASS")
    {
        addAndMakeVisible (modePanel);
        addAndMakeVisible (knobsPanel);

        configureSectionLabel (typeLabel, "TYPE");
        configureSectionLabel (slopeLabel, "SLOPE");
        addAndMakeVisible (typeLabel);
        addAndMakeVisible (slopeLabel);

        type.addItemList (strings (filterTypes), 1);
        slope.addItemList (strings (slopes), 1);
        type.attachTo (state, "type");
        slope.attachTo (state, "slope");
        type.getComboBox().onChange = [this]
        {
            updateSlopeChoices();
            updateShelfGainVisibility();
        };
        addAndMakeVisible (type);
        addAndMakeVisible (slope);
        addAndMakeVisible (bypass);

        for (auto* knob : { &cutoffKnob, &qKnob, &gainKnob, &mixKnob, &outputKnob })
            addAndMakeVisible (*knob);

        updateSlopeChoices();
        updateShelfGainVisibility();
    }

    void setSkin (const mx::MxSkin& skin)
    {
        modePanel.setSkin (skin);
        knobsPanel.setSkin (skin);
        typeLabel.setSkin (skin);
        slopeLabel.setSkin (skin);
        type.setSkin (skin);
        slope.setSkin (skin);
        bypass.setSkin (skin);
        for (auto* knob : { &cutoffKnob, &qKnob, &gainKnob, &mixKnob, &outputKnob })
            knob->setSkin (skin);
    }

    void updateControls()
    {
        updateSlopeChoices();
        updateShelfGainVisibility();
    }

    void resetParameters()
    {
        for (const auto* parameterId : parameterIds)
        {
            if (auto* parameter = state.getParameter (parameterId))
                processor.setParameterValue (
                    parameterId, parameter->convertFrom0to1 (parameter->getDefaultValue()));
        }
        updateControls();
    }

    void resized() override
    {
        auto area = getLocalBounds();
        const int modeWidth = juce::jlimit (144, 176, area.getWidth() / 4);
        modePanel.setBounds (area.removeFromLeft (modeWidth));
        area.removeFromLeft (mx::MxLayoutTokens::filterPanelGap);
        knobsPanel.setBounds (area);

        layoutModePanel();
        layoutKnobsPanel();
    }

private:
    void configureSectionLabel (mx::MxValueField& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setTextRole (mx::MxValueField::TextRole::Secondary);
        label.setFont (Fonts::strong (mx::MxLayoutTokens::labelFontSize));
        label.setJustificationType (juce::Justification::centredLeft);
    }

    void layoutModePanel()
    {
        auto content = modePanel.getContentBounds().translated (modePanel.getX(), modePanel.getY());
        int y = content.getY();
        typeLabel.setBounds (content.getX(), y, content.getWidth(),
                             mx::MxLayoutTokens::filterBandSectionLabelHeight);
        y += mx::MxLayoutTokens::filterBandSectionLabelHeight + 4;
        type.setBounds (content.getX(), y, content.getWidth(), mx::MxLayoutTokens::controlHeight);
        y += mx::MxLayoutTokens::controlHeight + 10;

        slopeLabel.setBounds (content.getX(), y, content.getWidth(),
                              mx::MxLayoutTokens::filterBandSectionLabelHeight);
        y += mx::MxLayoutTokens::filterBandSectionLabelHeight + 4;
        slope.setBounds (content.getX(), y, content.getWidth(), mx::MxLayoutTokens::controlHeight);

        bypass.setBounds (content.getX(), content.getBottom() - mx::MxLayoutTokens::controlHeight,
                          content.getWidth(), mx::MxLayoutTokens::controlHeight);
    }

    void layoutKnobsPanel()
    {
        auto content = knobsPanel.getContentBounds().translated (knobsPanel.getX(), knobsPanel.getY());
        const bool showShelfGain = gainKnob.isVisible();
        const int columnCount = showShelfGain ? 5 : 4;
        const int columnWidth = content.getWidth() / columnCount;
        const int rowHeight = cutoffKnob.getPreferredHeight();
        const int rowY = content.getY() + juce::jmax (0, (content.getHeight() - rowHeight) / 2);

        std::array<mx::MxLavaKnobControl*, 5> activeKnobs {};
        int activeCount = 0;
        activeKnobs[activeCount++] = &cutoffKnob;
        activeKnobs[activeCount++] = &qKnob;
        if (showShelfGain)
            activeKnobs[activeCount++] = &gainKnob;
        activeKnobs[activeCount++] = &mixKnob;
        activeKnobs[activeCount++] = &outputKnob;

        for (int index = 0; index < activeCount; ++index)
        {
            auto* knob = activeKnobs[static_cast<std::size_t> (index)];
            const int knobHeight = juce::jmin (rowHeight, knob->getPreferredHeight());
            knob->setBounds (content.getX() + index * columnWidth,
                             rowY + (rowHeight - knobHeight) / 2,
                             columnWidth, knobHeight);
        }
    }

    void updateSlopeChoices()
    {
        const int typeIndex = static_cast<int> (std::round (processor.getParameterValue ("type")));
        const bool restricted = typeIndex == 2 || typeIndex == 3;
        if (lastRestrictedSlope.has_value() && *lastRestrictedSlope == restricted)
            return;
        lastRestrictedSlope = restricted;

        const float selectedSlope = processor.getParameterValue ("slope");
        slope.clear();
        if (restricted)
            slope.addItemList ({ "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 2);
        else
            slope.addItemList (strings (slopes), 1);
        if (restricted && selectedSlope < 0.5f)
            processor.setParameterValue ("slope", 1.0f);
        const int syncedSlope = static_cast<int> (std::round (processor.getParameterValue ("slope")));
        slope.getComboBox().setSelectedId (syncedSlope + 1, juce::dontSendNotification);
    }

    void updateShelfGainVisibility()
    {
        const int typeIndex = static_cast<int> (std::round (processor.getParameterValue ("type")));
        const bool isShelf = typeIndex == 4 || typeIndex == 5;
        if (gainKnob.isVisible() != isShelf)
        {
            gainKnob.setVisible (isShelf);
            resized();
        }
    }

    FilterMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxPanel modePanel;
    mx::MxPanel knobsPanel;
    mx::MxValueField typeLabel { "TYPE" };
    mx::MxValueField slopeLabel { "SLOPE" };
    mx::MxComboBox type { "filter_type" };
    mx::MxComboBox slope { "filter_slope" };
    mx::MxLavaKnobControl cutoffKnob, qKnob, gainKnob, mixKnob, outputKnob;
    mx::MxToggle bypass;
    std::optional<bool> lastRestrictedSlope;
};

class FilterMasterEditor final : public juce::AudioProcessorEditor,
                                 private juce::Timer,
                                 private juce::ChangeListener
{
public:
    explicit FilterMasterEditor (FilterMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          skin (mx::MxSkin::current()),
          shell ("Filter Master", "BASIC FILTER & SPECTRUM", mx::MxSizeClass::M),
          display (effect),
          body (effect)
    {
        mx::MxSkinManager::getInstance().addChangeListener (this);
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
        shell.setDisplayHeightOverride (136);

        auto* parameterState = &effect.getParameters();
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Init"));
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Subsonic Cut", {
            { "type", "High Pass" }, { "cutoff", "30 Hz" },
            { "q", "0.707" }, { "slope", "12 dB/oct" }, { "mix", "100%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Warm Low Pass", {
            { "type", "Low Pass" }, { "cutoff", "8500 Hz" },
            { "q", "0.8" }, { "slope", "12 dB/oct" }, { "mix", "100%" },
            { "output_gain_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Band Pass Radio", {
            { "type", "Band Pass" }, { "cutoff", "1400 Hz" },
            { "q", "1.8" }, { "slope", "24 dB/oct" }, { "mix", "100%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (effect, "Air High Shelf", {
            { "type", "High Shelf" }, { "cutoff", "6500 Hz" },
            { "gain", "4 dB" }, { "q", "0.707" }, { "mix", "100%" }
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
        setSize (mx::MxLayoutTokens::chainSizeMWidth, mx::MxLayoutTokens::chainSizeMHeight);
        startTimerHz (30);
    }

    ~FilterMasterEditor() override
    {
        stopTimer();
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void resized() override
    {
        const auto newSizeClass = getWidth() < mx::MxLayoutTokens::chainSizeMWidth
            ? mx::MxSizeClass::S
            : (getWidth() > mx::MxLayoutTokens::chainSizeMWidth ? mx::MxSizeClass::L : mx::MxSizeClass::M);
        if (shell.getSizeClass() != newSizeClass)
            shell.setSizeClass (newSizeClass);
        const int displayH = newSizeClass == mx::MxSizeClass::S ? 120
                           : (newSizeClass == mx::MxSizeClass::L ? 156 : 136);
        shell.setDisplayHeightOverride (displayH);
        shell.setBounds (getLocalBounds());
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        skin = mx::MxSkin::current();
        shell.setSkin (skin);
        body.setSkin (skin);
        repaint();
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
