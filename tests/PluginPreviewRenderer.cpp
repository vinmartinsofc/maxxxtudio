#include "NativeEffectProcessors.h"
#include "ChorusMasterProcessor.h"
#include "HarmonicMasterProcessor.h"
#include "MeterMasterProcessor.h"
#include "ReverbMasterProcessor.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGrHistory.h"
#include "WaveformDisplay.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <vector>

float refreshNativeEffectEditorForPreview (juce::AudioProcessorEditor*);
bool validateNativeEffectAnalyzerForPreview (juce::AudioProcessorEditor*);
std::array<double, 3> benchmarkEqMasterEditorForPreview (
    juce::AudioProcessorEditor*, int iterations);

namespace
{
constexpr double previewSampleRate = 48000.0;
constexpr int syntheticWaveformDurationSeconds = 32;
constexpr int currentWaveformResolution = 16384;

void setNormalized (juce::AudioProcessor& processor, const juce::String& id, float value)
{
    for (auto* parameter : processor.getParameters())
        if (const auto* identified =
                dynamic_cast<const juce::AudioProcessorParameterWithID*> (parameter);
            identified != nullptr && identified->paramID == id)
            parameter->setValueNotifyingHost (value);
}

template <typename Processor, typename Fill>
void feed (Processor& processor, int blockCount, int blockSize, Fill&& fill)
{
    juce::AudioBuffer<float> block (2, blockSize);
    juce::MidiBuffer midi;
    for (int blockIndex = 0; blockIndex < blockCount; ++blockIndex)
    {
        fill (block, blockIndex);
        processor.processBlock (block, midi);
    }
}

void feedCompressor (CompMasterProcessor& processor)
{
    setNormalized (processor, "threshold", 0.48f);
    setNormalized (processor, "ratio", 0.72f);
    setNormalized (processor, "attack", 0.3f);
    setNormalized (processor, "release", 0.52f);
    processor.setRateAndBufferSizeDetails (previewSampleRate, 400);
    processor.prepareToPlay (previewSampleRate, 400);
    double phase = 0.0;
    feed (processor, 120, 400, [&phase] (juce::AudioBuffer<float>& block, int index)
    {
        auto level = 0.06f + 0.84f * static_cast<float> (index % 120) / 119.0f;
        if (index % 24 < 4)
            level = 0.95f;
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            const auto value = level * static_cast<float> (std::sin (phase));
            phase += 2.0 * juce::MathConstants<double>::pi * 173.0 / previewSampleRate;
            block.setSample (0, sample, value);
            block.setSample (1, sample, value * 0.92f);
        }
    });
}

void feedReverb (ReverbMasterProcessor& processor, bool useDefaultMix = false)
{
    if (! useDefaultMix)
        processor.setParameterValue ("mix", 65.0f);
    processor.setRateAndBufferSizeDetails (previewSampleRate, 256);
    processor.prepareToPlay (previewSampleRate, 256);
    double phase = 0.0;
    feed (processor, 96, 256, [&phase] (juce::AudioBuffer<float>& block, int index)
    {
        const auto level = index % 24 < 5 ? 0.9f : 0.2f;
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            const auto value = level * static_cast<float> (
                0.7 * std::sin (phase) + 0.3 * std::sin (phase * 2.13));
            phase += 2.0 * juce::MathConstants<double>::pi * 137.0 / previewSampleRate;
            block.setSample (0, sample, value);
            block.setSample (1, sample, value * 0.86f);
        }
    });
}

void feedEqualizer (EqMasterProcessor& processor)
{
    const auto normalizedFrequency = [] (float frequency)
    {
        return std::log (frequency / 20.0f) / std::log (1000.0f);
    };
    setNormalized (processor, "band2_frequency", normalizedFrequency (180.0f));
    setNormalized (processor, "band2_gain", 0.39f);
    setNormalized (processor, "band4_frequency", normalizedFrequency (2600.0f));
    setNormalized (processor, "band4_gain", 0.66f);
    setNormalized (processor, "band4_quality", 0.58f);
    setNormalized (processor, "band7_frequency", normalizedFrequency (9000.0f));
    setNormalized (processor, "band7_gain", 0.59f);
    processor.setRateAndBufferSizeDetails (previewSampleRate, 256);
    processor.prepareToPlay (previewSampleRate, 256);
    constexpr std::size_t toneCount = 128;
    std::array<double, toneCount> frequencies {};
    std::array<float, toneCount> weights {};
    std::array<double, toneCount> phases {};
    for (std::size_t tone = 0; tone < toneCount; ++tone)
    {
        const auto position = (static_cast<double> (tone) + 0.5)
                            / static_cast<double> (toneCount);
        frequencies[tone] = 20.0 * std::pow (1000.0, position);
        auto emphasis = 1.0f;
        if (tone >= 70 && tone <= 74)
            emphasis = 2.2f;
        else if ((tone >= 40 && tone <= 44) || (tone >= 94 && tone <= 98))
            emphasis = 0.38f;
        weights[tone] = 0.018f * emphasis
                      / std::sqrt (static_cast<float> (frequencies[tone] / 20.0));
    }
    feed (processor, 64, 256, [&] (juce::AudioBuffer<float>& block, int)
    {
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            auto value = 0.0f;
            for (std::size_t tone = 0; tone < frequencies.size(); ++tone)
            {
                value += weights[tone] * static_cast<float> (std::sin (phases[tone]));
                phases[tone] += 2.0 * juce::MathConstants<double>::pi
                              * frequencies[tone] / previewSampleRate;
            }
            block.setSample (0, sample, value);
            block.setSample (1, sample, value * 0.91f);
        }
    });
}

