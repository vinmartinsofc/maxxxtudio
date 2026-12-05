#include "ScopeMasterProcessor.h"

#include "NativePluginUi.h"
#include "StereoLevelMeter.h"
#include "Theme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
class ScopeWaveformDisplay final : public juce::Component
{
public:
    ScopeWaveformDisplay()
    {
        setInterceptsMouseClicks (true, false);
    }

    void setSnapshot (const ScopeMasterProcessor::ScopeColumn* columns, int count)
    {
        if (columns == nullptr || count <= 0)
            return;

        snapshotCount = std::min (count, static_cast<int> (snapshot.size()));
        std::copy_n (columns, snapshotCount, snapshot.begin());
        repaint();
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (! getPlotBounds().contains (event.position))
            return;

        if (event.mods.isRightButtonDown())
            changeZoom (1.0 / 1.5, event.position.x);
        else if (event.mods.isLeftButtonDown())
            changeZoom (1.5, event.position.x);
    }

    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override
    {
        if (! getPlotBounds().contains (event.position) || wheel.deltaY == 0.0f)
            return;

        changeZoom (std::pow (1.25, static_cast<double> (wheel.deltaY)), event.position.x);
    }

    void paint (juce::Graphics& graphics) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (bounds.isEmpty())
            return;

        graphics.setColour (theme::panel());
        graphics.fillRoundedRectangle (bounds, 7.0f);
        graphics.setColour (theme::border());
        graphics.drawRoundedRectangle (bounds.reduced (0.5f), 7.0f, 1.0f);

        const auto plot = getPlotBounds();
        if (plot.isEmpty())
            return;

        constexpr float laneGap = 16.0f;
        const auto laneHeight = (plot.getHeight() - laneGap) * 0.5f;
        const std::array<juce::Rectangle<float>, 2> lanes {
            juce::Rectangle<float> (plot.getX(), plot.getY(), plot.getWidth(), laneHeight),
            juce::Rectangle<float> (plot.getX(), plot.getY() + laneHeight + laneGap,
                                    plot.getWidth(), laneHeight)
        };
        for (std::size_t channel = 0; channel < lanes.size(); ++channel)
        {
            const auto lane = lanes[channel];
            graphics.setColour (theme::textDim());
            graphics.setFont (theme::fontOptions (9.0f, juce::Font::bold));
            graphics.drawText (channel == 0 ? "L" : "R", 8,
                               juce::roundToInt (lane.getY() + 2.0f), 24, 14,
                               juce::Justification::centred, false);

            for (const auto level : { 1.0f, 0.0f, -1.0f })
            {
                const auto y = yForAmplitude (level, lane);
                graphics.setColour (theme::gridLine());
                graphics.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
                graphics.setColour (theme::textDim());
                const auto label = level > 0.0f ? "+1" : level < 0.0f ? "-1" : "0";
                graphics.setFont (theme::fontOptions (8.5f));
                graphics.drawText (label, 8, juce::roundToInt (y - 6.0f), 24, 12,
                                   juce::Justification::centredRight, false);
            }
        }

        constexpr int timeDivisions = 8;
        for (int division = 0; division <= timeDivisions; ++division)
        {
            const auto x = plot.getX() + plot.getWidth() * static_cast<float> (division)
                                      / static_cast<float> (timeDivisions);
            graphics.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
        }

        if (snapshotCount == 0)
        {
            graphics.setColour (theme::textDim());
            graphics.setFont (theme::fontOptions (12.0f));
            graphics.drawText ("Waiting for audio", plot.toNearestInt(),
                               juce::Justification::centred, false);
            return;
        }