void feedMeterMaster (MeterMasterProcessor& processor, float leftAmplitude,
                      float rightAmplitude)
{
    processor.setRateAndBufferSizeDetails (previewSampleRate, 256);
    processor.prepareToPlay (previewSampleRate, 256);
    double phase = 0.0;
    constexpr int blockCount = 600;
    constexpr int blockSize = 256;
    const auto phaseIncrement = 2.0 * juce::MathConstants<double>::pi
                              * 1000.0 / previewSampleRate;
    feed (processor, blockCount, blockSize,
          [&phase, phaseIncrement, leftAmplitude, rightAmplitude]
          (juce::AudioBuffer<float>& block, int)
    {
        for (int sample = 0; sample < block.getNumSamples(); ++sample)
        {
            const auto value = static_cast<float> (std::sin (phase));
            phase += phaseIncrement;
            if (phase >= 2.0 * juce::MathConstants<double>::pi)
                phase -= 2.0 * juce::MathConstants<double>::pi;
            block.setSample (0, sample, value * leftAmplitude);
            block.setSample (1, sample, value * rightAmplitude);
        }
    });
}

enum class SyntheticWaveformKind
{
    SineSweep,
    DrumLoop,
    QuietPad,
    Clipped,
    Stereo
};

struct SyntheticWaveformSpec
{
    const char* name;
    const char* fileName;
    SyntheticWaveformKind kind;
    double sampleLevelStartSeconds;
};

struct WaveformPreviewView
{
    const char* label;
    double startSeconds;
    double durationSeconds;
};

std::vector<std::vector<float>> makeSyntheticWaveformSamples (SyntheticWaveformKind kind)
{
    const auto sampleCount = static_cast<std::size_t> (
        previewSampleRate * syntheticWaveformDurationSeconds);
    const int channelCount = kind == SyntheticWaveformKind::Stereo ? 2 : 1;
    std::vector<std::vector<float>> channels (
        static_cast<std::size_t> (channelCount), std::vector<float> (sampleCount));
    double phase = 0.0;

    for (std::size_t index = 0; index < sampleCount; ++index)
    {
        const double time = static_cast<double> (index) / previewSampleRate;
        float left = 0.0f;
        float right = 0.0f;
        switch (kind)
        {
            case SyntheticWaveformKind::SineSweep:
            {
                const double frequency = 55.0 * std::pow (
                    12000.0 / 55.0, time / syntheticWaveformDurationSeconds);
                phase += 2.0 * juce::MathConstants<double>::pi
                       * frequency / previewSampleRate;
                left = 0.82f * static_cast<float> (std::sin (phase));
                break;
            }
            case SyntheticWaveformKind::DrumLoop:
            {
                const double kickPhase = std::fmod (time, 0.5);
                const double snarePhase = std::fmod (time + 0.25, 1.0);
                const double hatPhase = std::fmod (time, 0.25);
                if (kickPhase < 0.11)
                {
                    const double kick = std::exp (-kickPhase * 38.0)
                        * std::sin (2.0 * juce::MathConstants<double>::pi
                            * (105.0 * kickPhase - 270.0 * kickPhase * kickPhase));
                    left += 0.95f * static_cast<float> (kick);
                }
                if (snarePhase < 0.075)
                {
                    const double noise = std::sin (static_cast<double> (index) * 0.731)
                                       * std::sin (static_cast<double> (index) * 0.193);
                    const double snare = std::exp (-snarePhase * 52.0)
                        * (0.65 * noise + 0.35 * std::sin (
                            2.0 * juce::MathConstants<double>::pi * 190.0 * snarePhase));
                    left += 0.72f * static_cast<float> (snare);
                }
                if (hatPhase < 0.012)
                {
                    const double hat = std::exp (-hatPhase * 220.0)
                        * std::sin (static_cast<double> (index) * 1.917);
                    left += 0.22f * static_cast<float> (hat);
                }
                break;
            }
            case SyntheticWaveformKind::QuietPad:
            {
                phase += 2.0 * juce::MathConstants<double>::pi * 110.0 / previewSampleRate;
                left = 0.5f * static_cast<float> (std::sin (phase))
                     + 0.32f * static_cast<float> (std::sin (phase * 1.5 + 0.7))
                     + 0.18f * static_cast<float> (std::sin (phase * 2.01 + 1.2));
                break;
            }
            case SyntheticWaveformKind::Clipped:
            {
                phase += 2.0 * juce::MathConstants<double>::pi * 330.0 / previewSampleRate;
                left = std::clamp (1.45f * static_cast<float> (std::sin (phase)),
                                   -1.15f, 1.15f);
                break;
            }
            case SyntheticWaveformKind::Stereo:
            {
                const double leftPhase = 2.0 * juce::MathConstants<double>::pi
                                       * 220.0 * time;
                const double rightPhase = 2.0 * juce::MathConstants<double>::pi
                                        * 660.0 * time + 0.4;
                left = 0.75f * static_cast<float> (std::sin (leftPhase));
                right = 0.42f * static_cast<float> (std::sin (rightPhase));
                break;
            }
        }

        channels[0][index] = left;
        if (channelCount > 1)
            channels[1][index] = right;
    }

    if (kind == SyntheticWaveformKind::QuietPad)
    {
        float peak = 0.0f;
        for (const auto sample : channels.front())
            peak = std::max (peak, std::abs (sample));
        const float scale = peak > 0.0f ? 0.0630957f / peak : 1.0f;
        for (auto& sample : channels.front())
            sample *= scale;
    }

    return channels;
}

std::vector<roll::WaveformRange> makeCurrentWaveformCache (
    const std::vector<std::vector<float>>& channels)
{
    if (channels.empty() || channels.front().empty())
        return {};

    const auto sampleCount = channels.front().size();
    const auto resolution = std::min (sampleCount,
        static_cast<std::size_t> (currentWaveformResolution));
    std::vector<roll::WaveformRange> waveform (resolution);
    for (std::size_t bin = 0; bin < resolution; ++bin)
    {
        const auto start = bin * sampleCount / resolution;
        const auto end = std::max (start + 1, (bin + 1) * sampleCount / resolution);
        float minimum = 1.0f;
        float maximum = -1.0f;
        for (const auto& channel : channels)
            for (auto sample = start; sample < std::min (end, channel.size()); ++sample)
            {
                minimum = std::min (minimum, channel[sample]);
                maximum = std::max (maximum, channel[sample]);
            }
        waveform[bin] = { minimum, maximum };
    }
    return waveform;
}

std::vector<roll::WaveformRange> makeCurrentVisibleWaveform (
    const std::vector<roll::WaveformRange>& source, double sourceDurationSeconds,
    double startSeconds, double visibleDurationSeconds, int columns)
{
    if (source.empty() || sourceDurationSeconds <= 0.0 || columns <= 0)
        return {};

    std::vector<roll::WaveformRange> visible;
    visible.reserve (static_cast<std::size_t> (columns));
    for (int column = 0; column < columns; ++column)
    {
        const double sourceSeconds = startSeconds
            + (static_cast<double> (column) + 0.5) / columns * visibleDurationSeconds;
        const auto index = static_cast<std::size_t> (std::clamp (
            sourceSeconds / sourceDurationSeconds * source.size(),
            0.0, static_cast<double> (source.size() - 1)));
        visible.push_back (source[index]);
    }
    return visible;
}

class WaveformPreviewComponent final : public juce::Component
{
public:
    WaveformPreviewComponent (juce::String signalNameIn, juce::String zoomLabelIn,
                              std::vector<roll::WaveformRange> waveformIn)
        : signalName (std::move (signalNameIn)), zoomLabel (std::move (zoomLabelIn)),
          waveform (std::move (waveformIn))
    {
        setSize (1120, 170);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff111216));
        g.setColour (juce::Colour (0xffe6e8ed));
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText (signalName, 20, 10, getWidth() - 250, 24,
                    juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xffb7bac2));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (zoomLabel, getWidth() - 250, 10, 230, 24,
                    juce::Justification::centredRight);

        const auto clip = juce::Rectangle<float> (16.0f, 42.0f,
            static_cast<float> (getWidth() - 32), static_cast<float> (getHeight() - 54));
        const auto trackColour = juce::Colour (0xff6ba5ff);
        g.setColour (juce::Colour (0xff191b20));
        g.fillRoundedRectangle (clip, 4.0f);
        g.setColour (trackColour.darker (0.15f));
        g.fillRect (clip.withHeight (15.0f));
        g.setColour (juce::Colour (0xffe6e8ed));
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (signalName, clip.toNearestInt().withTrimmedLeft (6).withHeight (15),
                    juce::Justification::centredLeft, true);

        auto waveformArea = clip.withY (clip.getY() + 15.0f)
                                .withHeight (clip.getHeight() - 15.0f);
        g.setColour (juce::Colour (0xff20232a));
        g.fillRect (waveformArea);
        g.setColour (juce::Colour (0xffaeb3bd).withAlpha (0.65f));
        g.drawHorizontalLine (static_cast<int> (waveformArea.getCentreY()),
                              waveformArea.getX(), waveformArea.getRight());
        drawWaveformEnvelope (g, waveformArea, waveform, trackColour.brighter (0.25f),
                              std::min (14.0f, waveformArea.getHeight() * 0.3f));
        g.setColour (trackColour.withAlpha (0.65f));
        g.drawRoundedRectangle (clip, 4.0f, 1.0f);
    }

private:
    juce::String signalName, zoomLabel;
    std::vector<roll::WaveformRange> waveform;
};