        const auto visibleColumns = getVisibleColumnCount();
        const auto visibleEnd = snapshotCount - 1 - juce::jlimit (0, snapshotCount - visibleColumns,
            juce::roundToInt (viewEndOffset));
        const auto visibleStart = visibleEnd - visibleColumns + 1;
        const auto displayColumns = juce::jmax (1, juce::roundToInt (plot.getWidth()));
        for (std::size_t channel = 0; channel < lanes.size(); ++channel)
        {
            const auto lane = lanes[channel];
            for (int pixel = 0; pixel < displayColumns; ++pixel)
            {
                const auto firstColumn = pixel * visibleColumns / displayColumns;
                const auto endColumn = std::max (firstColumn + 1,
                    (pixel + 1) * visibleColumns / displayColumns);
                auto minimum = 1.0f;
                auto maximum = -1.0f;
                for (int index = firstColumn; index < std::min (endColumn, visibleColumns); ++index)
                {
                    const auto& column = snapshot[static_cast<std::size_t> (visibleStart + index)];
                    minimum = std::min (minimum, column.minimum[channel]);
                    maximum = std::max (maximum, column.maximum[channel]);
                }

                const auto x = plot.getX() + (static_cast<float> (pixel) + 0.5f)
                                               * plot.getWidth() / static_cast<float> (displayColumns);
                const auto top = yForAmplitude (maximum, lane);
                const auto bottom = yForAmplitude (minimum, lane);
                graphics.setColour (theme::accent().withAlpha (0.82f));
                graphics.fillRect (juce::Rectangle<float> (
                    x, top, std::max (1.0f, plot.getWidth() / static_cast<float> (displayColumns)),
                    std::max (1.0f, bottom - top)));
            }
        }

        graphics.setColour (theme::textDim());
        graphics.setFont (theme::fontOptions (9.0f));
        graphics.drawText ("ZOOM " + juce::String (zoomFactor, 1) + "x  |  CLICK: IN  |  RIGHT CLICK: OUT  |  WHEEL: ZOOM",
                           juce::Rectangle<int> (42, 3, getWidth() - 54, 17),
                           juce::Justification::centredRight, false);
    }

private:
    juce::Rectangle<float> getPlotBounds() const
    {
        return getLocalBounds().toFloat().reduced (42.0f, 22.0f).withTrimmedBottom (8.0f);
    }

    static float yForAmplitude (float value, juce::Rectangle<float> plot)
    {
        return plot.getY() + (1.0f - juce::jlimit (-1.0f, 1.0f, value)) * 0.5f
                            * plot.getHeight();
    }

    int getVisibleColumnCount() const
    {
        if (snapshotCount <= 0)
            return 0;
        return std::clamp (juce::roundToInt (static_cast<float> (snapshotCount) / zoomFactor),
                           1, snapshotCount);
    }

    void changeZoom (double factor, float cursorX)
    {
        if (snapshotCount <= 1)
            return;

        const auto plot = getPlotBounds();
        const auto cursorPosition = juce::jlimit (0.0, 1.0,
            static_cast<double> ((cursorX - plot.getX()) / plot.getWidth()));
        const auto oldVisibleColumns = getVisibleColumnCount();
        const auto cursorAge = viewEndOffset
            + static_cast<double> (oldVisibleColumns - 1) * (1.0 - cursorPosition);

        zoomFactor = juce::jlimit (1.0, 64.0, zoomFactor * factor);
        const auto newVisibleColumns = getVisibleColumnCount();
        viewEndOffset = cursorAge
            - static_cast<double> (newVisibleColumns - 1) * (1.0 - cursorPosition);
        viewEndOffset = juce::jlimit (0.0,
            static_cast<double> (snapshotCount - newVisibleColumns), viewEndOffset);
        repaint();
    }

    std::array<ScopeMasterProcessor::ScopeColumn, ScopeMasterProcessor::scopeBufferSize> snapshot {};
    int snapshotCount = 0;
    double zoomFactor = 1.0;
    double viewEndOffset = 0.0;
};

class ScopeMasterEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ScopeMasterEditor (ScopeMasterProcessor& scope)
        : juce::AudioProcessorEditor (scope), processor (scope)
    {
        setSize (900, 520);
        setResizable (false, false);
        setBufferedToImage (true);

        addAndMakeVisible (waveform);
        meter.setName ("scope_meter");
        addAndMakeVisible (meter);
        addAndMakeVisible (freezeButton);
        freezeButton.setClickingTogglesState (true);
        freezeButton.setButtonText ("FREEZE DISPLAY");
        nativePluginUi::styleButton (freezeButton);
        freezeButton.setTooltip ("Freeze the waveform and stereo level meter.");
        freezeButton.onClick = [this]
        {
            frozen = freezeButton.getToggleState();
            freezeButton.setButtonText (frozen ? "RESUME DISPLAY" : "FREEZE DISPLAY");
            if (frozen)
            {
                frozenMeter = meter.createComponentSnapshot (meter.getLocalBounds());
                meter.setVisible (false);
            }
            else
            {
                frozenMeter = juce::Image();
                meter.setVisible (true);
            }
            repaint();
        };

        resized();
        startTimerHz (24);
    }

    ~ScopeMasterEditor() override
    {
        stopTimer();
    }

    void paint (juce::Graphics& graphics) override
    {
        nativePluginUi::drawChassis (graphics, getLocalBounds());
        nativePluginUi::drawHeader (graphics, { 18, 12, 300, 44 },
                                    "SCOPE MASTER", "REAL-TIME WAVEFORM + LEVEL");
        graphics.setColour (theme::border());
        graphics.drawHorizontalLine (73, 16.0f, static_cast<float> (getWidth() - 16));
        const auto panel = getMeterPanelBounds();
        nativePluginUi::drawWell (graphics, panel);
        nativePluginUi::drawHeader (graphics, panel.reduced (10, 8).withHeight (32),
                                    "LEVEL", "PEAK / HOLD");
        if (frozen && frozenMeter.isValid())
            graphics.drawImageWithin (frozenMeter, meter.getX(), meter.getY(),
                                      meter.getWidth(), meter.getHeight(),
                                      juce::RectanglePlacement::stretchToFit);
    }

    void resized() override
    {
        freezeButton.setBounds (getWidth() - 174, 24, 152, 30);
        auto content = getLocalBounds().reduced (16).withTrimmedTop (76).withTrimmedBottom (16);
        auto meterPanel = content.removeFromRight (152);
        content.removeFromRight (12);
        waveform.setBounds (content);
        meter.setBounds (meterPanel.reduced (12, 42));
    }

private:
    void timerCallback() override
    {
        const auto leftPeak = processor.consumePeak (0);
        const auto rightPeak = processor.consumePeak (1);
        if (! frozen)
            meter.setLevels (leftPeak, rightPeak);

        if (frozen)
            return;

        const auto count = processor.copyScopeSnapshot (snapshot.data(),
                                                         static_cast<int> (snapshot.size()));
        if (count > 0)
            waveform.setSnapshot (snapshot.data(), count);
    }

    juce::Rectangle<int> getMeterPanelBounds() const
    {
        auto content = getLocalBounds().reduced (16).withTrimmedTop (76).withTrimmedBottom (16);
        return content.removeFromRight (152);
    }

    ScopeMasterProcessor& processor;
    ScopeWaveformDisplay waveform;
    StereoLevelMeter meter { StereoLevelMeter::Density::Scope, true };
    juce::TextButton freezeButton;
    std::array<ScopeMasterProcessor::ScopeColumn, ScopeMasterProcessor::scopeBufferSize> snapshot {};
    juce::Image frozenMeter;
    bool frozen = false;
};
}

ScopeMasterProcessor::ScopeMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int index = 0; index < scopeBufferSize; ++index)
    {
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            minimums[static_cast<std::size_t> (index)][channel]
                .store (0.0f, std::memory_order_relaxed);
            maximums[static_cast<std::size_t> (index)][channel]
                .store (0.0f, std::memory_order_relaxed);
        }
        columnVersions[static_cast<std::size_t> (index)].store (0, std::memory_order_relaxed);
    }
}

void ScopeMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    samplesPerColumn = std::max (1, static_cast<int> (std::round (
        sampleRate / static_cast<double> (scopeColumnsPerSecond))));
    samplesInColumn = 0;
    totalColumnsWritten = 0;
    columnMinimum.fill (0.0f);
    columnMaximum.fill (0.0f);
    publishedColumnsWritten.store (0, std::memory_order_release);
    for (auto& level : peakLevels)
        level.store (0.0f, std::memory_order_relaxed);
}

void ScopeMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto channels = std::min (buffer.getNumChannels(), getTotalNumInputChannels());
    if (channels <= 0)
        return;

    std::array<float, 2> blockPeaks {};
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        if (samplesInColumn == 0)
        {
            for (std::size_t channel = 0; channel < 2; ++channel)
            {
                const auto sourceChannel = std::min (static_cast<int> (channel), channels - 1);
                columnMinimum[channel] = buffer.getSample (sourceChannel, sample);
                columnMaximum[channel] = columnMinimum[channel];
                blockPeaks[channel] = std::max (blockPeaks[channel],
                                                  std::abs (columnMinimum[channel]));
            }
        }
        else
        {
            for (std::size_t channel = 0; channel < 2; ++channel)
            {
                const auto sourceChannel = std::min (static_cast<int> (channel), channels - 1);
                const auto value = buffer.getSample (sourceChannel, sample);
                columnMinimum[channel] = std::min (columnMinimum[channel], value);
                columnMaximum[channel] = std::max (columnMaximum[channel], value);
                blockPeaks[channel] = std::max (blockPeaks[channel], std::abs (value));
            }
        }

        if (++samplesInColumn >= samplesPerColumn)
        {
            publishScopeColumn();
            samplesInColumn = 0;
        }
    }

    for (std::size_t channel = 0; channel < blockPeaks.size(); ++channel)
    {
        const auto previousPeak = peakLevels[channel].load (std::memory_order_relaxed);
        if (blockPeaks[channel] > previousPeak)
            peakLevels[channel].store (blockPeaks[channel], std::memory_order_relaxed);
    }
}

void ScopeMasterProcessor::publishScopeColumn()
{
    const auto index = static_cast<std::size_t> (totalColumnsWritten % scopeBufferSize);
    auto& version = columnVersions[index];
    version.fetch_add (1, std::memory_order_acq_rel);
    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        minimums[index][channel].store (columnMinimum[channel], std::memory_order_relaxed);
        maximums[index][channel].store (columnMaximum[channel], std::memory_order_relaxed);
    }
    version.fetch_add (1, std::memory_order_release);

    ++totalColumnsWritten;
    publishedColumnsWritten.store (totalColumnsWritten, std::memory_order_release);
}

int ScopeMasterProcessor::copyScopeSnapshot (ScopeColumn* destination, int capacity) const
{
    if (destination == nullptr || capacity <= 0)
        return 0;

    const auto totalWritten = publishedColumnsWritten.load (std::memory_order_acquire);
    const auto count = std::min (capacity, static_cast<int> (
        std::min<std::uint64_t> (totalWritten, scopeBufferSize)));
    const auto position = static_cast<int> (totalWritten % scopeBufferSize);
    const auto start = (position - count + scopeBufferSize) % scopeBufferSize;

    for (int index = 0; index < count; ++index)
    {
        const auto ringIndex = static_cast<std::size_t> ((start + index) % scopeBufferSize);
        const auto& version = columnVersions[ringIndex];
        bool copied = false;
        for (int attempt = 0; attempt < 3 && ! copied; ++attempt)
        {
            const auto before = version.load (std::memory_order_acquire);
            if ((before & 1u) != 0u)
                continue;

            ScopeColumn column;
            for (std::size_t channel = 0; channel < 2; ++channel)
            {
                column.minimum[channel] = minimums[ringIndex][channel]
                    .load (std::memory_order_relaxed);
                column.maximum[channel] = maximums[ringIndex][channel]
                    .load (std::memory_order_relaxed);
            }
            const auto after = version.load (std::memory_order_acquire);
            if (before == after && (after & 1u) == 0u)
            {
                destination[index] = column;
                copied = true;
            }
        }

        if (! copied)
            return 0;
    }

    return count;
}

juce::AudioProcessorEditor* ScopeMasterProcessor::createEditor()
{
    return new ScopeMasterEditor (*this);
}