std::vector<std::vector<WaveformPeakRms>> makePeakRmsPreviewData (
    const std::vector<std::vector<float>>& channels, double startSeconds,
    double durationSeconds, int columns, bool splitStereo)
{
    const int laneCount = splitStereo && channels.size() > 1 ? 2 : 1;
    std::vector<std::vector<WaveformPeakRms>> result (
        static_cast<std::size_t> (laneCount));
    for (auto& lane : result)
        lane.reserve (static_cast<std::size_t> (columns));

    const auto sampleCount = channels.empty() ? 0 : channels.front().size();
    for (int column = 0; column < columns; ++column)
    {
        const double firstTime = startSeconds
            + static_cast<double> (column) / columns * durationSeconds;
        const double lastTime = startSeconds
            + static_cast<double> (column + 1) / columns * durationSeconds;
        const auto first = std::min (sampleCount, static_cast<std::size_t> (
            std::floor (firstTime * previewSampleRate)));
        auto last = std::min (sampleCount, static_cast<std::size_t> (
            std::ceil (lastTime * previewSampleRate)));
        if (last <= first && first < sampleCount)
            last = first + 1;

        for (int laneIndex = 0; laneIndex < laneCount; ++laneIndex)
        {
            const int firstChannel = laneCount == 2 ? laneIndex : 0;
            const int lastChannel = laneCount == 2
                ? laneIndex + 1 : static_cast<int> (channels.size());
            float minimum = std::numeric_limits<float>::max();
            float maximum = std::numeric_limits<float>::lowest();
            double squaredEnergy = 0.0;
            std::uint32_t count = 0;
            for (int channel = firstChannel; channel < lastChannel; ++channel)
                for (auto sample = first; sample < std::min (
                         last, channels[static_cast<std::size_t> (channel)].size()); ++sample)
                {
                    const auto value = channels[static_cast<std::size_t> (channel)][sample];
                    minimum = std::min (minimum, value);
                    maximum = std::max (maximum, value);
                    squaredEnergy += static_cast<double> (value) * value;
                    ++count;
                }
            result[static_cast<std::size_t> (laneIndex)].push_back ({
                count == 0 ? 0.0f : minimum,
                count == 0 ? 0.0f : maximum,
                count == 0 ? 0.0f
                    : static_cast<float> (std::sqrt (squaredEnergy / count)),
                count
            });
        }
    }
    return result;
}

std::vector<std::vector<float>> makeSampleLevelPreviewData (
    const std::vector<std::vector<float>>& channels, double startSeconds,
    double durationSeconds)
{
    const auto sampleCount = channels.empty() ? 0 : channels.front().size();
    const auto first = std::min (sampleCount, static_cast<std::size_t> (
        std::floor (startSeconds * previewSampleRate)));
    const auto last = std::min (sampleCount, static_cast<std::size_t> (
        std::ceil ((startSeconds + durationSeconds) * previewSampleRate)));
    std::vector<std::vector<float>> result;
    result.reserve (channels.size());
    for (const auto& channel : channels)
    {
        auto& samples = result.emplace_back();
        const auto channelLast = std::min (last, channel.size());
        if (channelLast > first)
            samples.assign (channel.begin() + static_cast<std::ptrdiff_t> (first),
                            channel.begin() + static_cast<std::ptrdiff_t> (channelLast));
    }
    return result;
}

class WaveformAfterPreviewComponent final : public juce::Component
{
public:
    WaveformAfterPreviewComponent (juce::String signalNameIn, juce::String zoomLabelIn,
                                   std::vector<std::vector<WaveformPeakRms>> waveformIn,
                                   std::vector<std::vector<float>> samplesIn,
                                   bool sampleAccurateIn)
        : signalName (std::move (signalNameIn)), zoomLabel (std::move (zoomLabelIn)),
          waveform (std::move (waveformIn)), samples (std::move (samplesIn)),
          sampleAccurate (sampleAccurateIn)
    {
        setSize (1120, 170);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff111216));
        g.setColour (juce::Colour (0xffe6e8ed));
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText (signalName, 20, 10, getWidth() - 250, 24,
                    juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xffb7bac2));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (zoomLabel, getWidth() - 250, 10, 230, 24,
                    juce::Justification::centredRight);

        const auto clip = juce::Rectangle<float> (16.0f, 42.0f,
            static_cast<float> (getWidth() - 32), static_cast<float> (getHeight() - 54));
        const auto trackColour = juce::Colour (0xff85b5ff);
        g.setColour (juce::Colour (0xff191b20));
        g.fillRoundedRectangle (clip, 4.0f);
        const auto headerBackground = trackColour.darker (0.15f);
        g.setColour (headerBackground);
        g.fillRect (clip.withHeight (15.0f));
        g.setColour (waveformClipHeaderTextColour (headerBackground));
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (signalName, clip.toNearestInt().withTrimmedLeft (6).withHeight (15),
                    juce::Justification::centredLeft, true);

        const auto waveformArea = clip.withY (clip.getY() + 15.0f)
                                      .withHeight (clip.getHeight() - 15.0f);
        g.setColour (juce::Colour (0xff20232a));
        g.fillRect (waveformArea);
        const int lanes = std::max (1, static_cast<int> (waveform.size()));
        const float laneHeight = waveformArea.getHeight() / static_cast<float> (lanes);
        for (int lane = 0; lane < lanes; ++lane)
        {
            const auto laneArea = waveformArea.withY (
                waveformArea.getY() + laneHeight * lane).withHeight (laneHeight);
            if (sampleAccurate && static_cast<std::size_t> (lane) < samples.size()
                && ! samples[static_cast<std::size_t> (lane)].empty())
                drawSampleAccurateWaveform (g, laneArea,
                    samples[static_cast<std::size_t> (lane)], 0,
                    samples[static_cast<std::size_t> (lane)].size() - 1,
                    trackColour, false);
            else
                drawPeakRmsWaveform (g, laneArea,
                    waveform[static_cast<std::size_t> (lane)], trackColour, false);
            if (! sampleAccurate)
            {
                g.setColour (juce::Colour (0xffaeb3bd).withAlpha (0.04f));
                g.drawHorizontalLine (juce::roundToInt (laneArea.getCentreY()),
                                      laneArea.getX(), laneArea.getRight());
            }
        }
        if (lanes == 2)
        {
            g.setColour (juce::Colour (0xffaeb3bd).withAlpha (0.12f));
            g.drawHorizontalLine (juce::roundToInt (
                waveformArea.getY() + laneHeight),
                waveformArea.getX(), waveformArea.getRight());
        }
        g.setColour (trackColour.withAlpha (0.65f));
        g.drawRoundedRectangle (clip, 4.0f, 1.0f);
    }

private:
    juce::String signalName, zoomLabel;
    std::vector<std::vector<WaveformPeakRms>> waveform;
    std::vector<std::vector<float>> samples;
    bool sampleAccurate = false;
};

template <typename PreviewComponent>
bool saveWaveformPreview (PreviewComponent& component, const juce::File& destination)
{
    component.setTopLeftPosition (-10000, -10000);
    component.addToDesktop (juce::ComponentPeer::windowIsTemporary);
    component.setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
    const auto image = component.createComponentSnapshot (
        component.getLocalBounds(), true, 1.0f);
    component.setVisible (false);
    component.removeFromDesktop();
    if (! image.isValid())
        return false;

    destination.getParentDirectory().createDirectory();
    if (destination.existsAsFile() && ! destination.deleteFile())
        return false;
    juce::FileOutputStream output (destination);
    juce::PNGImageFormat png;
    if (! output.openedOk() || ! png.writeImageToStream (image, output))
        return false;
    output.flush();
    return true;
}

bool renderWaveformBeforePreviews (const juce::File& outputDirectory)
{
    constexpr int width = 1120;
    constexpr double duration = syntheticWaveformDurationSeconds;
    constexpr std::array<SyntheticWaveformSpec, 5> signalSpecs {{
        { "Sine sweep", "sine_sweep", SyntheticWaveformKind::SineSweep, 20.0 },
        { "Drum loop - strong transients", "drum_loop",
          SyntheticWaveformKind::DrumLoop, 0.5 },
        { "Quiet pad -24 dBFS peak", "quiet_pad", SyntheticWaveformKind::QuietPad, 16.0 },
        { "Hard-clipped tone", "clipped", SyntheticWaveformKind::Clipped, 7.0 },
        { "Stereo - different L/R", "stereo", SyntheticWaveformKind::Stereo, 12.0 }
    }};
    const std::array<WaveformPreviewView, 3> views {{
        { "WHOLE CLIP", 0.0, duration },
        { "~10 ms / pixel", 4.0, static_cast<double> (width - 32) * 0.01 },
        { "SAMPLE LEVEL (<0.5 sample / pixel)", 0.0,
          static_cast<double> (width - 32) * 0.45 / previewSampleRate }
    }};

    for (const auto& spec : signalSpecs)
    {
        const auto channels = makeSyntheticWaveformSamples (spec.kind);
        const auto source = makeCurrentWaveformCache (channels);
        for (std::size_t viewIndex = 0; viewIndex < views.size(); ++viewIndex)
        {
            const auto& view = views[viewIndex];
            const double startSeconds = viewIndex == 2
                ? spec.sampleLevelStartSeconds : view.startSeconds;
            auto waveform = makeCurrentVisibleWaveform (
                source, duration, startSeconds, view.durationSeconds, width - 32);
            WaveformPreviewComponent preview (
                spec.name, view.label, std::move (waveform));
            const auto filename = juce::String ("waveform_before_")
                + spec.fileName
                + (viewIndex == 0 ? "_whole.png"
                    : viewIndex == 1 ? "_10ms_per_pixel.png" : "_sample_level.png");
            const auto destination = outputDirectory.getChildFile (filename);
            if (! saveWaveformPreview (preview, destination))
            {
                std::cerr << "Failed to write waveform baseline preview: "
                          << destination.getFullPathName() << '\n';
                return false;
            }
            std::cout << destination.getFullPathName() << '\n';
        }
    }
    return true;
}

bool saveWaveformComparison (const juce::File& beforeFile, const juce::File& afterFile,
                             const juce::File& destination)
{
    const auto before = juce::ImageFileFormat::loadFrom (beforeFile);
    const auto after = juce::ImageFileFormat::loadFrom (afterFile);
    if (! before.isValid() || ! after.isValid())
        return false;

    juce::Image comparison (juce::Image::ARGB,
        before.getWidth() + after.getWidth(),
        std::max (before.getHeight(), after.getHeight()) + 24, true);
    {
        juce::Graphics graphics (comparison);
        graphics.fillAll (juce::Colour (0xff111216));
        graphics.setColour (juce::Colour (0xffe6e8ed));
        graphics.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        graphics.drawText ("BEFORE", 0, 0, before.getWidth(), 24,
                           juce::Justification::centred);
        graphics.drawText ("AFTER", before.getWidth(), 0, after.getWidth(), 24,
                           juce::Justification::centred);
        graphics.drawImageAt (before, 0, 24);
        graphics.drawImageAt (after, before.getWidth(), 24);
    }

    destination.getParentDirectory().createDirectory();
    if (destination.existsAsFile() && ! destination.deleteFile())
        return false;
    juce::FileOutputStream output (destination);
    juce::PNGImageFormat png;
    if (! output.openedOk() || ! png.writeImageToStream (comparison, output))
        return false;
    output.flush();
    return true;
}

bool saveWaveformComparisonContactSheet (const std::vector<juce::File>& comparisons,
                                         const juce::File& destination)
{
    constexpr int columns = 2;
    constexpr int cellWidth = 1120;
    constexpr int cellHeight = 97;
    const int rows = static_cast<int> ((comparisons.size() + columns - 1) / columns);
    juce::Image sheet (juce::Image::ARGB, columns * cellWidth, rows * cellHeight, true);
    {
        juce::Graphics graphics (sheet);
        graphics.fillAll (juce::Colour (0xff111216));
        for (std::size_t index = 0; index < comparisons.size(); ++index)
        {
            const auto comparison = juce::ImageFileFormat::loadFrom (comparisons[index]);
            if (! comparison.isValid())
                return false;
            const int x = static_cast<int> (index % columns) * cellWidth;
            const int y = static_cast<int> (index / columns) * cellHeight;
            graphics.drawImageWithin (comparison, x, y, cellWidth, cellHeight,
                                      juce::RectanglePlacement::stretchToFit);
        }
    }

    destination.getParentDirectory().createDirectory();
    if (destination.existsAsFile() && ! destination.deleteFile())
        return false;
    juce::FileOutputStream output (destination);
    juce::PNGImageFormat png;
    if (! output.openedOk() || ! png.writeImageToStream (sheet, output))
        return false;
    output.flush();
    return true;
}

bool renderWaveformAfterPreviews (const juce::File& outputDirectory)
{
    constexpr int width = 1120;
    constexpr double duration = syntheticWaveformDurationSeconds;
    constexpr std::array<SyntheticWaveformSpec, 5> signalSpecs {{
        { "Sine sweep", "sine_sweep", SyntheticWaveformKind::SineSweep, 20.0 },
        { "Drum loop - strong transients", "drum_loop",
          SyntheticWaveformKind::DrumLoop, 0.5 },
        { "Quiet pad -24 dBFS peak", "quiet_pad", SyntheticWaveformKind::QuietPad, 16.0 },
        { "Clipped / over-range tone", "clipped", SyntheticWaveformKind::Clipped, 7.0 },
        { "Stereo - different L/R", "stereo", SyntheticWaveformKind::Stereo, 12.0 }
    }};
    const std::array<WaveformPreviewView, 3> views {{
        { "WHOLE CLIP", 0.0, duration },
        { "~10 ms / pixel", 4.0, static_cast<double> (width - 32) * 0.01 },
        { "SAMPLE LEVEL (<0.5 sample / pixel)", 0.0,
          static_cast<double> (width - 32) * 0.45 / previewSampleRate }
    }};

    std::vector<juce::File> comparisonFiles;
    comparisonFiles.reserve (signalSpecs.size() * views.size());
    for (const auto& specification : signalSpecs)
    {
        const auto channels = makeSyntheticWaveformSamples (specification.kind);
        for (std::size_t viewIndex = 0; viewIndex < views.size(); ++viewIndex)
        {
            const auto& view = views[viewIndex];
            const double startSeconds = viewIndex == 2
                ? specification.sampleLevelStartSeconds : view.startSeconds;
            const bool splitStereo = channels.size() > 1;
            auto waveform = makePeakRmsPreviewData (
                channels, startSeconds, view.durationSeconds, width - 32, splitStereo);
            auto samples = viewIndex == 2
                ? makeSampleLevelPreviewData (
                    channels, startSeconds, view.durationSeconds)
                : std::vector<std::vector<float>> {};
            WaveformAfterPreviewComponent preview (
                specification.name, view.label, std::move (waveform),
                std::move (samples), viewIndex == 2);

            const auto suffix = viewIndex == 0 ? "_whole.png"
                : viewIndex == 1 ? "_10ms_per_pixel.png" : "_sample_level.png";
            const auto fileStem = juce::String (specification.fileName);
            const auto beforeFile = outputDirectory.getChildFile (
                "waveform_before_" + fileStem + suffix);
            const auto afterFile = outputDirectory.getChildFile (
                "waveform_after_" + fileStem + suffix);
            const auto comparisonFile = outputDirectory.getChildFile (
                "waveform_compare_" + fileStem + suffix);
            if (! saveWaveformPreview (preview, afterFile))
            {
                std::cerr << "Failed to write waveform after preview: "
                          << afterFile.getFullPathName() << '\n';
                return false;
            }
            if (! saveWaveformComparison (beforeFile, afterFile, comparisonFile))
            {
                std::cerr << "Failed to write waveform comparison: "
                          << comparisonFile.getFullPathName() << '\n';
                return false;
            }
            comparisonFiles.push_back (comparisonFile);
            std::cout << afterFile.getFullPathName() << '\n'
                      << comparisonFile.getFullPathName() << '\n';
        }
    }
    const auto contactSheet = outputDirectory.getChildFile (
        "waveform_compare_contact_sheet_2.png");
    if (! saveWaveformComparisonContactSheet (comparisonFiles, contactSheet))
    {
        std::cerr << "Failed to write waveform comparison contact sheet.\n";
        return false;
    }
    std::cout << contactSheet.getFullPathName() << '\n';
    return true;
}

juce::Component* findNamed (juce::Component& root, const juce::String& name)
{
    if (root.getName() == name)
        return &root;
    for (int index = 0; index < root.getNumChildComponents(); ++index)
        if (auto* result = findNamed (*root.getChildComponent (index), name))
            return result;
    return nullptr;
}

bool capture (std::unique_ptr<juce::AudioProcessorEditor> editor,
              const juce::File& destination, bool curveMode = false,
              bool populateGrHistory = false)
{
    if (editor == nullptr)
        return false;
editor->setTopLeftPosition (-10000, -10000);
editor->addToDesktop (juce::ComponentPeer::windowIsTemporary);
    editor->setVisible (true);

    auto* curveButton = curveMode
        ? dynamic_cast<mx::MxButton*> (findNamed (*editor, "comp_display_mode")) : nullptr;
    const bool restoreMode = curveButton != nullptr && ! curveButton->getToggleState();
    if (restoreMode)
        curveButton->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (80);
    juce::Timer::callPendingTimersSynchronously();
    const auto analyzerPeak = refreshNativeEffectEditorForPreview (editor.get());
    if (analyzerPeak > 0.0f)
        std::cout << "Synthetic EQ spectrum peak: " << analyzerPeak << '\n';
    if (! validateNativeEffectAnalyzerForPreview (editor.get()))
    {
        std::cerr << "EQ analyzer lifecycle validation failed.\n";
        return false;
    }
    if (analyzerPeak > 0.0f)
        std::cout << "EQ analyzer lifecycle scenarios passed.\n";
    if (populateGrHistory)
        if (auto* history = dynamic_cast<mx::MxGrHistory*> (
                findNamed (*editor, "mx_gr_history")))
            for (int index = 0; index < mx::MxGrHistory::historyCapacity; ++index)
            {
                auto level = 2.0f + 6.0f
                    * (0.5f + 0.5f * std::sin (static_cast<float> (index) * 0.12f));
                if (index % 30 < 4)
                    level += 10.0f;
                history->pushGainReductionDb (level);
            }

    const auto image = editor->createComponentSnapshot (
        editor->getLocalBounds(), true, 2.0f);
    if (restoreMode)
        curveButton->triggerClick();
    editor->setVisible (false);
    editor->removeFromDesktop();
    if (! image.isValid())
        return false;

    destination.getParentDirectory().createDirectory();
    if (destination.existsAsFile() && ! destination.deleteFile())
        return false;
    juce::FileOutputStream output (destination);
    juce::PNGImageFormat png;
    if (! output.openedOk() || ! png.writeImageToStream (image, output))
        return false;
    output.flush();
    return true;
}
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto previewStage = argc > 2 ? juce::String (argv[2]) : juce::String();
    const bool renderCompStagePreview = previewStage == "--comp-stage2a"
                                     || previewStage == "--comp-stage2b"
                                     || previewStage == "--comp-stage2c";
    const juce::File outputDirectory = argc > 1
        ? juce::File (argv[1])
        : juce::File::getCurrentWorkingDirectory()
              .getChildFile ("docs").getChildFile ("previews");

    if (previewStage == "--waveform-before")
        return renderWaveformBeforePreviews (outputDirectory) ? 0 : 1;
    if (previewStage == "--waveform-after")
        return renderWaveformAfterPreviews (outputDirectory) ? 0 : 1;

    if (previewStage == "--meter-master-previews")
    {
        struct MeterPreview
        {
            const char* filename;
            float leftAmplitude;
            float rightAmplitude;
        };
        constexpr std::array<MeterPreview, 4> previews {{
            { "meter_master_stereo_sine.png", 0.5f, 0.5f },
            { "meter_master_left_only.png", 0.5f, 0.0f },
            { "meter_master_inverted_right.png", 0.5f, -0.5f },
            { "meter_master_over.png", 1.5f, 1.5f }
        }};

        for (const auto& specification : previews)
        {
            MeterMasterProcessor meter;
            feedMeterMaster (meter, specification.leftAmplitude,
                             specification.rightAmplitude);
            const auto preview = outputDirectory.getChildFile (specification.filename);
            if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                               meter.createEditor()), preview))
            {
                std::cerr << "Failed to write Meter Master preview: "
                          << specification.filename << '\n';
                return 1;
            }
            std::cout << preview.getFullPathName() << '\n';
        }
        return 0;
    }

    if (previewStage == "--stage5-previews")
    {
        HarmonicMasterProcessor harmonic;
        const auto harmonicPreview = outputDirectory.getChildFile ("stage5_harmonic.png");
        if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                           harmonic.createEditor()), harmonicPreview))
        {
            std::cerr << "Failed to write the Harmonic Master Stage 5 preview.\n";
            return 1;
        }

        ChorusMasterProcessor chorus;
        const auto chorusPreview = outputDirectory.getChildFile ("stage5_chorus.png");
        if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                           chorus.createEditor()), chorusPreview))
        {
            std::cerr << "Failed to write the Chorus Master Stage 5 preview.\n";
            return 1;
        }

        std::cout << harmonicPreview.getFullPathName() << '\n'
                  << chorusPreview.getFullPathName() << '\n';
        return 0;
    }

    CompMasterProcessor compressor;
    feedCompressor (compressor);
    if (renderCompStagePreview)
    {
        const auto previewName = previewStage == "--comp-stage2b" ? "stage2b_comp.png"
            : previewStage == "--comp-stage2c" ? "stage2c_comp.png"
            : "stage2a_comp.png";
        const auto preview = outputDirectory.getChildFile (previewName);
        if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                           compressor.createEditor()), preview, false,
                       previewStage == "--comp-stage2c"))
        {
            std::cerr << "Failed to write the Comp Master stage preview.\n";
            return 1;
        }
        std::cout << preview.getFullPathName() << '\n';
        return 0;
    }

    ReverbMasterProcessor reverb;
    feedReverb (reverb, previewStage == "--reverb-stage3");
    if (previewStage == "--reverb-stage3")
    {
        const auto preview = outputDirectory.getChildFile ("stage3_reverb.png");
        if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (
                           reverb.createEditor()), preview))
        {
            std::cerr << "Failed to write the Reverb Master Stage 3 preview.\n";
            return 1;
        }
        std::cout << preview.getFullPathName() << '\n';
        return 0;
    }

    EqMasterProcessor equalizer;
    const bool renderSilentEqPreview = previewStage == "--eq-stage4-silent";
    if (previewStage == "--eq-performance")
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor> (
            equalizer.createEditor());
        const auto timings = benchmarkEqMasterEditorForPreview (editor.get(), 100);
        std::cout << "EQ timerCallback mean: " << timings[0]
                  << " us; display paint mean: " << timings[1]
                  << " us; 512-sample processBlock mean: " << timings[2] << " us\n";
        return 0;
    }
    if (! renderSilentEqPreview)
        feedEqualizer (equalizer);
    if (previewStage == "--eq-stage4" || renderSilentEqPreview)
    {
        auto editor = std::unique_ptr<juce::AudioProcessorEditor> (
            equalizer.createEditor());
        if (editor == nullptr)
        {
            std::cerr << "Failed to create the EQ Master Stage 4 editor.\n";
            return 1;
        }
        if (auto* analyzer = dynamic_cast<mx::MxComboBox*> (
                findNamed (*editor, "eq_analyzer_mode")))
            analyzer->setSelectedId (3);
        const auto preview = outputDirectory.getChildFile (
            renderSilentEqPreview ? "stage4_eq_silent.png" : "stage4_eq.png");
        if (! capture (std::move (editor), preview))
        {
            std::cerr << "Failed to write the EQ Master Stage 4 preview.\n";
            return 1;
        }
        std::cout << preview.getFullPathName() << '\n';
        return 0;
    }

    const auto compPreview = outputDirectory.getChildFile ("stage1_comp.png");
    const auto reverbPreview = outputDirectory.getChildFile ("stage1_reverb.png");
    const auto eqPreview = outputDirectory.getChildFile ("stage1_eq.png");
    if (! capture (std::unique_ptr<juce::AudioProcessorEditor> (compressor.createEditor()),
                   compPreview, true)
        || ! capture (std::unique_ptr<juce::AudioProcessorEditor> (reverb.createEditor()),
                      reverbPreview)
        || ! capture (std::unique_ptr<juce::AudioProcessorEditor> (equalizer.createEditor()),
                      eqPreview))
    {
        std::cerr << "Failed to write one or more preview images.\n";
        return 1;
    }

    std::cout << compPreview.getFullPathName() << '\n'
              << reverbPreview.getFullPathName() << '\n'
              << eqPreview.getFullPathName() << '\n';

    std::cout << "Synthetic Reverb peaks: input "
              << reverb.getInputPeak (0) << ", wet " << reverb.getWetPeak (0) << '\n';
    return 0;
}
