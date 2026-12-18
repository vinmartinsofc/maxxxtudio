#include "ArrangementView.h"
#include "AppModalDialog.h"
#include "AudioEngine.h"
#include "Icons.h"
#include "PeakReadoutPill.h"
#include "StereoLevelMeter.h"
#include "ThemeKnobSlider.h"
#include "WaveformDisplay.h"
#include "ZoomCursor.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <iterator>
#include <limits>
#include <numeric>
#include <unordered_map>
#include <utility>

juce::Colour ArrangementView::colourFor (int trackId)
{
    if (trackId == 0)
        return theme::accent();

    const auto index = static_cast<std::size_t> (trackId - 1)
                     % theme::ThemeColors::default_track_colors.size();
    return theme::ThemeColors::default_track_colors[index];
}

namespace
{
bool parseDeviceDragDescription (const juce::String& description, int& sourceTrackId,
                                 int& sourceDeviceId, bool& copy)
{
    copy = false;
    const auto prefix = description.startsWith ("device-order:") ? juce::String ("device-order:")
        : description.startsWith ("device-move:") ? juce::String ("device-move:")
        : description.startsWith ("device-copy:") ? juce::String ("device-copy:")
        : juce::String();
    if (prefix.isEmpty())
        return false;

    const auto payload = description.substring (prefix.length());
    const int separator = payload.indexOfChar (':');
    if (separator <= 0)
        return false;

    sourceTrackId = payload.substring (0, separator).getIntValue();
    sourceDeviceId = payload.substring (separator + 1).getIntValue();
    copy = description.startsWith ("device-copy:");
    return sourceTrackId >= 0 && sourceDeviceId > 0;
}

constexpr auto& trackColours = theme::ThemeColors::track_color_options;
constexpr std::array<const char*, trackColours.size()> trackColourNames {
    "Amber", "Orange", "Yellow", "Green", "Teal",
    "Blue", "Violet", "Magenta", "Red"
};

WaveformPeakRms mergeWaveformPeakRanges (const WaveformPeakRms& left,
                                         const WaveformPeakRms& right) noexcept
{
    return { std::min (left.minimum, right.minimum),
             std::max (left.maximum, right.maximum),
             0.0f,
             left.sampleCount + right.sampleCount };
}

WaveformPeakRms queryRawWaveformRange (const juce::AudioBuffer<float>& samples,
                                       int channel, std::size_t first, std::size_t last)
{
    const auto sampleCount = static_cast<std::size_t> (std::max (0, samples.getNumSamples()));
    first = std::min (first, sampleCount);
    last = std::clamp (last, first, sampleCount);
    if (first == last && first < sampleCount)
        ++last;
    if (first >= last || channel < 0 || channel >= samples.getNumChannels())
        return {};

    const float* channelData = samples.getReadPointer (channel);
    float minimum = std::numeric_limits<float>::max();
    float maximum = std::numeric_limits<float>::lowest();
    for (auto sample = first; sample < last; ++sample)
    {
        const auto value = channelData[sample];
        minimum = std::min (minimum, value);
        maximum = std::max (maximum, value);
    }
    return { minimum, maximum, 0.0f, static_cast<std::uint32_t> (last - first) };
}

WaveformPeakRms queryCachedWaveformRange (const WaveformCacheLevel& level, int channel,
                                          std::size_t first, std::size_t last)
{
    if (channel < 0 || channel >= level.channelCount || level.blockSize <= 0)
        return {};
    const auto& entries = level.channels[static_cast<std::size_t> (channel)];
    if (entries.empty())
        return {};

    const auto blockSize = static_cast<std::size_t> (level.blockSize);
    const auto firstEntry = std::min (entries.size() - 1, first / blockSize);
    const auto lastEntry = std::min (entries.size(), (last + blockSize - 1) / blockSize);
    WaveformPeakRms result { std::numeric_limits<float>::max(),
                             std::numeric_limits<float>::lowest(), 0.0f, 0 };
    for (auto index = firstEntry; index < std::max (firstEntry + 1, lastEntry); ++index)
        result = result.sampleCount == 0 ? entries[index]
                                         : mergeWaveformPeakRanges (result, entries[index]);
    return result;
}

WaveformPeakRms queryWaveformInterval (const AudioFileData& data,
                                       const WaveformCacheLevel* level, int channel,
                                       double firstSeconds, double lastSeconds)
{
    if (data.samples == nullptr || data.sampleRate <= 0.0)
        return {};

    const double low = std::clamp (std::min (firstSeconds, lastSeconds),
                                   0.0, data.durationSeconds);
    const double high = std::clamp (std::max (firstSeconds, lastSeconds),
                                    0.0, data.durationSeconds);
    const auto sampleCount = static_cast<std::size_t> (data.samples->getNumSamples());
    const auto first = std::min (sampleCount, static_cast<std::size_t> (
        std::floor (low * data.sampleRate)));
    auto last = std::min (sampleCount, static_cast<std::size_t> (
        std::ceil (high * data.sampleRate)));
    if (last <= first && first < sampleCount)
        last = first + 1;

    if (level != nullptr)
        return queryCachedWaveformRange (*level, channel, first, last);
    return queryRawWaveformRange (*data.samples, channel, first, last);
}

WaveformPeakRms queryCoarseWaveformRange (const AudioFileData& data,
                                          double firstSeconds, double lastSeconds)
{
    if (data.samples == nullptr || data.waveform.empty())
        return {};

    const auto sampleCount = static_cast<std::size_t> (data.samples->getNumSamples());
    if (sampleCount == 0)
        return {};
    const double low = std::clamp (std::min (firstSeconds, lastSeconds),
                                   0.0, data.durationSeconds);
    const double high = std::clamp (std::max (firstSeconds, lastSeconds),
                                    0.0, data.durationSeconds);
    const auto firstSample = std::min (sampleCount, static_cast<std::size_t> (
        std::floor (low * data.sampleRate)));
    auto lastSample = std::min (sampleCount, static_cast<std::size_t> (
        std::ceil (high * data.sampleRate)));
    if (lastSample <= firstSample && firstSample < sampleCount)
        lastSample = firstSample + 1;

    const auto binCount = data.waveform.size();
    const auto firstBin = std::min (binCount - 1, firstSample * binCount / sampleCount);
    auto lastBin = std::min (binCount, (lastSample * binCount + sampleCount - 1) / sampleCount);
    if (lastBin <= firstBin)
        lastBin = firstBin + 1;

    const auto samplesPerBin = static_cast<std::uint32_t> (
        (sampleCount + binCount - 1) / binCount);
    WaveformPeakRms result {};
    for (auto bin = firstBin; bin < lastBin; ++bin)
    {
        const auto bounds = data.waveform[bin];
        const WaveformPeakRms range {
            bounds.minimum, bounds.maximum, 0.0f, samplesPerBin
        };
        result = result.sampleCount == 0 ? range : mergeWaveformPeakRanges (result, range);
    }
    return result;
}

struct WaveformSourceIntervals
{
    std::array<std::pair<double, double>, 2> values {};
    std::size_t count = 0;

    const std::pair<double, double>* begin() const noexcept { return values.data(); }
    const std::pair<double, double>* end() const noexcept { return values.data() + count; }
    std::size_t size() const noexcept { return count; }
    const std::pair<double, double>& front() const noexcept { return values[0]; }
};

WaveformSourceIntervals waveformSourceIntervals (
    const roll::AudioPlacement& clip, double firstBeat, double lastBeat,
    double bpm, double sourceDuration)
{
    const auto unwrappedPositionAtBeat = [&] (double beat)
    {
        double position = 0.0;
        if (clip.warpMarkers.size() >= 2)
        {
            const auto& markers = clip.warpMarkers;
            if (beat < markers.front().beat)
            {
                const auto& first = markers[0];
                const auto& second = markers[1];
                position = first.sourceSeconds + (beat - first.beat)
                    * (second.sourceSeconds - first.sourceSeconds)
                    / (second.beat - first.beat);
            }
            else if (beat > markers.back().beat)
            {
                const auto& previous = markers[markers.size() - 2];
                const auto& last = markers.back();
                position = last.sourceSeconds + (beat - last.beat)
                    * (last.sourceSeconds - previous.sourceSeconds)
                    / (last.beat - previous.beat);
            }
            else
                position = roll::audioSourceSecondsAtBeat (clip, beat);
        }
        else
        {
            const double playbackBpm = clip.warpEnabled ? clip.sourceBpm : bpm;
            position = clip.sourceOffsetSeconds + beat * 60.0
                     / std::max (playbackBpm, 20.0);
        }

        if (clip.reverse)
            position = clip.sourceOffsetSeconds + clip.durationSeconds
                     - (position - clip.sourceOffsetSeconds);
        return position;
    };

    const double first = roll::audioSourcePositionAtBeat (
        clip, firstBeat, bpm, sourceDuration);
    const double last = roll::audioSourcePositionAtBeat (
        clip, lastBeat, bpm, sourceDuration);
    const double unwrappedFirst = unwrappedPositionAtBeat (firstBeat);
    const double unwrappedLast = unwrappedPositionAtBeat (lastBeat);
    double loopStart = std::max (0.0, clip.sourceLoopStartSeconds);
    double loopEnd = clip.sourceLoopEndSeconds > loopStart
        ? std::min (sourceDuration, clip.sourceLoopEndSeconds) : sourceDuration;
    if (loopEnd <= loopStart)
    {
        loopStart = 0.0;
        loopEnd = sourceDuration;
    }
    const double loopLength = loopEnd - loopStart;
    if (loopLength <= 0.0)
    {
        WaveformSourceIntervals interval;
        interval.values[0] = { first, last };
        interval.count = 1;
        return interval;
    }

    const double sourceSpan = std::abs (unwrappedLast - unwrappedFirst);
    if (sourceSpan >= loopLength)
    {
        WaveformSourceIntervals interval;
        interval.values[0] = { loopStart, loopEnd };
        interval.count = 1;
        return interval;
    }

    const double wrappedStart = first;

    WaveformSourceIntervals intervals;
    if (unwrappedLast >= unwrappedFirst)
    {
        const double wrappedEnd = wrappedStart + sourceSpan;
        if (wrappedEnd <= loopEnd)
        {
            intervals.values[0] = { wrappedStart, wrappedEnd };
            intervals.count = 1;
        }
        else
        {
            intervals.values[0] = { wrappedStart, loopEnd };
            intervals.values[1] = { loopStart, loopStart + wrappedEnd - loopEnd };
            intervals.count = 2;
        }
    }
    else
    {
        const double wrappedEnd = wrappedStart - sourceSpan;
        if (wrappedEnd >= loopStart)
        {
            intervals.values[0] = { wrappedEnd, wrappedStart };
            intervals.count = 1;
        }
        else
        {
            intervals.values[0] = { loopStart, wrappedStart };
            intervals.values[1] = { loopEnd - (loopStart - wrappedEnd), loopEnd };
            intervals.count = 2;
        }
    }
    return intervals;
}

const WaveformCacheLevel* waveformLevelForZoom (
    const std::array<std::shared_ptr<const WaveformCacheLevel>,
                     WaveformPyramid::levelCount>& levels,
    double samplesPerPixel)
{
    const WaveformCacheLevel* chosen = nullptr;
    for (int index = 0; index < WaveformPyramid::levelCount; ++index)
    {
        const auto* level = levels[static_cast<std::size_t> (index)].get();
        if (level == nullptr)
            continue;
        if (level->blockSize <= samplesPerPixel
            && (chosen == nullptr || level->blockSize > chosen->blockSize))
            chosen = level;
    }
    return chosen;
}

float audioClipFadeGainAtBeat (const roll::AudioPlacement& clip, double beat) noexcept
{
    double gain = 1.0;
    if (clip.fadeInBeats > 0.0 && beat < clip.fadeInBeats)
        gain *= roll::audioFadeCurveValue (beat / clip.fadeInBeats, clip.fadeInCurve);
    if (clip.fadeOutBeats > 0.0 && beat > clip.lengthBeats - clip.fadeOutBeats)
        gain *= 1.0 - roll::audioFadeCurveValue (
            1.0 - (clip.lengthBeats - beat) / clip.fadeOutBeats, clip.fadeOutCurve);
    return static_cast<float> (std::clamp (gain, 0.0, 1.0));
}

struct WaveformPathScratch
{
    std::array<std::vector<WaveformPeakRms>, 2> lanes;
    std::vector<juce::Point<float>> peakTop, peakBottom;
};

struct WaveformPathData
{
    int firstColumn = 0;
    int lastColumn = 0;
    int laneCount = 1;
    float laneHeight = 0.0f;
    float areaWidth = 0.0f;
    std::array<PeakWaveformGeometry, 2> geometries;
};

bool buildAudioClipWaveformData (const roll::AudioPlacement& clip,
                                 const AudioFileData* data, double sourceDuration,
                                 double bpm, float areaWidth, float areaHeight,
                                 bool stereoSplit, float amplitudeScale,
                                 int firstColumn, int lastColumn,
                                 WaveformPathData& out,
                                 WaveformPathScratch& scratch)
{
    if (data == nullptr || data->samples == nullptr
        || data->samples->getNumSamples() <= 0
        || sourceDuration <= 0.0 || data->sampleRate <= 0.0
        || areaWidth <= 0.0f || areaHeight <= 0.0f || lastColumn <= firstColumn)
        return false;

    std::array<std::shared_ptr<const WaveformCacheLevel>,
               WaveformPyramid::levelCount> waveformLevels;
    bool hasWaveformLevel = false;
    for (int index = 0; data->waveformPyramid != nullptr
         && index < WaveformPyramid::levelCount; ++index)
    {
        waveformLevels[static_cast<std::size_t> (index)]
            = data->waveformPyramid->getLevel (index);
        hasWaveformLevel = hasWaveformLevel
            || waveformLevels[static_cast<std::size_t> (index)] != nullptr;
    }
    if (! hasWaveformLevel && data->waveform.empty())
        return false;

    const bool splitStereo = stereoSplit && areaHeight >= 28.0f
                          && data->sourceChannelCount >= 2
                          && data->samples->getNumChannels() >= 2;
    const int laneCount = splitStereo ? 2 : 1;
    const float laneHeight = areaHeight / static_cast<float> (laneCount);
    const int columnCount = lastColumn - firstColumn;
    for (int lane = 0; lane < laneCount; ++lane)
    {
        scratch.lanes[static_cast<std::size_t> (lane)].clear();
        scratch.lanes[static_cast<std::size_t> (lane)].reserve (
            static_cast<std::size_t> (columnCount));
    }

    const bool canUseAffinePath = clip.warpMarkers.size() < 2;
    double loopStart = std::max (0.0, clip.sourceLoopStartSeconds);
    double loopEnd = clip.sourceLoopEndSeconds > loopStart
        ? std::min (sourceDuration, clip.sourceLoopEndSeconds) : sourceDuration;
    if (loopEnd <= loopStart)
    {
        loopStart = 0.0;
        loopEnd = sourceDuration;
    }
    const double loopLength = loopEnd - loopStart;
    const double playbackBpm = clip.warpEnabled ? clip.sourceBpm : bpm;
    const double secondsPerBeat = 60.0 / std::max (playbackBpm, 20.0);
    const int sampleChannelLimit = std::min (2, data->samples->getNumChannels());

    for (int column = firstColumn; column < lastColumn; ++column)
    {
        const float columnX = static_cast<float> (column);
        const float columnWidth = std::min (1.0f, areaWidth - columnX);
        const double beatStart = static_cast<double> (column) / areaWidth
                               * clip.lengthBeats;
        const double beatEnd = std::min (clip.lengthBeats,
            static_cast<double> (column + columnWidth) / areaWidth
                * clip.lengthBeats);

        WaveformSourceIntervals intervals;
        double samplesPerPixel = 0.0;
        bool usedFastPath = false;
        if (canUseAffinePath && loopLength > 0.0)
        {
            double posStart = clip.sourceOffsetSeconds + std::min (beatStart, clip.lengthBeats) * secondsPerBeat;
            double posEnd = clip.sourceOffsetSeconds + beatEnd * secondsPerBeat;
            if (clip.reverse)
            {
                posStart = clip.sourceOffsetSeconds + clip.durationSeconds - (posStart - clip.sourceOffsetSeconds);
                posEnd = clip.sourceOffsetSeconds + clip.durationSeconds - (posEnd - clip.sourceOffsetSeconds);
            }
            const double low = std::min (posStart, posEnd);
            const double high = std::max (posStart, posEnd);
            if (low >= loopStart && high <= loopEnd)
            {
                intervals.values[0] = { low, high };
                intervals.count = 1;
                samplesPerPixel = (high - low) * data->sampleRate / std::max (0.01f, columnWidth);
                usedFastPath = true;
            }
        }
        if (! usedFastPath)
        {
            intervals = waveformSourceIntervals (
                clip, std::min (beatStart, clip.lengthBeats), beatEnd, bpm, sourceDuration);
            for (const auto& interval : intervals)
                samplesPerPixel += std::abs (interval.second - interval.first)
                                 * data->sampleRate / std::max (0.01f, columnWidth);
        }

        const auto* level = waveformLevelForZoom (waveformLevels, samplesPerPixel);
        const float fadeGain = audioClipFadeGainAtBeat (clip, 0.5 * (beatStart + beatEnd));

        for (int lane = 0; lane < laneCount; ++lane)
        {
            WaveformPeakRms combined {};
            const int firstChannel = splitStereo ? lane : 0;
            const int channelCount = splitStereo ? 1 : sampleChannelLimit;
            for (const auto& interval : intervals)
            {
                for (int channel = firstChannel;
                     channel < firstChannel + channelCount; ++channel)
                {
                    const auto range = ! hasWaveformLevel && samplesPerPixel > 256.0
                        ? queryCoarseWaveformRange (
                            *data, interval.first, interval.second)
                        : queryWaveformInterval (
                            *data, level, channel, interval.first, interval.second);
                    combined = combined.sampleCount == 0
                        ? range : mergeWaveformPeakRanges (combined, range);
                }
            }
            if (fadeGain < 1.0f)
            {
                combined.minimum *= fadeGain;
                combined.maximum *= fadeGain;
            }
            scratch.lanes[static_cast<std::size_t> (lane)].push_back (combined);
        }
    }

    out.firstColumn = firstColumn;
    out.lastColumn = lastColumn;
    out.laneCount = laneCount;
    out.laneHeight = laneHeight;
    out.areaWidth = areaWidth;
    for (int lane = 0; lane < laneCount; ++lane)
    {
        const juce::Rectangle<float> laneArea (
            static_cast<float> (firstColumn),
            laneHeight * static_cast<float> (lane),
            static_cast<float> (columnCount), laneHeight);
        buildPeakWaveformGeometry (
            laneArea, scratch.lanes[static_cast<std::size_t> (lane)],
            out.geometries[static_cast<std::size_t> (lane)],
            scratch.peakTop, scratch.peakBottom, amplitudeScale);
    }
    return true;
}

void drawWaveformPathData (juce::Graphics& graphics, const WaveformPathData& data,
                           juce::Rectangle<float> area, juce::Colour colour,
                           int visibleFirstColumn, int visibleLastColumn)
{
    const auto translation = juce::AffineTransform::translation (area.getX(), area.getY());
    for (int lane = 0; lane < data.laneCount; ++lane)
    {
        drawPeakWaveformGeometry (
            graphics, data.geometries[static_cast<std::size_t> (lane)],
            colour, translation);
        if (data.laneCount == 2 && visibleFirstColumn == 0 && area.getWidth() >= 48.0f
            && data.laneHeight >= 20.0f)
        {
            graphics.setColour (theme::ThemeColors::text_primary.withAlpha (0.45f));
            graphics.setFont (Fonts::mono (9.0f));
            graphics.drawText (lane == 0 ? "L" : "R",
                juce::Rectangle<int> (
                    juce::roundToInt (area.getX()) + 5,
                    juce::roundToInt (area.getY() + data.laneHeight * static_cast<float> (lane)) + 2,
                    16, 12),
                juce::Justification::left);
        }
    }
    if (data.laneCount == 2)
    {
        graphics.setColour (juce::Colour (0xffaeb3bd).withAlpha (0.12f));
        graphics.drawHorizontalLine (juce::roundToInt (area.getY() + data.laneHeight),
            area.getX() + static_cast<float> (visibleFirstColumn),
            area.getX() + static_cast<float> (visibleLastColumn));
    }
}

std::size_t audioClipWaveformSignature (
    const roll::AudioPlacement& clip, const AudioFileData& data,
    double sourceDuration, double bpm, juce::Rectangle<float> area,
    juce::Colour colour, bool stereoSplit, float amplitudeScale)
{
    std::size_t signature = 0;
    const auto combine = [&signature] (std::size_t value)
    {
        signature ^= value + static_cast<std::size_t> (0x9e3779b9)
                   + (signature << 6) + (signature >> 2);
    };
    const auto addDouble = [&combine] (double value)
    {
        combine (std::hash<double> {} (value));
    };
    const auto addInt = [&combine] (int value)
    {
        combine (std::hash<int> {} (value));
    };

    combine (std::hash<const void*> {} (&data));
    combine (std::hash<const void*> {} (data.samples.get()));
    combine (std::hash<const void*> {} (data.waveformPyramid.get()));
    addInt (data.waveformPyramid != nullptr ? data.waveformPyramid->getRevision() : 0);
    combine (std::hash<std::size_t> {} (static_cast<std::size_t> (
        std::max (0, data.samples != nullptr ? data.samples->getNumSamples() : 0))));
    addDouble (data.sampleRate);
    addInt (data.sourceChannelCount);
    addDouble (sourceDuration);
    addDouble (bpm);
    addDouble (clip.lengthBeats);
    addDouble (clip.durationSeconds);
    addDouble (clip.sourceOffsetSeconds);
    addDouble (clip.sourceLoopStartSeconds);
    addDouble (clip.sourceLoopEndSeconds);
    addDouble (clip.sourceBpm);
    addDouble (clip.gainDb);
    addDouble (clip.fadeInBeats);
    addDouble (clip.fadeInCurve);
    addDouble (clip.fadeOutBeats);
    addDouble (clip.fadeOutCurve);
    combine (std::hash<bool> {} (clip.warpEnabled));
    combine (std::hash<bool> {} (clip.reverse));
    combine (std::hash<bool> {} (stereoSplit));
    combine (std::hash<float> {} (amplitudeScale));
    combine (std::hash<float> {} (area.getWidth()));
    combine (std::hash<float> {} (area.getHeight()));
    combine (std::hash<juce::uint32> {} (colour.getARGB()));
    combine (std::hash<std::size_t> {} (clip.warpMarkers.size()));
    for (const auto& marker : clip.warpMarkers)
    {
        addDouble (marker.sourceSeconds);
        addDouble (marker.beat);
    }
    return signature;
}

juce::String formatTimelineTime (double seconds)
{
    const int totalSeconds = std::max (0, juce::roundToInt (seconds));
    const int hours = totalSeconds / 3600;
    const int minutes = (totalSeconds % 3600) / 60;
    const int secs = totalSeconds % 60;
    if (hours > 0)
        return juce::String (hours) + ":"
             + juce::String (minutes).paddedLeft ('0', 2) + ":"
             + juce::String (secs).paddedLeft ('0', 2);
    return juce::String (minutes).paddedLeft ('0', 2)
         + ":" + juce::String (secs).paddedLeft ('0', 2);
}

juce::String formatPlayheadTime (double seconds)
{
    const double clamped = std::max (0.0, std::isfinite (seconds) ? seconds : 0.0);
    const auto totalCentiseconds = static_cast<juce::int64> (std::floor (clamped * 100.0 + 1.0e-6));
    const auto totalSeconds = totalCentiseconds / 100;
    const auto centiseconds = totalCentiseconds % 100;
    const auto hours = totalSeconds / 3600;
    const auto minutes = (totalSeconds % 3600) / 60;
    const auto secs = totalSeconds % 60;
    const auto csText = juce::String (centiseconds).paddedLeft ('0', 2);
    if (hours > 0)
        return juce::String (hours) + ":"
             + juce::String (minutes).paddedLeft ('0', 2) + ":"
             + juce::String (secs).paddedLeft ('0', 2) + "." + csText;
    return juce::String (minutes).paddedLeft ('0', 2)
         + ":" + juce::String (secs).paddedLeft ('0', 2) + "." + csText;
}

int arrangementBarStride (double pixelsPerBeat)
{
    int bars = 1;
    while (bars < (1 << 20) && bars * 4.0 * pixelsPerBeat < 64.0)
        bars *= 2;
    return bars;
}

void showMidiMappingMenu (juce::Component& component, const juce::String& mappingInfo,
                          std::function<void()> onLearn, std::function<void()> onClear)
{
    juce::PopupMenu menu;
    if (mappingInfo.isNotEmpty())
        menu.addSectionHeader ("MIDI: " + mappingInfo);
    menu.addItem (1, theme::ui ("Learn MIDI Control..."));
    menu.addItem (2, theme::ui ("Remove MIDI Mapping"), mappingInfo.isNotEmpty());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&component),
                        [onLearn = std::move (onLearn), onClear = std::move (onClear)] (int result)
                        {
                            if (result == 1 && onLearn)
                                onLearn();
                            else if (result == 2 && onClear)
                                onClear();
                        });
}

juce::String midiMappingInfo (const ProjectModel& project, int trackId, MidiMappingTarget target)
{
    const auto mapping = std::find_if (project.midiMappings.begin(), project.midiMappings.end(),
        [trackId, target] (const MidiMapping& candidate)
        {
            return candidate.trackId == trackId && candidate.target == target;
        });
    if (mapping == project.midiMappings.end())
        return {};

    return "Ch " + juce::String (mapping->channel) + " / "
         + (mapping->messageType == MidiMappingMessageType::ControlChange ? "CC " : "Note ")
         + juce::String (mapping->number);
}

class MidiLearnButton final : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;

    std::function<void()> onMidiLearn, onMidiClear;
    juce::String mappingInfo;

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu())
        {
            showMidiMappingMenu (*this, mappingInfo, onMidiLearn, onMidiClear);
            return;
        }

        juce::TextButton::mouseDown (event);
    }
};

class MixerKnobSlider final : public ThemeKnobSlider
{
public:
    std::function<void()> onDoubleClick, onMidiLearn, onMidiClear;
    juce::String mappingInfo;

    MixerKnobSlider()
    {
        setScrollWheelEnabled (true);
    }

    void mouseDoubleClick (const juce::MouseEvent& event) override
    {
        if (onDoubleClick)
            onDoubleClick();
        else
            juce::Slider::mouseDoubleClick (event);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu())
        {
            showMidiMappingMenu (*this, mappingInfo, onMidiLearn, onMidiClear);
            return;
        }

        if (event.mods.isLeftButtonDown())
            wheelControlEnabled = true;
        ThemeKnobSlider::mouseDown (event);
    }

    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override
    {
        if (wheelControlEnabled)
            juce::Slider::mouseWheelMove (event, wheel);
        else
            juce::Component::mouseWheelMove (event, wheel);
    }

private:
    bool wheelControlEnabled = true;
};
}

juce::Colour ArrangementView::colourFor (const roll::Track& track)
{
    return track.colour == 0 ? colourFor (track.id)
                             : juce::Colour (static_cast<juce::uint32> (track.colour));
}

juce::String ArrangementView::displayNameFor (const roll::Track& track)
{
    const auto typeName = track.type == roll::TrackType::Audio ? "AUDIO"
                        : track.type == roll::TrackType::Group ? "GROUP"
                        : track.type == roll::TrackType::Return ? "RETURN" : "MIDI";
    const juce::String generatedName = juce::String (track.id) + " " + typeName;
    const juce::String storedName (track.name);
    return storedName == generatedName ? juce::String (typeName) : storedName;
}

// ============================================================ Lanes (clips)

class ArrangementView::Lanes : public juce::Component, public juce::DragAndDropTarget,
                               public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    struct WaveformPathCacheEntry
    {
        std::size_t signature = 0;
        std::uint64_t lastUsed = 0;
        WaveformPathData data;
    };

    struct AudioClipRef
    {
        int clipId = 0;
        double start = 0.0, end = 0.0;
    };

    struct AudioClipIndex
    {
        std::vector<AudioClipRef> clips;
        std::vector<double> maxEndTree;
        std::size_t treeBase = 1;

        void buildTree()
        {
            treeBase = 1;
            while (treeBase < clips.size())
                treeBase *= 2;
            maxEndTree.assign (treeBase * 2, -std::numeric_limits<double>::infinity());
            for (std::size_t index = 0; index < clips.size(); ++index)
                maxEndTree[treeBase + index] = clips[index].end;
            for (std::size_t node = treeBase; node-- > 1;)
                maxEndTree[node] = std::max (maxEndTree[node * 2],
                                             maxEndTree[node * 2 + 1]);
        }

        void collectVisible (double startBeat, double endBeat,
                             std::vector<int>& result) const
        {
            if (! clips.empty())
                collectVisibleFromNode (1, 0, treeBase, startBeat, endBeat, result);
        }

    private:
        void collectVisibleFromNode (std::size_t node, std::size_t first, std::size_t last,
                                     double startBeat, double endBeat,
                                     std::vector<int>& result) const
        {
            if (first >= clips.size() || maxEndTree[node] <= startBeat
                || clips[first].start >= endBeat)
                return;
            if (last - first == 1)
            {
                if (clips[first].end > startBeat && clips[first].start < endBeat)
                    result.push_back (clips[first].clipId);
                return;
            }

            const auto middle = first + (last - first) / 2;
            collectVisibleFromNode (node * 2, first, middle,
                                    startBeat, endBeat, result);
            collectVisibleFromNode (node * 2 + 1, middle, last,
                                    startBeat, endBeat, result);
        }
    };

    enum class Mode { None, Move, Slip, Resize, ResizeLeft, TimeStretch, TimeStretchLeft,
                      AutomationEdit, FadeIn, FadeOut, FadeInCurve, FadeOutCurve,
                      RangeSelect, EmptyClickPending, ClipTimeSelectPending, ShiftPending,
                      CtrlPending, CtrlMarqueePending };
    enum class MoveAxisLock { None, Time, Track };
    enum class AutomationAxisLock { None, Horizontal, Vertical };

    struct ClipSelection
    {
        int trackId = -1;
        int clipId = -1;
        bool audio = false;
    };

    struct MultiDragSource
    {
        ClipSelection selection;
        int trackIndex = -1;
        double start = 0.0, length = 0.0;
        std::unique_ptr<roll::Placement> midiClip;
        std::unique_ptr<roll::AudioPlacement> audioClip;
    };

    struct MovePreviewItem
    {
        int trackIndex = -1;
        double start = 0.0, length = 0.0;
        bool replacesSource = false;
        juce::Colour colour;
        juce::String name;
    };

    Lanes (ProjectModel& p, ArrangementView& o) : project (p), owner (o)
    {
        setWantsKeyboardFocus (true);
        rebuildAudioClipIndices();
        startTimerHz (60);
    }

    void drawWaveform (juce::Graphics& graphics, const roll::AudioPlacement& clip,
                       juce::Rectangle<float> area, juce::Colour colour,
                       const std::shared_ptr<const AudioFileData>& data,
                       double sourceDuration, double bpm)
    {
        if (area.isEmpty())
            return;

        if (data == nullptr || data->samples == nullptr)
        {
            graphics.setColour (colour.withAlpha (0.55f));
            graphics.drawHorizontalLine (juce::roundToInt (area.getCentreY()),
                                         area.getX(), area.getRight());
            return;
        }

        const auto visibleArea = area.getIntersection (graphics.getClipBounds().toFloat());
        if (visibleArea.isEmpty())
            return;

        const float amplitudeScale = static_cast<float> (
            std::pow (10.0, clip.gainDb / 20.0));
        const auto signature = audioClipWaveformSignature (
            clip, *data, sourceDuration, bpm, area, colour, true, amplitudeScale);

        const int columns = std::max (1, static_cast<int> (std::ceil (area.getWidth())));
        const int visibleFirst = std::clamp (static_cast<int> (
            std::floor (visibleArea.getX() - area.getX())), 0, columns - 1);
        const int visibleLast = std::clamp (static_cast<int> (
            std::ceil (visibleArea.getRight() - area.getX())), visibleFirst + 1, columns);

        auto found = waveformPathCache.find (&clip);
        bool signatureMatched = false;
        if (found == waveformPathCache.end())
        {
            constexpr std::size_t maximumCachedWaveformClips = 64;
            if (waveformPathCache.size() >= maximumCachedWaveformClips)
            {
                const auto leastRecentlyUsed = std::min_element (
                    waveformPathCache.begin(), waveformPathCache.end(),
                    [] (const auto& left, const auto& right)
                    {
                        return left.second.lastUsed < right.second.lastUsed;
                    });
                if (leastRecentlyUsed != waveformPathCache.end())
                    waveformPathCache.erase (leastRecentlyUsed);
            }
            found = waveformPathCache.try_emplace (&clip).first;
        }
        else
        {
            signatureMatched = (found->second.signature == signature);
        }

        found->second.lastUsed = ++waveformPathCacheClock;

        const bool coveredByCache = signatureMatched
            && visibleFirst >= found->second.data.firstColumn
            && visibleLast <= found->second.data.lastColumn;
        if (! coveredByCache)
        {
            // During zoom (signature changes), compute only the visible columns for speed.
            // During horizontal scroll/Follow (signature matches), pad by 256 columns to amortize panning.
            const int margin = signatureMatched ? 256 : 0;
            const int buildFirst = std::max (0, visibleFirst - margin);
            const int buildLast = std::min (columns, visibleLast + margin);
            found->second.signature = signature;
            if (! buildAudioClipWaveformData (
                    clip, data.get(), sourceDuration, bpm,
                    area.getWidth(), area.getHeight(), true, amplitudeScale,
                    buildFirst, buildLast, found->second.data, waveformScratch))
            {
                waveformPathCache.erase (found);
                graphics.setColour (colour.withAlpha (0.55f));
                graphics.drawHorizontalLine (juce::roundToInt (area.getCentreY()),
                                             area.getX(), area.getRight());
                return;
            }
        }

        drawWaveformPathData (graphics, found->second.data, area, colour,
                              visibleFirst, visibleLast);
    }

    void rebuildAudioClipIndices()
    {
        audioClipIndices.clear();
        for (const auto& track : project.tracks)
        {
            if (track == nullptr || track->type != roll::TrackType::Audio)
                continue;

            AudioClipIndex index;
            index.clips.reserve (track->audioClips.size());
            for (const auto& clip : track->audioClips)
                if (clip != nullptr)
                    index.clips.push_back ({ clip->id, clip->start, clip->end() });
            std::sort (index.clips.begin(), index.clips.end(),
                [] (const auto& left, const auto& right) { return left.start < right.start; });
            index.buildTree();
            audioClipIndices.emplace (track->id, std::move (index));
        }
    }

    void timerCallback() override
    {
        if (dragActive && (mode == Mode::Move || mode == Mode::RangeSelect))
            autoScrollDuringDrag();

        if (mode == Mode::FadeIn || mode == Mode::FadeOut
            || mode == Mode::FadeInCurve || mode == Mode::FadeOutCurve
            || mode == Mode::RangeSelect || mode == Mode::AutomationEdit)
            repaint();
    }

    void autoScrollDuringDrag()
    {
        const auto viewportBounds = owner.viewport.getScreenBounds();
        const auto mouse = juce::Desktop::getMousePosition();
        const int pointerX = mouse.x - viewportBounds.getX();
        const int visibleWidth = owner.viewport.getMaximumVisibleWidth();
        constexpr int edgeSize = 36;
        int delta = 0;
        if (pointerX < edgeSize)
            delta = -std::clamp ((edgeSize - pointerX) / 2, 2, 24);
        else if (pointerX > visibleWidth - edgeSize)
            delta = std::clamp ((pointerX - (visibleWidth - edgeSize)) / 2, 2, 24);
        else
            return;

        int viewX = owner.viewport.getViewPositionX();
        int maxViewX = std::max (0, getWidth() - visibleWidth);
        if (delta > 0 && viewX >= maxViewX)
        {
            const double visibleBeats = visibleWidth / owner.pixelsPerBeat;
            project.growTo (project.totalBeats + std::max (16.0, visibleBeats));
            owner.updateSizes();
            viewX = owner.viewport.getViewPositionX();
            maxViewX = std::max (0, getWidth() - visibleWidth);
        }

        const int nextViewX = std::clamp (viewX + delta, 0, maxViewX);
        if (nextViewX == viewX)
            return;

        owner.viewport.setViewPosition (nextViewX, owner.viewport.getViewPositionY());
        owner.syncPositions();
        const auto currentView = owner.viewport.getViewPosition();
        const juce::Point<float> pointerInLanes (
            static_cast<float> (pointerX + currentView.x),
            static_cast<float> (mouse.y - viewportBounds.getY() + currentView.y));
        const auto modifiers = juce::ModifierKeys::getCurrentModifiers();
        if (mode == Mode::Move)
            updateMovePreview (pointerInLanes, modifiers);
        else
            updateRangeSelection (pointerInLanes, modifiers);
        repaint();
    }

    void updateRangeSelection (juce::Point<float> position, juce::ModifierKeys modifiers)
    {
        const double beat = position.x / owner.pixelsPerBeat;
        rangeEndBeat = std::max (0.0, modifiers.isAltDown() ? beat : owner.snapBeat (beat));
        rangeEndTrack = std::clamp (owner.rowAt (juce::roundToInt (position.y)),
                                    0, static_cast<int> (project.tracks.size()) - 1);
    }

    struct SnapFeedback
    {
        bool active = false;
        double guideBeat = 0.0;
        juce::String label;
    };

    static juce::String formatBarBeat (double beat)
    {
        const double safe = std::max (0.0, beat);
        const int totalSixteenths = static_cast<int> (std::llround (safe * 4.0));
        const int bar = (totalSixteenths / 16) + 1;
        const int beatInBar = ((totalSixteenths / 4) % 4) + 1;
        const int sixteenth = (totalSixteenths % 4) + 1;
        return juce::String (bar) + "." + juce::String (beatInBar) + "." + juce::String (sixteenth);
    }

    double snapClipBeat (double beat) const
    {
        const double grid = owner.gridBeats();
        if (grid <= 0.0)
            return std::max (0.0, beat);
        return std::max (0.0, std::round (beat / grid) * grid);
    }

    SnapFeedback smartSnapBeat (double rawStart,
                                double clipLength,
                                int targetTrackIndex,
                                int ignoreTrackId,
                                int ignoreClipId,
                                bool ignoreIsAudio,
                                bool checkEndEdge,
                                bool altBypass,
                                double* outSnappedStart) const
    {
        SnapFeedback feedback;
        if (altBypass)
        {
            if (outSnappedStart != nullptr)
                *outSnappedStart = std::max (0.0, rawStart);
            return feedback;
        }

        const double ppb = std::max (1.0, owner.pixelsPerBeat);
        const double magneticBeats = 8.0 / ppb;
        double bestBeat = snapClipBeat (rawStart);
        double bestDist = std::numeric_limits<double>::max();
        double bestGuide = bestBeat;
        juce::String bestLabel = owner.gridBeats() > 0.0 ? "Grid" : "";

        auto testCandidate = [&] (double anchorBeat, double candidateStart, const juce::String& label)
        {
            const double dist = std::abs (candidateStart - rawStart);
            if (dist <= magneticBeats && dist < bestDist && candidateStart >= -1.0e-6)
            {
                bestDist = dist;
                bestBeat = std::max (0.0, candidateStart);
                bestGuide = std::max (0.0, anchorBeat);
                bestLabel = label;
            }
        };

        auto testEdges = [&] (double anchorBeat, const juce::String& label)
        {
            testCandidate (anchorBeat, anchorBeat, label);
            if (checkEndEdge && clipLength > 1.0e-6)
                testCandidate (anchorBeat, anchorBeat - clipLength, label + " (End)");
        };

        testEdges (owner.playhead, "Playhead");
        if (project.loopEnd > project.loopStart)
        {
            testEdges (project.loopStart, "Loop Start");
            testEdges (project.loopEnd, "Loop End");
        }

        if (targetTrackIndex >= 0 && targetTrackIndex < static_cast<int> (project.tracks.size()))
        {
            if (const auto* track = project.tracks[static_cast<std::size_t> (targetTrackIndex)].get())
            {
                for (const auto& c : track->clips)
                {
                    if (c == nullptr)
                        continue;
                    if (! ignoreIsAudio && track->id == ignoreTrackId && c->id == ignoreClipId)
                        continue;
                    testEdges (c->start, "Clip");
                    testEdges (c->end(), "Clip End");
                }
                for (const auto& ac : track->audioClips)
                {
                    if (ac == nullptr)
                        continue;
                    if (ignoreIsAudio && track->id == ignoreTrackId && ac->id == ignoreClipId)
                        continue;
                    testEdges (ac->start, "Clip");
                    testEdges (ac->end(), "Clip End");
                }
            }
        }

        if (owner.gridBeats() <= 0.0)
        {
            const double nearestBar = std::max (0.0, std::round (rawStart / 4.0) * 4.0);
            testEdges (nearestBar, "Bar");
        }

        if (bestDist < std::numeric_limits<double>::max())
        {
            feedback.active = true;
            feedback.guideBeat = bestGuide;
            feedback.label = bestLabel;
        }
        else if (owner.gridBeats() > 0.0)
        {
            feedback.active = true;
            feedback.guideBeat = bestBeat;
            feedback.label = "Grid";
        }

        if (outSnappedStart != nullptr)
            *outSnappedStart = bestBeat;
        return feedback;
    }

    double moveClipBeat (double beat, juce::ModifierKeys modifiers) const
    {
        if (modifiers.isAltDown())
            return std::max (0.0, beat);
        return snapClipBeat (beat);
    }

    void updateMovePreview (juce::Point<float> position, juce::ModifierKeys modifiers)
    {
        const double beat = position.x / owner.pixelsPerBeat;
        const double requestedStart = origStart + (beat - downBeat);
        int ti = std::clamp (owner.rowAt (juce::roundToInt (position.y)),
                             0, static_cast<int> (project.tracks.size()) - 1);
        const int anchorTrack = ! multiDragSources.empty()
            ? multiDragAnchorTrackIndex : project.trackIndex (curTrack);
        if (modifiers.isShiftDown() && anchorTrack >= 0)
        {
            if (moveAxisLock == MoveAxisLock::None)
            {
                const double horizontalDistance = std::abs (requestedStart - origStart)
                                                * owner.pixelsPerBeat;
                const double verticalDistance = std::abs (
                    owner.rowTop (ti) - owner.rowTop (anchorTrack));
                if (std::max (horizontalDistance, verticalDistance) >= 4.0)
                    moveAxisLock = horizontalDistance >= verticalDistance
                        ? MoveAxisLock::Time : MoveAxisLock::Track;
            }

            if (moveAxisLock == MoveAxisLock::Time)
                ti = anchorTrack;
        }
        else
            moveAxisLock = MoveAxisLock::None;

        double newStart = origStart;
        if (modifiers.isShiftDown() && moveAxisLock == MoveAxisLock::Track)
        {
            activeSnapFeedback = {};
        }
        else
        {
            activeSnapFeedback = smartSnapBeat (
                requestedStart,
                origLen,
                ti,
                curTrack,
                curAudioClipId >= 0 ? curAudioClipId : curClip,
                curAudioClipId >= 0,
                multiDragSources.empty(),
                modifiers.isAltDown(),
                &newStart);
        }

        movePreviewIsCopy = modifiers.isCtrlDown();
        const auto* targetTrack = project.tracks[static_cast<std::size_t> (ti)].get();
        movePreviewActive = true;
        movePreviewStart = newStart;
        movePreviewTrackIndex = ti;
        multiMovePreviewItems.clear();
        if (! multiDragSources.empty())
        {
            const int trackOffset = ti - multiDragAnchorTrackIndex;
            const double beatOffset = newStart - origStart;
            movePreviewAllowed = true;
            movePreviewReplacesSource = false;
            for (const auto& source : multiDragSources)
            {
                const int targetIndex = source.trackIndex + trackOffset;
                const double targetStart = source.start + beatOffset;
                if (targetIndex < 0 || targetIndex >= static_cast<int> (project.tracks.size())
                    || targetStart < 0.0)
                {
                    movePreviewAllowed = false;
                    continue;
                }

                const auto* target = project.tracks[static_cast<std::size_t> (targetIndex)].get();
                const auto* sourceTrack = project.track (source.selection.trackId);
                if (target == nullptr || sourceTrack == nullptr || target->type != sourceTrack->type)
                {
                    movePreviewAllowed = false;
                    continue;
                }

                const bool replacesSource = movePreviewIsCopy
                    && std::any_of (multiDragSources.begin(), multiDragSources.end(),
                        [&source, target, targetStart] (const auto& other)
                        {
                            if (other.selection.trackId != target->id)
                                return false;
                            return targetStart < other.start + other.length - 1.0e-9
                                && targetStart + source.length > other.start + 1.0e-9;
                        });
                movePreviewReplacesSource = movePreviewReplacesSource || replacesSource;
                juce::Colour previewColour = owner.colourFor (*sourceTrack);
                juce::String previewName ("Clip");
                if (source.audioClip != nullptr)
                {
                    if (source.audioClip->colour != 0)
                        previewColour = juce::Colour (static_cast<juce::uint32> (source.audioClip->colour));
                    if (! source.audioClip->name.empty())
                        previewName = juce::String::fromUTF8 (source.audioClip->name.c_str());
                }
                else if (source.midiClip != nullptr)
                {
                    if (source.midiClip->colour != 0)
                        previewColour = juce::Colour (static_cast<juce::uint32> (source.midiClip->colour));
                    if (! source.midiClip->name.empty())
                        previewName = juce::String::fromUTF8 (source.midiClip->name.c_str());
                }
                multiMovePreviewItems.push_back ({
                    targetIndex, targetStart, source.length, replacesSource,
                    previewColour, previewName });
            }
            movePreviewAllowed = movePreviewAllowed
                && multiMovePreviewItems.size() == multiDragSources.size();
            setMouseCursor (movePreviewIsCopy ? juce::MouseCursor::CopyingCursor
                                              : juce::MouseCursor::DraggingHandCursor);
            return;
        }

        const auto* sourceTrack = project.track (curTrack);
        movePreviewReplacesSource = movePreviewIsCopy && targetTrack != nullptr
            && curTrack == targetTrack->id
            && newStart < origStart + origLen - 1.0e-9
            && newStart + origLen > origStart + 1.0e-9;
        movePreviewAllowed = targetTrack != nullptr && sourceTrack != nullptr
            && targetTrack->type == sourceTrack->type;
        setMouseCursor (movePreviewIsCopy ? juce::MouseCursor::CopyingCursor
                                          : juce::MouseCursor::DraggingHandCursor);
    }

    void updateSize()
    {
        setSize (std::max ({ 1, static_cast<int> (project.totalBeats * owner.pixelsPerBeat),
                             owner.viewport.getMaximumVisibleWidth() }),
                 std::max (owner.rowTop (static_cast<int> (project.tracks.size()))
                               + owner.masterRowHeight(),
                           owner.viewport.getMaximumVisibleHeight()));
    }

    void focusGained (FocusChangeType) override { owner.repaint(); }
    void focusLost (FocusChangeType) override   { owner.repaint(); }

    void setPlayhead (double beats)
    {
        const int oldX = static_cast<int> (owner.playhead * owner.pixelsPerBeat);
        const int newX = static_cast<int> (beats * owner.pixelsPerBeat);
        owner.playhead = beats;
        if (oldX != newX)
        {
            if (std::abs (newX - oldX) <= 5)
                repaint (std::min (oldX, newX) - 2, 0,
                         std::abs (newX - oldX) + 5, getHeight());
            else
            {
                repaint (oldX - 2, 0, 5, getHeight());
                repaint (newX - 2, 0, 5, getHeight());
            }
        }
    }

    void setInsertMarker (double beat)
    {
        const double clamped = std::max (0.0, beat);
        owner.hasInsertMarker = true;
        owner.insertMarkerBeat = clamped;
        const bool isPlaying = owner.playbackStateProvider && owner.playbackStateProvider();
        if (isPlaying)
        {
            if (owner.onInsertMarkerChanged)
                owner.onInsertMarkerChanged (clamped);
        }
        else
        {
            if (owner.onSeek)
                owner.onSeek (clamped);
            else
                owner.setPlayhead (clamped);
        }
        repaint();
    }

    void finishPendingAutomationEdit()
    {
        if (mode == Mode::AutomationEdit)
        {
            finishAutomationEdit();
            mode = Mode::None;
        }
    }

    void clearSelection()
    {
        selectedClips.clear();
        selectionAnchor = {};
        selectedFrozenTrackId = -1;
        hasRangeSelection = false;
        shiftRangeAnchorBeat = -1.0;
        shiftRangeAnchorTrack = -1;
        repaint();
    }

    bool getTimeSelectionStart (double& startBeat) const
    {
        if (! hasRangeSelection || std::abs (rangeEndBeat - rangeStartBeat) < 1.0e-9)
            return false;

        startBeat = std::min (rangeStartBeat, rangeEndBeat);
        return true;
    }

    bool getTimeSelectionRange (double& startBeat, double& endBeat) const
    {
        if (! hasRangeSelection || std::abs (rangeEndBeat - rangeStartBeat) < 1.0e-9)
            return false;

        startBeat = std::min (rangeStartBeat, rangeEndBeat);
        endBeat = std::max (rangeStartBeat, rangeEndBeat);
        return endBeat > startBeat + 1.0e-9;
    }

    bool hasSelectionToDuplicate() const
    {
        return hasRangeSelection
            || (! selectedClips.empty()
                && (project.selectedClipId >= 0 || project.selectedAudioClipId >= 0));
    }

    void duplicateSelection()
    {
        if (hasSelectionToDuplicate())
            duplicateSelectedClips();
    }

    void paint (juce::Graphics& g) override
    {
        const auto cb = g.getClipBounds();
        const double ppb = owner.pixelsPerBeat;
        g.fillAll (theme::ThemeColors::bg_canvas);

        const size_t totalRows = project.tracks.size();
        for (size_t i = 0; i < totalRows; ++i)
        {
            const int row = static_cast<int> (i);
            const int y = owner.rowTop (row);
            const int height = owner.rowHeight (row);
            if (height <= 0)
                continue;

            const bool isReturn = project.tracks[i]->type == roll::TrackType::Return;
            const bool firstReturn = isReturn && std::none_of (
                project.tracks.begin(), project.tracks.begin() + static_cast<std::ptrdiff_t> (i),
                [] (const auto& track) { return track->type == roll::TrackType::Return; });
            auto rowColour = (i % 2 == 0) ? theme::rowWhite() : theme::rowBlack();
            if (isReturn)
                rowColour = rowColour.interpolatedWith (theme::accent(), 0.035f);
            g.setColour (rowColour);
            g.fillRect (cb.getX(), y, cb.getWidth(), height);
            if (firstReturn)
            {
                g.setColour (theme::accent().withAlpha (0.55f));
                g.fillRect (cb.getX(), y, cb.getWidth(), 2);
            }
            if (project.isTrackSelected (project.tracks[i]->id))
            {
                g.setColour (colourFor (*project.tracks[i]).withAlpha (0.10f));
                g.fillRect (cb.getX(), y, cb.getWidth(), height);
            }
            g.setColour (theme::ThemeColors::border_subtle);
            g.drawHorizontalLine (y + height - 1, static_cast<float> (cb.getX()), static_cast<float> (cb.getRight()));
        }

        // Loop region.
        const float lx0 = static_cast<float> (project.loopStart * ppb), lx1 = static_cast<float> (project.loopEnd * ppb);
        g.setColour (theme::accent().withAlpha (owner.loopEnabled ? 0.07f : 0.03f));
        g.fillRect (lx0, 0.0f, lx1 - lx0, static_cast<float> (getHeight()));

        // bar/beat grid lines
        const int firstBeat = std::max (0, static_cast<int> (std::floor (cb.getX() / ppb)));
        const int lastBeat = static_cast<int> (std::ceil (cb.getRight() / ppb));
        const int barsPerMajorLine = arrangementBarStride (ppb);
        for (int b = firstBeat; b <= lastBeat; ++b)
        {
            const bool bar = (b % 4 == 0);
            if (! bar && ppb < 14.0) continue;
            if (bar && (b / 4) % barsPerMajorLine != 0) continue;
            g.setColour (bar ? theme::gridLine() : theme::gridLine().withAlpha (0.5f));
            g.drawVerticalLine (static_cast<int> (b * ppb), static_cast<float> (cb.getY()), static_cast<float> (cb.getBottom()));
        }
        const double grid = owner.gridBeats();
        if (grid > 0.0 && grid < 1.0 && grid * ppb >= 4.0)
        {
            const int firstGrid = std::max (0, static_cast<int> (std::floor (cb.getX() / (grid * ppb))));
            const int lastGrid = static_cast<int> (std::ceil (cb.getRight() / (grid * ppb)));
            for (int i = firstGrid; i <= lastGrid; ++i)
            {
                const double beat = i * grid;
                if (std::abs (std::remainder (beat, 1.0)) < 1.0e-6)
                    continue;
                g.setColour (theme::gridLine().withAlpha (0.25f));
                g.drawVerticalLine (static_cast<int> (beat * ppb), static_cast<float> (cb.getY()),
                                    static_cast<float> (cb.getBottom()));
            }
        }

        // clips
        for (size_t i = 0; i < project.tracks.size(); ++i)
        {
            const auto& t = *project.tracks[i];
            if (owner.rowHeight (static_cast<int> (i)) <= 0)
                continue;

            const auto base = colourFor (t);
            if (t.frozen)
            {
                if (t.frozenAudioClip == nullptr)
                    continue;
                const auto& clip = *t.frozenAudioClip;
                const auto clipColour = clip.colour != 0
                    ? juce::Colour (static_cast<juce::uint32> (clip.colour)) : base;
                const int rowTop = owner.rowTop (static_cast<int> (i));
                const int rowHeight = owner.rowHeight (static_cast<int> (i));
                const juce::Rectangle<float> r (
                    static_cast<float> (clip.start * ppb),
                    static_cast<float> (rowTop + (t.collapsed ? 3 : 4)),
                    static_cast<float> (clip.lengthBeats * ppb),
                    static_cast<float> (rowHeight - (t.collapsed ? 6 : 9)));
                if (r.toNearestInt().intersects (cb))
                {
                    const bool selected = selectedFrozenTrackId == t.id;
                    const auto clipFill = theme::work().interpolatedWith (
                        clipColour, selected ? 0.3f : 0.2f);
                    g.setColour (clipFill);
                    g.fillRoundedRectangle (r, 4.0f);
                    g.setColour (selected ? theme::ThemeColors::text_primary : clipColour.withAlpha (0.72f));
                    g.drawRoundedRectangle (r, 4.0f, selected ? 1.6f : 0.8f);
                    if (r.getWidth() > 10.0f)
                    {
                        const auto waveformArea = r.reduced (3.0f, 4.0f);
                        const auto audioData = owner.audioDataProvider
                            ? owner.audioDataProvider (clip.filePath) : nullptr;
                        const double sourceDuration = audioData != nullptr
                            && audioData->durationSeconds > 0.0
                            ? audioData->durationSeconds
                            : std::max (clip.sourceLoopEndSeconds,
                                        clip.sourceOffsetSeconds + clip.durationSeconds);
                        g.setColour (theme::workAlternate().interpolatedWith (clipColour, 0.06f));
                        g.fillRect (waveformArea);
                        drawWaveform (g, clip, waveformArea, clipColour.brighter (0.35f),
                            audioData, sourceDuration, owner.bpm);
                        g.setColour (waveformClipHeaderTextColour (clipFill));
                        g.setFont (theme::fontOptions (11.5f, juce::Font::bold));
                        g.drawText (clip.name, r.toNearestInt().reduced (5, 1),
                                    juce::Justification::centredLeft, true);
                    }
                }
            }
            else if (t.type == roll::TrackType::Audio)
            {
                visibleAudioClipIds.clear();
                const auto clipIndex = audioClipIndices.find (t.id);
                if (clipIndex != audioClipIndices.end())
                    clipIndex->second.collectVisible (cb.getX() / ppb,
                                                      cb.getRight() / ppb,
                                                      visibleAudioClipIds);
                for (const int visibleClipId : visibleAudioClipIds)
                {
                    const auto* clipPtr = t.findAudioClip (visibleClipId);
                    if (clipPtr == nullptr)
                        continue;
                    const auto* clip = clipPtr;
                    const auto clipColour = clip->colour != 0
                        ? juce::Colour (static_cast<juce::uint32> (clip->colour)) : base;
                    const int rowTop = owner.rowTop (static_cast<int> (i));
                    const int rowHeight = owner.rowHeight (static_cast<int> (i));
                    juce::Rectangle<float> r (static_cast<float> (clip->start * ppb),
                                              static_cast<float> (rowTop + (t.collapsed ? 3 : 4)),
                                              static_cast<float> (clip->lengthBeats * ppb),
                                              static_cast<float> (rowHeight - (t.collapsed ? 6 : 9)));
                    if (! r.toNearestInt().intersects (cb)) continue;

                    const bool selected = isClipSelected (t.id, clip->id, true);
                    const auto clipFill = theme::ThemeColors::bg_canvas.interpolatedWith (
                        clipColour, selected ? 0.20f : 0.11f);
                    g.setColour (clipFill);
                    g.fillRoundedRectangle (r, 5.0f);
                    if (t.collapsed)
                    {
                        g.setColour (waveformClipHeaderTextColour (clipFill));
                        g.drawText (juce::String::fromUTF8 (clip->name.c_str()), r.toNearestInt().reduced (5),
                                    juce::Justification::centredLeft, true);
                        if (! clip->enabled)
                        {
                            g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.62f));
                            g.fillRoundedRectangle (r, 5.0f);
                        }
                        if (selected)
                        {
                            g.setColour (theme::ThemeColors::text_primary);
                            g.drawRoundedRectangle (r, 5.0f, 1.6f);
                        }
                        continue;
                    }
                    g.saveState();
                    juce::Path clipShape;
                    clipShape.addRoundedRectangle (r, 5.0f);
                    g.reduceClipRegion (clipShape);
                    const auto headerBackground = clipColour.darker (selected ? 0.0f : 0.18f)
                                                      .withAlpha (selected ? 0.92f : 0.78f);
                    g.setColour (headerBackground);
                    g.fillRect (r.withHeight (17.0f));
                    g.setColour (waveformClipHeaderTextColour (headerBackground));
                    g.setFont (theme::fontOptions (11.0f, juce::Font::bold));
                    g.drawText (clip->name, r.toNearestInt().withTrimmedLeft (7).withHeight (17),
                                juce::Justification::centredLeft, true);
                    const auto waveformArea = r.withY (r.getY() + 17.0f).withHeight (r.getHeight() - 17.0f);
                    const auto audioData = owner.audioDataProvider
                        ? owner.audioDataProvider (clip->filePath) : nullptr;
                    const double sourceDuration = audioData != nullptr
                        && audioData->durationSeconds > 0.0
                        ? audioData->durationSeconds
                        : std::max (clip->sourceLoopEndSeconds,
                                    clip->sourceOffsetSeconds + clip->durationSeconds);
                    drawWaveform (g, *clip, waveformArea, clipColour.brighter (0.35f),
                        audioData, sourceDuration, owner.bpm);
                    if (clip->sourceOffsetSeconds > 1.0e-6)
                    {
                        g.setColour (theme::accent());
                        g.fillRect (juce::Rectangle<float> (
                            r.getX() + 1.0f, r.getY() + 17.0f, 3.0f,
                            std::max (4.0f, r.getHeight() - 17.0f)));
                        if (r.getWidth() >= 96.0f)
                        {
                            g.setColour (theme::ThemeColors::text_primary.withAlpha (0.85f));
                            g.setFont (Fonts::mono (9.5f));
                            g.drawText (
                                juce::String ("Source ") + juce::String (clip->sourceOffsetSeconds, 2) + " s",
                                r.toNearestInt().withTrimmedLeft (7).withTrimmedTop (19).withHeight (14),
                                juce::Justification::centredLeft, true);
                        }
                    }
                    const double loopStart = clip->sourceLoopStartSeconds;
                    const double loopEnd = clip->sourceLoopEndSeconds;
                    if (loopEnd > loopStart)
                    {
                        const double sourceStart = clip->reverse
                            ? clip->sourceOffsetSeconds + clip->durationSeconds
                            : clip->sourceOffsetSeconds;
                        const double secondsToLoop = clip->reverse
                            ? sourceStart - loopStart : loopEnd - sourceStart;
                        const double displayBpm = clip->warpEnabled
                            ? clip->sourceBpm : owner.bpm;
                        const double firstLoopBeat = std::max (
                            0.0, secondsToLoop * displayBpm / 60.0);
                        const double loopBeats = (loopEnd - loopStart) * displayBpm / 60.0;
                        if (loopBeats > 0.0)
                            for (double beat = firstLoopBeat; beat < clip->lengthBeats; beat += loopBeats)
                            {
                                const float markerX = r.getX() + static_cast<float> (beat * ppb);
                                g.setColour (theme::text().withAlpha (0.85f));
                                g.fillRect (markerX - 2.5f, waveformArea.getY(), 5.0f, 8.0f);
                                g.setColour (theme::ThemeColors::bg_canvas);
                                g.fillRect (markerX - 1.0f, waveformArea.getY() + 1.0f, 2.0f, 6.0f);
                                juce::Path marker;
                                marker.addTriangle (markerX - 3.0f, waveformArea.getY() + 1.0f,
                                                    markerX + 3.0f, waveformArea.getY() + 1.0f,
                                                    markerX, waveformArea.getY() + 5.0f);
                                g.fillPath (marker);
                            }
                    }

                    const float fadeTop = waveformArea.getY() + 3.0f;
                    const float fadeBottom = waveformArea.getBottom() - 3.0f;
                    const float fadeHandleInset = std::min (4.5f, r.getWidth() * 0.5f);
                    const float fadeInX = std::clamp (r.getX() + static_cast<float> (clip->fadeInBeats * ppb),
                                                      r.getX() + fadeHandleInset, r.getRight() - fadeHandleInset);
                    const float fadeOutX = std::clamp (r.getRight() - static_cast<float> (clip->fadeOutBeats * ppb),
                                                       r.getX() + fadeHandleInset, r.getRight() - fadeHandleInset);
                    const bool editingFadeIn = mode == Mode::FadeIn
                                            && curTrack == t.id && curAudioClipId == clip->id;
                    const bool editingFadeOut = mode == Mode::FadeOut
                                             && curTrack == t.id && curAudioClipId == clip->id;
                    const float pulse = 0.65f + 0.35f * std::sin (
                        static_cast<float> (juce::Time::getMillisecondCounterHiRes() * 0.008));
                    g.setColour (theme::accent().brighter (0.5f).withAlpha (
                        editingFadeIn || editingFadeOut ? pulse : 0.9f));
                    juce::Path fadeInPath;
                    fadeInPath.startNewSubPath (r.getX(), fadeBottom);
                    juce::Path fadeOutPath;
                    fadeOutPath.startNewSubPath (fadeOutX, fadeTop);
                    juce::Path fadeInShade;
                    fadeInShade.startNewSubPath (r.getX(), waveformArea.getY());
                    fadeInShade.lineTo (fadeInX, waveformArea.getY());
                    fadeInShade.lineTo (fadeInX, fadeTop);
                    juce::Path fadeOutShade;
                    fadeOutShade.startNewSubPath (fadeOutX, waveformArea.getY());
                    fadeOutShade.lineTo (r.getRight(), waveformArea.getY());
                    fadeOutShade.lineTo (r.getRight(), fadeBottom);
                    constexpr int curveSteps = 24;
                    for (int step = 1; step <= curveSteps; ++step)
                    {
                        const float amount = static_cast<float> (step) / curveSteps;
                        const float fadeInGain = static_cast<float> (
                            roll::audioFadeCurveValue (amount, clip->fadeInCurve));
                        const float fadeOutGain = static_cast<float> (
                            roll::audioFadeCurveValue (amount, clip->fadeOutCurve));
                        fadeInPath.lineTo (r.getX() + (fadeInX - r.getX()) * amount,
                                           fadeBottom - (fadeBottom - fadeTop) * fadeInGain);
                        fadeOutPath.lineTo (fadeOutX + (r.getRight() - fadeOutX) * amount,
                                            fadeTop + (fadeBottom - fadeTop) * fadeOutGain);
                    }
                    for (int step = curveSteps; step >= 0; --step)
                    {
                        const float amount = static_cast<float> (step) / curveSteps;
                        const float fadeInGain = static_cast<float> (
                            roll::audioFadeCurveValue (amount, clip->fadeInCurve));
                        const float fadeOutGain = static_cast<float> (
                            roll::audioFadeCurveValue (amount, clip->fadeOutCurve));
                        fadeInShade.lineTo (r.getX() + (fadeInX - r.getX()) * amount,
                                            fadeBottom - (fadeBottom - fadeTop) * fadeInGain);
                        fadeOutShade.lineTo (fadeOutX + (r.getRight() - fadeOutX) * amount,
                                             fadeTop + (fadeBottom - fadeTop) * fadeOutGain);
                    }
                    fadeInShade.closeSubPath();
                    fadeOutShade.closeSubPath();
                    g.setColour (juce::Colours::black.withAlpha (0.28f));
                    if (clip->fadeInBeats > 0.02)
                        g.fillPath (fadeInShade);
                    if (clip->fadeOutBeats > 0.02)
                        g.fillPath (fadeOutShade);
                    g.setColour (theme::accent().brighter (0.5f).withAlpha (
                        editingFadeIn || editingFadeOut ? pulse : 0.9f));
                    const bool editingCurveIn = mode == Mode::FadeInCurve
                                             && curTrack == t.id && curAudioClipId == clip->id;
                    const bool editingCurveOut = mode == Mode::FadeOutCurve
                                              && curTrack == t.id && curAudioClipId == clip->id;
                    g.strokePath (fadeInPath, juce::PathStrokeType (
                        editingFadeIn || editingCurveIn ? 2.8f : 2.0f));
                    g.strokePath (fadeOutPath, juce::PathStrokeType (
                        editingFadeOut || editingCurveOut ? 2.8f : 2.0f));
                    const float inHandleSize = editingFadeIn ? 9.0f + pulse : 8.0f;
                    const float outHandleSize = editingFadeOut ? 9.0f + pulse : 8.0f;
                    const auto drawFadeHandle = [&g] (float x, float y, float size)
                    {
                        const auto handle = juce::Rectangle<float> (
                            x - size * 0.5f, y - size * 0.5f, size, size);
                        g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.96f));
                        g.fillRoundedRectangle (handle.expanded (1.5f), 2.5f);
                        g.setColour (theme::accent().brighter (0.55f));
                        g.fillRoundedRectangle (handle, 2.0f);
                        g.setColour (theme::ThemeColors::text_primary.withAlpha (0.9f));
                        g.drawRoundedRectangle (handle, 2.0f, 0.8f);
                    };
                    drawFadeHandle (fadeInX, fadeTop, inHandleSize);
                    drawFadeHandle (fadeOutX, fadeTop, outHandleSize);
                    constexpr float curveHandleProgress = 0.25f;
                    const float fadeInCurveX = r.getX() + (fadeInX - r.getX()) * curveHandleProgress;
                    const float fadeOutCurveX = fadeOutX + (r.getRight() - fadeOutX) * curveHandleProgress;
                    const float fadeInCurveY = fadeBottom - (fadeBottom - fadeTop) * static_cast<float> (
                        roll::audioFadeCurveValue (curveHandleProgress, clip->fadeInCurve));
                    const float fadeOutCurveY = fadeTop + (fadeBottom - fadeTop) * static_cast<float> (
                        roll::audioFadeCurveValue (curveHandleProgress, clip->fadeOutCurve));
                    g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.96f));
                    if (clip->fadeInBeats > 0.02)
                        g.fillEllipse (fadeInCurveX - 5.0f, fadeInCurveY - 5.0f, 10.0f, 10.0f);
                    if (clip->fadeOutBeats > 0.02)
                        g.fillEllipse (fadeOutCurveX - 5.0f, fadeOutCurveY - 5.0f, 10.0f, 10.0f);
                    g.setColour (theme::accent().brighter (0.4f));
                    if (clip->fadeInBeats > 0.02)
                        g.fillEllipse (fadeInCurveX - 3.5f, fadeInCurveY - 3.5f, 7.0f, 7.0f);
                    if (clip->fadeOutBeats > 0.02)
                        g.fillEllipse (fadeOutCurveX - 3.5f, fadeOutCurveY - 3.5f, 7.0f, 7.0f);
                    if (! clip->enabled)
                    {
                        g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.62f));
                        g.fillRect (r);
                        g.setColour (theme::ThemeColors::text_primary.withAlpha (0.9f));
                        g.setFont (theme::fontOptions (11.5f, juce::Font::bold));
                        g.drawText (theme::ui ("Disabled"), r.toNearestInt().reduced (3),
                                    juce::Justification::centred, true);
                    }
                    if (isClipBeingMoved (t.id, clip->id, true))
                    {
                        g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.52f));
                        g.fillRoundedRectangle (r, 5.0f);
                    }
                    g.restoreState();
                    if (isClipBeingMoved (t.id, clip->id, true))
                    {
                        g.setColour (clipColour.withAlpha (0.45f));
                        g.drawRoundedRectangle (r, 5.0f, 1.2f);
                    }
                    else if (selected)
                    {
                        g.setColour (theme::ThemeColors::text_primary);
                        g.drawRoundedRectangle (r, 5.0f, 1.6f);
                    }
                    else
                    {
                        g.setColour (clipColour.withAlpha (0.78f));
                        g.drawRoundedRectangle (r, 5.0f, 1.1f);
                    }
                }
                continue;
            }

            for (const auto& p : t.clips)
            {
                const auto clipColour = p->colour != 0
                    ? juce::Colour (static_cast<juce::uint32> (p->colour)) : base;
                const int rowTop = owner.rowTop (static_cast<int> (i));
                const int rowHeight = owner.rowHeight (static_cast<int> (i));
                juce::Rectangle<float> r (static_cast<float> (p->start * ppb),
                                          static_cast<float> (rowTop + (t.collapsed ? 3 : 4)),
                                          static_cast<float> (p->clip.length() * ppb),
                                          static_cast<float> (rowHeight - (t.collapsed ? 6 : 9)));
                if (! r.toNearestInt().intersects (cb)) continue;

                const bool sel = isClipSelected (t.id, p->id, false);
                const auto clipFill = theme::work().interpolatedWith (
                    clipColour, sel ? 0.24f : 0.14f);
                g.setColour (clipFill);
                g.fillRoundedRectangle (r, 5.0f);
                if (t.collapsed)
                {
                    g.setColour (waveformClipHeaderTextColour (clipFill));
                    const auto name = p->name.empty() ? juce::String ("Clip")
                                                       : juce::String::fromUTF8 (p->name.c_str());
                    g.drawText (name, r.toNearestInt().reduced (5), juce::Justification::centredLeft, true);
                    if (! p->enabled)
                    {
                        g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.62f));
                        g.fillRoundedRectangle (r, 5.0f);
                    }
                    if (sel)
                    {
                        g.setColour (theme::ThemeColors::text_primary);
                        g.drawRoundedRectangle (r, 5.0f, 1.6f);
                    }
                    continue;
                }

                g.saveState();
                juce::Path clipShape;
                clipShape.addRoundedRectangle (r, 5.0f);
                g.reduceClipRegion (clipShape);
                g.setColour (clipColour.withAlpha (0.14f));
                g.fillRect (r.withHeight (17.0f));
                g.setColour (theme::ThemeColors::text_primary.withAlpha (0.94f));
                g.setFont (theme::fontOptions (11.0f, juce::Font::bold));
                g.drawText (p->name.empty() ? juce::String ("Clip") : juce::String (p->name),
                            r.toNearestInt().withTrimmedLeft (7).withHeight (17),
                            juce::Justification::centredLeft, true);

                const auto& notes = p->clip.notes();
                if (! notes.empty())
                {
                    int lo = 127, hi = 0;
                    for (const auto& n : notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
                    const int pitchSpan = std::max (hi - lo, 11);
                    const auto area = r.reduced (2.0f).withTrimmedTop (15.0f);
                    const float previewHeight = area.getHeight() * 0.44f;
                    const float previewTop = area.getCentreY() - previewHeight * 0.5f;
                    const float noteHeight = std::clamp (
                        previewHeight / static_cast<float> (pitchSpan + 1) * 0.85f,
                        2.0f, 3.0f);
                    g.setColour (clipColour.brighter (0.32f).withAlpha (0.88f));
                    for (const auto& n : notes)
                    {
                        const float pitchPosition = hi == lo ? 0.5f
                            : static_cast<float> (n.pitch - lo) / static_cast<float> (pitchSpan);
                        const float y = previewTop + (1.0f - pitchPosition) * previewHeight
                                      - noteHeight * 0.5f;
                        g.fillRoundedRectangle (
                            r.getX() + static_cast<float> (n.startBeats * ppb), y,
                            std::max (2.0f, static_cast<float> (n.lengthBeats * ppb)),
                            noteHeight, 1.2f);
                    }
                }
                if (! p->enabled)
                {
                    g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.62f));
                    g.fillRect (r);
                    g.setColour (theme::ThemeColors::text_primary.withAlpha (0.9f));
                    g.setFont (theme::fontOptions (11.5f, juce::Font::bold));
                    g.drawText (theme::ui ("Disabled"), r.toNearestInt().reduced (3),
                                juce::Justification::centred, true);
                }
                if (isClipBeingMoved (t.id, p->id, false))
                {
                    g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.52f));
                    g.fillRoundedRectangle (r, 5.0f);
                }
                g.restoreState();

                if (isClipBeingMoved (t.id, p->id, false))
                {
                    g.setColour (clipColour.withAlpha (0.45f));
                    g.drawRoundedRectangle (r, 5.0f, 1.2f);
                }
                else if (sel)
                {
                    g.setColour (theme::ThemeColors::text_primary);
                    g.drawRoundedRectangle (r, 5.0f, 1.6f);
                }
                else
                {
                    g.setColour (clipColour.withAlpha (0.78f));
                    g.drawRoundedRectangle (r, 5.0f, 1.1f);
                }
            }
        }

        if (owner.liveMidiRecordingProvider)
        {
            const auto preview = owner.liveMidiRecordingProvider();
            if (preview.active)
            {
                const int trackIndex = project.trackIndex (preview.trackId);
                const int rowH = trackIndex >= 0 ? owner.rowHeight (trackIndex) : 0;
                if (rowH > 0)
                {
                    const double startBeat = std::min (preview.startBeat, preview.currentBeat);
                    const double endBeat = std::max ({ preview.endBeat, preview.currentBeat, startBeat + 0.25 });
                    const float x = static_cast<float> (startBeat * ppb);
                    const float w = std::max (8.0f, static_cast<float> ((endBeat - startBeat) * ppb));
                    const float y = static_cast<float> (owner.rowTop (trackIndex) + 3);
                    const float h = static_cast<float> (std::max (1, rowH - 6));
                    const auto rect = juce::Rectangle<float> (x, y, w, h);
                    const auto recColour = juce::Colour (0xffe63946);

                    g.setColour (recColour.withAlpha (0.24f));
                    g.fillRoundedRectangle (rect, 5.0f);
                    g.setColour (recColour);
                    g.drawRoundedRectangle (rect, 5.0f, 1.8f);

                    g.saveState();
                    g.reduceClipRegion (rect.toNearestInt());

                    const auto headerRect = juce::Rectangle<float> (x, y, w, std::min (18.0f, h));
                    g.setColour (recColour.withAlpha (0.85f));
                    g.fillRect (headerRect);
                    g.setColour (theme::ThemeColors::text_primary);
                    g.setFont (theme::fontOptions (10.5f, juce::Font::bold));
                    if (w >= 46.0f)
                        g.drawText ("REC MIDI", headerRect.toNearestInt().reduced (6, 0),
                                    juce::Justification::centredLeft, true);

                    if (! preview.notes.empty() && h > 22.0f)
                    {
                        int minPitch = 127;
                        int maxPitch = 0;
                        for (const auto& note : preview.notes)
                        {
                            minPitch = std::min (minPitch, note.pitch);
                            maxPitch = std::max (maxPitch, note.pitch);
                        }
                        const int span = std::max (8, maxPitch - minPitch + 2);
                        const float noteAreaTop = y + 20.0f;
                        const float noteAreaHeight = std::max (4.0f, h - 24.0f);
                        const float noteHeight = std::clamp (noteAreaHeight / static_cast<float> (span), 2.5f, 6.0f);

                        g.setColour (theme::ThemeColors::text_primary.withAlpha (0.9f));
                        for (const auto& note : preview.notes)
                        {
                            const float noteX = static_cast<float> ((startBeat + note.startBeats) * ppb);
                            const float noteW = std::max (3.0f, static_cast<float> (note.lengthBeats * ppb));
                            const float norm = static_cast<float> (note.pitch - minPitch + 1) / static_cast<float> (span);
                            const float noteY = noteAreaTop + noteAreaHeight - norm * noteAreaHeight;
                            g.fillRoundedRectangle (noteX, noteY, noteW, noteHeight, 1.0f);
                        }
                    }

                    g.restoreState();
                }
            }
        }

        if (owner.automationMode)
        {
            for (size_t i = 0; i < project.tracks.size(); ++i)
            {
                const auto& track = *project.tracks[i];
                if (owner.rowHeight (static_cast<int> (i)) <= 0)
                    continue;
                if (! track.automation.empty()
                    || (automationEditTrackId == track.id && ! automationEditEnvelope.points.empty()))
                {
                    const float top = static_cast<float> (owner.rowTop (static_cast<int> (i)) + 4);
                    const float height = static_cast<float> (std::max (10, owner.rowHeight (static_cast<int> (i)) - 8));
                    g.setColour (theme::panel().withAlpha (0.72f));
                    g.fillRect (0.0f, top, static_cast<float> (getWidth()), height);
                }
                for (const auto& envelope : track.automation)
                {
                    const bool selected = envelope.target == owner.automationTarget;
                    if (automationEditTrackId == track.id
                        && automationEditEnvelope.target == envelope.target)
                        drawAutomationEnvelope (g, static_cast<int> (i), track,
                                               automationEditEnvelope, selected);
                    else
                        drawAutomationEnvelope (g, static_cast<int> (i), track, envelope, selected);
                }
                if (automationEditTrackId == track.id
                    && findEnvelope (track, owner.automationTarget) == nullptr
                    && ! automationEditEnvelope.points.empty())
                    drawAutomationEnvelope (g, static_cast<int> (i), track,
                                           automationEditEnvelope, true);
            }
            if (project.masterTrack != nullptr)
            {
                const int row = static_cast<int> (project.tracks.size());
                const auto& track = *project.masterTrack;
                if (owner.rowHeight (row) > 0
                    && (! track.automation.empty()
                        || (automationEditTrackId == track.id && ! automationEditEnvelope.points.empty())))
                {
                    const float top = static_cast<float> (owner.rowTop (row) + 4);
                    const float height = static_cast<float> (std::max (10, owner.rowHeight (row) - 8));
                    g.setColour (theme::panel().withAlpha (0.72f));
                    g.fillRect (0.0f, top, static_cast<float> (getWidth()), height);
                }
                if (owner.rowHeight (row) > 0)
                    for (const auto& envelope : track.automation)
                    {
                        const bool selected = envelope.target == owner.automationTarget;
                        if (automationEditTrackId == track.id
                            && automationEditEnvelope.target == envelope.target)
                            drawAutomationEnvelope (g, row, track, automationEditEnvelope, selected);
                        else
                            drawAutomationEnvelope (g, row, track, envelope, selected);
                    }
                if (owner.rowHeight (row) > 0 && automationEditTrackId == track.id
                    && findEnvelope (track, owner.automationTarget) == nullptr
                    && ! automationEditEnvelope.points.empty())
                    drawAutomationEnvelope (g, row, track, automationEditEnvelope, true);
            }

            if (owner.automationTarget.type == roll::AutomationParameterType::PluginParameter
                || owner.automationTarget.type == roll::AutomationParameterType::DeviceOn)
            {
                const int targetTrackId = owner.automationTargetTrackId >= 0
                    ? owner.automationTargetTrackId : project.selectedTrackId;
                const roll::Track* track = targetTrackId == 0 ? project.masterTrack.get()
                                                               : project.track (targetTrackId);
                int row = targetTrackId == 0 ? static_cast<int> (project.tracks.size()) : -1;
                if (row < 0)
                    for (std::size_t i = 0; i < project.tracks.size(); ++i)
                        if (project.tracks[i]->id == targetTrackId)
                        {
                            row = static_cast<int> (i);
                            break;
                        }

                if (track != nullptr && row >= 0 && owner.rowHeight (row) > 0
                    && automationEditTrackId != targetTrackId
                    && findEnvelope (*track, owner.automationTarget) == nullptr)
                {
                    const auto [minimum, maximum] =
                        roll::automationValueRange (owner.automationTarget.type);
                    const float top = static_cast<float> (owner.rowTop (row) + 7);
                    const float height = static_cast<float> (
                        std::max (10, owner.rowHeight (row) - 14));
                    const double value = std::clamp (owner.automationTarget.currentValue,
                                                     minimum, maximum);
                    const float y = top + height * static_cast<float> (
                        1.0 - (value - minimum) / (maximum - minimum));
                    g.setColour (theme::panel().withAlpha (0.32f));
                    g.fillRect (0.0f, top, static_cast<float> (getWidth()), height);
                    g.setColour (theme::accent().withAlpha (0.7f));
                    g.drawHorizontalLine (juce::roundToInt (y), 0.0f,
                                          static_cast<float> (getWidth()));
                    g.fillEllipse (static_cast<float> (owner.playhead * owner.pixelsPerBeat) - 3.0f,
                                   y - 3.0f, 6.0f, 6.0f);
                }
            }
        }

        if (hasRangeSelection)
        {
            const double origStartBeat = std::min (rangeStartBeat, rangeEndBeat);
            const double origEndBeat = std::max (rangeStartBeat, rangeEndBeat);
            const int origFirstTrack = std::min (rangeStartTrack, rangeEndTrack);
            const int origLastTrack = std::max (rangeStartTrack, rangeEndTrack);
            double startBeat = origStartBeat;
            double endBeat = origEndBeat;
            int firstTrack = origFirstTrack;
            int lastTrack = origLastTrack;

            const bool movingRangePreview = mode == Mode::Move && movePreviewActive
                                         && ! project.tracks.empty();
            if (movingRangePreview)
            {
                if (movePreviewIsCopy)
                {
                    const float origX = static_cast<float> (origStartBeat * ppb);
                    const float origW = std::max (1.0f, static_cast<float> ((origEndBeat - origStartBeat) * ppb));
                    const float origY = static_cast<float> (owner.rowTop (origFirstTrack));
                    const float origH = static_cast<float> (owner.rowTop (origLastTrack + 1) - owner.rowTop (origFirstTrack));
                    g.setColour (theme::accent().withAlpha (0.28f));
                    g.drawRect (origX, origY, origW, origH, 1.0f);
                }
                const int anchorTrack = ! multiDragSources.empty()
                    ? multiDragAnchorTrackIndex : project.trackIndex (curTrack);
                const double beatOffset = movePreviewStart - origStart;
                const int trackOffset = anchorTrack >= 0 ? (movePreviewTrackIndex - anchorTrack) : 0;
                const double span = origEndBeat - origStartBeat;
                startBeat = std::max (0.0, origStartBeat + beatOffset);
                endBeat = startBeat + span;
                const int maxRow = static_cast<int> (project.tracks.size()) - 1;
                firstTrack = std::clamp (origFirstTrack + trackOffset, 0, maxRow);
                lastTrack = std::clamp (origLastTrack + trackOffset, firstTrack, maxRow);
            }

            const float x = static_cast<float> (startBeat * ppb);
            const float width = std::max (1.0f, static_cast<float> ((endBeat - startBeat) * ppb));
            const float y = static_cast<float> (owner.rowTop (firstTrack));
            const float height = static_cast<float> (owner.rowTop (lastTrack + 1) - owner.rowTop (firstTrack));
            const bool selecting = mode == Mode::RangeSelect || movingRangePreview;
            const float pulse = selecting
                ? 0.45f + 0.2f * std::sin (static_cast<float> (juce::Time::getMillisecondCounterHiRes() * 0.006))
                : 0.45f;
            const auto selectionBounds = juce::Rectangle<float> (x, y, width, height);
            g.setColour (theme::accent().withAlpha (selecting ? 0.14f : 0.09f));
            g.fillRect (selectionBounds);
            g.setColour (theme::accent().withAlpha (pulse));
            g.drawRect (selectionBounds, selecting ? 2.0f : 1.0f);
            g.drawVerticalLine (static_cast<int> (x), y, y + height);
            g.drawVerticalLine (static_cast<int> (x + width), y, y + height);
            if (! movingRangePreview && height >= 30.0f && width >= 120.0f)
            {
                const auto label = juce::Rectangle<int> (static_cast<int> (x) + 6,
                    static_cast<int> (y) + 5, 146, 18);
                g.setColour (theme::panel().withAlpha (0.9f));
                g.fillRoundedRectangle (label.toFloat(), 3.0f);
                g.setColour (theme::text());
                g.setFont (theme::fontOptions (11.5f));
                g.drawText (theme::ui ("Time Selection"),
                            label.reduced (4, 0), juce::Justification::centredLeft, true);
            }
            if (! selecting && height >= 48.0f && width >= 245.0f)
            {
                const auto hint = juce::Rectangle<int> (static_cast<int> (x) + 6,
                    static_cast<int> (y) + 25, 245, 18);
                g.setColour (theme::panel().withAlpha (0.9f));
                g.fillRoundedRectangle (hint.toFloat(), 3.0f);
                g.setColour (theme::text());
                g.setFont (theme::fontOptions (11.5f));
                g.drawText ("Ctrl+D duplicate | Delete remove | Ctrl+J consolidate",
                            hint.reduced (4, 0), juce::Justification::centredLeft, true);
            }
        }

        g.setColour (theme::playhead());
        g.drawVerticalLine (static_cast<int> (owner.playhead * ppb), 0.0f, static_cast<float> (getHeight()));

        if (owner.hasInsertMarker)
        {
            const float markerX = static_cast<float> (owner.insertMarkerBeat * ppb);
            g.setColour (theme::ThemeColors::text_primary.withAlpha (0.85f));
            g.drawVerticalLine (juce::roundToInt (markerX), 0.0f, static_cast<float> (getHeight()));
            juce::Path cap;
            cap.addTriangle (markerX - 4.0f, 0.0f, markerX + 4.0f, 0.0f, markerX, 6.0f);
            g.fillPath (cap);
        }

        drawMovePreview (g, ppb);

        if (activeSnapFeedback.active
            && activeSnapFeedback.label.isNotEmpty()
            && activeSnapFeedback.label != "Grid"
            && (mode == Mode::Move || mode == Mode::Resize || mode == Mode::ResizeLeft))
        {
            const float guideX = static_cast<float> (activeSnapFeedback.guideBeat * ppb);
            const auto guideColour = juce::Colour (0xff4cc9f0);
            g.setColour (guideColour.withAlpha (0.85f));
            g.drawLine (guideX, 0.0f, guideX, static_cast<float> (getHeight()), 1.5f);
            const int targetRow = movePreviewActive
                ? movePreviewTrackIndex
                : project.trackIndex (curTrack);
            if (targetRow >= 0 && targetRow < static_cast<int> (project.tracks.size()))
            {
                const int badgeY = owner.rowTop (targetRow) + 4;
                const auto badge = juce::Rectangle<int> (
                    juce::roundToInt (guideX) + 4, badgeY, 82, 16);
                g.setColour (theme::panel().withAlpha (0.94f));
                g.fillRoundedRectangle (badge.toFloat(), 3.0f);
                g.setColour (guideColour);
                g.drawRoundedRectangle (badge.toFloat(), 3.0f, 1.0f);
                g.setFont (theme::fontOptions (10.0f, juce::Font::bold));
                g.drawText (activeSnapFeedback.label, badge.reduced (4, 0),
                            juce::Justification::centredLeft, true);
            }
        }

        if (dragTrackIndex >= 0)
        {
            const auto colour = dragDropAllowed ? theme::accent() : theme::textDim();
            const int y = owner.rowTop (dragTrackIndex);
            const int height = owner.rowHeight (dragTrackIndex);
            g.setColour (colour.withAlpha (0.18f));
            g.fillRect (0, y, getWidth(), height);
            g.setColour (colour);
            g.drawRect (0, y, getWidth(), height, 2);

            if (dragDropAllowed)
            {
                const int markerX = static_cast<int> (dragBeat * ppb);
                g.drawVerticalLine (markerX, static_cast<float> (y), static_cast<float> (y + height));
                if (! dragDropIsDevice && dragTrackIndex < static_cast<int> (project.tracks.size()))
                {
                    const auto* targetTrack = project.tracks[static_cast<std::size_t> (dragTrackIndex)].get();
                    const auto ghostColour = targetTrack != nullptr ? owner.colourFor (*targetTrack) : colour;
                    const juce::Rectangle<float> ghost (
                        static_cast<float> (dragBeat * ppb),
                        static_cast<float> (y + 4),
                        static_cast<float> (4.0 * ppb),
                        static_cast<float> (std::max (1, height - 9)));
                    drawGhostClipPreview (g, ghost, ghostColour,
                                          dragDropIsAudio ? "Audio" : "MIDI", "DROP", true);
                }
            }

            const bool masterTarget = dragTrackIndex == static_cast<int> (project.tracks.size());
            const juce::String message = dragDropAllowed
                ? (dragDropIsDevice ? dragDropIsCopy ? "Copy plugin to this channel"
                                                      : "Move plugin to this channel"
                   : masterTarget ? "Drop an effect to add it to Master"
                   : dragDropIsAudio ? "Drop audio to add it"
                   : "Drop content to add it")
                : (masterTarget ? "The Master track only accepts effects"
                                : dragDropIsAudio ? "Audio unavailable on this track" : "Plugin unavailable on this track");
            const auto hint = juce::Rectangle<int> (8, y + 6, 220, 22);
            g.setColour (theme::panel().withAlpha (0.95f));
            g.fillRoundedRectangle (hint.toFloat(), 5.0f);
            g.setColour (colour);
            g.drawRoundedRectangle (hint.toFloat(), 5.0f, 1.0f);
            g.setColour (theme::text());
            g.setFont (theme::fontOptions (12.5f, juce::Font::bold));
            g.drawText (message, hint.reduced (7, 0), juce::Justification::centredLeft, true);
        }

        if (owner.trackReorderSourceId >= 0 && owner.trackReorderDropIndex >= 0)
        {
            const int y = owner.rowTop (owner.trackReorderDropIndex);
            g.setColour (theme::accent());
            g.fillRect (0, y - 2, getWidth(), 4);
        }

        drawActionHint (g);
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        // JUCE checks interest before converting localPosition to this target's coordinates.
        const auto description = details.description.toString();
        const bool midiDrop = description.startsWith ("browser-item:")
            && juce::File (description.substring (13)).hasFileExtension (".mid;.midi");
        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        const bool deviceDrop = parseDeviceDragDescription (
            description, sourceTrackId, sourceDeviceId, copy);
        return description.startsWith ("plugin:") || description.startsWith ("audio:")
            || midiDrop || (deviceDrop && owner.canAcceptDeviceDrop);
    }

    void itemDragEnter (const SourceDetails& details) override
    {
        updateDragTarget (details);
        const auto description = details.description.toString();
        const bool audio = description.startsWith ("audio:");
        const auto screenPosition = localPointToGlobal (details.localPosition);
        const bool drumPreview = audio && owner.onAudioDropHover
            && owner.onAudioDropHover (juce::File (description.substring (6)), screenPosition, true);
        const bool midi = description.startsWith ("browser-item:")
            && juce::File (description.substring (13)).hasFileExtension (".mid;.midi");
        const bool plugin = description.startsWith ("plugin:");
        const bool pluginPreview = plugin && owner.onPluginDropHover
            && owner.onPluginDropHover (description.substring (7), screenPosition, true);
        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        const bool device = parseDeviceDragDescription (
            description, sourceTrackId, sourceDeviceId, copy);
        if (drumPreview || pluginPreview)
            notifyAction (juce::String(), icons::Icon::Pointer, false, 0);
        else
            notifyAction (device ? copy ? "Copying a plugin to another channel"
                                       : "Moving a plugin to another channel"
                                : audio ? "Dragging audio into the Arrangement"
                                : midi ? "Dragging MIDI into the Arrangement"
                                       : "Dragging a plugin into the Arrangement",
                         audio ? icons::Icon::Waveform : midi ? icons::Icon::PianoRoll : icons::Icon::Mixer,
                         true, 0);
    }

    void itemDragMove (const SourceDetails& details) override
    {
        updateDragTarget (details);
        const auto description = details.description.toString();
        const auto screenPosition = localPointToGlobal (details.localPosition);
        bool drumPreview = false;
        if (description.startsWith ("audio:") && owner.onAudioDropHover)
            drumPreview = owner.onAudioDropHover (
                juce::File (description.substring (6)), screenPosition, true);
        else if (description.startsWith ("plugin:") && owner.onPluginDropHover)
            drumPreview = owner.onPluginDropHover (description.substring (7), screenPosition, true);
        if (drumPreview)
        {
            notifyAction (juce::String(), icons::Icon::Pointer, false, 0);
            return;
        }

        const bool audio = description.startsWith ("audio:");
        const bool midi = description.startsWith ("browser-item:")
            && juce::File (description.substring (13)).hasFileExtension (".mid;.midi");
        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        const bool device = parseDeviceDragDescription (
            description, sourceTrackId, sourceDeviceId, copy);
        notifyAction (device ? copy ? "Copying a plugin to another channel"
                                   : "Moving a plugin to another channel"
                            : audio ? "Dragging audio into the Arrangement"
                            : midi ? "Dragging MIDI into the Arrangement"
                                   : "Dragging a plugin into the Arrangement",
                     audio ? icons::Icon::Waveform : midi ? icons::Icon::PianoRoll : icons::Icon::Mixer,
                     true, 0);
    }
    void itemDragExit (const SourceDetails& details) override
    {
        const auto description = details.description.toString();
        if (description.startsWith ("audio:") && owner.onAudioDropHover)
            owner.onAudioDropHover ({}, {}, false);
        if (description.startsWith ("plugin:") && owner.onPluginDropHover)
            owner.onPluginDropHover ({}, {}, false);
        dragTrackIndex = -1;
        dragDropAllowed = false;
        dragDropIsAudio = false;
        dragDropIsDevice = dragDropIsCopy = false;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        notifyAction (juce::String(), icons::Icon::Pointer, false, 0);
        repaint();
    }

    void itemDropped (const SourceDetails& details) override
    {
        const auto description = details.description.toString();
        const auto trackIndex = trackIndexAt (details.localPosition.y);
        dragTrackIndex = -1;
        dragDropAllowed = false;
        const bool audioDrop = description.startsWith ("audio:");
        const bool midiDrop = description.startsWith ("browser-item:")
            && juce::File (description.substring (13)).hasFileExtension (".mid;.midi");
        if (description.startsWith ("audio:") && owner.onAudioDropHover)
            owner.onAudioDropHover ({}, {}, false);
        if (description.startsWith ("plugin:") && owner.onPluginDropHover)
            owner.onPluginDropHover ({}, {}, false);
        dragDropIsAudio = false;
        dragDropIsDevice = dragDropIsCopy = false;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
        const auto trackId = trackIdAt (trackIndex);
        const auto beat = snapClipBeat (details.localPosition.x / owner.pixelsPerBeat);
        if (audioDrop)
        {
            const juce::File file (description.substring (6));
            if (owner.onAudioDropIntercept
                && owner.onAudioDropIntercept (file, localPointToGlobal (details.localPosition)))
                return;
            notifyAction ("Audio dropped in the Arrangement", icons::Icon::Waveform, false, 650);
            if (owner.canAcceptAudioDrop && owner.canAcceptAudioDrop (file, trackId) && owner.onAudioDropped)
                owner.onAudioDropped (file, trackId, beat);
            return;
        }

        if (midiDrop)
        {
            juce::File file (description.substring (13));
            notifyAction ("MIDI dropped in the Arrangement", icons::Icon::PianoRoll, false, 650);
            if (owner.onMidiDropped)
                owner.onMidiDropped (file, trackId, beat);
            return;
        }

        if (description.startsWith ("plugin:"))
        {
            const auto identifier = description.substring (7);
            if (owner.onPluginDropIntercept
                && owner.onPluginDropIntercept (identifier, localPointToGlobal (details.localPosition)))
                return;
            if (owner.canAcceptPluginDrop && owner.canAcceptPluginDrop (identifier, trackId)
                && owner.onPluginDropped)
            {
                notifyAction ("Plugin dropped in the Arrangement", icons::Icon::Mixer, false, 650);
                owner.onPluginDropped (identifier, trackId, beat);
                return;
            }
        }

        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        if (parseDeviceDragDescription (description, sourceTrackId, sourceDeviceId, copy)
            && owner.canAcceptDeviceDrop
            && owner.canAcceptDeviceDrop (sourceTrackId, sourceDeviceId, trackId, copy)
            && owner.onDeviceDropped)
        {
            notifyAction (copy ? "Plugin copied to the Arrangement channel"
                               : "Plugin moved to the Arrangement channel",
                          icons::Icon::Mixer, false, 650);
            owner.onDeviceDropped (sourceTrackId, sourceDeviceId, trackId, copy);
        }
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        const juce::File file (files.size() == 1 ? files[0] : juce::String());
        return files.size() == 1
            && (isAudioFile (file) || file.hasFileExtension (".mid;.midi"));
    }

    void fileDragEnter (const juce::StringArray& files, int x, int y) override
    {
        updateFileDragTarget (files, x, y);
        const juce::File file (files.size() == 1 ? files[0] : juce::String());
        const bool drumPreview = ! file.hasFileExtension (".mid;.midi")
            && owner.onAudioDropHover
            && owner.onAudioDropHover (
                file, localPointToGlobal (juce::Point<int> (x, y)), true);
        if (drumPreview)
        {
            notifyAction (juce::String(), icons::Icon::Pointer, false, 0);
            return;
        }
        notifyAction (file.hasFileExtension (".mid;.midi")
            ? "Dragging MIDI into the Arrangement"
            : "Dragging audio into the Arrangement",
            file.hasFileExtension (".mid;.midi") ? icons::Icon::PianoRoll : icons::Icon::Waveform,
            true, 0);
    }
    void fileDragMove  (const juce::StringArray& files, int x, int y) override
    {
        updateFileDragTarget (files, x, y);
        const juce::File file (files.size() == 1 ? files[0] : juce::String());
        const bool drumPreview = ! file.hasFileExtension (".mid;.midi")
            && owner.onAudioDropHover
            && owner.onAudioDropHover (
                file, localPointToGlobal (juce::Point<int> (x, y)), true);
        const bool midi = file.hasFileExtension (".mid;.midi");
        notifyAction (drumPreview ? juce::String()
                                  : midi ? "Dragging MIDI into the Arrangement"
                                         : "Dragging audio into the Arrangement",
                     drumPreview ? icons::Icon::Pointer
                                 : midi ? icons::Icon::PianoRoll : icons::Icon::Waveform,
                     ! drumPreview, 0);
    }

    void fileDragExit (const juce::StringArray&) override
    {
        if (owner.onAudioDropHover)
            owner.onAudioDropHover ({}, {}, false);
        dragTrackIndex = -1;
        dragDropAllowed = false;
        dragDropIsAudio = false;
        dragDropIsDevice = dragDropIsCopy = false;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        notifyAction (juce::String(), icons::Icon::Pointer, false, 0);
        repaint();
    }

    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        if (owner.onAudioDropHover)
            owner.onAudioDropHover ({}, {}, false);
        const int trackIndex = trackIndexAt (y);
        if (files.size() != 1)
        {
            dragTrackIndex = -1;
            dragDropAllowed = false;
            dragDropIsAudio = false;
            dragDropIsDevice = dragDropIsCopy = false;
            notifyAction ("Drop an audio file", icons::Icon::Waveform, false, 650);
            repaint();
            return;
        }
        const juce::File file (files[0]);
        const int trackId = trackIdAt (trackIndex);
        if (file.hasFileExtension (".mid;.midi"))
        {
            notifyAction ("MIDI dropped in the Arrangement", icons::Icon::PianoRoll, false, 650);
            if (owner.onMidiDropped)
                owner.onMidiDropped (file, trackId, snapClipBeat (static_cast<double> (x) / owner.pixelsPerBeat));
        }
        else if (owner.onAudioDropIntercept
                 && owner.onAudioDropIntercept (file, localPointToGlobal (juce::Point<int> (x, y))))
        {
            dragTrackIndex = -1;
            dragDropAllowed = false;
            dragDropIsAudio = false;
            dragDropIsDevice = dragDropIsCopy = false;
            repaint();
            return;
        }
        else if (owner.canAcceptAudioDrop && owner.canAcceptAudioDrop (file, trackId) && owner.onAudioDropped)
        {
            notifyAction ("Audio dropped in the Arrangement", icons::Icon::Waveform, false, 650);
            owner.onAudioDropped (file, trackId, snapClipBeat (static_cast<double> (x) / owner.pixelsPerBeat));
        }
        dragTrackIndex = -1;
        dragDropAllowed = false;
        dragDropIsAudio = false;
        dragDropIsDevice = dragDropIsCopy = false;
        repaint();
    }

    // ---- mouse ----
    struct Hit
    {
        int trackIndex = -1;
        roll::Placement* clip = nullptr;
        roll::AudioPlacement* audioClip = nullptr;
        roll::AudioPlacement* frozenClip = nullptr;
    };

    Hit hit (juce::Point<float> p) const
    {
        Hit h;
        h.trackIndex = owner.rowAt (juce::roundToInt (p.y));
        if (h.trackIndex < 0 || h.trackIndex >= static_cast<int> (project.tracks.size())) { h.trackIndex = -1; return h; }
        const auto* track = project.tracks[static_cast<size_t> (h.trackIndex)].get();
        const double beat = p.x / owner.pixelsPerBeat;
        if (track->frozen)
        {
            if (track->frozenAudioClip != nullptr && beat >= track->frozenAudioClip->start
                && beat < track->frozenAudioClip->end())
                h.frozenClip = track->frozenAudioClip.get();
            return h;
        }
        if (track->type == roll::TrackType::Audio)
        {
            for (auto clip = track->audioClips.rbegin(); clip != track->audioClips.rend(); ++clip)
                if (beat >= (*clip)->start && beat < (*clip)->end())
                {
                    h.audioClip = clip->get();
                    break;
                }
        }
        else
        {
            for (const auto& clip : track->clips)
                if (beat >= clip->start && beat < clip->end()) { h.clip = clip.get(); break; }
        }
        return h;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && isCopyDragPending())
        {
            cancelCopyDrag();
            return;
        }

        grabKeyboardFocus();
        mode = Mode::None;
        dragActive = false;
        activeSnapFeedback = {};
        resizeTrackSnapshot.reset();
        resizeReplacedContent = false;
        timeStretchRejected = false;
        movePreviewActive = movePreviewIsCopy = false;
        moveAxisLock = MoveAxisLock::None;
        clipMarqueeSelection = false;
        movePreviewAllowed = true;
        movePreviewReplacesSource = false;
        multiDragSources.clear();
        multiMovePreviewItems.clear();
        multiDragAnchorTrackIndex = -1;
        selectedFrozenTrackId = -1;
        shiftClickedTimeArea = false;
        draggedAudioExternalHover = false;
        draggedAudioFile = {};

        const int row = owner.rowAt (juce::roundToInt (e.position.y));
        if (owner.automationMode && row >= 0 && row <= static_cast<int> (project.tracks.size()))
        {
            if (e.mods.isPopupMenu())
            {
                showAutomationContextMenu (trackIdAt (row), e.getScreenPosition());
                return;
            }
            if (e.mods.isLeftButtonDown())
            {
                beginAutomationEdit (e, row);
                return;
            }
        }

        if (! (hasRangeSelection && (e.mods.isCtrlDown() || e.mods.isShiftDown()
                                     || e.mods.isPopupMenu())))
            hasRangeSelection = false;

        if (row == static_cast<int> (project.tracks.size()))
        {
            selectedClips.clear();
            selectionAnchor = {};
            project.selectTrack (0);
            notifyAction ("Selected Bus", icons::Icon::Pointer, false, 700);
            return;
        }

        const auto h = hit (e.position);
        if (h.trackIndex < 0) return;
        const int trackId = project.tracks[static_cast<size_t> (h.trackIndex)]->id;

        if (e.mods.isPopupMenu())
        {
            const ClipSelection clicked = h.audioClip != nullptr
                ? ClipSelection { trackId, h.audioClip->id, true }
                : h.clip != nullptr ? ClipSelection { trackId, h.clip->id, false }
                                    : ClipSelection {};
            const double clickBeat = e.position.x / owner.pixelsPerBeat;
            const double selMinBeat = std::min (rangeStartBeat, rangeEndBeat);
            const double selMaxBeat = std::max (rangeStartBeat, rangeEndBeat);
            const int selMinRow = std::min (rangeStartTrack, rangeEndTrack);
            const int selMaxRow = std::max (rangeStartTrack, rangeEndTrack);
            const bool insideRangeSelection = hasRangeSelection
                && h.trackIndex >= selMinRow && h.trackIndex <= selMaxRow
                && clickBeat >= selMinBeat - 1.0e-6 && clickBeat <= selMaxBeat + 1.0e-6;
            if (! insideRangeSelection && clicked.clipId >= 0 && ! isClipSelected (
                    clicked.trackId, clicked.clipId, clicked.audio))
            {
                selectedClips.clear();
                selectedClips.push_back (clicked);
                selectionAnchor = clicked;
            }
            if (h.audioClip != nullptr)
            {
                project.selectAudioClip (trackId, h.audioClip->id);
            }
            else if (h.clip != nullptr)
            {
                project.selectClip (trackId, h.clip->id);
            }
            else
                project.selectClip (trackId, -1);

            showContextMenu (h, trackId);
            notifyAction ("Clip Menu", icons::Icon::Pointer, false, 700);
            return;
        }

        if (e.mods.isCtrlDown() && e.mods.isShiftDown()
            && (h.audioClip != nullptr || h.clip != nullptr))
        {
            const double clipStart = h.audioClip != nullptr ? h.audioClip->start : h.clip->start;
            const double clipEnd = h.audioClip != nullptr ? h.audioClip->end() : h.clip->end();
            const float left = static_cast<float> (clipStart * owner.pixelsPerBeat);
            const float right = static_cast<float> (clipEnd * owner.pixelsPerBeat);
            if (e.position.x > left + 9.0f && e.position.x < right - 9.0f
                && (h.audioClip == nullptr || fadeModeAt (h, e.position) == Mode::None))
            {
                const bool isAudio = h.audioClip != nullptr;
                const int clipId = isAudio ? h.audioClip->id : h.clip->id;
                selectedClips.assign (1, { trackId, clipId, isAudio });
                selectionAnchor = selectedClips.front();
                if (isAudio)
                    project.selectAudioClip (trackId, clipId);
                else
                    project.selectClip (trackId, clipId);
                curTrack = trackId;
                curClip = isAudio ? -1 : clipId;
                curAudioClipId = isAudio ? clipId : -1;
                origStart = clipStart;
                origLen = clipEnd - clipStart;
                origSourceOffset = isAudio ? h.audioClip->sourceOffsetSeconds : 0.0;
                origMidiSlipNotes = isAudio ? std::vector<roll::Note>{} : h.clip->clip.notes();
                midiSlipDeltaBeats = 0.0;
                downBeat = e.position.x / owner.pixelsPerBeat;
                mode = Mode::Slip;
                setMouseCursor (juce::MouseCursor::DraggingHandCursor);
                notifyInteraction (true);
                return;
            }
        }

        if (h.frozenClip != nullptr)
        {
            selectedFrozenTrackId = trackId;
            project.selectClip (trackId, -1);
            setInsertMarker (h.frozenClip->start);
            notifyAction ("Clip selected", icons::Icon::Pointer, false, 650);
            repaint();
            return;
        }

        if (h.clip == nullptr && h.audioClip == nullptr)
        {
            if (e.mods.isCtrlDown())
            {
                selectionDownPosition = e.position;
                mode = Mode::CtrlMarqueePending;
                notifyInteraction (true);
                return;
            }

            if (e.mods.isShiftDown())
            {
                pendingSelection = { trackId, -1, false };
                selectionDownPosition = e.position;
                mode = Mode::ShiftPending;
                setMouseCursor (juce::MouseCursor::DraggingHandCursor);
                notifyInteraction (true);
                return;
            }

            selectedClips.clear();
            selectionAnchor = {};
            shiftRangeAnchorBeat = e.mods.isAltDown()
                ? std::max (0.0, e.position.x / owner.pixelsPerBeat)
                : owner.snapBeat (std::max (0.0, e.position.x / owner.pixelsPerBeat));
            shiftRangeAnchorTrack = h.trackIndex;
            project.selectClip (trackId, -1);
            selectionDownPosition = e.position;
            mode = Mode::EmptyClickPending;
            notifyInteraction (true);
            return;
        }

        const bool shiftStretchEdge = h.audioClip != nullptr
            && (e.position.x < h.audioClip->start * owner.pixelsPerBeat + 7.0f
                || e.position.x > h.audioClip->end() * owner.pixelsPerBeat - 7.0f);
        if (e.mods.isShiftDown() && ! shiftStretchEdge)
        {
            pendingSelection = { trackId,
                h.audioClip != nullptr ? h.audioClip->id : h.clip->id,
                h.audioClip != nullptr };
            shiftClickedTimeArea = isClipTimeSelectionArea (h, e.position);
            selectionDownPosition = e.position;
            mode = Mode::ShiftPending;
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            notifyInteraction (true);
            return;
        }

        if (e.mods.isCtrlDown())
        {
            pendingSelection = { trackId,
                h.audioClip != nullptr ? h.audioClip->id : h.clip->id,
                h.audioClip != nullptr };
            selectionDownPosition = e.position;
            curTrack = trackId;
            if (h.audioClip != nullptr)
            {
                curClip = -1;
                curAudioClipId = h.audioClip->id;
                origStart = h.audioClip->start;
                origLen = h.audioClip->lengthBeats;
            }
            else
            {
                curClip = h.clip->id;
                curAudioClipId = -1;
                origStart = h.clip->start;
                origLen = h.clip->clip.length();
            }
            downBeat = e.position.x / owner.pixelsPerBeat;
            captureMultiDragSources (pendingSelection);
            mode = Mode::CtrlPending;
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            notifyInteraction (true);
            return;
        }

        const ClipSelection clickedClip { trackId,
            h.audioClip != nullptr ? h.audioClip->id : h.clip->id,
            h.audioClip != nullptr };
        if (! e.mods.isCtrlDown())
        {
            shiftRangeAnchorBeat = h.audioClip != nullptr ? h.audioClip->start : h.clip->start;
            shiftRangeAnchorTrack = h.trackIndex;
        }
        const float left = static_cast<float> (
            (h.audioClip != nullptr ? h.audioClip->start : h.clip->start) * owner.pixelsPerBeat);
        const float right = static_cast<float> (
            (h.audioClip != nullptr ? h.audioClip->end() : h.clip->end()) * owner.pixelsPerBeat);
        mode = e.position.x < left + 7.0f ? Mode::ResizeLeft
            : e.position.x > right - 7.0f ? Mode::Resize
                                         : fadeModeAt (h, e.position);
        if (e.mods.isShiftDown() && h.audioClip != nullptr)
        {
            if (mode == Mode::ResizeLeft)
                mode = Mode::TimeStretchLeft;
            else if (mode == Mode::Resize)
                mode = Mode::TimeStretch;
        }
        const bool focusesClipTime = mode == Mode::None
            && (isClipTimeSelectionArea (h, e.position)
                || (e.mods.isShiftDown() && (h.clip != nullptr || h.audioClip != nullptr)));
        bool dragExistingSelection = ! focusesClipTime && selectedClips.size() > 1
            && isClipSelected (clickedClip.trackId, clickedClip.clipId, clickedClip.audio);
        if (focusesClipTime)
        {
            selectedClips.clear();
            selectionAnchor = {};
        }
        else if (! dragExistingSelection)
        {
            selectedClips.clear();
            selectionAnchor = clickedClip;
            selectedClips.push_back (selectionAnchor);
        }
        if (! focusesClipTime)
        {
            includeLinkedClipSelection();
            dragExistingSelection = selectedClips.size() > 1
                && isClipSelected (clickedClip.trackId, clickedClip.clipId, clickedClip.audio);
        }
        const double rawBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
        const double seekBeat = focusesClipTime && ! e.mods.isAltDown()
            ? owner.snapBeat (rawBeat) : rawBeat;
        if (h.audioClip != nullptr)
        {
            project.selectAudioClip (trackId, h.audioClip->id);
            setInsertMarker (focusesClipTime ? seekBeat : h.audioClip->start);
            curTrack = trackId; curClip = -1; curAudioClipId = h.audioClip->id;
            origStart = h.audioClip->start; origLen = h.audioClip->lengthBeats;
            origFadeIn = h.audioClip->fadeInBeats; origFadeOut = h.audioClip->fadeOutBeats;
            origFadeInCurve = h.audioClip->fadeInCurve;
            origFadeOutCurve = h.audioClip->fadeOutCurve;
        }
        else
        {
            project.selectClip (trackId, h.clip->id);
            setInsertMarker (focusesClipTime ? seekBeat : h.clip->start);
            curTrack = trackId; curClip = h.clip->id; curAudioClipId = -1;
            origStart = h.clip->start; origLen = h.clip->clip.length();
        }
        downBeat = e.position.x / owner.pixelsPerBeat;
        downY = e.position.y;
        if (focusesClipTime)
        {
            mode = Mode::ClipTimeSelectPending;
            selectionDownPosition = e.position;
            pendingRangeTrack = h.trackIndex;
        }
        else if (mode == Mode::None)
            mode = Mode::Move;
        if (mode == Mode::Move && h.audioClip != nullptr && ! dragExistingSelection)
            draggedAudioFile = juce::File (juce::String (h.audioClip->filePath));
        if (mode == Mode::Move && dragExistingSelection)
            captureMultiDragSources (clickedClip);
        if (mode == Mode::Resize || mode == Mode::ResizeLeft
            || mode == Mode::TimeStretch || mode == Mode::TimeStretchLeft)
            if (const auto* track = project.track (curTrack))
                resizeTrackSnapshot = std::make_unique<roll::Track> (*track);
        if (mode == Mode::FadeInCurve || mode == Mode::FadeOutCurve)
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        else
            setMouseCursor (mode == Mode::Resize || mode == Mode::ResizeLeft
                                || mode == Mode::TimeStretch || mode == Mode::TimeStretchLeft
                                || mode == Mode::FadeIn || mode == Mode::FadeOut
                                ? juce::MouseCursor::LeftRightResizeCursor
                                : juce::MouseCursor::DraggingHandCursor);
        notifyInteraction (true);
        repaint();
    }

    void showContextMenu (const Hit& h, int trackId)
    {
        juce::Component::SafePointer<Lanes> safeThis (this);
        juce::PopupMenu menu;
        const bool isAudio = h.audioClip != nullptr;
        const int clipId = isAudio ? h.audioClip->id : (h.clip != nullptr ? h.clip->id : -1);
        const bool hasSelection = ! selectedClips.empty() || hasRangeSelection;
        const bool hasClipboardContent = ! clipboard.empty() || ! clipboardAutomation.empty();
        menu.addItem (6, theme::ui ("Select All (Ctrl+A)"));
        menu.addSeparator();

        if (clipId >= 0)
        {
            menu.addItem (1, theme::ui ("Toggle Clip Loop"));
            const auto* selectedTrack = project.track (trackId);
            const auto* audioClip = isAudio && selectedTrack != nullptr
                ? selectedTrack->findAudioClip (clipId) : nullptr;
            const auto* midiClip = ! isAudio && selectedTrack != nullptr
                ? selectedTrack->find (clipId) : nullptr;
            const auto currentColour = isAudio
                ? (audioClip != nullptr ? audioClip->colour : 0u)
                : (midiClip != nullptr ? midiClip->colour : 0u);
            const bool canChangeClipColour = audioClip != nullptr || midiClip != nullptr;
            juce::PopupMenu colourMenu;
            colourMenu.addItem (
                juce::PopupMenu::Item (theme::ui ("Automatic"))
                    .setID (20)
                    .setTicked (currentColour == 0)
                    .setEnabled (canChangeClipColour)
                    .setAction ([safeThis, trackId, clipId, isAudio]
                    {
                        if (safeThis != nullptr)
                            safeThis->applyClipColourToSelection (trackId, clipId, isAudio, 0);
                    }));
            for (std::size_t i = 0; i < trackColourNames.size(); ++i)
            {
                const auto colour = trackColours[i];
                colourMenu.addItem (
                    juce::PopupMenu::Item (theme::ui (trackColourNames[i]))
                        .setID (21 + static_cast<int> (i))
                        .setTicked (currentColour == colour)
                        .setEnabled (canChangeClipColour)
                        .setAction ([safeThis, trackId, clipId, isAudio, colour]
                        {
                            if (safeThis != nullptr)
                                safeThis->applyClipColourToSelection (
                                    trackId, clipId, isAudio, colour);
                        }));
            }
            menu.addSubMenu (theme::ui ("Clip Color"), colourMenu);
            const bool enabled = isAudio ? (audioClip != nullptr && audioClip->enabled)
                                         : (midiClip != nullptr && midiClip->enabled);
            menu.addItem (4, theme::ui (enabled ? "Disable Clip (0)" : "Enable Clip (0)"));
            if (isAudio)
                menu.addItem (5, theme::ui ("Locate in Browser"));
            else
                menu.addItem (10, theme::ui ("Export MIDI Clip..."),
                              midiClip != nullptr && std::any_of (
                                  midiClip->clip.notes().begin(), midiClip->clip.notes().end(),
                                  [] (const auto& note) { return ! note.muted; }));
        }

        menu.addSeparator();
        menu.addItem (11, theme::ui ("Cut (Ctrl+X)"), hasSelection);
        menu.addItem (12, theme::ui ("Copy (Ctrl+C)"), hasSelection);
        menu.addItem (13, theme::ui ("Paste (Ctrl+V)"), hasClipboardContent);
        menu.addItem (14, theme::ui ("Duplicate (Ctrl+D)"), hasSelection);
        bool canSplitSelection = false;
        for (const auto& selected : selectedClips)
        {
            double start = 0.0, end = 0.0;
            if (getClipBounds (selected, start, end)
                && owner.playhead > start + 1.0e-9 && owner.playhead < end - 1.0e-9)
            {
                canSplitSelection = true;
                break;
            }
        }
        if (! canSplitSelection && clipId >= 0)
        {
            const auto* selectedTrack = project.track (trackId);
            if (isAudio && selectedTrack != nullptr)
                if (const auto* clip = selectedTrack->findAudioClip (clipId))
                    canSplitSelection = owner.playhead > clip->start + 1.0e-9
                                     && owner.playhead < clip->end() - 1.0e-9;
            if (! isAudio && selectedTrack != nullptr)
                if (const auto* clip = selectedTrack->find (clipId))
                    canSplitSelection = owner.playhead > clip->start + 1.0e-9
                                     && owner.playhead < clip->end() - 1.0e-9;
        }
        menu.addItem (3, theme::ui ("Split at Playhead (Ctrl+E)"), canSplitSelection);
        menu.addItem (16, theme::ui ("Consolidate (Ctrl+J)"),
                      hasRangeSelection && owner.onConsolidateRequested != nullptr);
        menu.addItem (17, theme::ui ("Rename (F2)"),
                      clipId >= 0 || selectedClips.size() == 1);
        menu.addItem (18, theme::ui ("Snap Clip Start to Grid"), clipId >= 0);
        menu.addItem (19, theme::ui ("Snap to Previous Clip End"), clipId >= 0);
        menu.addItem (2, theme::ui ("Delete (Del)"), hasSelection);

        const auto* contextTrack = project.track (trackId);
        if (contextTrack != nullptr && contextTrack->type != roll::TrackType::Group
            && contextTrack->type != roll::TrackType::Return)
        {
            if (contextTrack->frozen)
            {
                menu.addItem (8, theme::ui ("Unfreeze Track"), contextTrack->freezeReversible);
                menu.addItem (9, theme::ui ("Flatten Track"), contextTrack->freezeReversible);
            }
            else
                menu.addItem (7, theme::ui ("Freeze Track"));
            menu.addSeparator();
        }

        static constexpr double gridValues[] { 1.0, 0.5, 0.25, 0.125, 0.0625,
                                                2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0,
                                                1.0 / 12.0, 4.0 };
        static constexpr const char* gridLabels[] { "1/4", "1/8", "1/16", "1/32", "1/64",
                                                     "1/4T", "1/8T", "1/16T", "1/32T", "1 bar" };
        for (int i = 0; i < 10; ++i)
            menu.addItem (100 + i, theme::ui ("Grid: ") + theme::ui (gridLabels[i]), true,
                          std::abs (owner.gridBeats() - gridValues[i]) < 1.0e-9);
        menu.addItem (110, theme::ui ("Grid: No Grid"), true, owner.gridBeats() <= 0.0);
        menu.addItem (111, theme::ui ("Adaptive Grid"), true, owner.adaptiveGridEnabled);
        menu.addItem (112, theme::ui ("Narrow Grid"));
        menu.addItem (113, theme::ui ("Widen Grid"));

        const double splitBeat = owner.playhead;
        const auto* selectedTrack = project.track (trackId);
        const auto* currentAudioClip = isAudio && selectedTrack != nullptr
            ? selectedTrack->findAudioClip (clipId) : nullptr;
        const auto* currentMidiClip = ! isAudio && selectedTrack != nullptr
            ? selectedTrack->find (clipId) : nullptr;
        const bool enableClip = isAudio ? (currentAudioClip != nullptr && ! currentAudioClip->enabled)
                                        : (currentMidiClip != nullptr && ! currentMidiClip->enabled);
        const juce::File audioFile (currentAudioClip != nullptr
            ? juce::String (currentAudioClip->filePath) : juce::String());
        menu.showMenuAsync ({}, [safeThis, trackId, clipId, isAudio, splitBeat, enableClip, audioFile] (int result)
        {
            if (safeThis == nullptr) return;

            if (result >= 100 && result <= 109)
            {
                static constexpr double values[] { 1.0, 0.5, 0.25, 0.125, 0.0625,
                                                    2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0,
                                                    1.0 / 12.0, 4.0 };
                safeThis->owner.setGridBeat (values[result - 100]);
                return;
            }
            if (result == 110)
            {
                safeThis->owner.setGridBeat (0.0);
                return;
            }
            if (result == 111)
            {
                safeThis->owner.setAdaptiveGrid (! safeThis->owner.adaptiveGridEnabled);
                return;
            }
            if (result == 112)
            {
                safeThis->owner.setGridBeat (std::max (1.0 / 64.0, safeThis->owner.gridBeats() * 0.5));
                return;
            }
            if (result == 113)
            {
                safeThis->owner.setGridBeat (std::min (4.0, safeThis->owner.gridBeats() * 2.0));
                return;
            }
            if (result == 6)
            {
                safeThis->selectAll();
                return;
            }
            if (result == 7 && safeThis->owner.onFreezeTrackRequested)
            {
                safeThis->owner.onFreezeTrackRequested (trackId);
                return;
            }
            if (result == 8 && safeThis->owner.onUnfreezeTrackRequested)
            {
                safeThis->owner.onUnfreezeTrackRequested (trackId);
                return;
            }
            if (result == 9 && safeThis->owner.onFlattenTrackRequested)
            {
                safeThis->owner.onFlattenTrackRequested (trackId);
                return;
            }

            if (result == 11)
            {
                safeThis->copySelection (true);
                return;
            }
            if (result == 12)
            {
                safeThis->copySelection (false);
                return;
            }
            if (result == 13)
            {
                safeThis->pasteClipboard();
                return;
            }
            if (result == 14)
            {
                safeThis->duplicateSelectedClips();
                return;
            }
            if (result == 16 && safeThis->hasRangeSelection
                && safeThis->owner.onConsolidateRequested)
            {
                safeThis->owner.onConsolidateRequested (
                    std::min (safeThis->rangeStartBeat, safeThis->rangeEndBeat),
                    std::max (safeThis->rangeStartBeat, safeThis->rangeEndBeat),
                    std::min (safeThis->rangeStartTrack, safeThis->rangeEndTrack),
                    std::max (safeThis->rangeStartTrack, safeThis->rangeEndTrack));
                return;
            }
            if (result == 2)
            {
                if (! safeThis->selectedClips.empty())
                    safeThis->deleteSelectedClips();
                else if (safeThis->hasRangeSelection)
                    safeThis->deleteRangeSelection();
                else if (clipId >= 0)
                {
                    if (isAudio)
                        safeThis->project.deleteAudioClip (trackId, clipId);
                    else
                        safeThis->project.deleteClip (trackId, clipId);
                }
                return;
            }
            if (result == 3)
            {
                auto selection = safeThis->selectedClips;
                if (selection.empty() && clipId >= 0)
                    selection.push_back ({ trackId, clipId, isAudio });
                safeThis->project.beginEdit();
                bool changed = false;
                for (const auto& selected : selection)
                {
                    double start = 0.0, end = 0.0;
                    if (! safeThis->getClipBounds (selected, start, end)
                        || splitBeat <= start + 1.0e-9 || splitBeat >= end - 1.0e-9)
                        continue;
                    changed |= selected.audio
                        ? safeThis->project.splitAudioClip (
                            selected.trackId, selected.clipId, splitBeat) >= 0
                        : safeThis->project.splitClip (
                            selected.trackId, selected.clipId, splitBeat) >= 0;
                }
                if (changed)
                    safeThis->project.endEdit();
                else
                    safeThis->project.cancelEdit();
                return;
            }
            if (result == 17)
            {
                if (safeThis->selectedClips.size() == 1)
                {
                    const auto& selected = safeThis->selectedClips.front();
                    safeThis->startClipRename (
                        selected.trackId, selected.clipId, selected.audio);
                }
                else if (clipId >= 0)
                    safeThis->startClipRename (trackId, clipId, isAudio);
                return;
            }
            if (clipId < 0) return;
            if (result == 18)
            {
                double start = 0.0;
                bool found = false;
                if (const auto* track = safeThis->project.track (trackId))
                {
                    if (isAudio)
                    {
                        if (const auto* clip = track->findAudioClip (clipId))
                        {
                            start = clip->start;
                            found = true;
                        }
                    }
                    else if (const auto* clip = track->find (clipId))
                    {
                        start = clip->start;
                        found = true;
                    }
                }
                if (found)
                {
                    const double grid = safeThis->owner.gridBeats() > 0.0
                        ? safeThis->owner.gridBeats()
                        : (safeThis->owner.lastGridBeat > 0.0 ? safeThis->owner.lastGridBeat : 1.0);
                    const double snappedStart = std::max (0.0, std::round (start / grid) * grid);
                    if (std::abs (snappedStart - start) > 1.0e-9)
                    {
                        if (isAudio)
                            safeThis->project.moveAudioClip (trackId, clipId, trackId, snappedStart);
                        else
                            safeThis->project.moveClip (trackId, clipId, trackId, snappedStart);
                    }
                }
                return;
            }
            if (result == 19)
            {
                double currentStart = 0.0;
                double bestPrevEnd = -1.0;
                if (const auto* track = safeThis->project.track (trackId))
                {
                    bool found = false;
                    if (isAudio)
                    {
                        if (const auto* clip = track->findAudioClip (clipId))
                        {
                            currentStart = clip->start;
                            found = true;
                        }
                    }
                    else if (const auto* clip = track->find (clipId))
                    {
                        currentStart = clip->start;
                        found = true;
                    }
                    if (found)
                    {
                        for (const auto& c : track->clips)
                        {
                            if (c == nullptr || (! isAudio && c->id == clipId)) continue;
                            const double end = c->end();
                            if (end <= currentStart + 1.0e-6 && end > bestPrevEnd)
                                bestPrevEnd = end;
                        }
                        for (const auto& ac : track->audioClips)
                        {
                            if (ac == nullptr || (isAudio && ac->id == clipId)) continue;
                            const double end = ac->end();
                            if (end <= currentStart + 1.0e-6 && end > bestPrevEnd)
                                bestPrevEnd = end;
                        }
                    }
                }
                if (bestPrevEnd >= 0.0 && std::abs (bestPrevEnd - currentStart) > 1.0e-9)
                {
                    if (isAudio)
                        safeThis->project.moveAudioClip (trackId, clipId, trackId, bestPrevEnd);
                    else
                        safeThis->project.moveClip (trackId, clipId, trackId, bestPrevEnd);
                }
                return;
            }
            if (result == 4)
                safeThis->project.setClipEnabled (trackId, clipId, isAudio, enableClip);
            else if (result == 5 && isAudio && safeThis->owner.onLocateAudioFileRequested)
                safeThis->owner.onLocateAudioFileRequested (audioFile);
            else if (result == 10 && ! isAudio && safeThis->owner.onMidiClipExportRequested)
                safeThis->owner.onMidiClipExportRequested (trackId, clipId);
            else if (result == 1)
            {
                double start = 0.0, end = 0.0;
                if (const auto* track = safeThis->project.track (trackId))
                {
                    if (isAudio)
                    {
                        if (const auto* clip = track->findAudioClip (clipId))
                        {
                            start = clip->start;
                            end = clip->end();
                        }
                    }
                    else if (const auto* clip = track->find (clipId))
                    {
                        start = clip->start;
                        end = clip->end();
                    }
                }

                if (end > start)
                {
                    safeThis->project.setLoop (start, end);
                    if (safeThis->owner.onLoopToggleRequested)
                        safeThis->owner.onLoopToggleRequested (true);
                }
            }
        });
    }

    void startClipRename (int trackId, int clipId, bool audio)
    {
        auto* track = project.track (trackId);
        if (track == nullptr || track->frozen)
            return;

        std::string currentName;
        double start = 0.0, length = 0.0;
        if (audio)
        {
            const auto* clip = track->findAudioClip (clipId);
            if (clip == nullptr) return;
            currentName = clip->name;
            start = clip->start;
            length = clip->lengthBeats;
        }
        else
        {
            const auto* clip = track->find (clipId);
            if (clip == nullptr) return;
            currentName = clip->name;
            start = clip->start;
            length = clip->clip.length();
        }

        const int row = project.trackIndex (trackId);
        const int rowTop = owner.rowTop (row);
        const int rowHeight = owner.rowHeight (row);
        const bool collapsed = track->collapsed;
        const int clipX = juce::roundToInt (start * owner.pixelsPerBeat);
        const int clipWidth = juce::roundToInt (length * owner.pixelsPerBeat);
        const int visibleClipWidth = std::max (
            0, std::min (clipWidth, getWidth() - clipX));
        if (visibleClipWidth < 96)
        {
            juce::Component::SafePointer<Lanes> safeThis (this);
            AppModalDialog::showInput (
                *this, theme::ui ("Rename Clip"), theme::ui ("Enter a name for this clip."),
                juce::String::fromUTF8 (currentName.c_str()), theme::ui ("Clip name"),
                { { theme::ui ("Rename"), 1, AppModalDialog::ButtonStyle::Primary },
                  { theme::ui ("Cancel"), 0, AppModalDialog::ButtonStyle::Tertiary } },
                [safeThis, trackId, clipId, audio] (int result, juce::String name)
                {
                    if (safeThis != nullptr && result == 1)
                    {
                        safeThis->commitClipRename (trackId, clipId, audio, name);
                        safeThis->repaint();
                        safeThis->grabKeyboardFocus();
                    }
                });
            return;
        }

        clipRenameFinishing = false;
        clipRenameTrackId = trackId;
        clipRenameId = clipId;
        clipRenameIsAudio = audio;
        clipRenameEditor = std::make_unique<juce::TextEditor>();
        auto& editor = *clipRenameEditor;
        editor.setMultiLine (false);
        editor.setReturnKeyStartsNewLine (false);
        editor.setFont (theme::fontOptions (12.5f));
        editor.setColour (juce::TextEditor::backgroundColourId, theme::panel());
        editor.setColour (juce::TextEditor::textColourId, theme::text());
        editor.setColour (juce::TextEditor::outlineColourId, theme::accent());
        editor.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
        editor.setText (juce::String::fromUTF8 (currentName.c_str()), false);
        editor.setSelectAllWhenFocused (true);

        const int clipTop = rowTop + (collapsed ? 3 : 4);
        const int clipHeight = rowHeight - (collapsed ? 6 : 9);
        const int editorHeight = collapsed ? clipHeight : 14;
        const int inset = 5;
        editor.setBounds (clipX + inset,
                          clipTop + std::max (0, (clipHeight - editorHeight) / 2),
                          visibleClipWidth - inset * 2, editorHeight);

        juce::Component::SafePointer<Lanes> safeThis (this);
        editor.onReturnKey = [safeThis]
        {
            if (safeThis != nullptr) safeThis->finishClipRename (true);
        };
        editor.onEscapeKey = [safeThis]
        {
            if (safeThis != nullptr) safeThis->finishClipRename (false);
        };
        editor.onFocusLost = [safeThis]
        {
            if (safeThis != nullptr) safeThis->finishClipRename (true);
        };
        addAndMakeVisible (editor);
        editor.grabKeyboardFocus();
        editor.selectAll();
    }

    void commitClipRename (int trackId, int clipId, bool audio, juce::String name)
    {
        name = name.trim();
        if (name.isEmpty())
            return;

        auto* track = project.track (trackId);
        if (track == nullptr)
            return;

        if (audio)
        {
            auto* clip = track->findAudioClip (clipId);
            if (clip == nullptr) return;
            project.beginEdit();
            clip->name = name.toStdString();
        }
        else
        {
            auto* clip = track->find (clipId);
            if (clip == nullptr) return;
            project.beginEdit();
            clip->name = name.toStdString();
        }
        project.endEdit();
    }

    void renameFocusedClip()
    {
        if (! selectedClips.empty())
        {
            const auto selected = selectedClips.back();
            startClipRename (selected.trackId, selected.clipId, selected.audio);
            return;
        }

        const int trackId = project.selectedTrackId;
        if (project.selectedAudioClipId >= 0)
            startClipRename (trackId, project.selectedAudioClipId, true);
        else if (project.selectedClipId >= 0)
            startClipRename (trackId, project.selectedClipId, false);
    }

    void finishClipRename (bool commit)
    {
        if (clipRenameFinishing || clipRenameEditor == nullptr)
            return;
        clipRenameFinishing = true;
        juce::Component::SafePointer<Lanes> safeThis (this);
        juce::MessageManager::callAsync ([safeThis, commit]
        {
            if (safeThis == nullptr || safeThis->clipRenameEditor == nullptr)
                return;

            const auto name = safeThis->clipRenameEditor->getText().trim();
            if (commit && name.isNotEmpty())
                safeThis->commitClipRename (safeThis->clipRenameTrackId,
                    safeThis->clipRenameId, safeThis->clipRenameIsAudio, name);

            safeThis->removeChildComponent (safeThis->clipRenameEditor.get());
            safeThis->clipRenameEditor.reset();
            safeThis->clipRenameFinishing = false;
            safeThis->grabKeyboardFocus();
            safeThis->repaint();
        });
    }

    void mouseMove (const juce::MouseEvent& e) override { updateCursor (e.position); }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (mode == Mode::None)
            setMouseCursor (juce::MouseCursor::NormalCursor);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && isCopyDragPending())
        {
            cancelCopyDrag();
            return;
        }

        if (mode == Mode::AutomationEdit)
        {
            if (e.getDistanceFromDragStart() >= 2.0f)
            {
                automationWasDragged = true;
                updateAutomationPoint (e);
            }
            return;
        }

        if (mode == Mode::CtrlMarqueePending)
        {
            if (e.position.getDistanceFrom (selectionDownPosition) < 4.0f)
                return;

            mode = Mode::RangeSelect;
            clipMarqueeSelection = true;
            dragActive = true;
            hasRangeSelection = true;
            const double startBeat = std::max (0.0, selectionDownPosition.x / owner.pixelsPerBeat);
            const double endBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
            rangeStartBeat = e.mods.isAltDown() ? startBeat : owner.snapBeat (startBeat);
            rangeEndBeat = e.mods.isAltDown() ? endBeat : owner.snapBeat (endBeat);
            rangeStartTrack = std::clamp (
                owner.rowAt (juce::roundToInt (selectionDownPosition.y)),
                0, static_cast<int> (project.tracks.size()) - 1);
            rangeEndTrack = std::clamp (owner.rowAt (juce::roundToInt (e.position.y)),
                                        0, static_cast<int> (project.tracks.size()) - 1);
            notifyInteraction (true, 0, true);
            repaint();
            return;
        }

        if (mode == Mode::EmptyClickPending)
        {
            if (e.position.getDistanceFrom (selectionDownPosition) < 4.0f)
                return;

            mode = Mode::RangeSelect;
            clipMarqueeSelection = true;
            dragActive = true;
            selectedClips.clear();
            selectionAnchor = {};
            hasRangeSelection = true;
            const double startBeat = std::max (0.0, selectionDownPosition.x / owner.pixelsPerBeat);
            const double endBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
            rangeStartBeat = e.mods.isAltDown() ? startBeat : owner.snapBeat (startBeat);
            rangeEndBeat = e.mods.isAltDown() ? endBeat : owner.snapBeat (endBeat);
            rangeStartTrack = std::clamp (
                owner.rowAt (juce::roundToInt (selectionDownPosition.y)),
                0, static_cast<int> (project.tracks.size()) - 1);
            rangeEndTrack = std::clamp (owner.rowAt (juce::roundToInt (e.position.y)),
                                        0, static_cast<int> (project.tracks.size()) - 1);
            notifyInteraction (true, 0, true);
            repaint();
            return;
        }

        if (mode == Mode::ClipTimeSelectPending)
        {
            if (e.position.getDistanceFrom (selectionDownPosition) < 4.0f)
                return;

            mode = Mode::RangeSelect;
            dragActive = true;
            selectedClips.clear();
            selectionAnchor = {};
            hasRangeSelection = true;
            const double rawBeat = std::max (0.0, selectionDownPosition.x / owner.pixelsPerBeat);
            const double endBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
            rangeStartBeat = e.mods.isAltDown() ? rawBeat : owner.snapBeat (rawBeat);
            rangeEndBeat = e.mods.isAltDown() ? endBeat : owner.snapBeat (endBeat);
            rangeStartTrack = pendingRangeTrack;
            rangeEndTrack = std::clamp (owner.rowAt (juce::roundToInt (e.position.y)),
                                        0, static_cast<int> (project.tracks.size()) - 1);
            const int trackId = project.tracks[static_cast<std::size_t> (pendingRangeTrack)]->id;
            project.selectClip (trackId, -1);
            notifyInteraction (true, 0, true);
            repaint();
            return;
        }

        if (mode == Mode::ShiftPending)
        {
            if (e.position.getDistanceFrom (selectionDownPosition) < 4.0f)
                return;
            mode = Mode::RangeSelect;
            clipMarqueeSelection = true;
            dragActive = true;
            hasRangeSelection = true;
            const double startBeat = std::max (0.0, selectionDownPosition.x / owner.pixelsPerBeat);
            const double endBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
            rangeStartBeat = e.mods.isAltDown() ? startBeat : owner.snapBeat (startBeat);
            rangeEndBeat = e.mods.isAltDown() ? endBeat : owner.snapBeat (endBeat);
            rangeStartTrack = std::clamp (
                owner.rowAt (juce::roundToInt (selectionDownPosition.y)),
                0, static_cast<int> (project.tracks.size()) - 1);
            rangeEndTrack = std::clamp (
                owner.rowAt (juce::roundToInt (e.position.y)),
                0, static_cast<int> (project.tracks.size()) - 1);
            notifyInteraction (true, 0, true);
            repaint();
            return;
        }
        if (mode == Mode::CtrlPending)
        {
            if (e.position.getDistanceFrom (selectionDownPosition) < 4.0f)
                return;
            mode = Mode::Move;
            movePreviewIsCopy = true;
        }
        if (mode == Mode::None) return;
        if (! dragActive
            && (mode == Mode::Move || mode == Mode::Resize || mode == Mode::ResizeLeft
                || mode == Mode::TimeStretch || mode == Mode::TimeStretchLeft)
            && e.getDistanceFromDragStart() < 4.0f)
            return;
        dragActive = true;
        if ((mode == Mode::Resize || mode == Mode::ResizeLeft
             || mode == Mode::TimeStretch || mode == Mode::TimeStretchLeft)
            && resizeTrackSnapshot != nullptr)
        {
            if (! project.restoreTrackFromSnapshot (curTrack, *resizeTrackSnapshot))
                return;

            resizeReplacedContent = false;
            const double beat = e.position.x / owner.pixelsPerBeat;
            double replacementStart = 0.0;
            double replacementEnd = 0.0;
            if (mode == Mode::Resize || mode == Mode::TimeStretch)
            {
                const double newLength = std::max (
                    owner.gridBeats() > 0.0 ? owner.gridBeats() : 1.0 / 64.0,
                    e.mods.isAltDown() ? origLen + (beat - downBeat)
                                       : owner.snapBeat (origLen + (beat - downBeat)));
                replacementStart = origStart + origLen;
                replacementEnd = origStart + newLength;
            }
            else
            {
                const double requestedStart = e.mods.isAltDown() ? beat : owner.snapBeat (beat);
                const double end = origStart + origLen;
                const double minimumLength = owner.gridBeats() > 0.0
                    ? owner.gridBeats() : 1.0 / 64.0;
                replacementStart = std::clamp (requestedStart, 0.0, end - minimumLength);
                replacementEnd = origStart;
            }

            if (replacementEnd > replacementStart + 1.0e-9)
                if (const auto* track = resizeTrackSnapshot.get())
                {
                    if (track->type == roll::TrackType::Audio)
                    {
                        resizeReplacedContent = std::any_of (
                            track->audioClips.begin(), track->audioClips.end(),
                            [this, replacementStart, replacementEnd] (const auto& clip)
                            {
                                return clip->id != curAudioClipId
                                    && clip->start < replacementEnd - 1.0e-9
                                    && clip->end() > replacementStart + 1.0e-9;
                            });
                    }
                    else
                    {
                        resizeReplacedContent = std::any_of (
                            track->clips.begin(), track->clips.end(),
                            [this, replacementStart, replacementEnd] (const auto& clip)
                            {
                                return clip->id != curClip
                                    && clip->start < replacementEnd - 1.0e-9
                                    && clip->end() > replacementStart + 1.0e-9;
                            });
                    }
                }
        }
        if (mode != Mode::RangeSelect)
            project.beginEdit();
        const bool noSnap = e.mods.isAltDown();

        if (mode == Mode::RangeSelect)
        {
            updateRangeSelection (e.position, e.mods);
            owner.hasInsertMarker = true;
            owner.insertMarkerBeat = std::min (rangeStartBeat, rangeEndBeat);
            if (owner.playbackStateProvider && owner.playbackStateProvider() && owner.onInsertMarkerChanged)
                owner.onInsertMarkerChanged (owner.insertMarkerBeat);
            notifyInteraction (true, 0, true);
            repaint();
            return;
        }

        if (mode == Mode::Move)
        {
            const bool externalTargetHover = draggedAudioFile.existsAsFile()
                && multiDragSources.empty()
                && ((owner.onAudioDropHover
                     && owner.onAudioDropHover (draggedAudioFile, e.getScreenPosition(), true))
                    || ! getLocalBounds().toFloat().contains (e.position));
            if (externalTargetHover)
            {
                draggedAudioExternalHover = true;
                movePreviewActive = false;
                setMouseCursor (juce::MouseCursor::PointingHandCursor);
                notifyAction ("Drop onto Sample Master / Drum Master", icons::Icon::Pointer, true, 0);
                repaint();
                return;
            }
            if (draggedAudioExternalHover)
            {
                draggedAudioExternalHover = false;
                if (owner.onAudioDropHover)
                    owner.onAudioDropHover ({}, {}, false);
                setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            }
            updateMovePreview (e.position, e.mods);
            notifyInteraction (true, 0, true);
            repaint();
            return;
        }
        else if (mode == Mode::Slip)
        {
            const double beatDelta = e.position.x / owner.pixelsPerBeat - downBeat;
            const double snappedDelta = e.mods.isAltDown()
                ? beatDelta : owner.snapBeat (origStart + beatDelta) - origStart;
            if (curAudioClipId >= 0)
            {
                if (const auto* track = project.track (curTrack))
                    if (const auto* clip = track->findAudioClip (curAudioClipId))
                    {
                        const double referenceBpm = clip->warpEnabled ? clip->sourceBpm : owner.bpm;
                        const double requestedOffset = origSourceOffset
                            + snappedDelta * 60.0 / std::max (referenceBpm, 20.0);
                        project.setAudioClipSourceOffsetSeconds (
                            curTrack, curAudioClipId, requestedOffset);
                    }
            }
            else if (curClip >= 0)
            {
                midiSlipDeltaBeats = snappedDelta;
                project.setClipNotes (
                    curTrack, curClip, roll::slipNotes (origMidiSlipNotes, origLen, snappedDelta));
            }
        }
        else if (mode == Mode::TimeStretch || mode == Mode::TimeStretchLeft)
        {
            if (auto* track = project.track (curTrack))
                if (auto* clip = track->findAudioClip (curAudioClipId))
                {
                    const double beat = e.position.x / owner.pixelsPerBeat;
                    const double clipEnd = origStart + origLen;
                    double newLength = mode == Mode::TimeStretch
                        ? origLen + beat - downBeat
                        : clipEnd - (noSnap ? beat : owner.snapBeat (beat));
                    const double minimumLength = std::max (
                        1.0 / 64.0, clip->durationSeconds * 20.0 / 60.0);
                    const double maximumLength = clip->durationSeconds * 300.0 / 60.0;
                    if (mode == Mode::TimeStretch && ! noSnap)
                        newLength = owner.snapBeat (newLength);
                    newLength = std::clamp (newLength, minimumLength, maximumLength);
                    double newStart = origStart;
                    if (mode == Mode::TimeStretchLeft)
                    {
                        newStart = std::max (0.0, clipEnd - newLength);
                        newLength = clipEnd - newStart;
                    }
                    timeStretchRejected = ! project.timeStretchAudioClip (
                        curTrack, curAudioClipId, newStart, newLength);
                }
        }
        else if (mode == Mode::Resize)
        {
            const double beat = e.position.x / owner.pixelsPerBeat;
            const int trackIdx = project.trackIndex (curTrack);
            if (curAudioClipId >= 0)
            {
                const double minimumLength = owner.gridBeats() > 0.0 ? owner.gridBeats() : 1.0 / 64.0;
                if (auto* track = project.track (curTrack))
                    if (auto* clip = track->findAudioClip (curAudioClipId))
                    {
                        const double requestedEnd = clip->start + origLen + (beat - downBeat);
                        double snappedEnd = requestedEnd;
                        activeSnapFeedback = smartSnapBeat (
                            requestedEnd, 0.0, trackIdx, curTrack, curAudioClipId, true,
                            false, noSnap, &snappedEnd);
                        const double newLen = std::max (minimumLength, snappedEnd - clip->start);
                        if (std::abs (newLen - clip->lengthBeats) > 1.0e-9)
                            project.resizeAudioClip (curTrack, curAudioClipId, newLen);
                    }
            }
            else if (auto* t = project.track (curTrack))
                if (auto* p = t->find (curClip))
                {
                    const double minimumLength = owner.gridBeats() > 0.0 ? owner.gridBeats() : 1.0 / 64.0;
                    const double requestedEnd = p->start + origLen + (beat - downBeat);
                    double snappedEnd = requestedEnd;
                    activeSnapFeedback = smartSnapBeat (
                        requestedEnd, 0.0, trackIdx, curTrack, curClip, false,
                        false, noSnap, &snappedEnd);
                    const double newLen = std::max (minimumLength, snappedEnd - p->start);
                    if (std::abs (newLen - p->clip.length()) > 1.0e-9)
                        project.resizeClip (curTrack, curClip, newLen);
                }
        }
        else if (mode == Mode::ResizeLeft)
        {
            const double beat = e.position.x / owner.pixelsPerBeat;
            const int trackIdx = project.trackIndex (curTrack);
            double requestedStart = beat;
            activeSnapFeedback = smartSnapBeat (
                beat, 0.0, trackIdx, curTrack,
                curAudioClipId >= 0 ? curAudioClipId : curClip,
                curAudioClipId >= 0, false, noSnap, &requestedStart);
            if (curAudioClipId >= 0)
            {
                if (auto* track = project.track (curTrack))
                    if (auto* clip = track->findAudioClip (curAudioClipId))
                    {
                        const double minimumLength = owner.gridBeats() > 0.0 ? owner.gridBeats() : 1.0 / 64.0;
                        const double endBeat = clip->end();
                        const double newStart = std::clamp (
                            requestedStart, 0.0, endBeat - minimumLength);
                        const double newLength = endBeat - newStart;
                        project.resizeAudioClipStart (curTrack, curAudioClipId, newStart, newLength);
                    }
            }
            else if (curClip >= 0)
            {
                if (auto* track = project.track (curTrack))
                    if (auto* clip = track->find (curClip))
                    {
                        const double minimumLength = owner.gridBeats() > 0.0 ? owner.gridBeats() : 1.0 / 64.0;
                        const double endBeat = clip->end();
                        const double newStart = std::clamp (
                            requestedStart, 0.0, endBeat - minimumLength);
                        const double newLength = endBeat - newStart;
                        project.resizeClipStart (curTrack, curClip, newStart, newLength);
                    }
            }
        }
        else if (mode == Mode::FadeIn || mode == Mode::FadeOut)
        {
            const double beat = e.position.x / owner.pixelsPerBeat;
            if (auto* track = project.track (curTrack))
                if (auto* clip = track->findAudioClip (curAudioClipId))
                {
                    bool crossfadeHandled = false;
                    if (mode == Mode::FadeOut && beat > clip->end())
                    {
                        const auto next = std::find_if (
                            track->audioClips.begin(), track->audioClips.end(),
                            [clip] (const auto& candidate)
                            {
                                return candidate->id != clip->id
                                    && std::abs (candidate->start - clip->end()) < 1.0e-7;
                            });
                        if (next != track->audioClips.end())
                        {
                            const double maximum = std::min (
                                clip->lengthBeats - clip->fadeInBeats,
                                (*next)->lengthBeats - (*next)->fadeOutBeats);
                            const double crossfade = std::clamp (
                                beat - clip->end(), 0.0, std::max (0.0, maximum));
                            setLinkedAudioClipFades (
                                curTrack, clip->id, clip->fadeInBeats, crossfade);
                            setLinkedAudioClipFades (
                                curTrack, (*next)->id, crossfade, (*next)->fadeOutBeats);
                            crossfadeHandled = true;
                        }
                    }
                    if (mode == Mode::FadeIn && beat < clip->start)
                    {
                        const auto previous = std::find_if (
                            track->audioClips.begin(), track->audioClips.end(),
                            [clip] (const auto& candidate)
                            {
                                return candidate->id != clip->id
                                    && std::abs (candidate->end() - clip->start) < 1.0e-7;
                            });
                        if (previous != track->audioClips.end())
                        {
                            const double maximum = std::min (
                                clip->lengthBeats - clip->fadeOutBeats,
                                (*previous)->lengthBeats - (*previous)->fadeInBeats);
                            const double crossfade = std::clamp (
                                clip->start - beat, 0.0, std::max (0.0, maximum));
                            setLinkedAudioClipFades (
                                curTrack, clip->id, crossfade, clip->fadeOutBeats);
                            setLinkedAudioClipFades (
                                curTrack, (*previous)->id, (*previous)->fadeInBeats, crossfade);
                            crossfadeHandled = true;
                        }
                    }

                    if (! crossfadeHandled)
                    {
                        const double delta = beat - downBeat;
                        const double requested = mode == Mode::FadeIn ? origFadeIn + delta
                                                                      : origFadeOut - delta;
                        const double otherFade = mode == Mode::FadeIn ? clip->fadeOutBeats
                                                                      : clip->fadeInBeats;
                        const double fadeLength = std::clamp (
                            requested, 0.0, std::max (0.0, clip->lengthBeats - otherFade));
                        const double fadeIn = mode == Mode::FadeIn ? fadeLength : clip->fadeInBeats;
                        const double fadeOut = mode == Mode::FadeOut ? fadeLength : clip->fadeOutBeats;
                        setLinkedAudioClipFades (curTrack, curAudioClipId, fadeIn, fadeOut);
                    }
                }
        }
        else if (mode == Mode::FadeInCurve || mode == Mode::FadeOutCurve)
        {
            const double curveDelta = (downY - e.position.y) / 30.0;
            const double fadeInCurve = mode == Mode::FadeInCurve
                ? std::clamp (origFadeInCurve + curveDelta, -1.0, 1.0) : origFadeInCurve;
            const double fadeOutCurve = mode == Mode::FadeOutCurve
                ? std::clamp (origFadeOutCurve + curveDelta, -1.0, 1.0) : origFadeOutCurve;
            setLinkedAudioClipFadeCurves (
                curTrack, curAudioClipId, fadeInCurve, fadeOutCurve);
        }

        notifyInteraction (true, 0, true);
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && isCopyDragPending())
        {
            cancelCopyDrag();
            return;
        }

        dragActive = false;
        activeSnapFeedback = {};
        if (mode == Mode::AutomationEdit)
        {
            finishAutomationEdit();
            mode = Mode::None;
            repaint();
            return;
        }

        if (mode == Mode::CtrlMarqueePending)
        {
            mode = Mode::None;
            notifyInteraction (false, 0);
            repaint();
            return;
        }

        if (mode == Mode::EmptyClickPending)
        {
            const double rawBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
            const double beat = e.mods.isAltDown() ? rawBeat : owner.snapBeat (rawBeat);
            setInsertMarker (beat);

            const int bar = static_cast<int> (std::floor (beat / 4.0)) + 1;
            const double beatInBar = std::fmod (beat, 4.0) + 1.0;
            notifyAction ("Cursor: bar " + juce::String (bar) + " | beat "
                              + juce::String (beatInBar, 2),
                          icons::Icon::Pointer, false, 900);
            mode = Mode::None;
            movePreviewActive = false;
            updateCursor (e.position);
            repaint();
            return;
        }

        if (mode == Mode::ClipTimeSelectPending)
        {
            const double rawBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
            const double beat = e.mods.isAltDown() ? rawBeat : owner.snapBeat (rawBeat);
            setInsertMarker (beat);
            notifyAction ("Insert mark set", icons::Icon::Pointer, false, 650);
            mode = Mode::None;
            movePreviewActive = false;
            curAudioClipId = -1;
            updateCursor (e.position);
            repaint();
            return;
        }

        if (mode == Mode::ShiftPending)
        {
            if (pendingSelection.clipId >= 0 && ! shiftClickedTimeArea)
                extendClipSelection (pendingSelection);
            else
                extendClipSelectionToPosition (
                    e.mods.isAltDown()
                        ? std::max (0.0, e.position.x / owner.pixelsPerBeat)
                        : owner.snapBeat (std::max (0.0, e.position.x / owner.pixelsPerBeat)),
                    std::clamp (owner.rowAt (juce::roundToInt (e.position.y)),
                                0, static_cast<int> (project.tracks.size()) - 1));
            shiftClickedTimeArea = false;
            notifyAction ("Clip selected", icons::Icon::Pointer, false, 650);
            mode = Mode::None;
            movePreviewActive = false;
            curAudioClipId = -1;
            repaint();
            return;
        }
        if (mode == Mode::CtrlPending)
        {
            if (pendingSelection.clipId >= 0)
            {
                toggleClipSelection (pendingSelection);
                notifyAction ("Selection updated", icons::Icon::SelectRegion, false, 650);
            }
            else
                notifyAction ("Selection retained", icons::Icon::SelectRegion, false, 650);
            mode = Mode::None;
            movePreviewActive = false;
            multiDragSources.clear();
            multiMovePreviewItems.clear();
            multiDragAnchorTrackIndex = -1;
            curAudioClipId = -1;
            repaint();
            return;
        }

        if ((mode == Mode::Resize || mode == Mode::ResizeLeft)
            && e.getDistanceFromDragStart() >= 4.0f)
        {
            auto* track = project.track (curTrack);
            if (track != nullptr)
            {
                if (curAudioClipId >= 0)
                {
                    auto* clip = track->findAudioClip (curAudioClipId);
                    if (clip != nullptr && ! resizeReplacedContent)
                    {
                        if (mode == Mode::Resize)
                        {
                            for (const auto& adjacent : track->audioClips)
                                if (adjacent->id != curAudioClipId
                                    && std::abs (adjacent->start - clip->end()) < 1.0e-7)
                                {
                                    project.joinAudioClips (curTrack, curAudioClipId, adjacent->id);
                                    break;
                                }
                        }
                        else
                        {
                            for (const auto& adjacent : track->audioClips)
                                if (adjacent->id != curAudioClipId
                                    && std::abs (adjacent->end() - clip->start) < 1.0e-7)
                                {
                                    project.joinAudioClips (curTrack, adjacent->id, curAudioClipId);
                                    break;
                                }
                        }
                    }
                }
                else if (curClip >= 0)
                {
                    auto* clip = track->find (curClip);
                    if (clip != nullptr && ! resizeReplacedContent)
                    {
                        if (mode == Mode::Resize)
                        {
                            for (const auto& adjacent : track->clips)
                                if (adjacent->id != curClip
                                    && std::abs (adjacent->start - clip->end()) < 1.0e-7)
                                {
                                    project.joinMidiClips (curTrack, curClip, adjacent->id);
                                    break;
                                }
                        }
                        else
                        {
                            for (const auto& adjacent : track->clips)
                                if (adjacent->id != curClip
                                    && std::abs (adjacent->end() - clip->start) < 1.0e-7)
                                {
                                    project.joinMidiClips (curTrack, adjacent->id, curClip);
                                    break;
                                }
                        }
                    }
                }
            }
        }

        if (mode == Mode::Move && draggedAudioExternalHover && owner.onAudioDropHover)
        {
            owner.onAudioDropHover ({}, {}, false);
            draggedAudioExternalHover = false;
        }
        if (mode == Mode::Move && e.getDistanceFromDragStart() >= 4.0f
            && draggedAudioFile.existsAsFile() && multiDragSources.empty()
            && owner.onAudioDropIntercept
            && owner.onAudioDropIntercept (draggedAudioFile, e.getScreenPosition()))
        {
            mode = Mode::None;
            dragActive = false;
            movePreviewActive = false;
            draggedAudioFile = {};
            curAudioClipId = -1;
            updateCursor (e.position);
            notifyAction ("Loaded into instrument", icons::Icon::Pointer, false, 800);
            repaint();
            return;
        }

        bool moveFailed = false;
        bool editEndedAfterRollback = false;
        if (mode == Mode::Move && e.getDistanceFromDragStart() >= 4.0f
            && ! project.tracks.empty())
        {
            updateMovePreview (e.position, e.mods);
            if (! multiDragSources.empty())
            {
                if (! movePreviewAllowed || multiMovePreviewItems.size() != multiDragSources.size())
                    moveFailed = true;
                else
                {
                    bool unchangedPlacement = true;
                    for (std::size_t i = 0; i < multiDragSources.size() && unchangedPlacement; ++i)
                        unchangedPlacement = multiMovePreviewItems[i].trackIndex == multiDragSources[i].trackIndex
                            && std::abs (multiMovePreviewItems[i].start - multiDragSources[i].start) <= 1.0e-9;
                    if (! unchangedPlacement)
                    {
                        bool changed = false;
                        if (! movePreviewIsCopy)
                        {
                            for (const auto& source : multiDragSources)
                            {
                                const auto* track = project.track (source.selection.trackId);
                                const bool exists = track != nullptr && (source.selection.audio
                                    ? track->findAudioClip (source.selection.clipId) != nullptr
                                    : track->find (source.selection.clipId) != nullptr);
                                if (! exists)
                                    continue;

                                if (source.selection.audio)
                                    project.deleteAudioClip (source.selection.trackId, source.selection.clipId);
                                else
                                    project.deleteClip (source.selection.trackId, source.selection.clipId);
                                changed = true;
                            }
                        }

                        std::vector<ClipSelection> copies;
                        for (std::size_t i = 0; i < multiDragSources.size() && ! moveFailed; ++i)
                        {
                            const auto& source = multiDragSources[i];
                            const auto& preview = multiMovePreviewItems[i];
                            const int targetTrackId = project.tracks[static_cast<std::size_t> (preview.trackIndex)]->id;
                            const int newId = source.selection.audio
                                ? (movePreviewIsCopy
                                    ? project.copyAudioClip (*source.audioClip, targetTrackId, preview.start)
                                    : project.copyAudioClipReplacingRange (
                                        *source.audioClip, targetTrackId, preview.start))
                                : (movePreviewIsCopy
                                    ? project.copyClip (*source.midiClip, targetTrackId, preview.start)
                                    : project.copyClipReplacingRange (
                                        *source.midiClip, targetTrackId, preview.start));
                            if (newId < 0)
                            {
                                moveFailed = true;
                                break;
                            }
                            copies.push_back ({ targetTrackId, newId, source.selection.audio });
                            changed = true;
                        }

                        if (moveFailed && changed)
                        {
                            project.endEdit();
                            project.undo();
                            editEndedAfterRollback = true;
                        }
                        else if (! moveFailed)
                        {
                            selectedClips = std::move (copies);
                            selectionAnchor = selectedClips.front();
                            hasRangeSelection = false;
                            setProjectSelection (selectedClips.back());
                            updateRangeFromSelection (true);
                        }
                    }
                }
            }
            else
            {
                updateMovePreview (e.position, e.mods);
                if (! movePreviewAllowed)
                {
                    moveFailed = true;
                }
                const int trackId = project.tracks[static_cast<std::size_t> (movePreviewTrackIndex)]->id;
                const bool copy = movePreviewIsCopy;
                int newId = -1;
                if (! moveFailed && curAudioClipId >= 0)
                    newId = copy ? project.copyAudioClip (curTrack, curAudioClipId, trackId, movePreviewStart)
                                 : project.moveAudioClip (curTrack, curAudioClipId, trackId, movePreviewStart);
                else if (! moveFailed)
                    newId = copy ? project.copyClip (curTrack, curClip, trackId, movePreviewStart)
                                 : project.moveClip (curTrack, curClip, trackId, movePreviewStart);

                if (newId >= 0)
                {
                    curTrack = trackId;
                    if (curAudioClipId >= 0)
                        curAudioClipId = newId;
                    else
                        curClip = newId;
                    selectedClips = { { trackId, newId, curAudioClipId >= 0 } };
                    selectionAnchor = selectedClips.front();
                    hasRangeSelection = false;
                    setProjectSelection (selectionAnchor);
                    movePreviewIsCopy = copy;
                }
                else
                {
                    moveFailed = true;
                }
            }
        }

        if (mode == Mode::RangeSelect && clipMarqueeSelection)
        {
            const double start = std::min (rangeStartBeat, rangeEndBeat);
            const double end = std::max (rangeStartBeat, rangeEndBeat);
            const int firstTrack = std::min (rangeStartTrack, rangeEndTrack);
            const int lastTrack = std::max (rangeStartTrack, rangeEndTrack);
            for (int row = firstTrack; row <= lastTrack
                 && row < static_cast<int> (project.tracks.size()); ++row)
            {
                const auto* track = project.tracks[static_cast<std::size_t> (row)].get();
                if (track == nullptr || track->frozen)
                    continue;

                const auto addIfIntersecting = [this, track, start, end] (
                    int clipId, bool audio, double clipStart, double clipEnd)
                {
                    if (clipStart >= end || clipEnd <= start)
                        return;
                    const bool alreadySelected = std::any_of (
                        selectedClips.begin(), selectedClips.end(),
                        [trackId = track->id, clipId, audio] (const auto& selected)
                        {
                            return selected.trackId == trackId && selected.clipId == clipId
                                && selected.audio == audio;
                        });
                    if (! alreadySelected)
                        selectedClips.push_back ({ track->id, clipId, audio });
                };
                if (track->type == roll::TrackType::Audio)
                    for (const auto& clip : track->audioClips)
                        addIfIntersecting (clip->id, true, clip->start, clip->end());
                else
                    for (const auto& clip : track->clips)
                        addIfIntersecting (clip->id, false, clip->start, clip->end());
            }

            expandLinkedClipSelection (selectedClips);
            if (! selectedClips.empty())
            {
                if (selectionAnchor.trackId < 0)
                    selectionAnchor = selectedClips.front();
                setProjectSelection (selectedClips.back());
            }
            clipMarqueeSelection = false;
        }

        if (mode != Mode::RangeSelect && e.getDistanceFromDragStart() < 4.0f)
            notifyAction ("Clip selected", icons::Icon::Pointer, false, 650);
        else if (timeStretchRejected)
            notifyAction ("Time-stretch would overlap another audio clip.",
                          icons::Icon::Resize, false, 900);
        else if (moveFailed)
            notifyAction ("Could not drop the clip on this track.",
                          icons::Icon::Pointer, false, 900);
        else
            notifyInteraction (false, 700);
        if (mode != Mode::RangeSelect && ! editEndedAfterRollback)
            project.endEdit();
        mode = Mode::None;
        movePreviewActive = false;
        multiDragSources.clear();
        multiMovePreviewItems.clear();
        multiDragAnchorTrackIndex = -1;
        resizeTrackSnapshot.reset();
        resizeReplacedContent = false;
        timeStretchRejected = false;
        updateCursor (e.position);
        curAudioClipId = -1;
        origMidiSlipNotes.clear();
        midiSlipDeltaBeats = 0.0;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (owner.automationMode)
            return;

        const auto h = hit (e.position);
        if (h.frozenClip != nullptr)
            return;
        if (h.audioClip != nullptr)
        {
            const int trackId = project.tracks[static_cast<size_t> (h.trackIndex)]->id;
            project.selectAudioClip (trackId, h.audioClip->id);
            if (owner.onAudioClipDoubleClicked)
                owner.onAudioClipDoubleClicked (trackId, h.audioClip->id);
            return;
        }
        if (h.trackIndex < 0 || h.clip != nullptr) return;
        const int trackId = project.tracks[static_cast<size_t> (h.trackIndex)]->id;
        const double start = std::floor ((e.position.x / owner.pixelsPerBeat) / 4.0) * 4.0;
        if (project.tracks[static_cast<size_t> (h.trackIndex)]->type == roll::TrackType::Midi)
            project.addClip (trackId, start, 4.0);                     // 1 bar
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.mods.isCtrlDown())
        {
            const auto viewX = owner.viewport.getViewPosition().x;
            owner.zoomAt (w.deltaY > 0 ? 1.15 : 1.0 / 1.15,
                          e.position.x / owner.pixelsPerBeat,
                          static_cast<int> (std::lround (e.position.x - viewX)));
            return;
        }
        Component::mouseWheelMove (e, w);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        const bool ctrl = k.getModifiers().isCtrlDown() || k.getModifiers().isCommandDown();
        const auto key = juce::CharacterFunctions::toUpperCase (static_cast<juce::juce_wchar> (k.getKeyCode()));
        const bool computerMidiKeyboardEnabled = owner.computerMidiKeyboardEnabledProvider
            && owner.computerMidiKeyboardEnabledProvider();
        auto* t = project.selectedTrack();
        const auto modifiers = k.getModifiers();
        const bool shift = modifiers.isShiftDown();
        const bool alt = modifiers.isAltDown();
        if (k.isKeyCode (juce::KeyPress::escapeKey))
        {
            if (mode != Mode::None && project.isEditInProgress())
                project.cancelEdit();
            mode = Mode::None;
            dragActive = movePreviewActive = false;
            clipMarqueeSelection = false;
            moveAxisLock = MoveAxisLock::None;
            resizeTrackSnapshot.reset();
            multiDragSources.clear();
            multiMovePreviewItems.clear();
            clearSelection();
            notifyInteraction (false, 0);
            repaint();
            return true;
        }

        if (ctrl && shift && k.isKeyCode (juce::KeyPress::deleteKey))
        {
            if (! hasRangeSelection)
            {
                notifyAction ("Select a time range to delete.", icons::Icon::Pointer, false, 800);
                return true;
            }
            const double start = std::min (rangeStartBeat, rangeEndBeat);
            const double end = std::max (rangeStartBeat, rangeEndBeat);
            if (! project.cutTime (start, end))
                notifyAction ("Could not delete the selected time range.", icons::Icon::Pointer, false, 900);
            else
            {
                selectedClips.clear();
                selectionAnchor = {};
                hasRangeSelection = false;
                setInsertMarker (start);
                notifyAction ("Time deleted across all tracks.", icons::Icon::Pointer, false, 700);
            }
            repaint();
            return true;
        }

        if (! computerMidiKeyboardEnabled
            && ! ctrl && ! k.getModifiers().isAltDown() && ! k.getModifiers().isShiftDown()
            && key == 'A')
        {
            owner.toggleAutomationModeFromKey();
            return true;
        }
        if (owner.automationMode
            && (k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey)))
        {
            const int trackId = owner.automationTargetTrackId >= 0
                ? owner.automationTargetTrackId : project.selectedTrackId;
            if (trackId >= 0)
                project.removeAutomationEnvelope (trackId, owner.automationTarget);
            return true;
        }

        if (ctrl && k.getModifiers().isShiftDown() && key == 'M')
        {
            project.addLocator (owner.snapBeat (owner.activeEditBeat()));
            return true;
        }
        const bool left = k.isKeyCode (juce::KeyPress::leftKey);
        const bool right = k.isKeyCode (juce::KeyPress::rightKey);
        const bool up = k.isKeyCode (juce::KeyPress::upKey);
        const bool down = k.isKeyCode (juce::KeyPress::downKey);
        if (ctrl && shift && key == 'F')
        {
            owner.followPlayback = ! owner.followPlayback;
            owner.followScrollPending = false;
            owner.lastViewportPosition = owner.viewport.getViewPosition();
            notifyAction (owner.followPlayback ? "Follow playhead enabled."
                                               : "Follow playhead paused.",
                          icons::Icon::Pointer, false, 700);
            return true;
        }
        if (! computerMidiKeyboardEnabled && ! ctrl && ! shift && ! alt && key == 'Z')
        {
            if (hasRangeSelection)
                owner.zoomToTimeSelection (std::min (rangeStartBeat, rangeEndBeat),
                                           std::max (rangeStartBeat, rangeEndBeat));
            else
                owner.zoomToProject();
            return true;
        }
        if (! computerMidiKeyboardEnabled && ! ctrl && ! shift && ! alt && key == 'X')
        {
            owner.undoZoom();
            return true;
        }
        if (! computerMidiKeyboardEnabled && ! ctrl && ! shift && ! alt && key == 'W')
        {
            owner.zoomToProject();
            return true;
        }
        if (ctrl && (key == '+' || key == '='))
        {
            owner.zoomAt (1.2, owner.playhead,
                          owner.viewport.getMaximumVisibleWidth() / 2);
            return true;
        }
        if (ctrl && key == '-')
        {
            owner.zoomAt (1.0 / 1.2, owner.playhead,
                          owner.viewport.getMaximumVisibleWidth() / 2);
            return true;
        }
        if (shift && (left || right))
        {
            prepareRangeSelection();
            const double step = owner.gridBeats() > 0.0 ? owner.gridBeats() : owner.lastGridBeat;
            rangeEndBeat = owner.snapBeat (std::max (0.0, rangeEndBeat + (right ? step : -step)));
            if (owner.loopEnabled)
                project.setLoop (std::min (rangeStartBeat, rangeEndBeat),
                                 std::max (rangeStartBeat, rangeEndBeat));
            repaint();
            return true;
        }
        if ((left || right) && ! ctrl)
        {
            const double step = owner.gridBeats() > 0.0 ? owner.gridBeats() : owner.lastGridBeat;
            if (! selectedClips.empty())
            {
                struct NudgeItem
                {
                    int trackId = -1;
                    int clipId = -1;
                    bool audio = false;
                    double start = 0.0;
                    double length = 0.0;
                };

                const double delta = right ? step : -step;
                std::vector<NudgeItem> items;
                items.reserve (selectedClips.size());
                for (const auto& selected : selectedClips)
                {
                    const auto* track = project.track (selected.trackId);
                    if (track == nullptr)
                        continue;

                    if (selected.audio)
                    {
                        const auto* clip = track->findAudioClip (selected.clipId);
                        if (clip != nullptr)
                            items.push_back ({ selected.trackId, selected.clipId, true,
                                               clip->start, clip->lengthBeats });
                    }
                    else
                    {
                        const auto* clip = track->find (selected.clipId);
                        if (clip != nullptr)
                            items.push_back ({ selected.trackId, selected.clipId, false,
                                               clip->start, clip->clip.length() });
                    }
                }

                if (! items.empty())
                {
                    const bool valid = std::all_of (items.begin(), items.end(),
                        [&] (const NudgeItem& item)
                        {
                            const double newStart = item.start + delta;
                            if (newStart < 0.0)
                                return false;
                            const auto* track = project.track (item.trackId);
                            if (track == nullptr)
                                return false;

                            const auto overlaps = [newStart, &item] (double start, double end)
                            {
                                return newStart < end - 1.0e-9
                                    && newStart + item.length > start + 1.0e-9;
                            };

                            if (item.audio)
                            {
                                for (const auto& clip : track->audioClips)
                                    if (clip->id != item.clipId
                                        && ! isClipSelected (item.trackId, clip->id, true)
                                        && overlaps (clip->start, clip->end()))
                                        return false;
                            }
                            else
                            {
                                for (const auto& clip : track->clips)
                                    if (clip->id != item.clipId
                                        && ! isClipSelected (item.trackId, clip->id, false)
                                        && overlaps (clip->start,
                                                     clip->start + clip->clip.length()))
                                        return false;
                            }
                            return true;
                        });

                    if (! valid)
                    {
                        notifyAction ("Selected clips cannot be nudged into occupied space.",
                                      icons::Icon::Pointer, false, 900);
                        return true;
                    }

                    std::stable_sort (items.begin(), items.end(),
                        [right] (const NudgeItem& a, const NudgeItem& b)
                        {
                            return right ? a.start > b.start : a.start < b.start;
                        });
                    project.beginEdit();
                    for (const auto& item : items)
                    {
                        const int movedId = item.audio
                            ? project.moveAudioClip (item.trackId, item.clipId, item.trackId,
                                                     item.start + delta)
                            : project.moveClip (item.trackId, item.clipId, item.trackId,
                                                item.start + delta);
                        if (movedId < 0)
                        {
                            project.cancelEdit();
                            notifyAction ("Could not nudge the selected clips.",
                                          icons::Icon::Pointer, false, 900);
                            return true;
                        }
                    }
                    project.endEdit();
                    repaint();
                    return true;
                }
            }

            const double beat = owner.snapBeat (std::max (0.0, owner.activeEditBeat()
                + (right ? step : -step)));
            setInsertMarker (beat);
            return true;
        }
        if (ctrl && (left || right))
        {
            const double origin = owner.activeEditBeat();
            double target = right ? project.totalBeats : 0.0;
            bool found = false;
            const auto consider = [&] (double beat)
            {
                if (right && beat > origin + 1.0e-9
                    && (! found || beat < target))
                {
                    target = beat;
                    found = true;
                }
                else if (! right && beat < origin - 1.0e-9
                         && (! found || beat > target))
                {
                    target = beat;
                    found = true;
                }
            };
            for (const auto& track : project.tracks)
            {
                if (track->type == roll::TrackType::Audio)
                    for (const auto& clip : track->audioClips)
                    {
                        consider (clip->start);
                        consider (clip->end());
                    }
                else
                    for (const auto& clip : track->clips)
                    {
                        consider (clip->start);
                        consider (clip->end());
                    }
            }
            for (const auto& locator : project.locators)
                consider (locator.beat);
            setInsertMarker (target);
            return true;
        }
        if ((ctrl || shift) && (up || down))
        {
            if (project.tracks.empty())
                return true;
            const int currentRow = project.trackIndex (project.selectedTrackId);
            const int targetRow = std::clamp (currentRow + (up ? -1 : 1), 0,
                                              static_cast<int> (project.tracks.size()) - 1);
            if (targetRow >= 0 && targetRow < static_cast<int> (project.tracks.size()))
            {
                const int targetTrackId = project.tracks[static_cast<std::size_t> (targetRow)]->id;
                if (shift)
                {
                    const int anchor = owner.trackSelectionAnchorId >= 0
                        ? owner.trackSelectionAnchorId : project.selectedTrackId;
                    project.selectTrackRange (anchor, targetTrackId, false);
                    owner.trackSelectionAnchorId = anchor;
                }
                else
                {
                    project.selectTrack (targetTrackId);
                    owner.trackSelectionAnchorId = targetTrackId;
                }
                owner.viewport.setViewPosition (
                    owner.viewport.getViewPositionX(),
                    std::max (0, owner.rowTop (targetRow) - 24));
                owner.syncPositions();
            }
            return true;
        }
        if (ctrl && key == 'A')
        {
            selectAll();
            return true;
        }
        if (! ctrl && ! shift && ! alt && k.isKeyCode (juce::KeyPress::F2Key))
        {
            renameFocusedClip();
            return true;
        }
        if (ctrl && key == '3')
        {
            owner.toggleTripletGrid();
            return true;
        }
        if (ctrl && key == 'G')
        {
            if (k.getModifiers().isShiftDown())
            {
                if (t != nullptr && t->type == roll::TrackType::Group)
                    project.ungroupTrack (t->id);
            }
            else if (project.groupTracks (project.selectedTrackIds) < 0)
            {
                int selectedGroupId = -1;
                int groupCount = 0;
                for (const int id : project.selectedTrackIds)
                    if (const auto* candidate = project.track (id);
                        candidate != nullptr && candidate->type == roll::TrackType::Group)
                    {
                        selectedGroupId = candidate->id;
                        ++groupCount;
                    }
                if (groupCount == 1 && selectedGroupId > 0)
                    project.addTracksToGroup (project.selectedTrackIds, selectedGroupId);
            }
            return true;
        }
        if (ctrl && key == '1')
        {
            const double current = owner.gridBeats() > 0.0 ? owner.gridBeats() : owner.lastGridBeat;
            owner.setGridBeat (std::max (1.0 / 64.0, current * 0.5));
            return true;
        }
        if (ctrl && key == '2')
        {
            const double current = owner.gridBeats() > 0.0 ? owner.gridBeats() : owner.lastGridBeat;
            owner.setGridBeat (std::min (4.0, current * 2.0));
            return true;
        }
        if (ctrl && key == '5')
        {
            owner.setAdaptiveGrid (! owner.adaptiveGridEnabled);
            return true;
        }
        if (ctrl && key == '4')
        {
            owner.setGridBeat (owner.gridBeats() > 0.0 ? 0.0 : owner.lastGridBeat);
            return true;
        }
        if (ctrl && shift && key == 'X')
        {
            if (! hasRangeSelection)
            {
                notifyAction ("Select a time range to cut.", icons::Icon::Cut, false, 800);
                return true;
            }
            const double start = std::min (rangeStartBeat, rangeEndBeat);
            const double end = std::max (rangeStartBeat, rangeEndBeat);
            if (end <= start || ! copySelection (false, true, true))
                return true;
            if (! project.cutTime (start, end))
            {
                notifyAction ("Could not cut time across all tracks.", icons::Icon::Cut, false, 900);
                return true;
            }
            selectedClips.clear();
            selectionAnchor = {};
            hasRangeSelection = false;
            setInsertMarker (start);
            notifyAction ("Time cut across all tracks.", icons::Icon::Cut, false, 700);
            repaint();
            return true;
        }
        if (ctrl && shift && key == 'V')
        {
            if (! clipboardGlobalTime || clipboardDuration <= 0.0)
            {
                notifyAction ("Copy a time range before Paste Time.", icons::Icon::Pointer, false, 900);
                return true;
            }
            return pasteClipboardAt (owner.activeEditBeat(), true);
        }
        if (ctrl && shift && key == 'D')
        {
            if (! hasRangeSelection)
            {
                notifyAction ("Select a time range to duplicate.", icons::Icon::Pointer, false, 800);
                return true;
            }
            const double start = std::min (rangeStartBeat, rangeEndBeat);
            const double end = std::max (rangeStartBeat, rangeEndBeat);
            if (end <= start || ! copySelection (false, true, true))
                return true;
            return pasteClipboardAt (end, true);
        }
        if (ctrl && key == 'I')
        {
            const double start = owner.activeEditBeat();
            const double length = hasRangeSelection
                ? std::abs (rangeEndBeat - rangeStartBeat) : 4.0;
            if (! project.insertSilence (start, length))
            {
                notifyAction ("Could not insert silence at this position.", icons::Icon::Pointer, false, 900);
                return true;
            }
            setInsertMarker (start + length);
            notifyAction ("Silence inserted across all tracks.", icons::Icon::Pointer, false, 700);
            repaint();
            return true;
        }

        if (! ctrl && ! modifiers.isAltDown() && ! modifiers.isShiftDown()
            && key == 'S'
            && (! owner.computerMidiKeyboardEnabledProvider
                || ! owner.computerMidiKeyboardEnabledProvider())
            && t != nullptr)
        {
            project.setTrackSolo (t->id, ! t->solo, false);
            return true;
        }

        if (k.getTextCharacter() == '0' && ! modifiers.isCtrlDown() && ! modifiers.isCommandDown()
            && ! modifiers.isAltDown() && ! modifiers.isShiftDown())
        {
            if (! selectedClips.empty())
            {
                bool hasClip = false;
                bool shouldEnable = false;
                for (const auto& selected : selectedClips)
                {
                    const auto* track = project.track (selected.trackId);
                    if (track == nullptr)
                        continue;
                    if (selected.audio)
                    {
                        const auto* clip = track->findAudioClip (selected.clipId);
                        if (clip == nullptr)
                            continue;
                        hasClip = true;
                        shouldEnable |= ! clip->enabled;
                    }
                    else
                    {
                        const auto* clip = track->find (selected.clipId);
                        if (clip == nullptr)
                            continue;
                        hasClip = true;
                        shouldEnable |= ! clip->enabled;
                    }
                }

                if (hasClip)
                {
                    project.beginEdit();
                    for (const auto& selected : selectedClips)
                        project.setClipEnabled (selected.trackId, selected.clipId,
                                                selected.audio, shouldEnable);
                    project.endEdit();
                    return true;
                }
            }

            if (project.selectedTrackIds.size() > 1)
            {
                std::vector<roll::Track*> selectedTracks;
                for (const int trackId : project.selectedTrackIds)
                    if (auto* selectedTrack = project.track (trackId))
                        selectedTracks.push_back (selectedTrack);
                if (! selectedTracks.empty())
                {
                    const bool shouldMute = std::any_of (selectedTracks.begin(), selectedTracks.end(),
                        [] (const auto* selectedTrack) { return ! selectedTrack->mute; });
                    project.beginEdit();
                    for (auto* selectedTrack : selectedTracks)
                        selectedTrack->mute = shouldMute;
                    project.notifyMixer();
                    project.endEdit();
                    return true;
                }
            }

            if (t != nullptr && project.selectedAudioClipId >= 0)
                if (auto* clip = t->findAudioClip (project.selectedAudioClipId))
                {
                    project.setClipEnabled (t->id, clip->id, true, ! clip->enabled);
                    return true;
                }

            if (t != nullptr)
                if (auto* clip = project.selectedClip())
                {
                    project.setClipEnabled (t->id, clip->id, false, ! clip->enabled);
                    return true;
                }
            if (t != nullptr)
            {
                project.beginEdit();
                t->mute = ! t->mute;
                project.notifyMixer();
                project.endEdit();
                return true;
            }
            return false;
        }

        if (k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey))
        {
            if (! selectedClips.empty())
            {
                deleteSelectedClips();
                return true;
            }
            if (hasRangeSelection)
            {
                deleteRangeSelection();
                return true;
            }
            if (t != nullptr && project.selectedAudioClipId >= 0)
            {
                project.deleteAudioClip (t->id, project.selectedAudioClipId);
                return true;
            }
            if (t != nullptr && t->find (project.selectedClipId) != nullptr) { project.deleteClip (t->id, project.selectedClipId); return true; }
            if (project.selectedTrackIds.size() > 1)
            {
                auto tracksToDelete = project.selectedTrackIds;
                std::stable_sort (tracksToDelete.begin(), tracksToDelete.end(),
                    [this] (int a, int b) { return project.trackIndex (a) > project.trackIndex (b); });
                for (const int trackId : tracksToDelete)
                    if (project.tracks.size() > 1 && project.track (trackId) != nullptr)
                        project.removeTrack (trackId);

                if (std::any_of (tracksToDelete.begin(), tracksToDelete.end(),
                                 [this] (int trackId) { return project.track (trackId) != nullptr; }))
                    notifyAction ("The project must contain at least one track.", icons::Icon::Pointer, false, 1200);
                return true;
            }
            if (t != nullptr)
            {
                project.removeTrack (t->id);
                return true;
            }
            return false;
        }

        if (ctrl && key == 'D')
        {
            if (hasRangeSelection
                || (! selectedClips.empty()
                    && (project.selectedClipId >= 0 || project.selectedAudioClipId >= 0)))
            {
                duplicateSelectedClips();
                return true;
            }
            if (project.selectedTrackId > 0 && owner.onTrackDuplicateRequested)
            {
                owner.onTrackDuplicateRequested (project.selectedTrackId);
                return true;
            }
            return false;
        }

        if (ctrl && key == 'C')
            return copySelection (false);
        if (ctrl && key == 'X')
            return copySelection (true);
        if (ctrl && key == 'V')
            return pasteClipboard();

        if (ctrl && key == 'J')
        {
            if (! hasRangeSelection || owner.onConsolidateRequested == nullptr)
                return false;
            owner.onConsolidateRequested (std::min (rangeStartBeat, rangeEndBeat),
                                          std::max (rangeStartBeat, rangeEndBeat),
                                          std::min (rangeStartTrack, rangeEndTrack),
                                          std::max (rangeStartTrack, rangeEndTrack));
            return true;
        }

        if (ctrl && k.getModifiers().isShiftDown() && key == 'K')
        {
            if (! hasRangeSelection)
                return false;
            const double start = std::min (rangeStartBeat, rangeEndBeat);
            const double end = std::max (rangeStartBeat, rangeEndBeat);
            const int first = std::min (rangeStartTrack, rangeEndTrack);
            const int last = std::max (rangeStartTrack, rangeEndTrack);
            project.beginEdit();
            bool changed = false;
            for (int row = first; row <= last && row < static_cast<int> (project.tracks.size()); ++row)
            {
                const auto* track = project.tracks[static_cast<std::size_t> (row)].get();
                if (project.cropRange (track->id, start, end))
                    changed = true;
            }
            project.endEdit();
            if (changed)
            {
                notifyAction ("Selection cut", icons::Icon::Cut, false, 700);
                return true;
            }
        }

        if (ctrl && alt && key == 'F')
        {
            if (! applyFadesToSelection())
                notifyAction ("Select audio clips or a time range to create fades.",
                              icons::Icon::Pointer, false, 900);
            return true;
        }
        if (! ctrl && ! alt && ! shift && key == 'R')
        {
            if (! reverseAudioSelection())
                notifyAction ("Select audio clips or a time range to reverse.",
                              icons::Icon::Pointer, false, 900);
            return true;
        }

        if (ctrl && key == 'Z' && ! k.getModifiers().isShiftDown())
        {
            project.undo();
            return true;
        }
        if (ctrl && (key == 'Y' || (key == 'Z' && k.getModifiers().isShiftDown())))
        {
            project.redo();
            return true;
        }

        if (ctrl && key == 'L')
        {
            if (selectedClips.empty() && ! hasRangeSelection)
                return false;

            double start = std::min (rangeStartBeat, rangeEndBeat);
            double end = std::max (rangeStartBeat, rangeEndBeat);
            if (! selectedClips.empty())
                getSelectedClipBounds (start, end);
            if (end <= start)
                return true;

            project.setLoop (start, end);
            if (owner.onLoopToggleRequested)
                owner.onLoopToggleRequested (true);
            return true;
        }

        if (ctrl && key == 'E')
        {
            if (hasRangeSelection)
            {
                const double start = std::min (rangeStartBeat, rangeEndBeat);
                const double end = std::max (rangeStartBeat, rangeEndBeat);
                const int first = std::clamp (std::min (rangeStartTrack, rangeEndTrack), 0,
                                              std::max (0, static_cast<int> (project.tracks.size()) - 1));
                const int last = std::clamp (std::max (rangeStartTrack, rangeEndTrack), first,
                                             std::max (0, static_cast<int> (project.tracks.size()) - 1));
                if (end > start && ! project.tracks.empty())
                {
                    project.beginEdit();
                    bool changed = false;
                    for (int row = first; row <= last; ++row)
                    {
                        auto& track = *project.tracks[static_cast<std::size_t> (row)];
                        if (track.frozen)
                            continue;
                        if (track.type == roll::TrackType::Audio)
                        {
                            std::vector<int> ids;
                            for (const auto& clip : track.audioClips)
                                if (clip->start < end && clip->end() > start)
                                    ids.push_back (clip->id);
                            for (int id : ids)
                            {
                                auto* clip = track.findAudioClip (id);
                                if (clip == nullptr)
                                    continue;
                                if (start > clip->start && start < clip->end())
                                {
                                    id = project.splitAudioClip (track.id, id, start);
                                    if (id < 0)
                                        continue;
                                    changed = true;
                                    clip = track.findAudioClip (id);
                                }
                                if (clip != nullptr && end > clip->start && end < clip->end())
                                    changed |= project.splitAudioClip (track.id, id, end) >= 0;
                            }
                        }
                        else
                        {
                            std::vector<int> ids;
                            for (const auto& clip : track.clips)
                                if (clip->start < end && clip->end() > start)
                                    ids.push_back (clip->id);
                            for (int id : ids)
                            {
                                auto* clip = track.find (id);
                                if (clip == nullptr)
                                    continue;
                                if (start > clip->start && start < clip->end())
                                {
                                    id = project.splitClip (track.id, id, start);
                                    if (id < 0)
                                        continue;
                                    changed = true;
                                    clip = track.find (id);
                                }
                                if (clip != nullptr && end > clip->start && end < clip->end())
                                    changed |= project.splitClip (track.id, id, end) >= 0;
                            }
                        }
                    }
                    if (changed)
                        project.endEdit();
                    else
                        project.cancelEdit();
                }
            }
            else if (! selectedClips.empty())
            {
                const double splitBeat = owner.activeEditBeat();
                project.beginEdit();
                bool changed = false;
                for (const auto& selected : selectedClips)
                    changed |= selected.audio
                        ? project.splitAudioClip (selected.trackId, selected.clipId, splitBeat) >= 0
                        : project.splitClip (selected.trackId, selected.clipId, splitBeat) >= 0;
                if (changed)
                    project.endEdit();
                else
                    project.cancelEdit();
            }
            else if (t != nullptr && project.selectedAudioClipId >= 0)
                project.splitAudioClip (t->id, project.selectedAudioClipId, owner.activeEditBeat());
            else if (t != nullptr && project.selectedClipId >= 0)
                project.splitClip (t->id, project.selectedClipId, owner.activeEditBeat());
            return true;
        }

        if (up || down)
        {
            const int idx = project.trackIndex (project.selectedTrackId) + (k.isKeyCode (juce::KeyPress::upKey) ? -1 : 1);
            if (idx >= 0 && idx < static_cast<int> (project.tracks.size())) project.selectTrack (project.tracks[static_cast<size_t> (idx)]->id);
            return true;
        }

        const auto ch = k.getTextCharacter();
        if (! ctrl && (ch == '+' || ch == '=')) { owner.zoom (1.25);       return true; }
        if (! ctrl && (ch == '-' || ch == '_')) { owner.zoom (1.0 / 1.25); return true; }
        if (k.isKeyCode (juce::KeyPress::homeKey)) { if (owner.onSeek) owner.onSeek (0.0); return true; }
        return false;
    }

private:
    static const roll::AutomationEnvelope* findEnvelope (
        const roll::Track& track, const roll::AutomationTarget& target)
    {
        const auto found = std::find_if (track.automation.begin(), track.automation.end(),
            [&target] (const auto& envelope) { return envelope.target == target; });
        return found == track.automation.end() ? nullptr : &*found;
    }

    void drawAutomationEnvelope (juce::Graphics& g, int row, const roll::Track& track,
                                 const roll::AutomationEnvelope& envelope, bool selected)
    {
        if (envelope.points.empty())
            return;

        const auto [minimum, maximum] = roll::automationValueRange (envelope.target.type);
        if (maximum <= minimum)
            return;
        const float top = static_cast<float> (owner.rowTop (row) + 7);
        const float height = static_cast<float> (std::max (10, owner.rowHeight (row) - 14));
        const auto valueY = [=] (double value)
        {
            const double proportion = (value - minimum) / (maximum - minimum);
            return top + height * static_cast<float> (1.0 - std::clamp (proportion, 0.0, 1.0));
        };

        juce::Path path;
        const auto& points = envelope.points;
        if (points.size() == 1)
        {
            const float y = valueY (points.front().value);
            path.startNewSubPath (0.0f, y);
            path.lineTo (static_cast<float> (getWidth()), y);
        }
        else
        {
            path.startNewSubPath (static_cast<float> (points.front().beat * owner.pixelsPerBeat),
                                  valueY (points.front().value));
            for (std::size_t i = 1; i < points.size(); ++i)
            {
                const float x = static_cast<float> (points[i].beat * owner.pixelsPerBeat);
                if (envelope.target.type == roll::AutomationParameterType::Mute
                    || envelope.target.type == roll::AutomationParameterType::DeviceOn)
                    path.lineTo (x, valueY (points[i - 1].value));
                path.lineTo (x, valueY (points[i].value));
            }
        }

        const auto strokeColour = selected
            ? theme::accent()
            : colourFor (track).brighter (0.65f).withAlpha (0.58f);
        if (selected)
        {
            juce::Path fillPath (path);
            const float bottomY = top + height;
            if (points.size() == 1)
            {
                fillPath.lineTo (static_cast<float> (getWidth()), bottomY);
                fillPath.lineTo (0.0f, bottomY);
            }
            else
            {
                fillPath.lineTo (static_cast<float> (points.back().beat * owner.pixelsPerBeat), bottomY);
                fillPath.lineTo (static_cast<float> (points.front().beat * owner.pixelsPerBeat), bottomY);
            }
            fillPath.closeSubPath();
            g.setColour (strokeColour.withAlpha (0.11f));
            g.fillPath (fillPath);
        }

        if (mode == Mode::AutomationEdit && automationEditTrackId == track.id
            && automationEditEnvelope.target == envelope.target
            && automationPointIndex >= 0
            && automationPointIndex < static_cast<int> (points.size()))
        {
            const float activeX = static_cast<float> (
                points[static_cast<std::size_t> (automationPointIndex)].beat * owner.pixelsPerBeat);
            g.setColour (theme::accent().withAlpha (0.28f));
            g.drawVerticalLine (juce::roundToInt (activeX), top - 3.0f, top + height + 3.0f);
        }

        g.setColour (strokeColour);
        g.strokePath (path, juce::PathStrokeType (
            selected ? 2.6f : 1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        g.setColour (selected ? theme::ThemeColors::text_primary : theme::text().withAlpha (0.72f));
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const auto& point = points[i];
            const float x = static_cast<float> (point.beat * owner.pixelsPerBeat);
            const float y = valueY (point.value);
            const bool isActivePoint = mode == Mode::AutomationEdit
                && automationEditTrackId == track.id
                && automationEditEnvelope.target == envelope.target
                && static_cast<int> (i) == automationPointIndex;
            if (isActivePoint)
            {
                g.setColour (theme::accent().withAlpha (0.35f));
                g.fillEllipse (x - 7.0f, y - 7.0f, 14.0f, 14.0f);
                g.setColour (theme::ThemeColors::text_primary);
            }
            const float size = isActivePoint ? 9.0f : (selected ? 8.0f : 5.0f);
            g.fillEllipse (x - size * 0.5f, y - size * 0.5f, size, size);
        }
        juce::String label;
        switch (envelope.target.type)
        {
            case roll::AutomationParameterType::Volume: label = "Volume"; break;
            case roll::AutomationParameterType::Pan: label = "Pan"; break;
            case roll::AutomationParameterType::Mute: label = "Mute"; break;
            case roll::AutomationParameterType::SendLevel:
                if (const auto* destination = project.track (envelope.target.sendTargetTrackId))
                    label = "Send " + juce::String::fromUTF8 (destination->name.c_str());
                else
                    label = "Send";
                break;
            case roll::AutomationParameterType::PluginParameter:
                label = juce::String::fromUTF8 (envelope.target.parameterName.c_str());
                break;
            case roll::AutomationParameterType::DeviceOn:
                label = juce::String::fromUTF8 (envelope.target.parameterName.c_str());
                if (label.isEmpty())
                    label = "Device On";
                break;
            case roll::AutomationParameterType::AudioClipGain: label = "Clip Gain"; break;
            case roll::AutomationParameterType::AudioClipPitch: label = "Clip Pitch"; break;
            case roll::AutomationParameterType::AudioClipFadeIn: label = "Fade In"; break;
            case roll::AutomationParameterType::AudioClipFadeOut: label = "Fade Out"; break;
        }
        if (label.isNotEmpty())
        {
            const float x = static_cast<float> (points.front().beat * owner.pixelsPerBeat) + 7.0f;
            const float y = valueY (points.front().value) - 16.0f;
            const auto labelBounds = juce::Rectangle<float> (x, y, 108.0f, 14.0f);
            g.setColour (theme::panel().withAlpha (0.9f));
            g.fillRoundedRectangle (labelBounds, 3.0f);
            g.setColour (selected ? theme::accent() : theme::text().withAlpha (0.8f));
            g.setFont (theme::fontOptions (9.5f));
            g.drawText (label, labelBounds.reduced (3.0f, 0.0f),
                        juce::Justification::centredLeft, true);
        }

        if (mode == Mode::AutomationEdit && automationEditTrackId == track.id
            && automationEditEnvelope.target == envelope.target
            && automationPointIndex >= 0
            && automationPointIndex < static_cast<int> (points.size())
            && automationPointValueText.isNotEmpty())
        {
            const auto& point = points[static_cast<std::size_t> (automationPointIndex)];
            const float width = std::clamp (
                static_cast<float> (automationPointValueText.length()) * 6.5f + 12.0f,
                58.0f, 150.0f);
            const float valueTooltipHeight = 18.0f;
            const float x = std::clamp (
                static_cast<float> (point.beat * owner.pixelsPerBeat) + 9.0f,
                2.0f, std::max (2.0f, static_cast<float> (getWidth()) - width - 2.0f));
            const float y = std::clamp (
                valueY (point.value) - valueTooltipHeight - 5.0f,
                static_cast<float> (owner.rowTop (row) + 2),
                static_cast<float> (owner.rowTop (row) + owner.rowHeight (row))
                    - valueTooltipHeight - 2.0f);
            const auto valueBounds = juce::Rectangle<float> (
                x, y, width, valueTooltipHeight);
            g.setColour (theme::panel().withAlpha (0.96f));
            g.fillRoundedRectangle (valueBounds, 4.0f);
            g.setColour (theme::accent());
            g.drawRoundedRectangle (valueBounds, 4.0f, 1.0f);
            g.setColour (theme::text());
            g.setFont (Fonts::mono (10.5f));
            g.drawText (automationPointValueText, valueBounds.reduced (5.0f, 0.0f),
                        juce::Justification::centred, true);
        }
    }

    double automationBeatAt (const juce::MouseEvent& e) const
    {
        const double rawBeat = std::max (0.0, static_cast<double> (e.position.x) / owner.pixelsPerBeat);
        return e.mods.isAltDown() || owner.gridBeats() <= 0.0 ? rawBeat : owner.snapBeat (rawBeat);
    }

    double automationValueAtY (int row, float y) const
    {
        const auto [minimum, maximum] = roll::automationValueRange (owner.automationTarget.type);
        const float top = static_cast<float> (owner.rowTop (row) + 7);
        const float height = static_cast<float> (std::max (10, owner.rowHeight (row) - 14));
        const double proportion = std::clamp (1.0 - (static_cast<double> (y) - top) / height, 0.0, 1.0);
        double value = minimum + proportion * (maximum - minimum);
        if (owner.automationTarget.type == roll::AutomationParameterType::Mute
            || owner.automationTarget.type == roll::AutomationParameterType::DeviceOn)
            value = value >= 0.5 ? 1.0 : 0.0;
        return value;
    }

    void beginAutomationEdit (const juce::MouseEvent& e, int row)
    {
        automationEditRow = row;
        automationEditTrackId = row == static_cast<int> (project.tracks.size())
            ? 0 : project.tracks[static_cast<std::size_t> (row)]->id;
        auto* track = automationEditTrackId == 0 ? project.masterTrack.get()
                                                  : project.track (automationEditTrackId);
        if (track == nullptr)
        {
            automationEditTrackId = -1;
            return;
        }

        if (owner.automationTarget.type == roll::AutomationParameterType::PluginParameter
            || owner.automationTarget.type == roll::AutomationParameterType::DeviceOn)
        {
            const auto choices = owner.automationParametersProvider
                ? owner.automationParametersProvider (automationEditTrackId)
                : std::vector<AutomationParameterChoice>();
            const auto match = std::find_if (choices.begin(), choices.end(),
                [this] (const auto& choice) { return choice.target == owner.automationTarget; });
            if (match == choices.end())
            {
                automationEditTrackId = -1;
                notifyAction ("Parameter unavailable on this track",
                              icons::Icon::Automation, false, 1000);
                return;
            }
            owner.automationTarget.currentValue = match->target.currentValue;
        }

        if (automationEditTrackId > 0 && project.selectedTrackId != automationEditTrackId)
            project.selectTrack (automationEditTrackId);
        owner.automationTargetTrackId = automationEditTrackId;
        if (const auto* existing = findEnvelope (*track, owner.automationTarget))
            automationEditEnvelope = *existing;
        else
        {
            automationEditEnvelope = {};
            automationEditEnvelope.target = owner.automationTarget;
            if (owner.automationTarget.type == roll::AutomationParameterType::Volume)
                automationEditEnvelope.target.currentValue = track->volume;
            else if (owner.automationTarget.type == roll::AutomationParameterType::Pan)
                automationEditEnvelope.target.currentValue = track->pan;
            else if (owner.automationTarget.type == roll::AutomationParameterType::Mute)
                automationEditEnvelope.target.currentValue = track->mute ? 1.0 : 0.0;
            else if (owner.automationTarget.type == roll::AutomationParameterType::SendLevel)
            {
                const auto send = std::find_if (track->sends.begin(), track->sends.end(),
                    [this] (const roll::TrackSend& item)
                    {
                        return item.targetTrackId
                            == owner.automationTarget.sendTargetTrackId;
                    });
                automationEditEnvelope.target.currentValue = send != track->sends.end()
                    ? send->gain : 0.0;
            }
        }

        const double beat = automationBeatAt (e);
        const int rowTop = owner.rowTop (row);
        const float rowValueY = static_cast<float> (e.position.y);
        automationPointIndex = -1;
        double nearestDistance = 9.0;
        for (std::size_t i = 0; i < automationEditEnvelope.points.size(); ++i)
        {
            const auto& point = automationEditEnvelope.points[i];
            const auto [minimum, maximum] = roll::automationValueRange (owner.automationTarget.type);
            const float pointY = static_cast<float> (rowTop + 7)
                + static_cast<float> (std::max (10, owner.rowHeight (row) - 14))
                    * static_cast<float> (1.0 - std::clamp ((point.value - minimum) / (maximum - minimum), 0.0, 1.0));
            const double distance = std::hypot (
                static_cast<double> (e.position.x - point.beat * owner.pixelsPerBeat),
                static_cast<double> (rowValueY - pointY));
            if (distance < nearestDistance)
            {
                nearestDistance = distance;
                automationPointIndex = static_cast<int> (i);
            }
        }

        automationPointWasExisting = automationPointIndex >= 0;
        automationSegmentStartIndex = -1;
        automationShiftWasDown = e.mods.isShiftDown();
        automationAxisLock = AutomationAxisLock::None;
        automationDragStartPos = e.position;
        automationDoubleClick = e.getNumberOfClicks() > 1;
        automationWasDragged = false;
        automationDragOrigPoints = automationEditEnvelope.points;

        if (! automationPointWasExisting && e.mods.isShiftDown()
            && ! automationEditEnvelope.points.empty())
        {
            const double rawBeat = std::max (0.0, static_cast<double> (e.position.x) / owner.pixelsPerBeat);
            const auto [minimum, maximum] = roll::automationValueRange (owner.automationTarget.type);
            const double lineValue = roll::automationValueAt (
                automationEditEnvelope, rawBeat, automationEditEnvelope.target.currentValue);
            const float top = static_cast<float> (rowTop + 7);
            const float height = static_cast<float> (std::max (10, owner.rowHeight (row) - 14));
            const float lineY = top + height * static_cast<float> (
                1.0 - std::clamp ((lineValue - minimum) / (maximum - minimum), 0.0, 1.0));
            if (std::abs (e.position.y - lineY) <= 12.0f)
            {
                const auto& pts = automationEditEnvelope.points;
                if (rawBeat <= pts.front().beat)
                    automationPointIndex = 0;
                else if (rawBeat >= pts.back().beat)
                    automationPointIndex = static_cast<int> (pts.size()) - 1;
                else
                {
                    for (std::size_t i = 0; i + 1 < pts.size(); ++i)
                    {
                        if (rawBeat >= pts[i].beat && rawBeat <= pts[i + 1].beat)
                        {
                            automationSegmentStartIndex = static_cast<int> (i);
                            automationPointIndex = static_cast<int> (i);
                            break;
                        }
                    }
                }
            }
        }

        if (! automationPointWasExisting && automationPointIndex < 0
            && automationSegmentStartIndex < 0)
        {
            automationEditEnvelope.points.push_back ({ beat, automationValueAtY (row, e.position.y) });
            automationLastDragBeat = -1.0;
            normalizeAutomationPoints (static_cast<int> (automationEditEnvelope.points.size()) - 1, -1.0);
            automationDragOrigPoints = automationEditEnvelope.points;
        }
        if (automationPointIndex >= 0
            && automationPointIndex < static_cast<int> (automationEditEnvelope.points.size()))
        {
            const auto& active = automationEditEnvelope.points[static_cast<std::size_t> (automationPointIndex)];
            automationLastDragBeat = active.beat;
            automationDragStartPointBeat = active.beat;
            automationDragStartPointValue = active.value;
        }
        else
        {
            automationLastDragBeat = beat;
            automationDragStartPointBeat = beat;
            automationDragStartPointValue = automationValueAtY (row, e.position.y);
        }
        updateAutomationPointValueText();
        mode = Mode::AutomationEdit;
        repaint();
    }

    void normalizeAutomationPoints (int pointIndex, double previousBeat)
    {
        auto& points = automationEditEnvelope.points;
        if (pointIndex < 0 || pointIndex >= static_cast<int> (points.size()))
            return;

        constexpr double beatEps = 1.0e-9;
        constexpr double valueEps = 1.0e-5;
        auto movedPoint = points[static_cast<std::size_t> (pointIndex)];

        struct TaggedPoint
        {
            roll::AutomationPoint point;
            int orderKey = 0; // 0 = before/normal, 1 = movedPoint, -1 = movedPoint before same-beat neighbor
            bool isMoved = false;
        };

        std::vector<TaggedPoint> sameBeatOthers;
        std::vector<TaggedPoint> otherBeatPoints;
        otherBeatPoints.reserve (points.size());

        for (int i = 0; i < static_cast<int> (points.size()); ++i)
        {
            if (i == pointIndex)
                continue;
            const auto& p = points[static_cast<std::size_t> (i)];
            if (std::abs (p.beat - movedPoint.beat) < beatEps)
            {
                if (std::abs (p.value - movedPoint.value) < valueEps)
                    continue;
                sameBeatOthers.push_back ({ p, i < pointIndex ? -1 : 1, false });
            }
            else
            {
                otherBeatPoints.push_back ({ p, 0, false });
            }
        }

        if (! sameBeatOthers.empty())
            movedPoint.beat = sameBeatOthers.front().point.beat;

        const bool draggedFromLeft = previousBeat >= 0.0 && previousBeat < movedPoint.beat - beatEps;
        const bool draggedFromRight = previousBeat >= 0.0 && previousBeat > movedPoint.beat + beatEps;
        const bool placeMovedBefore = draggedFromLeft
            || (! draggedFromRight && ! sameBeatOthers.empty() && sameBeatOthers.front().orderKey > 0);

        if (sameBeatOthers.size() >= 2)
        {
            // Keep at most 2 points at the same beat (a 90-degree vertical step).
            if (placeMovedBefore)
                sameBeatOthers.erase (sameBeatOthers.begin());
            else
                sameBeatOthers.pop_back();
        }

        std::vector<TaggedPoint> combined;
        combined.reserve (otherBeatPoints.size() + sameBeatOthers.size() + 1);
        for (const auto& tp : otherBeatPoints)
            combined.push_back (tp);
        if (placeMovedBefore)
        {
            combined.push_back ({ movedPoint, 0, true });
            for (const auto& tp : sameBeatOthers)
                combined.push_back ({ tp.point, 1, false });
        }
        else
        {
            for (const auto& tp : sameBeatOthers)
                combined.push_back ({ tp.point, -1, false });
            combined.push_back ({ movedPoint, 0, true });
        }

        std::stable_sort (combined.begin(), combined.end(),
            [beatEps] (const TaggedPoint& a, const TaggedPoint& b)
            {
                if (std::abs (a.point.beat - b.point.beat) >= beatEps)
                    return a.point.beat < b.point.beat;
                return a.orderKey < b.orderKey;
            });

        points.clear();
        points.reserve (combined.size());
        automationPointIndex = -1;
        for (std::size_t i = 0; i < combined.size(); ++i)
        {
            points.push_back (combined[i].point);
            if (combined[i].isMoved)
                automationPointIndex = static_cast<int> (i);
        }
    }

    void updateAutomationPoint (const juce::MouseEvent& e)
    {
        const bool shiftHeld = e.mods.isShiftDown();
        if (automationSegmentStartIndex >= 0)
        {
            const int seg = automationSegmentStartIndex;
            if (seg < 0 || seg + 1 >= static_cast<int> (automationDragOrigPoints.size()))
                return;
            const auto [minimum, maximum] = roll::automationValueRange (owner.automationTarget.type);
            const float height = static_cast<float> (std::max (10, owner.rowHeight (automationEditRow) - 14));
            const double scale = shiftHeld ? 0.25 : 1.0;
            const double deltaVal = (static_cast<double> (automationDragStartPos.y - e.position.y) / height)
                                  * (maximum - minimum) * scale;
            automationEditEnvelope.points = automationDragOrigPoints;
            const auto clampVal = [&] (double v)
            {
                double clamped = std::clamp (v, minimum, maximum);
                if (owner.automationTarget.type == roll::AutomationParameterType::Mute
                    || owner.automationTarget.type == roll::AutomationParameterType::DeviceOn)
                    clamped = clamped >= 0.5 ? 1.0 : 0.0;
                return clamped;
            };
            automationEditEnvelope.points[static_cast<std::size_t> (seg)].value =
                clampVal (automationDragOrigPoints[static_cast<std::size_t> (seg)].value + deltaVal);
            if (owner.automationTarget.type != roll::AutomationParameterType::Mute
                && owner.automationTarget.type != roll::AutomationParameterType::DeviceOn)
            {
                automationEditEnvelope.points[static_cast<std::size_t> (seg + 1)].value =
                    clampVal (automationDragOrigPoints[static_cast<std::size_t> (seg + 1)].value + deltaVal);
            }
            automationPointIndex = seg;
            updateAutomationPointValueText();
            repaint();
            return;
        }

        if (automationPointIndex < 0
            || automationPointIndex >= static_cast<int> (automationEditEnvelope.points.size()))
            return;

        if (shiftHeld && ! automationShiftWasDown)
        {
            const auto& cur = automationEditEnvelope.points[static_cast<std::size_t> (automationPointIndex)];
            automationDragStartPos = e.position;
            automationDragStartPointBeat = cur.beat;
            automationDragStartPointValue = cur.value;
            automationAxisLock = AutomationAxisLock::None;
        }
        else if (! shiftHeld && automationShiftWasDown)
        {
            automationAxisLock = AutomationAxisLock::None;
        }
        automationShiftWasDown = shiftHeld;

        if (shiftHeld && automationAxisLock == AutomationAxisLock::None
            && e.position.getDistanceFrom (automationDragStartPos) >= 4.0f)
        {
            const float dx = std::abs (e.position.x - automationDragStartPos.x);
            const float dy = std::abs (e.position.y - automationDragStartPos.y);
            automationAxisLock = dx >= dy ? AutomationAxisLock::Horizontal
                                          : AutomationAxisLock::Vertical;
        }

        double nextBeat = automationBeatAt (e);
        double nextValue = automationValueAtY (automationEditRow, e.position.y);
        if (shiftHeld)
        {
            if (automationAxisLock == AutomationAxisLock::Vertical)
                nextBeat = automationDragStartPointBeat;
            if (automationAxisLock == AutomationAxisLock::Horizontal)
            {
                nextValue = automationDragStartPointValue;
            }
            else
            {
                const auto [minimum, maximum] = roll::automationValueRange (owner.automationTarget.type);
                const float height = static_cast<float> (std::max (10, owner.rowHeight (automationEditRow) - 14));
                const double deltaVal = (static_cast<double> (automationDragStartPos.y - e.position.y)
                                         / (height * 4.0)) * (maximum - minimum);
                nextValue = std::clamp (automationDragStartPointValue + deltaVal, minimum, maximum);
                if (owner.automationTarget.type == roll::AutomationParameterType::Mute
                    || owner.automationTarget.type == roll::AutomationParameterType::DeviceOn)
                    nextValue = nextValue >= 0.5 ? 1.0 : 0.0;
            }
        }

        auto& point = automationEditEnvelope.points[static_cast<std::size_t> (automationPointIndex)];
        const double prevBeat = automationLastDragBeat;
        point.beat = nextBeat;
        point.value = nextValue;
        normalizeAutomationPoints (automationPointIndex, prevBeat);
        if (automationPointIndex >= 0
            && automationPointIndex < static_cast<int> (automationEditEnvelope.points.size()))
            automationLastDragBeat = automationEditEnvelope.points[static_cast<std::size_t> (automationPointIndex)].beat;
        else
            automationLastDragBeat = nextBeat;
        updateAutomationPointValueText();
        repaint();
    }

    void updateAutomationPointValueText()
    {
        automationPointValueText.clear();
        if (automationPointIndex < 0
            || automationPointIndex >= static_cast<int> (automationEditEnvelope.points.size()))
            return;

        const auto value = automationEditEnvelope.points[static_cast<std::size_t> (
            automationPointIndex)].value;
        switch (automationEditEnvelope.target.type)
        {
            case roll::AutomationParameterType::Volume:
                automationPointValueText = juce::String (
                    roll::gainToDecibels (static_cast<float> (value), -100.0f), 1) + " dB";
                break;
            case roll::AutomationParameterType::Pan:
                automationPointValueText = value < -0.01
                    ? juce::String ("L ") + juce::String (-value * 100.0, 0) + "%"
                    : value > 0.01
                        ? juce::String ("R ") + juce::String (value * 100.0, 0) + "%"
                        : "Center";
                break;
            case roll::AutomationParameterType::Mute:
            case roll::AutomationParameterType::DeviceOn:
                automationPointValueText = value >= 0.5 ? "On" : "Off";
                break;
            case roll::AutomationParameterType::SendLevel:
                automationPointValueText = value <= 0.001 ? "-inf dB"
                    : juce::String (roll::gainToDecibels (static_cast<float> (value)), 1)
                        + " dB";
                break;
            case roll::AutomationParameterType::PluginParameter:
                if (owner.automationParameterValueTextProvider)
                    automationPointValueText = owner.automationParameterValueTextProvider (
                        automationEditTrackId, automationEditEnvelope.target, value);
                if (automationPointValueText.isEmpty())
                    automationPointValueText = juce::String (value * 100.0, 1) + "%";
                break;
            case roll::AutomationParameterType::AudioClipGain:
                automationPointValueText = juce::String (value, 1) + " dB";
                break;
            case roll::AutomationParameterType::AudioClipPitch:
                automationPointValueText = juce::String (value, 1) + " st";
                break;
            case roll::AutomationParameterType::AudioClipFadeIn:
            case roll::AutomationParameterType::AudioClipFadeOut:
                automationPointValueText = juce::String (value, 2) + " beats";
                break;
        }
    }

    void finishAutomationEdit()
    {
        if (automationEditTrackId < 0)
            return;
        if (automationPointWasExisting && ! automationWasDragged && ! automationDoubleClick
            && automationSegmentStartIndex < 0)
        {
            if (automationPointIndex >= 0
                && automationPointIndex < static_cast<int> (automationEditEnvelope.points.size()))
                automationEditEnvelope.points.erase (
                    automationEditEnvelope.points.begin() + automationPointIndex);
        }

        if (automationEditEnvelope.points.empty())
            project.removeAutomationEnvelope (automationEditTrackId, owner.automationTarget);
        else if (! project.setAutomationEnvelope (automationEditTrackId, automationEditEnvelope))
            notifyAction ("Could not save automation.", icons::Icon::Automation, false, 1000);
        automationEditTrackId = -1;
        automationPointIndex = -1;
        automationSegmentStartIndex = -1;
        automationShiftWasDown = false;
        automationAxisLock = AutomationAxisLock::None;
        automationDragOrigPoints.clear();
        automationLastDragBeat = -1.0;
        automationPointValueText.clear();
    }

    void notifyAction (const juce::String& message, icons::Icon icon, bool active, int holdMilliseconds)
    {
        if (owner.onInteractionChanged)
            owner.onInteractionChanged (message, icon, active, holdMilliseconds);
    }

    void notifyInteraction (bool active, int holdMilliseconds = 0, bool dragging = false)
    {
        juce::String message;
        auto icon = icons::Icon::Pointer;
        switch (mode)
        {
            case Mode::Move:          message = active ? (dragging ? "Dragging clip" : "Moving clip")
                                                       : (movePreviewIsCopy ? "Clip copied" : "Clip moved");
                                          icon = icons::Icon::Move; break;
            case Mode::Slip:          message = active ? "Slip-editing audio content" : "Audio content slipped";
                                          icon = icons::Icon::Move; break;
            case Mode::Resize:        message = active ? (dragging ? "Resizing clip" : "Dragging clip edge") : "Clip resized"; icon = icons::Icon::Resize; break;
            case Mode::TimeStretch:
            case Mode::TimeStretchLeft:
                                      message = active ? "Time-stretching audio" : "Audio time-stretched";
                                      icon = icons::Icon::Resize; break;
            case Mode::FadeIn:        message = active ? (dragging ? "Adjusting fade-in" : "Holding fade-in") : "Fade-in adjusted"; icon = icons::Icon::FadeIn; break;
            case Mode::FadeOut:       message = active ? (dragging ? "Adjusting fade-out" : "Holding fade-out") : "Fade-out adjusted"; icon = icons::Icon::FadeOut; break;
            case Mode::FadeInCurve:   message = active ? (dragging ? "Adjusting fade curve" : "Dragging fade curve") : "Fade curve adjusted"; icon = icons::Icon::FadeIn; break;
            case Mode::FadeOutCurve:  message = active ? (dragging ? "Adjusting fade curve" : "Dragging fade curve") : "Fade curve adjusted"; icon = icons::Icon::FadeOut; break;
            case Mode::AutomationEdit: message = active ? "Editing automation" : "Automation edited"; icon = icons::Icon::Automation; break;
            case Mode::RangeSelect:   message = active ? "Selecting region" : "Region selected"; icon = icons::Icon::SelectRegion; break;
            case Mode::EmptyClickPending: message = active ? "Positioning cursor" : "Cursor positioned"; break;
            case Mode::ClipTimeSelectPending: message = "Focusing clip region"; icon = icons::Icon::SelectRegion; break;
            case Mode::ShiftPending:  message = active ? "Dragging clip selection" : "Clip selected"; break;
            case Mode::CtrlPending:   message = active ? "Dragging clip selection" : "Selection updated"; break;
            case Mode::CtrlMarqueePending: message = active ? "Adding to selection" : "Selection retained"; icon = icons::Icon::SelectRegion; break;
            case Mode::None:          return;
        }
        notifyAction (message, icon, active, holdMilliseconds);
    }

    struct ClipboardClip
    {
        int trackOffset = 0;
        double relativeStart = 0.0;
        bool audio = false;
        std::unique_ptr<roll::Placement> midiClip;
        std::unique_ptr<roll::AudioPlacement> audioClip;
    };

    struct ClipboardAutomation
    {
        int trackOffset = 0;
        roll::AutomationEnvelope envelope;
    };

    bool isClipSelected (int trackId, int clipId, bool audio) const
    {
        return std::any_of (selectedClips.begin(), selectedClips.end(),
            [=] (const auto& selected)
            {
                return selected.trackId == trackId && selected.clipId == clipId
                    && selected.audio == audio;
            });
    }

    bool isClipBeingMoved (int trackId, int clipId, bool audio) const
    {
        if (mode != Mode::Move || ! movePreviewActive || movePreviewIsCopy)
            return false;
        if (! multiDragSources.empty())
            return std::any_of (multiDragSources.begin(), multiDragSources.end(),
                [=] (const auto& source)
                {
                    return source.selection.trackId == trackId
                        && source.selection.clipId == clipId
                        && source.selection.audio == audio;
                });
        return trackId == curTrack
            && (audio ? clipId == curAudioClipId : clipId == curClip);
    }

    void expandLinkedClipSelection (std::vector<ClipSelection>& selection) const
    {
        const auto initialSelection = selection;
        constexpr double epsilon = 1.0e-7;
        for (const auto& source : initialSelection)
        {
            double sourceStart = 0.0, sourceEnd = 0.0;
            if (! getClipBounds (source, sourceStart, sourceEnd))
                continue;
            const auto* sourceTrack = project.track (source.trackId);
            if (sourceTrack == nullptr || sourceTrack->linkedGroupId <= 0)
                continue;

            for (const auto& target : project.tracks)
            {
                if (target->id == source.trackId
                    || target->linkedGroupId != sourceTrack->linkedGroupId
                    || target->frozen)
                    continue;
                const auto addIfMatching = [&] (int clipId, bool audio, double start, double end)
                {
                    if (std::abs (start - sourceStart) <= epsilon
                        && std::abs (end - sourceEnd) <= epsilon
                        && std::none_of (selection.begin(), selection.end(),
                            [targetId = target->id, clipId, audio] (const auto& item)
                            {
                                return item.trackId == targetId && item.clipId == clipId
                                    && item.audio == audio;
                            }))
                        selection.push_back ({ target->id, clipId, audio });
                };
                if (target->type == roll::TrackType::Audio)
                {
                    for (const auto& clip : target->audioClips)
                        addIfMatching (clip->id, true, clip->start, clip->end());
                }
                else
                {
                    for (const auto& clip : target->clips)
                        addIfMatching (clip->id, false, clip->start, clip->end());
                }
            }
        }
    }

    void includeLinkedClipSelection()
    {
        expandLinkedClipSelection (selectedClips);
    }

    bool getClipBounds (const ClipSelection& selected, double& start, double& end) const
    {
        const auto* track = project.track (selected.trackId);
        if (track == nullptr)
            return false;
        if (selected.audio)
        {
            const auto* clip = track->findAudioClip (selected.clipId);
            if (clip == nullptr) return false;
            start = clip->start;
            end = clip->end();
            return true;
        }
        const auto* clip = track->find (selected.clipId);
        if (clip == nullptr) return false;
        start = clip->start;
        end = clip->end();
        return true;
    }

    bool isCopyDragPending() const
    {
        return mode == Mode::CtrlPending || (mode == Mode::Move && movePreviewIsCopy);
    }

    void cancelCopyDrag()
    {
        if (mode == Mode::Move)
            project.cancelEdit();
        mode = Mode::None;
        dragActive = false;
        movePreviewActive = false;
        movePreviewIsCopy = false;
        multiDragSources.clear();
        multiMovePreviewItems.clear();
        multiDragAnchorTrackIndex = -1;
        curClip = curAudioClipId = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        notifyAction ("Copy cancelled", icons::Icon::Pointer, false, 700);
        repaint();
    }

    void captureMultiDragSources (const ClipSelection& anchor, int anchorTrackIndex = -1)
    {
        multiDragSources.clear();
        multiMovePreviewItems.clear();

        std::vector<ClipSelection> sources;
        if (selectedClips.size() > 1 && isClipSelected (anchor.trackId, anchor.clipId, anchor.audio))
        {
            sources = selectedClips;
        }
        else if (hasRangeSelection)
        {
            const double selectionStart = std::min (rangeStartBeat, rangeEndBeat);
            const double selectionEnd = std::max (rangeStartBeat, rangeEndBeat);
            const int firstTrack = std::min (rangeStartTrack, rangeEndTrack);
            const int lastTrack = std::max (rangeStartTrack, rangeEndTrack);
            if (selectionEnd <= selectionStart)
                return;

            for (int row = firstTrack; row <= lastTrack
                 && row < static_cast<int> (project.tracks.size()); ++row)
            {
                const auto* track = project.tracks[static_cast<std::size_t> (row)].get();
                if (track == nullptr || track->frozen)
                    continue;

                if (track->type == roll::TrackType::Audio)
                {
                    for (const auto& clip : track->audioClips)
                        if (clip->start < selectionEnd && clip->end() > selectionStart)
                            sources.push_back ({ track->id, clip->id, true });
                }
                else
                {
                    for (const auto& clip : track->clips)
                        if (clip->start < selectionEnd && clip->end() > selectionStart)
                            sources.push_back ({ track->id, clip->id, false });
                }
            }

            if (anchor.clipId >= 0)
            {
                const bool includesAnchor = std::any_of (sources.begin(), sources.end(),
                    [&anchor] (const ClipSelection& source)
                    {
                        return source.trackId == anchor.trackId && source.clipId == anchor.clipId
                            && source.audio == anchor.audio;
                    });
                if (! includesAnchor)
                    sources.clear();
            }
        }

        if (sources.empty())
            return;
        expandLinkedClipSelection (sources);

        multiDragAnchorTrackIndex = anchorTrackIndex >= 0
            ? anchorTrackIndex : project.trackIndex (anchor.trackId);
        for (const auto& selected : sources)
        {
            MultiDragSource source;
            source.selection = selected;
            source.trackIndex = project.trackIndex (selected.trackId);
            double end = 0.0;
            if (source.trackIndex < 0 || ! getClipBounds (selected, source.start, end))
            {
                multiDragSources.clear();
                multiDragAnchorTrackIndex = -1;
                return;
            }
            source.length = end - source.start;

            const auto* track = project.track (selected.trackId);
            if (selected.audio)
            {
                const auto* clip = track != nullptr ? track->findAudioClip (selected.clipId) : nullptr;
                if (clip == nullptr)
                {
                    multiDragSources.clear();
                    multiDragAnchorTrackIndex = -1;
                    return;
                }
                source.audioClip = std::make_unique<roll::AudioPlacement> (*clip);
            }
            else
            {
                const auto* clip = track != nullptr ? track->find (selected.clipId) : nullptr;
                if (clip == nullptr)
                {
                    multiDragSources.clear();
                    multiDragAnchorTrackIndex = -1;
                    return;
                }
                source.midiClip = std::make_unique<roll::Placement> (*clip);
            }
            multiDragSources.push_back (std::move (source));
        }

        if (! hasRangeSelection && multiDragSources.size() != selectedClips.size())
        {
            multiDragSources.clear();
            multiDragAnchorTrackIndex = -1;
        }
    }

    bool getSelectedClipBounds (double& start, double& end) const
    {
        start = std::numeric_limits<double>::max();
        end = 0.0;
        bool found = false;
        for (const auto& selected : selectedClips)
        {
            double clipStart = 0.0, clipEnd = 0.0;
            if (! getClipBounds (selected, clipStart, clipEnd))
                continue;
            start = std::min (start, clipStart);
            end = std::max (end, clipEnd);
            found = true;
        }
        return found;
    }

    void setProjectSelection (const ClipSelection& selected)
    {
        if (selected.audio)
            project.selectAudioClip (selected.trackId, selected.clipId);
        else
            project.selectClip (selected.trackId, selected.clipId);
    }

    void updateRangeFromSelection (bool force)
    {
        if (selectedClips.empty() || (! force && selectedClips.size() == 1))
        {
            hasRangeSelection = false;
            return;
        }

        if (! getSelectedClipBounds (rangeStartBeat, rangeEndBeat))
        {
            hasRangeSelection = false;
            return;
        }

        rangeStartTrack = static_cast<int> (project.tracks.size());
        rangeEndTrack = -1;
        for (const auto& selected : selectedClips)
        {
            const int row = project.trackIndex (selected.trackId);
            if (row < 0) continue;
            rangeStartTrack = std::min (rangeStartTrack, row);
            rangeEndTrack = std::max (rangeEndTrack, row);
        }
        hasRangeSelection = rangeEndTrack >= rangeStartTrack;
    }

    void toggleClipSelection (const ClipSelection& selected)
    {
        const auto it = std::find_if (selectedClips.begin(), selectedClips.end(),
            [&selected] (const auto& current)
            {
                return current.trackId == selected.trackId && current.clipId == selected.clipId
                    && current.audio == selected.audio;
            });
        if (it == selectedClips.end())
        {
            selectedClips.push_back (selected);
            selectionAnchor = selected;
        }
        else
        {
            selectedClips.erase (it);
            if (selectionAnchor.trackId == selected.trackId
                && selectionAnchor.clipId == selected.clipId
                && selectionAnchor.audio == selected.audio)
                selectionAnchor = selectedClips.empty() ? ClipSelection {}
                                                        : selectedClips.back();
        }

        if (selectedClips.empty())
        {
            hasRangeSelection = false;
            project.selectClip (selected.trackId, -1);
        }
        else
        {
            setProjectSelection (selectedClips.back());
            updateRangeFromSelection (false);
        }
        repaint();
    }

    void extendClipSelection (const ClipSelection& target)
    {
        auto anchor = selectionAnchor;
        double anchorStart = 0.0, anchorEnd = 0.0;
        if (anchor.trackId < 0 || ! getClipBounds (anchor, anchorStart, anchorEnd))
            anchor = target;

        double targetStart = 0.0, targetEnd = 0.0;
        double start = 0.0, end = 0.0;
        if (! getClipBounds (anchor, anchorStart, anchorEnd)
            || ! getClipBounds (target, targetStart, targetEnd))
            return;
        start = std::min (anchorStart, targetStart);
        end = std::max (anchorEnd, targetEnd);
        const int anchorRow = project.trackIndex (anchor.trackId);
        const int targetRow = project.trackIndex (target.trackId);
        if (anchorRow < 0 || targetRow < 0)
            return;

        rangeStartBeat = start;
        rangeEndBeat = end;
        rangeStartTrack = std::min (anchorRow, targetRow);
        rangeEndTrack = std::max (anchorRow, targetRow);
        hasRangeSelection = true;
        selectedClips.clear();
        for (int row = rangeStartTrack; row <= rangeEndTrack
             && row < static_cast<int> (project.tracks.size()); ++row)
        {
            const auto& track = project.tracks[static_cast<std::size_t> (row)];
            if (track->frozen)
                continue;
            if (track->type == roll::TrackType::Audio)
            {
                for (const auto& clip : track->audioClips)
                    if (clip->start <= end && clip->end() >= start)
                        selectedClips.push_back ({ track->id, clip->id, true });
            }
            else
            {
                for (const auto& clip : track->clips)
                    if (clip->start <= end && clip->end() >= start)
                        selectedClips.push_back ({ track->id, clip->id, false });
            }
        }
        if (selectedClips.empty())
            selectedClips.push_back (target);

        setProjectSelection (target);
        repaint();
    }

    void extendClipSelectionToPosition (double targetBeat, int targetRow)
    {
        if (project.tracks.empty() || targetRow < 0)
            return;

        double start = shiftRangeAnchorBeat >= 0.0 ? shiftRangeAnchorBeat : targetBeat;
        double end = targetBeat;
        int anchorRow = shiftRangeAnchorTrack;
        if (shiftRangeAnchorBeat < 0.0)
        {
            double anchorStart = 0.0, anchorEnd = 0.0;
            if (selectionAnchor.trackId >= 0
                && getClipBounds (selectionAnchor, anchorStart, anchorEnd))
            {
                start = std::min (start, anchorStart);
                end = std::max (end, anchorEnd);
                const int clipAnchorRow = project.trackIndex (selectionAnchor.trackId);
                if (clipAnchorRow >= 0)
                    anchorRow = clipAnchorRow;
            }
        }
        if (anchorRow < 0)
            anchorRow = targetRow;

        rangeStartBeat = std::min (start, end);
        rangeEndBeat = std::max (start, end);
        rangeStartTrack = std::clamp (std::min (anchorRow, targetRow), 0,
                                      static_cast<int> (project.tracks.size()) - 1);
        rangeEndTrack = std::clamp (std::max (anchorRow, targetRow), 0,
                                    static_cast<int> (project.tracks.size()) - 1);
        hasRangeSelection = true;
        selectedClips.clear();

        for (int row = rangeStartTrack; row <= rangeEndTrack
             && row < static_cast<int> (project.tracks.size()); ++row)
        {
            const auto& track = project.tracks[static_cast<std::size_t> (row)];
            if (track->frozen)
                continue;
            if (track->type == roll::TrackType::Audio)
            {
                for (const auto& clip : track->audioClips)
                    if (clip->start < rangeEndBeat && clip->end() > rangeStartBeat)
                        selectedClips.push_back ({ track->id, clip->id, true });
            }
            else
            {
                for (const auto& clip : track->clips)
                    if (clip->start < rangeEndBeat && clip->end() > rangeStartBeat)
                        selectedClips.push_back ({ track->id, clip->id, false });
            }
        }

        if (! selectedClips.empty())
        {
            if (selectionAnchor.trackId < 0)
                selectionAnchor = selectedClips.front();
            setProjectSelection (selectedClips.back());
        }
        else
            project.selectClip (project.tracks[static_cast<std::size_t> (targetRow)]->id, -1);
        repaint();
    }

    void prepareRangeSelection()
    {
        if (hasRangeSelection)
            return;
        if (selectedClips.empty())
        {
            rangeStartBeat = rangeEndBeat = owner.snapBeat (owner.playhead);
            const int row = project.trackIndex (project.selectedTrackId);
            rangeStartTrack = rangeEndTrack = std::max (0, row);
        }
        else
            updateRangeFromSelection (true);
        hasRangeSelection = true;
    }

    void deleteSelectedClips()
    {
        const auto selection = selectedClips;
        project.beginEdit();
        for (const auto& selected : selection)
        {
            if (selected.audio)
                project.deleteAudioClip (selected.trackId, selected.clipId);
            else
                project.deleteClip (selected.trackId, selected.clipId);
        }
        project.endEdit();
        selectedClips.clear();
        selectionAnchor = {};
        hasRangeSelection = false;
        if (! selection.empty())
            project.selectClip (selection.back().trackId, -1);
        repaint();
    }

    void duplicateSelectedClips()
    {
        double start = 0.0, end = 0.0;
        const bool duplicateRange = hasRangeSelection;
        std::vector<ClipSelection> sources = duplicateRange
            ? std::vector<ClipSelection>() : selectedClips;
        std::vector<int> selectedTrackIds;

        if (duplicateRange)
        {
            if (project.tracks.empty())
                return;
            start = std::min (rangeStartBeat, rangeEndBeat);
            end = std::max (rangeStartBeat, rangeEndBeat);
            const int first = std::clamp (std::min (rangeStartTrack, rangeEndTrack), 0,
                                          static_cast<int> (project.tracks.size()) - 1);
            const int last = std::clamp (std::max (rangeStartTrack, rangeEndTrack), first,
                                         static_cast<int> (project.tracks.size()) - 1);
            for (int row = first; row <= last; ++row)
            {
                const auto& track = *project.tracks[static_cast<std::size_t> (row)];
                if (track.frozen)
                    continue;
                selectedTrackIds.push_back (track.id);
                if (track.type == roll::TrackType::Audio)
                {
                    for (const auto& clip : track.audioClips)
                        if (clip->start < end - 1.0e-9 && clip->end() > start + 1.0e-9)
                            sources.push_back ({ track.id, clip->id, true });
                }
                else
                {
                    for (const auto& clip : track.clips)
                        if (clip->start < end - 1.0e-9 && clip->end() > start + 1.0e-9)
                            sources.push_back ({ track.id, clip->id, false });
                }
            }
        }
        else
        {
            if (! getSelectedClipBounds (start, end))
                return;
            for (const auto& selected : sources)
                if (std::find (selectedTrackIds.begin(), selectedTrackIds.end(), selected.trackId) == selectedTrackIds.end())
                    selectedTrackIds.push_back (selected.trackId);
        }

        if (end <= start || sources.empty())
            return;

        const double offset = end - start;
        struct CopyAction { ClipSelection selected; double start; };
        std::vector<CopyAction> copyActions;
        std::vector<ClipSelection> copies;
        project.beginEdit();

        const auto splitBoundary = [this] (double beat, const std::vector<int>* tracksToSplit)
        {
            for (const auto& track : project.tracks)
            {
                if (track->frozen)
                    continue;
                if (tracksToSplit != nullptr
                    && std::find (tracksToSplit->begin(), tracksToSplit->end(), track->id) == tracksToSplit->end())
                    continue;

                std::vector<int> midiIds, audioIds;
                for (const auto& clip : track->clips)
                    if (clip->start < beat - 1.0e-9 && clip->end() > beat + 1.0e-9)
                        midiIds.push_back (clip->id);
                for (const auto& clip : track->audioClips)
                    if (clip->start < beat - 1.0e-9 && clip->end() > beat + 1.0e-9)
                        audioIds.push_back (clip->id);

                for (const int id : midiIds)
                    if (project.splitClip (track->id, id, beat) < 0)
                        return false;
                for (const int id : audioIds)
                    if (project.splitAudioClip (track->id, id, beat) < 0)
                        return false;
            }
            return true;
        };

        bool succeeded = splitBoundary (end, &selectedTrackIds);
        if (succeeded && duplicateRange)
            succeeded = splitBoundary (start, &selectedTrackIds);

        if (succeeded)
        {
            if (duplicateRange)
            {
                sources.clear();
                for (const auto& track : project.tracks)
                {
                    if (std::find (selectedTrackIds.begin(), selectedTrackIds.end(), track->id) == selectedTrackIds.end())
                        continue;
                    if (track->frozen)
                        continue;
                    if (track->type == roll::TrackType::Audio)
                    {
                        for (const auto& clip : track->audioClips)
                            if (clip->start >= start - 1.0e-9 && clip->end() <= end + 1.0e-9)
                                sources.push_back ({ track->id, clip->id, true });
                    }
                    else
                    {
                        for (const auto& clip : track->clips)
                            if (clip->start >= start - 1.0e-9 && clip->end() <= end + 1.0e-9)
                                sources.push_back ({ track->id, clip->id, false });
                    }
                }
            }

            for (const auto& source : sources)
            {
                double clipStart = 0.0, clipEnd = 0.0;
                if (getClipBounds (source, clipStart, clipEnd) && clipStart < end - 1.0e-9)
                    copyActions.push_back ({ source, clipStart + offset });
            }
            succeeded = ! copyActions.empty();
        }

        if (succeeded)
        {
            const double destinationEnd = end + offset;
            succeeded = splitBoundary (destinationEnd, &selectedTrackIds);
            if (succeeded)
            {
                for (const int trackId : selectedTrackIds)
                {
                    const auto* track = project.track (trackId);
                    if (track == nullptr)
                        continue;

                    std::vector<int> midiIds, audioIds;
                    for (const auto& clip : track->clips)
                        if (clip->start >= end - 1.0e-9
                            && clip->end() <= destinationEnd + 1.0e-9)
                            midiIds.push_back (clip->id);
                    for (const auto& clip : track->audioClips)
                        if (clip->start >= end - 1.0e-9
                            && clip->end() <= destinationEnd + 1.0e-9)
                            audioIds.push_back (clip->id);

                    for (const int id : midiIds)
                        project.deleteClip (trackId, id);
                    for (const int id : audioIds)
                        project.deleteAudioClip (trackId, id);
                }
            }
        }

        if (succeeded)
        {
            for (const auto& action : copyActions)
            {
                int id = -1;
                if (action.selected.audio)
                {
                    if (const auto* track = project.track (action.selected.trackId))
                        if (const auto* source = track->findAudioClip (action.selected.clipId))
                            id = project.copyAudioClip (*source, action.selected.trackId, action.start);
                }
                else if (const auto* track = project.track (action.selected.trackId))
                    if (const auto* source = track->find (action.selected.clipId))
                        id = project.copyClip (*source, action.selected.trackId, action.start);

                if (id < 0)
                {
                    succeeded = false;
                    break;
                }
                copies.push_back ({ action.selected.trackId, id, action.selected.audio });
            }
        }

        project.endEdit();
        if (! succeeded)
        {
            project.undo();
            notifyAction ("Could not duplicate the selection.", icons::Icon::Pointer, false, 900);
            return;
        }

        selectedClips = std::move (copies);
        selectionAnchor = selectedClips.front();
        setProjectSelection (selectedClips.back());
        updateRangeFromSelection (true);
        repaint();
    }

    bool copySelection (bool cut, bool forceRange = false, bool globalTime = false)
    {
        double start = 0.0, end = 0.0;
        const bool rangeSelection = forceRange || hasRangeSelection;
        std::vector<ClipSelection> sources = (globalTime || rangeSelection)
            ? std::vector<ClipSelection>() : selectedClips;
        if (rangeSelection)
        {
            if (project.tracks.empty())
                return false;
            start = std::min (rangeStartBeat, rangeEndBeat);
            end = std::max (rangeStartBeat, rangeEndBeat);
            const int first = globalTime ? 0
                : std::clamp (std::min (rangeStartTrack, rangeEndTrack), 0,
                              static_cast<int> (project.tracks.size()) - 1);
            const int last = globalTime ? static_cast<int> (project.tracks.size()) - 1
                : std::clamp (std::max (rangeStartTrack, rangeEndTrack), first,
                              static_cast<int> (project.tracks.size()) - 1);
            for (int row = first; row <= last; ++row)
            {
                const auto& track = *project.tracks[static_cast<std::size_t> (row)];
                if (track.frozen)
                    continue;
                if (track.type == roll::TrackType::Audio)
                {
                    for (const auto& clip : track.audioClips)
                        if (clip->start < end - 1.0e-9 && clip->end() > start + 1.0e-9)
                            sources.push_back ({ track.id, clip->id, true });
                }
                else
                {
                    for (const auto& clip : track.clips)
                        if (clip->start < end - 1.0e-9 && clip->end() > start + 1.0e-9)
                            sources.push_back ({ track.id, clip->id, false });
                }
            }
        }
        else if (! getSelectedClipBounds (start, end))
            return false;

        if ((sources.empty() && ! globalTime) || end <= start)
            return false;

        int baseTrackRow = globalTime ? 0 : static_cast<int> (project.tracks.size());
        if (globalTime)
        {
            baseTrackRow = 0;
        }
        else if (! sources.empty())
        {
            for (const auto& source : sources)
            {
                const int rowIdx = project.trackIndex (source.trackId);
                if (rowIdx >= 0)
                    baseTrackRow = std::min (baseTrackRow, rowIdx);
            }
        }
        else if (rangeSelection)
            baseTrackRow = std::min (rangeStartTrack, rangeEndTrack);
        if (baseTrackRow < 0 || baseTrackRow >= static_cast<int> (project.tracks.size()))
            return false;

        clipboard.clear();
        clipboardAutomation.clear();
        clipboardGlobalTime = globalTime;
        clipboardDuration = end - start;
        if (globalTime)
        {
            const auto copyEnvelopeRange = [this, start, end] (
                int trackOffset, const roll::AutomationEnvelope& source)
            {
                switch (source.target.type)
                {
                    case roll::AutomationParameterType::AudioClipGain:
                    case roll::AutomationParameterType::AudioClipPitch:
                    case roll::AutomationParameterType::AudioClipFadeIn:
                    case roll::AutomationParameterType::AudioClipFadeOut:
                        return;
                    default:
                        break;
                }

                roll::AutomationEnvelope clipped = source;
                clipped.points.clear();
                clipped.points.push_back ({ 0.0, roll::automationValueAt (
                    source, start, source.target.currentValue) });
                for (const auto& point : source.points)
                    if (point.beat > start + 1.0e-9 && point.beat < end - 1.0e-9)
                        clipped.points.push_back ({ point.beat - start, point.value });
                clipped.points.push_back ({ end - start, roll::automationValueAt (
                    source, end, source.target.currentValue) });
                clipboardAutomation.push_back ({ trackOffset, std::move (clipped) });
            };

            if (project.masterTrack != nullptr)
                for (const auto& envelope : project.masterTrack->automation)
                    copyEnvelopeRange (-1, envelope);
            for (std::size_t row = 0; row < project.tracks.size(); ++row)
                for (const auto& envelope : project.tracks[row]->automation)
                    copyEnvelopeRange (static_cast<int> (row), envelope);
        }

        for (const auto& source : sources)
        {
            const auto* track = project.track (source.trackId);
            if (track == nullptr || track->frozen)
                continue;
            const int trackOffset = project.trackIndex (source.trackId) - baseTrackRow;
            if (source.audio)
            {
                if (const auto* clip = track->findAudioClip (source.clipId))
                {
                    const double clippedStart = std::max (clip->start, start);
                    const double clippedEnd = std::min (clip->end(), end);
                    if (clippedEnd - clippedStart <= 1.0e-9)
                        continue;
                    roll::AudioPlacement snapshot = roll::sliceAudioPlacement (
                        *clip, clippedStart, clippedEnd);
                    clipboard.push_back ({ trackOffset, clippedStart - start, true, nullptr,
                                           std::make_unique<roll::AudioPlacement> (std::move (snapshot)) });
                }
            }
            else if (const auto* clip = track->find (source.clipId))
            {
                roll::Placement snapshot (*clip);
                const double clippedStart = std::max (snapshot.start, start);
                const double clippedEnd = std::min (snapshot.end(), end);
                const double overlap = clippedEnd - clippedStart;
                if (overlap <= 1.0e-9)
                    continue;
                std::vector<roll::Note> clippedNotes;
                for (const auto& note : snapshot.clip.notes())
                {
                    const double absoluteStart = snapshot.start + note.startBeats;
                    const double absoluteEnd = absoluteStart + note.lengthBeats;
                    if (absoluteEnd <= clippedStart + 1.0e-9 || absoluteStart >= clippedEnd - 1.0e-9)
                        continue;
                    roll::Note clipped = note;
                    const double relativeStart = std::max (absoluteStart, clippedStart) - clippedStart;
                    const double relativeEnd = std::min (absoluteEnd, clippedEnd) - clippedStart;
                    clipped.startBeats = relativeStart;
                    clipped.lengthBeats = std::max (1.0e-9, relativeEnd - relativeStart);
                    clippedNotes.push_back (clipped);
                }
                snapshot.start = 0.0;
                snapshot.clip.setLength (overlap);
                snapshot.clip.setNotes (std::move (clippedNotes));
                clipboard.push_back ({ trackOffset, clippedStart - start, false,
                                       std::make_unique<roll::Placement> (std::move (snapshot)), nullptr });
            }
        }
        if (clipboard.empty() && clipboardAutomation.empty() && ! globalTime)
        {
            clipboardGlobalTime = false;
            clipboardDuration = 0.0;
            return false;
        }

        if (cut)
        {
            if (rangeSelection)
                deleteRangeSelection();
            else
                deleteSelectedClips();
        }
        return true;
    }

    bool pasteClipboard()
    {
        return pasteClipboardAt (owner.activeEditBeat(), false);
    }

    bool pasteClipboardAt (double beat, bool insertTime)
    {
        if (clipboard.empty() && clipboardAutomation.empty()
            && (! insertTime || ! clipboardGlobalTime || clipboardDuration <= 0.0))
            return false;

        const int baseTrackRow = clipboardGlobalTime ? 0 : project.trackIndex (project.selectedTrackId);
        if (baseTrackRow < 0)
            return false;

        std::vector<int> targetTrackIds;
        targetTrackIds.reserve (clipboard.size());
        for (const auto& item : clipboard)
        {
            const int targetRow = baseTrackRow + item.trackOffset;
            if (targetRow < 0 || targetRow >= static_cast<int> (project.tracks.size()))
            {
                notifyAction ("No destination track is available for all clips.", icons::Icon::Pointer, false, 900);
                return true;
            }
            const auto& targetTrack = *project.tracks[static_cast<std::size_t> (targetRow)];
            if (targetTrack.frozen
                || (item.audio && targetTrack.type != roll::TrackType::Audio)
                || (! item.audio && targetTrack.type != roll::TrackType::Midi))
            {
                notifyAction ("The track type does not match the copied clip.", icons::Icon::Pointer, false, 900);
                return true;
            }
            targetTrackIds.push_back (targetTrack.id);
        }

        project.beginEdit();
        if (insertTime
            && (! clipboardGlobalTime || clipboardDuration <= 0.0
                || ! project.insertSilence (beat, clipboardDuration)))
        {
            project.endEdit();
            project.undo();
            notifyAction ("Could not insert the copied time range.", icons::Icon::Pointer, false, 900);
            return true;
        }
        if (clipboard.empty() && clipboardAutomation.empty())
        {
            project.endEdit();
            setInsertMarker (beat + clipboardDuration);
            return true;
        }
        std::vector<ClipSelection> pasted;
        bool succeeded = true;
        double pastedEnd = beat;
        for (std::size_t i = 0; i < clipboard.size(); ++i)
        {
            const auto& item = clipboard[i];
            const int targetTrackId = targetTrackIds[i];
            const double start = beat + item.relativeStart;
            const double length = item.audio
                ? (item.audioClip != nullptr ? item.audioClip->lengthBeats : 0.0)
                : (item.midiClip != nullptr ? item.midiClip->clip.length() : 0.0);
            const int id = item.audio
                ? (item.audioClip != nullptr ? project.copyAudioClipReplacingRange (*item.audioClip, targetTrackId, start) : -1)
                : (item.midiClip != nullptr ? project.copyClipReplacingRange (*item.midiClip, targetTrackId, start) : -1);
            if (id < 0)
            {
                succeeded = false;
                break;
            }
            pasted.push_back ({ targetTrackId, id, item.audio });
            pastedEnd = std::max (pastedEnd, start + length);
        }
        if (succeeded && clipboardGlobalTime)
            succeeded = pasteAutomationClipboardAt (beat);
        project.endEdit();
        if (! succeeded)
        {
            project.undo();
            notifyAction ("Could not paste the clips here.", icons::Icon::Pointer, false, 900);
            return true;
        }

        if (pasted.empty())
        {
            setInsertMarker (beat + clipboardDuration);
            repaint();
            return true;
        }

        selectedClips = std::move (pasted);
        selectionAnchor = selectedClips.front();
        setProjectSelection (selectedClips.back());
        updateRangeFromSelection (true);
        setInsertMarker (pastedEnd);
        repaint();
        return true;
    }

    bool pasteAutomationClipboardAt (double beat)
    {
        constexpr double epsilon = 1.0e-9;
        const double pasteEnd = beat + clipboardDuration;
        for (const auto& item : clipboardAutomation)
        {
            const int trackId = item.trackOffset < 0
                ? 0
                : item.trackOffset < static_cast<int> (project.tracks.size())
                    ? project.tracks[static_cast<std::size_t> (item.trackOffset)]->id : -1;
            auto* track = trackId == 0 ? project.masterTrack.get() : project.track (trackId);
            if (track == nullptr || track->frozen)
                return false;

            auto envelope = item.envelope;
            const auto existing = std::find_if (
                track->automation.begin(), track->automation.end(),
                [&envelope] (const auto& candidate)
                {
                    return candidate.target == envelope.target;
                });
            std::vector<roll::AutomationPoint> pastedPoints;
            pastedPoints.reserve (envelope.points.size());
            for (auto point : envelope.points)
            {
                point.beat += beat;
                pastedPoints.push_back (point);
            }
            if (existing != track->automation.end())
            {
                envelope.target.currentValue = existing->target.currentValue;
                envelope.points.clear();
                for (const auto& point : existing->points)
                {
                    if (point.beat < beat - epsilon || point.beat > pasteEnd + epsilon)
                        envelope.points.push_back (point);
                }
            }
            envelope.points.insert (envelope.points.end(),
                                    pastedPoints.begin(), pastedPoints.end());
            std::stable_sort (envelope.points.begin(), envelope.points.end(),
                [] (const auto& a, const auto& b) { return a.beat < b.beat; });
            std::vector<roll::AutomationPoint> normalized;
            normalized.reserve (envelope.points.size());
            for (const auto& point : envelope.points)
            {
                if (! normalized.empty()
                    && std::abs (normalized.back().beat - point.beat) <= epsilon)
                    normalized.back() = point;
                else
                    normalized.push_back (point);
            }
            envelope.points = std::move (normalized);
            if (! project.setAutomationEnvelope (trackId, std::move (envelope)))
                return false;
        }
        return true;
    }

    void setLinkedAudioClipFades (int trackId, int clipId, double fadeIn, double fadeOut)
    {
        const auto* sourceTrack = project.track (trackId);
        const auto* sourceClip = sourceTrack != nullptr
            ? sourceTrack->findAudioClip (clipId) : nullptr;
        if (sourceTrack == nullptr || sourceClip == nullptr)
            return;

        project.setAudioClipFades (trackId, clipId, fadeIn, fadeOut);
        if (sourceTrack->linkedGroupId <= 0)
            return;

        const double start = sourceClip->start;
        const double end = sourceClip->end();
        for (const auto& candidateTrack : project.tracks)
        {
            if (candidateTrack->id == trackId
                || candidateTrack->linkedGroupId != sourceTrack->linkedGroupId
                || candidateTrack->type != roll::TrackType::Audio
                || candidateTrack->frozen)
                continue;
            const auto candidate = std::find_if (
                candidateTrack->audioClips.begin(), candidateTrack->audioClips.end(),
                [start, end] (const auto& clip)
                {
                    return std::abs (clip->start - start) <= 1.0e-7
                        && std::abs (clip->end() - end) <= 1.0e-7;
                });
            if (candidate != candidateTrack->audioClips.end())
                project.setAudioClipFades (
                    candidateTrack->id, (*candidate)->id, fadeIn, fadeOut);
        }
    }

    void setLinkedAudioClipFadeCurves (
        int trackId, int clipId, double fadeInCurve, double fadeOutCurve)
    {
        const auto* sourceTrack = project.track (trackId);
        const auto* sourceClip = sourceTrack != nullptr
            ? sourceTrack->findAudioClip (clipId) : nullptr;
        if (sourceTrack == nullptr || sourceClip == nullptr)
            return;

        project.setAudioClipFadeCurves (trackId, clipId, fadeInCurve, fadeOutCurve);
        if (sourceTrack->linkedGroupId <= 0)
            return;

        const double start = sourceClip->start;
        const double end = sourceClip->end();
        for (const auto& candidateTrack : project.tracks)
        {
            if (candidateTrack->id == trackId
                || candidateTrack->linkedGroupId != sourceTrack->linkedGroupId
                || candidateTrack->type != roll::TrackType::Audio
                || candidateTrack->frozen)
                continue;
            const auto candidate = std::find_if (
                candidateTrack->audioClips.begin(), candidateTrack->audioClips.end(),
                [start, end] (const auto& clip)
                {
                    return std::abs (clip->start - start) <= 1.0e-7
                        && std::abs (clip->end() - end) <= 1.0e-7;
                });
            if (candidate != candidateTrack->audioClips.end())
                project.setAudioClipFadeCurves (
                    candidateTrack->id, (*candidate)->id, fadeInCurve, fadeOutCurve);
        }
    }

    bool applyFadesToSelection()
    {
        std::vector<ClipSelection> audio;
        if (hasRangeSelection)
        {
            const double start = std::min (rangeStartBeat, rangeEndBeat);
            const double end = std::max (rangeStartBeat, rangeEndBeat);
            for (const auto& track : project.tracks)
                if (! track->frozen && track->type == roll::TrackType::Audio)
                    for (const auto& clip : track->audioClips)
                        if (clip->start < end && clip->end() > start)
                            audio.push_back ({ track->id, clip->id, true });
        }
        else
            for (const auto& selected : selectedClips)
                if (selected.audio)
                    audio.push_back (selected);

        if (audio.empty())
            return false;

        const double fadeBeats = std::max (1.0 / 64.0, owner.bpm * 0.004 / 60.0);
        project.beginEdit();
        bool changed = false;
        for (const auto& selected : audio)
        {
            const auto* track = project.track (selected.trackId);
            const auto* clip = track != nullptr ? track->findAudioClip (selected.clipId) : nullptr;
            if (clip == nullptr)
                continue;
            const double fadeIn = std::min (clip->lengthBeats,
                                            std::max (clip->fadeInBeats, fadeBeats));
            const double fadeOut = std::min (clip->lengthBeats,
                                             std::max (clip->fadeOutBeats, fadeBeats));
            if (fadeIn != clip->fadeInBeats || fadeOut != clip->fadeOutBeats)
                changed |= project.setAudioClipFades (
                    selected.trackId, selected.clipId, fadeIn, fadeOut);
        }
        if (changed)
            project.endEdit();
        else
            project.cancelEdit();
        if (changed)
            notifyAction ("Short fades applied to selected audio.", icons::Icon::Pointer, false, 700);
        return true;
    }

    bool reverseAudioSelection()
    {
        constexpr double epsilon = 1.0e-9;
        std::vector<ClipSelection> audio;
        const bool timeRange = hasRangeSelection;
        double start = std::min (rangeStartBeat, rangeEndBeat);
        double end = std::max (rangeStartBeat, rangeEndBeat);
        if (timeRange && end <= start + epsilon)
            return false;

        if (! timeRange)
            for (const auto& selected : selectedClips)
                if (selected.audio)
                    audio.push_back (selected);
        if (! timeRange && audio.empty() && project.selectedAudioClipId >= 0)
            audio.push_back ({ project.selectedTrackId, project.selectedAudioClipId, true });

        project.beginEdit();
        if (timeRange)
        {
            for (const auto& track : project.tracks)
            {
                if (track->frozen || track->type != roll::TrackType::Audio)
                    continue;
                std::vector<int> splitAtEnd;
                for (const auto& clip : track->audioClips)
                    if (clip->start < end - epsilon && clip->end() > end + epsilon)
                        splitAtEnd.push_back (clip->id);
                for (const int id : splitAtEnd)
                    if (project.splitAudioClip (track->id, id, end) < 0)
                    {
                        project.cancelEdit();
                        return false;
                    }

                std::vector<int> splitAtStart;
                for (const auto& clip : track->audioClips)
                    if (clip->start < start - epsilon && clip->end() > start + epsilon)
                        splitAtStart.push_back (clip->id);
                for (const int id : splitAtStart)
                    if (project.splitAudioClip (track->id, id, start) < 0)
                    {
                        project.cancelEdit();
                        return false;
                    }

                for (const auto& clip : track->audioClips)
                    if (clip->start >= start - epsilon && clip->end() <= end + epsilon)
                        audio.push_back ({ track->id, clip->id, true });
            }
        }
        if (audio.empty())
        {
            project.cancelEdit();
            return false;
        }

        bool changed = false;
        for (const auto& selected : audio)
        {
            const auto* track = project.track (selected.trackId);
            const auto* clip = track != nullptr ? track->findAudioClip (selected.clipId) : nullptr;
            if (clip == nullptr)
                continue;
            changed |= project.setAudioClipPlayback (
                selected.trackId, selected.clipId, clip->pitchSemitones, clip->pitchCents,
                clip->gainDb, clip->warpMode, ! clip->reverse);
        }
        if (! changed)
        {
            project.cancelEdit();
            return false;
        }
        project.endEdit();
        notifyAction ("Selected audio reversed.", icons::Icon::Pointer, false, 700);
        return true;
    }

    void selectAll()
    {
        selectedClips.clear();
        selectionAnchor = {};
        double start = std::numeric_limits<double>::max();
        double end = 0.0;
        int first = -1, last = -1;
        for (size_t row = 0; row < project.tracks.size(); ++row)
        {
            const auto& track = *project.tracks[row];
            if (track.frozen)
                continue;
            bool rowHasClips = false;
            if (track.type == roll::TrackType::Audio)
            {
                for (const auto& clip : track.audioClips)
                {
                    start = std::min (start, clip->start);
                    end = std::max (end, clip->end());
                    rowHasClips = true;
                }
            }
            else
            {
                for (const auto& clip : track.clips)
                {
                    start = std::min (start, clip->start);
                    end = std::max (end, clip->end());
                    rowHasClips = true;
                }
            }
            if (rowHasClips)
            {
                if (first < 0) first = static_cast<int> (row);
                last = static_cast<int> (row);
            }
        }

        if (first < 0 || end <= start)
            return;

        hasRangeSelection = true;
        rangeStartBeat = start;
        rangeEndBeat = end;
        rangeStartTrack = first;
        rangeEndTrack = last;
        project.selectClip (project.tracks[static_cast<std::size_t> (first)]->id, -1);
        repaint();
    }

    void deleteRangeSelection()
    {
        const double start = std::min (rangeStartBeat, rangeEndBeat);
        const double end = std::max (rangeStartBeat, rangeEndBeat);
        if (end - start <= 1.0e-9)
            return;

        const int first = std::min (rangeStartTrack, rangeEndTrack);
        const int last = std::max (rangeStartTrack, rangeEndTrack);
        project.beginEdit();
        bool changed = false;
        for (int row = first; row <= last && row < static_cast<int> (project.tracks.size()); ++row)
        {
            const auto* track = project.tracks[static_cast<std::size_t> (row)].get();
            if (project.deleteRange (track->id, start, end))
                changed = true;
        }
        project.endEdit();
        if (changed)
            notifyAction ("Track removed", icons::Icon::Eraser, false, 700);
        repaint();
    }

    int trackIndexAt (int y) const
    {
        return owner.rowAt (y);
    }

    int trackIdAt (int row) const
    {
        if (row == static_cast<int> (project.tracks.size()))
            return 0;
        if (row >= 0 && row < static_cast<int> (project.tracks.size()))
            return project.tracks[static_cast<std::size_t> (row)]->id;
        return -1;
    }

    void updateDragTarget (const SourceDetails& details)
    {
        const auto description = details.description.toString();
        const int target = trackIndexAt (details.localPosition.y);
        dragDropIsAudio = description.startsWith ("audio:");
        int sourceTrackId = -1, sourceDeviceId = -1;
        dragDropIsDevice = parseDeviceDragDescription (
            description, sourceTrackId, sourceDeviceId, dragDropIsCopy);
        const bool midiDrop = description.startsWith ("browser-item:")
            && juce::File (description.substring (13)).hasFileExtension (".mid;.midi");
        dragTrackIndex = target;
        dragBeat = snapClipBeat (details.localPosition.x / owner.pixelsPerBeat);
        dragDropAllowed = false;
        const int trackId = trackIdAt (target);
        if (dragDropIsAudio)
            dragDropAllowed = owner.canAcceptAudioDrop
                           && owner.canAcceptAudioDrop (juce::File (description.substring (6)), trackId);
        else if (midiDrop)
        {
            const auto* track = project.track (trackId);
            dragDropAllowed = track != nullptr;
        }
        else if (description.startsWith ("plugin:"))
            dragDropAllowed = owner.canAcceptPluginDrop
                           && owner.canAcceptPluginDrop (description.substring (7), trackId);
        else if (dragDropIsDevice)
            dragDropAllowed = owner.canAcceptDeviceDrop
                           && owner.canAcceptDeviceDrop (
                                  sourceTrackId, sourceDeviceId, trackId, dragDropIsCopy);
        setMouseCursor (dragDropAllowed
            ? dragDropIsDevice && ! dragDropIsCopy ? juce::MouseCursor::DraggingHandCursor
                                                   : juce::MouseCursor::CopyingCursor
            : juce::MouseCursor::NormalCursor);
        repaint();
    }

    static bool isAudioFile (const juce::File& file)
    {
        const auto extension = file.getFileExtension().toLowerCase();
        return extension == ".wav" || extension == ".wave" || extension == ".aif"
            || extension == ".aiff" || extension == ".flac" || extension == ".ogg";
    }

    void updateFileDragTarget (const juce::StringArray& files, int x, int y)
    {
        const juce::File file (files.size() == 1 ? files[0] : juce::String());
        dragDropIsAudio = isAudioFile (file);
        dragTrackIndex = trackIndexAt (y);
        dragBeat = snapClipBeat (static_cast<double> (x) / owner.pixelsPerBeat);
        dragDropAllowed = false;
        if (files.size() == 1 && dragDropIsAudio && owner.canAcceptAudioDrop)
        {
            const int trackId = trackIdAt (dragTrackIndex);
            dragDropAllowed = owner.canAcceptAudioDrop (file, trackId);
        }
        else if (files.size() == 1 && file.hasFileExtension (".mid;.midi"))
            dragDropAllowed = true;
        setMouseCursor (dragDropAllowed ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    void updateCursor (juce::Point<float> position)
    {
        if (mode == Mode::Resize || mode == Mode::ResizeLeft
            || mode == Mode::TimeStretch || mode == Mode::TimeStretchLeft)
        {
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            return;
        }

        if (mode == Mode::FadeIn || mode == Mode::FadeOut)
        {
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            return;
        }

        if (mode == Mode::FadeInCurve || mode == Mode::FadeOutCurve)
        {
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            return;
        }

        if (mode == Mode::Move || mode == Mode::Slip)
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            return;
        }

        const auto h = hit (position);
        if (h.frozenClip != nullptr)
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            return;
        }
        if (h.audioClip != nullptr || h.clip != nullptr)
        {
            const float left = static_cast<float> (
                (h.audioClip != nullptr ? h.audioClip->start : h.clip->start) * owner.pixelsPerBeat);
            const float right = static_cast<float> (
                (h.audioClip != nullptr ? h.audioClip->end() : h.clip->end()) * owner.pixelsPerBeat);
            if (position.x < left + 7.0f || position.x > right - 7.0f)
            {
                setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
                return;
            }
        }
        if (fadeModeAt (h, position) != Mode::None)
        {
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            return;
        }
        if (isClipTimeSelectionArea (h, position))
        {
            setMouseCursor (juce::MouseCursor::IBeamCursor);
            return;
        }
        if (h.clip == nullptr && h.audioClip == nullptr)
        {
            setMouseCursor (juce::MouseCursor::NormalCursor);
            return;
        }

        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    Mode fadeModeAt (const Hit& h, juce::Point<float> position) const
    {
        if (h.audioClip == nullptr)
            return Mode::None;

        if (owner.rowHeight (h.trackIndex) <= collapsedTrackHeight)
            return Mode::None;

        const float rowTop = static_cast<float> (owner.rowTop (h.trackIndex) + 22);
        const float left = static_cast<float> (h.audioClip->start * owner.pixelsPerBeat);
        const float right = static_cast<float> (h.audioClip->end() * owner.pixelsPerBeat);
        const float inset = std::min (4.5f, (right - left) * 0.5f);
        const float fadeInX = std::clamp (left + static_cast<float> (h.audioClip->fadeInBeats
                                                                     * owner.pixelsPerBeat),
                                          left + inset, right - inset);
        const float fadeOutX = std::clamp (right - static_cast<float> (h.audioClip->fadeOutBeats
                                                                       * owner.pixelsPerBeat),
                                           left + inset, right - inset);
        constexpr float curveHandleProgress = 0.25f;
        const float fadeTop = static_cast<float> (owner.rowTop (h.trackIndex) + 22);
        const float fadeBottom = static_cast<float> (owner.rowTop (h.trackIndex) + 70);
        const float inCurveX = left + (fadeInX - left) * curveHandleProgress;
        const float outCurveX = fadeOutX + (right - fadeOutX) * curveHandleProgress;
        const float inCurveY = fadeBottom - (fadeBottom - fadeTop) * static_cast<float> (
            roll::audioFadeCurveValue (curveHandleProgress, h.audioClip->fadeInCurve));
        const float outCurveY = fadeTop + (fadeBottom - fadeTop) * static_cast<float> (
            roll::audioFadeCurveValue (curveHandleProgress, h.audioClip->fadeOutCurve));
        const float inCurveDistance = h.audioClip->fadeInBeats > 0.02
            ? std::hypot (position.x - inCurveX, position.y - inCurveY)
            : std::numeric_limits<float>::max();
        const float outCurveDistance = h.audioClip->fadeOutBeats > 0.02
            ? std::hypot (position.x - outCurveX, position.y - outCurveY)
            : std::numeric_limits<float>::max();
        if (std::min (inCurveDistance, outCurveDistance) <= 9.0f)
            return inCurveDistance <= outCurveDistance ? Mode::FadeInCurve : Mode::FadeOutCurve;

        const float inDistance = std::hypot (position.x - fadeInX, position.y - rowTop);
        const float outDistance = std::hypot (position.x - fadeOutX, position.y - rowTop);
        constexpr float handleRadius = 10.0f;
        if (inDistance > handleRadius && outDistance > handleRadius)
            return Mode::None;
        return inDistance <= outDistance ? Mode::FadeIn : Mode::FadeOut;
    }

    bool isClipTimeSelectionArea (const Hit& h, juce::Point<float> position) const
    {
        if ((h.clip == nullptr && h.audioClip == nullptr) || h.trackIndex < 0)
            return false;

        const int rowHeight = owner.rowHeight (h.trackIndex);
        if (rowHeight <= collapsedTrackHeight)
            return false;

        const float clipTop = static_cast<float> (owner.rowTop (h.trackIndex) + 4);
        const float clipBottom = static_cast<float> (owner.rowTop (h.trackIndex) + rowHeight - 5);
        const float right = static_cast<float> (
            (h.audioClip != nullptr ? h.audioClip->end() : h.clip->end()) * owner.pixelsPerBeat);
        constexpr float titleHeight = 14.0f;
        return position.y >= clipTop + titleHeight && position.y < clipBottom
            && position.x <= right - 7.0f;
    }

    static void drawGhostClipPreview (juce::Graphics& g,
                                      juce::Rectangle<float> preview,
                                      juce::Colour clipColour,
                                      const juce::String& name,
                                      const juce::String& badge,
                                      bool allowed)
    {
        if (preview.isEmpty())
            return;

        const auto colour = allowed ? clipColour : theme::textDim();
        g.setColour (colour.withAlpha (allowed ? 0.34f : 0.16f));
        g.fillRoundedRectangle (preview, 5.0f);

        if (preview.getHeight() >= 24.0f)
        {
            g.saveState();
            juce::Path shape;
            shape.addRoundedRectangle (preview, 5.0f);
            g.reduceClipRegion (shape);
            g.setColour (colour.withAlpha (allowed ? 0.44f : 0.22f));
            g.fillRect (preview.withHeight (17.0f));
            g.restoreState();
        }

        g.setColour (allowed ? colour.brighter (0.35f) : colour);
        g.drawRoundedRectangle (preview, 5.0f, 1.8f);

        if (preview.getWidth() >= 36.0f)
        {
            const juce::String label = allowed
                ? (preview.getWidth() >= 96.0f && name.isNotEmpty()
                    ? (badge + "  " + name) : badge)
                : juce::String ("INCOMPATIBLE TYPE");
            const auto textRect = preview.getHeight() >= 24.0f
                ? preview.withHeight (17.0f).toNearestInt().reduced (6, 0)
                : preview.toNearestInt().reduced (5, 0);
            g.setColour (theme::ThemeColors::text_primary);
            g.setFont (theme::fontOptions (11.0f, juce::Font::bold));
            g.drawText (label, textRect, juce::Justification::centredLeft, true);
        }
    }

    void drawMovePreview (juce::Graphics& g, double ppb)
    {
        if (! movePreviewActive || mode != Mode::Move || movePreviewTrackIndex < 0
            || movePreviewTrackIndex >= static_cast<int> (project.tracks.size()))
            return;

        if (! multiDragSources.empty())
        {
            for (const auto& item : multiMovePreviewItems)
            {
                const int rowTop = owner.rowTop (item.trackIndex);
                const int rowHeight = owner.rowHeight (item.trackIndex);
                if (rowHeight <= 0 || item.length <= 0.0)
                    continue;

                const juce::Rectangle<float> preview (
                    static_cast<float> (item.start * ppb), static_cast<float> (rowTop + 4),
                    static_cast<float> (item.length * ppb),
                    static_cast<float> (std::max (1, rowHeight - 9)));
                const juce::String badge = movePreviewIsCopy
                    ? (item.replacesSource ? "REPLACE" : "COPY") : "MOVE";
                drawGhostClipPreview (g, preview, item.colour, item.name, badge, movePreviewAllowed);
            }
            return;
        }

        const auto* track = project.track (curTrack);
        double length = origLen;
        juce::Colour clipColour = track != nullptr ? owner.colourFor (*track) : theme::accent();
        juce::String clipName ("Clip");
        if (track != nullptr)
        {
            if (curAudioClipId >= 0)
            {
                if (const auto* clip = track->findAudioClip (curAudioClipId))
                {
                    length = clip->lengthBeats;
                    if (clip->colour != 0)
                        clipColour = juce::Colour (static_cast<juce::uint32> (clip->colour));
                    if (! clip->name.empty())
                        clipName = juce::String::fromUTF8 (clip->name.c_str());
                }
            }
            else if (const auto* clip = track->find (curClip))
            {
                length = clip->clip.length();
                if (clip->colour != 0)
                    clipColour = juce::Colour (static_cast<juce::uint32> (clip->colour));
                if (! clip->name.empty())
                    clipName = juce::String::fromUTF8 (clip->name.c_str());
            }
        }

        const int rowTop = owner.rowTop (movePreviewTrackIndex);
        const int rowHeight = owner.rowHeight (movePreviewTrackIndex);
        if (rowHeight <= 0 || length <= 0.0)
            return;

        const juce::Rectangle<float> preview (
            static_cast<float> (movePreviewStart * ppb),
            static_cast<float> (rowTop + 4),
            static_cast<float> (length * ppb),
            static_cast<float> (std::max (1, rowHeight - 9)));
        const juce::String badge = movePreviewReplacesSource ? "REPLACE"
                                 : movePreviewIsCopy ? "COPY" : "MOVE";
        drawGhostClipPreview (g, preview, clipColour, clipName, badge, movePreviewAllowed);
    }

    void drawActionHint (juce::Graphics& g)
    {
        if (mode == Mode::None || ! dragActive)
            return;

        const auto* track = project.track (curTrack);
        double clipStart = 0.0, clipLength = 0.0;
        if (curAudioClipId >= 0)
        {
            const auto* clip = track != nullptr ? track->findAudioClip (curAudioClipId) : nullptr;
            if (clip == nullptr) return;
            clipStart = clip->start;
            clipLength = clip->lengthBeats;
        }
        else
        {
            const auto* clip = track != nullptr ? track->find (curClip) : nullptr;
            if (clip == nullptr) return;
            clipStart = clip->start;
            clipLength = clip->clip.length();
        }

        const juce::String snapSuffix =
            (activeSnapFeedback.active && activeSnapFeedback.label.isNotEmpty())
                ? (" [" + activeSnapFeedback.label + "]")
                : "";
        juce::String message;
        if (mode == Mode::TimeStretch || mode == Mode::TimeStretchLeft)
            message = "Time-stretch: " + juce::String (clipLength / 4.0, 1) + " bars";
        else if (mode == Mode::Resize || mode == Mode::ResizeLeft)
            message = formatBarBeat (clipStart) + " | Len " + juce::String (clipLength, 2) + " b" + snapSuffix;
        else if (mode == Mode::FadeIn || mode == Mode::FadeOut)
        {
            const auto* clip = track->findAudioClip (curAudioClipId);
            if (clip == nullptr) return;
            const double fadeLength = mode == Mode::FadeIn ? clip->fadeInBeats : clip->fadeOutBeats;
            message = (mode == Mode::FadeIn ? "Fade-in: " : "Fade-out: ")
                    + juce::String (fadeLength, 2) + " beats";
        }
        else if (mode == Mode::FadeInCurve || mode == Mode::FadeOutCurve)
        {
            const auto* clip = track->findAudioClip (curAudioClipId);
            if (clip == nullptr) return;
            const double curve = mode == Mode::FadeInCurve ? clip->fadeInCurve : clip->fadeOutCurve;
            message = (mode == Mode::FadeInCurve ? "Fade-in curve: " : "Fade-out curve: ")
                    + juce::String (curve, 2);
        }
        else if (mode == Mode::Slip)
        {
            if (curAudioClipId >= 0)
            {
                const auto* slipClip = track != nullptr
                    ? track->findAudioClip (curAudioClipId) : nullptr;
                if (slipClip == nullptr) return;
                clipStart = slipClip->start;
                message = "Slip content: source "
                        + juce::String (slipClip->sourceOffsetSeconds, 2) + " s";
            }
            else
            {
                const auto* slipClip = track != nullptr ? track->find (curClip) : nullptr;
                if (slipClip == nullptr) return;
                clipStart = slipClip->start;
                message = "Slip MIDI: " + juce::String (midiSlipDeltaBeats, 2) + " b";
            }
        }
        else if (movePreviewActive)
        {
            clipStart = movePreviewStart;
            const juce::String prefix = movePreviewReplacesSource ? "Replace "
                                      : movePreviewIsCopy ? "Copy " : "Move ";
            message = prefix + formatBarBeat (clipStart) + " | Len " + juce::String (clipLength, 2) + " b" + snapSuffix;
        }
        else
            message = formatBarBeat (clipStart) + " | Len " + juce::String (clipLength, 2) + " b" + snapSuffix;
        const int targetRow = movePreviewActive ? movePreviewTrackIndex : project.trackIndex (curTrack);
        const int hintWidth = mode == Mode::Resize || mode == Mode::ResizeLeft
                           || mode == Mode::TimeStretch || mode == Mode::TimeStretchLeft
            ? 320 : 275;
        const int x = std::clamp (static_cast<int> ((clipStart + clipLength) * owner.pixelsPerBeat) + 8,
                                  4, std::max (4, getWidth() - hintWidth - 4));
        const int y = owner.rowTop (targetRow) + 8;
        const auto hint = juce::Rectangle<int> (x, y, hintWidth, 24);
        g.setColour (theme::panel().withAlpha (0.96f));
        g.fillRoundedRectangle (hint.toFloat(), 5.0f);
        g.setColour (theme::accent());
        g.drawRoundedRectangle (hint.toFloat(), 5.0f, 1.0f);
        g.setColour (theme::text());
        g.setFont (theme::fontOptions (12.5f, juce::Font::bold));
        g.drawText (message, hint.reduced (7, 0), juce::Justification::centredLeft, true);
    }

    ProjectModel& project;
    ArrangementView& owner;
    std::unordered_map<int, AudioClipIndex> audioClipIndices;
    std::vector<int> visibleAudioClipIds;
    std::unordered_map<const roll::AudioPlacement*, WaveformPathCacheEntry>
        waveformPathCache;
    std::uint64_t waveformPathCacheClock = 0;
    WaveformPathScratch waveformScratch;
    roll::AutomationEnvelope automationEditEnvelope;
    juce::String automationPointValueText;
    int automationEditTrackId = -1, automationPointIndex = -1, automationEditRow = -1;
    int automationSegmentStartIndex = -1;
    bool automationPointWasExisting = false, automationWasDragged = false, automationDoubleClick = false;
    bool automationShiftWasDown = false;
    AutomationAxisLock automationAxisLock = AutomationAxisLock::None;
    double automationLastDragBeat = -1.0;
    double automationDragStartPointBeat = 0.0, automationDragStartPointValue = 0.0;
    juce::Point<float> automationDragStartPos;
    std::vector<roll::AutomationPoint> automationDragOrigPoints;
    Mode mode = Mode::None;
    MoveAxisLock moveAxisLock = MoveAxisLock::None;
    SnapFeedback activeSnapFeedback;
    bool clipMarqueeSelection = false;
    bool dragActive = false, movePreviewActive = false, movePreviewIsCopy = false, movePreviewAllowed = true;
    bool movePreviewReplacesSource = false;
    int movePreviewTrackIndex = -1;
    double movePreviewStart = 0.0;
    bool dragDropAllowed = false, dragDropIsAudio = false;
    bool dragDropIsDevice = false, dragDropIsCopy = false;
    int curTrack = -1, curClip = -1, curAudioClipId = -1;
    int dragTrackIndex = -1;
    double origStart = 0.0, origLen = 4.0, downBeat = 0.0, dragBeat = 0.0;
    double origSourceOffset = 0.0, midiSlipDeltaBeats = 0.0;
    std::vector<roll::Note> origMidiSlipNotes;
    double origFadeIn = 0.0, origFadeOut = 0.0;
    double origFadeInCurve = 0.0, origFadeOutCurve = 0.0, downY = 0.0;
    void applyClipColourToSelection (int clickedTrackId, int clickedClipId,
                                      bool clickedIsAudio, std::uint32_t colour)
    {
        if (hasRangeSelection && std::abs (rangeEndBeat - rangeStartBeat) > 1.0e-9)
        {
            const double start = std::min (rangeStartBeat, rangeEndBeat);
            const double end = std::max (rangeStartBeat, rangeEndBeat);
            const int firstRow = std::clamp (std::min (rangeStartTrack, rangeEndTrack), 0,
                                             static_cast<int> (project.tracks.size()) - 1);
            const int lastRow = std::clamp (std::max (rangeStartTrack, rangeEndTrack), 0,
                                            static_cast<int> (project.tracks.size()) - 1);
            project.beginEdit();
            for (int row = firstRow; row <= lastRow; ++row)
            {
                const auto* track = project.tracks[static_cast<std::size_t> (row)].get();
                if (track == nullptr || track->frozen)
                    continue;
                const int tid = track->id;
                if (track->type == roll::TrackType::Audio)
                {
                    std::vector<int> candidateIds;
                    for (const auto& ac : track->audioClips)
                        if (ac != nullptr && ac->end() > start + 1.0e-6 && ac->start < end - 1.0e-6)
                            candidateIds.push_back (ac->id);
                    for (const int id : candidateIds)
                    {
                        const auto* ac = track->findAudioClip (id);
                        if (ac == nullptr)
                            continue;
                        int targetId = id;
                        if (ac->start < start - 1.0e-6 && ac->end() > start + 1.0e-6)
                        {
                            const int rightId = project.splitAudioClip (tid, targetId, start);
                            if (rightId >= 0)
                                targetId = rightId;
                        }
                        if (const auto* targetClip = track->findAudioClip (targetId);
                            targetClip != nullptr && targetClip->start < end - 1.0e-6
                            && targetClip->end() > end + 1.0e-6)
                            project.splitAudioClip (tid, targetId, end);
                    }
                    for (const auto& ac : track->audioClips)
                        if (ac != nullptr && ac->end() > start + 1.0e-6 && ac->start < end - 1.0e-6)
                            project.setClipColour (tid, ac->id, true, colour);
                }
                else
                {
                    std::vector<int> candidateIds;
                    for (const auto& mc : track->clips)
                        if (mc != nullptr && mc->end() > start + 1.0e-6 && mc->start < end - 1.0e-6)
                            candidateIds.push_back (mc->id);
                    for (const int id : candidateIds)
                    {
                        const auto* mc = track->find (id);
                        if (mc == nullptr)
                            continue;
                        int targetId = id;
                        if (mc->start < start - 1.0e-6 && mc->end() > start + 1.0e-6)
                        {
                            const int rightId = project.splitClip (tid, targetId, start);
                            if (rightId >= 0)
                                targetId = rightId;
                        }
                        if (const auto* targetClip = track->find (targetId);
                            targetClip != nullptr && targetClip->start < end - 1.0e-6
                            && targetClip->end() > end + 1.0e-6)
                            project.splitClip (tid, targetId, end);
                    }
                    for (const auto& mc : track->clips)
                        if (mc != nullptr && mc->end() > start + 1.0e-6 && mc->start < end - 1.0e-6)
                            project.setClipColour (tid, mc->id, false, colour);
                }
            }
            project.endEdit();
            repaint();
            return;
        }

        if (selectedClips.size() > 1)
        {
            project.beginEdit();
            for (const auto& sel : selectedClips)
                project.setClipColour (sel.trackId, sel.clipId, sel.audio, colour);
            project.endEdit();
            repaint();
            return;
        }

        project.setClipColour (clickedTrackId, clickedClipId, clickedIsAudio, colour);
        repaint();
    }

    void showAutomationContextMenu (int targetTrackId, juce::Point<int> screenPosition)
    {
        const auto* track = targetTrackId == 0 ? project.masterTrack.get()
                                               : project.track (targetTrackId);
        const bool hasCurrentEnv = track != nullptr
            && findEnvelope (*track, owner.automationTarget) != nullptr;
        const bool hasTrackAutomation = track != nullptr && ! track->automation.empty();
        const bool hasAnyAutomation = (project.masterTrack != nullptr && ! project.masterTrack->automation.empty())
            || std::any_of (project.tracks.begin(), project.tracks.end(),
                            [] (const auto& t) { return t != nullptr && ! t->automation.empty(); });

        juce::Component::SafePointer<Lanes> safeThis (this);
        juce::PopupMenu menu;
        menu.addItem (1, theme::ui ("Clear Current Parameter Automation"), hasCurrentEnv);
        menu.addItem (2, theme::ui ("Clear All Automation on Track"), hasTrackAutomation);
        menu.addItem (3, theme::ui ("Clear All Automation in Project"), hasAnyAutomation);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (
            { screenPosition.x, screenPosition.y, 1, 1 }),
            [safeThis, targetTrackId] (int result)
            {
                if (safeThis == nullptr)
                    return;
                if (result == 1 && targetTrackId >= 0)
                    safeThis->project.removeAutomationEnvelope (
                        targetTrackId, safeThis->owner.automationTarget);
                else if (result == 2 && targetTrackId >= 0)
                    safeThis->project.clearAllAutomationForTrack (targetTrackId);
                else if (result == 3)
                    safeThis->project.clearAllAutomationInProject();
            });
    }

    bool hasRangeSelection = false;
    bool shiftClickedTimeArea = false;
    bool draggedAudioExternalHover = false;
    juce::File draggedAudioFile;
    bool resizeReplacedContent = false;
    bool timeStretchRejected = false;
    double rangeStartBeat = 0.0, rangeEndBeat = 0.0;
    int rangeStartTrack = 0, rangeEndTrack = 0;
    int selectedFrozenTrackId = -1;
    double shiftRangeAnchorBeat = -1.0;
    int shiftRangeAnchorTrack = -1;
    int multiDragAnchorTrackIndex = -1;
    int pendingRangeTrack = -1;
    std::vector<ClipSelection> selectedClips;
    std::vector<MultiDragSource> multiDragSources;
    std::vector<MovePreviewItem> multiMovePreviewItems;
    std::vector<ClipboardClip> clipboard;
    std::vector<ClipboardAutomation> clipboardAutomation;
    double clipboardDuration = 0.0;
    bool clipboardGlobalTime = false;
    std::unique_ptr<juce::TextEditor> clipRenameEditor;
    int clipRenameTrackId = -1, clipRenameId = -1;
    bool clipRenameIsAudio = false, clipRenameFinishing = false;
    std::unique_ptr<roll::Track> resizeTrackSnapshot;
    ClipSelection selectionAnchor, pendingSelection;
    juce::Point<float> selectionDownPosition;
};

// ============================================================ Ruler (ruler + loop bracket)

class ArrangementView::Ruler : public juce::Component, public juce::SettableTooltipClient
{
public:
    Ruler (ProjectModel& p, ArrangementView& o) : project (p), owner (o)
    {
        setTooltip ("On the ruler: drag vertically to zoom and horizontally to scroll.");
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::panelLight());
        g.setColour (theme::background().darker (0.28f));
        g.fillRect (0, 0, getWidth(), 10);
        g.setColour (theme::ThemeColors::border_subtle);
        g.drawHorizontalLine (10, 0.0f, static_cast<float> (getWidth()));

        const auto cb = g.getClipBounds();
        const double ppb = owner.pixelsPerBeat;

        // Loop bracket.
        const float lx0 = static_cast<float> (project.loopStart * ppb), lx1 = static_cast<float> (project.loopEnd * ppb);
        const bool loopInteraction = mode == Mode::LoopLeft || mode == Mode::LoopRight || mode == Mode::LoopMove
                                  || hoverMode == Mode::LoopLeft || hoverMode == Mode::LoopRight || hoverMode == Mode::LoopMove;
        const auto braceColour = loopInteraction
                               ? theme::accent().brighter (0.2f)
                               : owner.loopEnabled ? theme::accent() : theme::textDim().withAlpha (0.6f);
        g.setColour (braceColour);
        g.fillRect (lx0, 0.0f, lx1 - lx0, 8.0f);
        g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.4f));
        g.fillRect (lx0, 0.0f, 3.0f, 8.0f);
        g.fillRect (lx1 - 3.0f, 0.0f, 3.0f, 8.0f);

        for (std::size_t i = 0; i < project.locators.size(); ++i)
        {
            const auto& marker = project.locators[i];
            const float x = static_cast<float> (marker.beat * ppb);
            if (x < cb.getX() - 70.0f || x > cb.getRight() + 8.0f)
                continue;

            const bool emphasized = marker.id == project.selectedLocatorId || marker.id == hoveredLocatorId;
            const auto markerColour = emphasized ? theme::accent() : theme::textTertiary();

            juce::Path pole;
            pole.startNewSubPath (x, 0.0f);
            pole.lineTo (x, 26.0f);
            g.setColour (markerColour);
            g.strokePath (pole, juce::PathStrokeType (2.0f));

            juce::Path flag;
            flag.startNewSubPath (x + 1.0f, 1.0f);
            flag.lineTo (x + 14.0f, 1.0f);
            flag.lineTo (x + 11.0f, 7.0f);
            flag.lineTo (x + 14.0f, 13.0f);
            flag.lineTo (x + 1.0f, 13.0f);
            flag.closeSubPath();
            g.setColour (markerColour.withAlpha (0.82f));
            g.fillPath (flag);

            const bool hasGeneratedName = marker.name.empty() || marker.name == std::to_string (marker.id);
            const juce::String label = hasGeneratedName ? juce::String (static_cast<int> (i + 1))
                                                        : juce::String (marker.name);
            int labelWidth = std::clamp (label.length() * 7 + 12, 24, 76);
            if (! emphasized && i + 1 < project.locators.size())
            {
                const auto gap = static_cast<int> (
                    (project.locators[i + 1].beat - marker.beat) * ppb) - 18;
                labelWidth = std::min (labelWidth, gap);
            }

            if (labelWidth >= 20)
            {
                int labelX = static_cast<int> (x) + 16;
                if (labelX + labelWidth > getWidth() - 2)
                    labelX = static_cast<int> (x) - labelWidth - 2;
                labelX = std::clamp (labelX, 2, std::max (2, getWidth() - labelWidth - 2));
                const juce::Rectangle<int> labelBounds (labelX, 1, labelWidth, 13);
                g.setColour (markerColour.withAlpha (0.18f));
                g.fillRoundedRectangle (labelBounds.toFloat(), 3.0f);
                g.setColour (markerColour.withAlpha (emphasized ? 0.95f : 0.65f));
                g.drawRoundedRectangle (labelBounds.toFloat(), 3.0f, emphasized ? 1.3f : 0.8f);
                g.setColour (theme::text());
                g.setFont (theme::fontOptions (emphasized ? 12.5f : 11.5f, juce::Font::bold));
                g.drawText (label, labelBounds.reduced (4, 0), juce::Justification::centredLeft, true);
            }
        }
        if (hoveredInfo.isNotEmpty())
        {
            const auto font = juce::Font (theme::fontOptions (12.0f));
            const int width = std::clamp (hoveredInfo.length() * 7 + 14, 80, 320);
            const juce::Rectangle<int> hint (
                std::clamp (static_cast<int> (lastMouseX) + 10, 2, std::max (2, getWidth() - width - 2)),
                2, width, 20);
            g.setColour (theme::panel().withAlpha (0.97f));
            g.fillRoundedRectangle (hint.toFloat(), 4.0f);
            g.setColour (theme::accent());
            g.drawRoundedRectangle (hint.toFloat(), 4.0f, 1.0f);
            g.setColour (theme::text());
            g.setFont (font);
            g.drawText (hoveredInfo, hint.reduced (6, 0), juce::Justification::centredLeft, true);
        }

        const bool leftActive = mode == Mode::LoopLeft || (mode == Mode::Seek && hoverMode == Mode::LoopLeft);
        const bool rightActive = mode == Mode::LoopRight || (mode == Mode::Seek && hoverMode == Mode::LoopRight);
        if (leftActive || rightActive)
        {
            g.setColour (theme::ThemeColors::text_primary);
            if (leftActive)
                g.fillRoundedRectangle (lx0 - 2.0f, 0.0f, 5.0f, 10.0f, 2.0f);
            if (rightActive)
                g.fillRoundedRectangle (lx1 - 3.0f, 0.0f, 5.0f, 10.0f, 2.0f);
        }

        g.setFont (theme::fontOptions (11.5f));
        const double visibleStartBeat = std::max (0.0, cb.getX() / ppb - 4.0);
        const double visibleEndBeat = cb.getRight() / ppb + 1.0;
        const int barsPerLabel = arrangementBarStride (ppb);
        std::vector<std::pair<double, int>> visibleBars;
        int barsBeforeSegment = 0;
        for (std::size_t signatureIndex = 0;
             signatureIndex < project.timeSignatures.size(); ++signatureIndex)
        {
            const auto& signature = project.timeSignatures[signatureIndex];
            const double barLength = signature.numerator * 4.0 / signature.denominator;
            const double segmentEnd = signatureIndex + 1 < project.timeSignatures.size()
                ? project.timeSignatures[signatureIndex + 1].beat
                : std::max (project.totalBeats, visibleEndBeat + barLength);
            if (barLength <= 0.0 || segmentEnd <= signature.beat)
                continue;

            const int barsInSegment = std::max (1, static_cast<int> (
                std::ceil ((segmentEnd - signature.beat) / barLength - 1.0e-9)));
            if (segmentEnd < visibleStartBeat)
            {
                barsBeforeSegment += barsInSegment;
                continue;
            }

            const int firstBar = std::max (0, static_cast<int> (
                std::floor ((visibleStartBeat - signature.beat) / barLength)));
            for (int barIndex = firstBar; barIndex < barsInSegment; ++barIndex)
            {
                const double beat = signature.beat + barIndex * barLength;
                if (beat > visibleEndBeat || beat >= segmentEnd - 1.0e-9)
                    break;
                visibleBars.emplace_back (beat, barsBeforeSegment + barIndex + 1);
            }
            barsBeforeSegment += barsInSegment;
        }

        int minorBarStride = 1;
        while (minorBarStride < barsPerLabel && minorBarStride * 4.0 * ppb < 10.0)
            minorBarStride *= 2;

        const float rulerBottom = static_cast<float> (getHeight());
        const float minorTickTop = std::max (12.0f, rulerBottom - 5.0f);
        const float beatTickTop = std::max (12.0f, rulerBottom - 4.0f);

        // Pass 1: bar ticks (major bars span the label band; minor bars sit at the bottom edge).
        for (const auto& [beat, barNumber] : visibleBars)
        {
            const int x = juce::roundToInt (beat * ppb);
            const int zeroBasedBar = barNumber - 1;
            const bool isMajor = (zeroBasedBar % barsPerLabel == 0);
            if (isMajor)
            {
                g.setColour (theme::textDim());
                g.drawVerticalLine (x, 12.0f, rulerBottom);
            }
            else if (zeroBasedBar % minorBarStride == 0)
            {
                g.setColour (theme::textDim().withAlpha (0.55f));
                g.drawVerticalLine (x, minorTickTop, rulerBottom);
            }
        }

        for (const auto& signature : project.timeSignatures)
        {
            const int x = juce::roundToInt (signature.beat * ppb);
            if (x < cb.getX() - 40 || x > cb.getRight() + 8)
                continue;
            const auto sigText = juce::String (signature.numerator) + "/"
                               + juce::String (signature.denominator);
            const auto badge = juce::Rectangle<int> (x + 22, 13, 30, 14);
            g.setColour (theme::accent().withAlpha (0.16f));
            g.fillRoundedRectangle (badge.toFloat(), 3.0f);
            g.setColour (theme::accent());
            g.setFont (Fonts::mono (10.0f));
            g.drawText (sigText, badge, juce::Justification::centred, true);
        }

        // Pass 2: beat ticks along the bottom edge so they stay below bar labels.
        const int firstBeat = std::max (0, static_cast<int> (std::floor (visibleStartBeat)));
        const int lastBeat = static_cast<int> (std::ceil (visibleEndBeat));
        for (int beat = firstBeat; beat <= lastBeat; ++beat)
        {
            const bool bar = std::any_of (visibleBars.begin(), visibleBars.end(),
                [beat] (const auto& item) { return std::abs (item.first - beat) < 1.0e-6; });
            if (bar || ppb < 14.0)
                continue;
            const int x = juce::roundToInt (beat * ppb);
            g.setColour (theme::textDim().withAlpha (0.45f));
            g.drawVerticalLine (x, beatTickTop, rulerBottom);
        }

        // Pass 3: bar numbers drawn after ticks in the band above minor/beat ticks.
        g.setColour (theme::text());
        const int labelHeight = std::max (10, getHeight() - 17);
        for (const auto& [beat, barNumber] : visibleBars)
        {
            if ((barNumber - 1) % barsPerLabel != 0)
                continue;
            const int x = juce::roundToInt (beat * ppb);
            g.drawText (juce::String (barNumber), x + 4, 12,
                        std::clamp (juce::roundToInt (barsPerLabel * 4.0 * ppb) - 6, 32, 64),
                        labelHeight, juce::Justification::centredLeft, false);
        }

        g.setColour (theme::playhead());
        juce::Path tri;
        const float px = static_cast<float> (owner.playhead * ppb);
        tri.addTriangle (px - 4.0f, 10.0f, px + 4.0f, 10.0f, px, 18.0f);
        g.fillPath (tri);

        if (mode == Mode::LoopLeft || mode == Mode::LoopRight || mode == Mode::LoopMove)
            drawActionHint (g);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        mode = Mode::Seek;
        navigationPending = false;
        lastMouseX = e.position.x;
        if (e.mods.isPopupMenu())
        {
            showContextMenu (e);
            repaint();
            return;
        }

        if (auto* marker = locatorAt (e.position))
        {
            owner.grabFocus();
            mode = Mode::LocatorMove;
            draggedLocatorId = marker->id;
            grabOffset = e.position.x / owner.pixelsPerBeat - marker->beat;
            project.selectLocator (marker->id);
            if (owner.onSeek)
                owner.onSeek (marker->beat);
            if (owner.onArrangementSeekRequested)
                owner.onArrangementSeekRequested (marker->beat);
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            notifyInteraction (true);
            repaint();
            return;
        }

        if (e.mods.isCtrlDown() || e.mods.isCommandDown())
        {
            owner.grabFocus();
            const double rawBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
            const double beat = std::max (0.0, e.mods.isAltDown() ? rawBeat : owner.snapBeat (rawBeat));
            if (e.mods.isShiftDown())
            {
                if (beat > project.loopStart + 1.0 / 64.0)
                    project.setLoop (project.loopStart, beat);
            }
            else if (beat < project.loopEnd - 1.0 / 64.0)
            {
                project.setLoop (beat, project.loopEnd);
            }
            else
            {
                project.setLoop (beat, beat + std::max (1.0, project.loopEnd - project.loopStart));
            }
            notifyInteraction (false, 650);
            repaint();
            return;
        }

        if (e.y <= 10 && ! e.mods.isShiftDown())
        {
            const double ppb = owner.pixelsPerBeat;
            const float lx0 = static_cast<float> (project.loopStart * ppb), lx1 = static_cast<float> (project.loopEnd * ppb);
            if (std::abs (e.position.x - lx0) < 6.0f)       mode = Mode::LoopLeft;
            else if (std::abs (e.position.x - lx1) < 6.0f)  mode = Mode::LoopRight;
            else if (e.position.x > lx0 && e.position.x < lx1) { mode = Mode::LoopMove; grabOffset = e.position.x / ppb - project.loopStart; }
        }
        hoverMode = mode;
        updateCursor (e.position);
        if (mode == Mode::Seek)
        {
            navigationPending = e.position.y > 10.0f && ! e.mods.isShiftDown();
            if (navigationPending)
            {
                navigationLastScreenPosition = e.getScreenPosition();
                navigationAnchorBeat = e.position.x / owner.pixelsPerBeat;
                navigationAnchorScreenX = static_cast<int> (std::lround (
                    e.position.x - owner.viewport.getViewPositionX()));
            }
            else
            {
                const double rawBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
                const double beat = e.mods.isShiftDown() && ! e.mods.isAltDown()
                    ? owner.snapBeat (rawBeat) : rawBeat;
                if (owner.onSeek) owner.onSeek (beat);
                if (owner.onArrangementSeekRequested)
                    owner.onArrangementSeekRequested (beat);
            }
        }
        notifyInteraction (true);
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        lastMouseX = e.position.x;
        const auto* marker = locatorAt (e.position);
        hoveredLocatorId = marker != nullptr ? marker->id : -1;
        hoveredInfo = marker == nullptr ? juce::String()
                      : marker->info.empty() ? juce::String (marker->name)
                                             : juce::String (marker->name + " | " + marker->info);
        if (mode == Mode::Seek)
        {
            hoverMode = modeAt (e.position);
            updateCursor (e.position);
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (mode == Mode::Seek)
        {
            hoverMode = Mode::Seek;
            hoveredLocatorId = -1;
            hoveredInfo.clear();
            setMouseCursor (juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        lastMouseX = e.position.x;
        const auto screenPosition = e.getScreenPosition();
        if (mode == Mode::Seek && navigationPending)
        {
            if (e.getDistanceFromDragStart() < 4.0f)
                return;

            mode = Mode::PanZoomView;
            updateCursor (e.position);
        }

        const double rawBeat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
        const double beat = std::max (0.0, e.mods.isAltDown() ? rawBeat : owner.snapBeat (rawBeat));
        switch (mode)
        {
            case Mode::Seek:
            {
                const double seekBeat = e.mods.isShiftDown() && ! e.mods.isAltDown()
                    ? owner.snapBeat (rawBeat) : rawBeat;
                if (owner.onSeek) owner.onSeek (seekBeat);
                if (owner.onArrangementSeekRequested)
                    owner.onArrangementSeekRequested (seekBeat);
                break;
            }
            case Mode::PanZoomView:
            {
                const auto delta = screenPosition - navigationLastScreenPosition;
                navigationLastScreenPosition = screenPosition;
                if (delta.y != 0)
                    owner.zoomAt (std::exp (static_cast<double> (delta.y) * 0.012),
                                  navigationAnchorBeat, navigationAnchorScreenX);

                if (delta.x != 0)
                {
                    const int oldViewX = owner.viewport.getViewPositionX();
                    owner.viewport.setViewPosition (std::max (0, oldViewX + delta.x),
                                                    owner.viewport.getViewPositionY());
                    const int actualDelta = owner.viewport.getViewPositionX() - oldViewX;
                    if (actualDelta != 0)
                    {
                        navigationAnchorBeat += static_cast<double> (actualDelta) / owner.pixelsPerBeat;
                        owner.syncPositions();
                    }
                }
                break;
            }
            case Mode::LoopLeft:  project.setLoop (std::min (beat, project.loopEnd - 1.0), project.loopEnd); break;
            case Mode::LoopRight: project.setLoop (project.loopStart, std::max (beat, project.loopStart + 1.0)); break;
            case Mode::LocatorMove:
            {
                if (! locatorEditStarted)
                {
                    project.beginEdit();
                    locatorEditStarted = true;
                }
                const double position = std::max (0.0, rawBeat - grabOffset);
                project.moveLocator (draggedLocatorId,
                    e.mods.isAltDown() ? position : owner.snapBeat (position));
                break;
            }
            case Mode::LoopMove:
            {
                const double len = project.loopEnd - project.loopStart;
                const double s = std::max (0.0, std::round (e.position.x / owner.pixelsPerBeat - grabOffset));
                project.setLoop (s, s + len);
                break;
            }
        }
        notifyInteraction (true, 0, true);
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (mode == Mode::Seek && navigationPending)
        {
            const double beat = std::max (0.0, e.position.x / owner.pixelsPerBeat);
            if (owner.onSeek) owner.onSeek (beat);
            if (owner.onArrangementSeekRequested)
                owner.onArrangementSeekRequested (beat);
        }
        navigationPending = false;
        if (locatorEditStarted)
        {
            project.endEdit();
            locatorEditStarted = false;
        }
        notifyInteraction (false, 650);
        mode = Mode::Seek;
        hoverMode = modeAt (e.position);
        updateCursor (e.position);
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (const auto* marker = locatorAt (e.position))
        {
            project.selectLocator (marker->id);
            if (owner.onLocatorLaunchRequested)
                owner.onLocatorLaunchRequested (marker->beat);
            repaint();
        }
    }

private:
    enum class Mode { Seek, PanZoomView, LoopLeft, LoopRight, LoopMove, LocatorMove };
    void notifyInteraction (bool active, int holdMilliseconds = 0, bool dragging = false)
    {
        if (! owner.onInteractionChanged)
            return;

        juce::String message;
        auto icon = icons::Icon::Pointer;
        switch (mode)
        {
            case Mode::Seek:       message = active ? (dragging ? "Dragging playhead" : "Dragging playhead") : "Cursor positioned"; break;
            case Mode::PanZoomView:message = active ? "Adjusting zoom and scrolling" : "Zoom and scrolling adjusted"; icon = icons::Icon::Resize; break;
            case Mode::LoopLeft:
            case Mode::LoopRight:  message = active ? (dragging ? "Adjusting loop" : "Dragging loop boundary") : "Loop adjusted"; icon = icons::Icon::SelectRegion; break;
            case Mode::LoopMove:   message = active ? (dragging ? "Moving loop" : "Dragging loop") : "Loop moved"; icon = icons::Icon::Loop; break;
            case Mode::LocatorMove:message = active ? (dragging ? "Moving locator" : "Dragging locator") : "Locator moved"; icon = icons::Icon::Move; break;
        }
        owner.onInteractionChanged (message, icon, active, holdMilliseconds);
    }

    ProjectModel& project;
    ArrangementView& owner;
    Mode mode = Mode::Seek;
    Mode hoverMode = Mode::Seek;
    double grabOffset = 0.0;
    float lastMouseX = 0.0f;
    int draggedLocatorId = -1;
    bool locatorEditStarted = false;
    bool navigationPending = false;
    juce::Point<int> navigationLastScreenPosition;
    int navigationAnchorScreenX = 0;
    double navigationAnchorBeat = 0.0;
    int hoveredLocatorId = -1;
    juce::String hoveredInfo;

    ArrangementLocator* locatorAt (juce::Point<float> position) const
    {
        if (position.y >= rulerHeight)
            return nullptr;
        for (std::size_t reverseIndex = project.locators.size(); reverseIndex > 0; --reverseIndex)
        {
            const auto index = reverseIndex - 1;
            const auto& marker = project.locators[index];
            const float x = static_cast<float> (marker.beat * owner.pixelsPerBeat);
            const bool onPole = std::abs (position.x - x) < 5.0f && position.y <= 26.0f;
            const bool onFlag = position.x >= x && position.x <= x + 14.0f
                             && position.y <= 14.0f;
            if (onPole || onFlag)
                return project.locator (marker.id);

            const bool emphasized = marker.id == project.selectedLocatorId || marker.id == hoveredLocatorId;
            const bool hasGeneratedName = marker.name.empty() || marker.name == std::to_string (marker.id);
            const juce::String label = hasGeneratedName ? juce::String (static_cast<int> (index + 1))
                                                        : juce::String (marker.name);
            int labelWidth = std::clamp (label.length() * 7 + 12, 24, 76);
            if (! emphasized && index + 1 < project.locators.size())
            {
                const auto gap = static_cast<int> (
                    (project.locators[index + 1].beat - marker.beat) * owner.pixelsPerBeat) - 18;
                labelWidth = std::min (labelWidth, gap);
            }
            if (labelWidth < 20)
                continue;

            int labelX = static_cast<int> (x) + 16;
            if (labelX + labelWidth > getWidth() - 2)
                labelX = static_cast<int> (x) - labelWidth - 2;
            labelX = std::clamp (labelX, 2, std::max (2, getWidth() - labelWidth - 2));
            if (juce::Rectangle<float> (static_cast<float> (labelX), 1.0f,
                                        static_cast<float> (labelWidth), 14.0f).contains (position))
                return project.locator (marker.id);
        }
        return nullptr;
    }

    void showContextMenu (const juce::MouseEvent& e)
    {
        const double beat = owner.snapBeat (std::max (0.0, e.position.x / owner.pixelsPerBeat));
        const auto* marker = locatorAt (e.position);
        const int markerId = marker != nullptr ? marker->id : -1;
        const auto signature = std::find_if (project.timeSignatures.begin(),
            project.timeSignatures.end(), [beat] (const auto& item)
            {
                return std::abs (item.beat - beat) <= 1.0 / 64.0;
            });
        const double signatureBeat = signature != project.timeSignatures.end()
            ? signature->beat : beat;
        juce::PopupMenu menu;
        menu.addItem (7, "Previous Locator", locatorInDirection (markerId, beat, false) != nullptr);
        menu.addItem (8, "Next Locator", locatorInDirection (markerId, beat, true) != nullptr);
        menu.addSeparator();
        menu.addItem (1, "Add Locator Here");
        menu.addItem (9, "Set Time Signature...");
        if (signature != project.timeSignatures.end() && signature->beat > 0.0)
            menu.addItem (10, "Remove Time Signature");
        if (marker != nullptr)
        {
            menu.addItem (2, "Rename Locator");
            menu.addItem (3, "Edit Locator Info");
            menu.addItem (4, "Loop to Next Locator", std::any_of (
                project.locators.begin(), project.locators.end(),
                [marker] (const auto& other) { return other.beat >= marker->beat + 1.0 / 64.0; }));
            menu.addItem (5, markerId == project.songStartLocatorId
                                  ? "Clear Song Start" : "Set Song Start Here");
            menu.addItem (6, "Delete Locator");
        }

        juce::Component::SafePointer<Ruler> safeThis (this);
        const auto screen = localPointToGlobal (e.position.toInt());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (
            { screen.x, screen.y, 1, 1 }),
            [safeThis, markerId, beat, signatureBeat] (int result)
            {
                if (safeThis == nullptr)
                    return;
                auto& model = safeThis->project;
                safeThis->owner.grabFocus();
                if (result == 1)
                    model.addLocator (beat);
                else if (result == 9)
                    safeThis->editTimeSignature (signatureBeat);
                else if (result == 10)
                    model.removeTimeSignature (signatureBeat);
                else if (result == 2 || result == 3)
                    safeThis->editLocator (markerId, result == 3);
                else if (result == 4)
                    safeThis->loopToNextLocator (markerId);
                else if (result == 5)
                    model.setSongStartLocator (markerId == model.songStartLocatorId ? -1 : markerId);
                else if (result == 6)
                    model.removeLocator (markerId);
                else if (result == 7 || result == 8)
                    safeThis->navigateLocator (markerId, beat, result == 8);
            });
    }

    const ArrangementLocator* locatorInDirection (int id, double beat, bool forward) const
    {
        auto current = std::find_if (project.locators.begin(), project.locators.end(),
            [id] (const auto& marker) { return id >= 0 && marker.id == id; });
        if (current != project.locators.end())
        {
            if (forward)
                return ++current == project.locators.end() ? nullptr : &*current;
            return current == project.locators.begin() ? nullptr : &*std::prev (current);
        }

        if (forward)
        {
            const auto next = std::upper_bound (project.locators.begin(), project.locators.end(), beat,
                [] (double targetBeat, const auto& marker) { return targetBeat < marker.beat; });
            return next == project.locators.end() ? nullptr : &*next;
        }
        auto previous = std::lower_bound (project.locators.begin(), project.locators.end(), beat,
            [] (const auto& marker, double targetBeat) { return marker.beat < targetBeat; });
        return previous == project.locators.begin() ? nullptr : &*std::prev (previous);
    }

    void navigateLocator (int id, double beat, bool forward)
    {
        if (const auto* marker = locatorInDirection (id, beat, forward))
        {
            project.selectLocator (marker->id);
            if (owner.onSeek)
                owner.onSeek (marker->beat);
            if (owner.onArrangementSeekRequested)
                owner.onArrangementSeekRequested (marker->beat);
        }
    }

    void editLocator (int id, bool editInfo)
    {
        const auto* marker = project.locator (id);
        if (marker == nullptr)
            return;

        juce::Component::SafePointer<Ruler> safeThis (this);
        AppModalDialog::showInput (
            *this, editInfo ? "Edit Locator Information" : "Rename Locator",
            editInfo ? "Locator Information:" : "Locator Name:",
            juce::String (editInfo ? marker->info : marker->name), {},
            { { "OK", 1, AppModalDialog::ButtonStyle::Primary },
              { "Cancel", 0, AppModalDialog::ButtonStyle::Tertiary } },
            [safeThis, id, editInfo] (int result, juce::String value)
            {
                if (safeThis != nullptr && result == 1)
                {
                    const auto text = value.toStdString();
                    if (editInfo)
                        safeThis->project.setLocatorInfo (id, text);
                    else
                        safeThis->project.renameLocator (id, text);
                }
            });
    }

    void editTimeSignature (double beat)
    {
        const auto marker = std::find_if (project.timeSignatures.begin(),
            project.timeSignatures.end(), [beat] (const auto& item)
            {
                return std::abs (item.beat - beat) <= 1.0 / 64.0;
            });
        const auto initial = marker == project.timeSignatures.end()
            ? juce::String ("4/4")
            : juce::String (marker->numerator) + "/" + juce::String (marker->denominator);
        juce::Component::SafePointer<Ruler> safeThis (this);
        AppModalDialog::showInput (
            *this, "Set Time Signature", "Numerator / denominator (e.g. 3/4):",
            initial, {},
            { { "Apply", 1, AppModalDialog::ButtonStyle::Primary },
              { "Cancel", 0, AppModalDialog::ButtonStyle::Tertiary } },
            [safeThis, beat] (int result, juce::String text)
            {
                if (safeThis == nullptr || result != 1)
                    return;
                const int slash = text.indexOfChar ('/');
                if (slash < 1)
                    return;
                const int numerator = text.substring (0, slash).getIntValue();
                const int denominator = text.substring (slash + 1).getIntValue();
                safeThis->project.setTimeSignature (beat, numerator, denominator);
            });
    }

    void loopToNextLocator (int id)
    {
        const auto* marker = project.locator (id);
        if (marker == nullptr)
            return;
        const auto next = std::find_if (project.locators.begin(), project.locators.end(),
            [marker] (const auto& other) { return other.beat >= marker->beat + 1.0 / 64.0; });
        if (next == project.locators.end())
            return;
        project.setLoop (marker->beat, next->beat);
        if (owner.onLoopToggleRequested)
            owner.onLoopToggleRequested (true);
    }

    Mode modeAt (juce::Point<float> position) const
    {
        if (locatorAt (position) != nullptr)
            return Mode::LocatorMove;
        if (position.y > 10.0f)
            return Mode::Seek;

        const float left = static_cast<float> (project.loopStart * owner.pixelsPerBeat);
        const float right = static_cast<float> (project.loopEnd * owner.pixelsPerBeat);
        if (std::abs (position.x - left) < 6.0f)  return Mode::LoopLeft;
        if (std::abs (position.x - right) < 6.0f) return Mode::LoopRight;
        if (position.x > left && position.x < right) return Mode::LoopMove;
        return Mode::Seek;
    }

    void updateCursor (juce::Point<float> position)
    {
        const auto target = mode == Mode::Seek ? modeAt (position) : mode;
        if (target == Mode::LoopLeft || target == Mode::LoopRight)
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        else if (target == Mode::LoopMove || target == Mode::LocatorMove)
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        else if (target == Mode::PanZoomView
                 || (target == Mode::Seek && position.y > 10.0f && locatorAt (position) == nullptr))
            setMouseCursor (ui::zoomCursor());
        else
            setMouseCursor (juce::MouseCursor::NormalCursor);
    }

    static juce::String formatPosition (double beat)
    {
        const int wholeBeat = std::max (0, static_cast<int> (std::round (beat)));
        return juce::String (wholeBeat / 4 + 1) + "."
             + juce::String (wholeBeat % 4 + 1) + ".1";
    }

    void drawActionHint (juce::Graphics& g) const
    {
        juce::String message;
        if (mode == Mode::LoopLeft)
            message = "Loop start: " + formatPosition (project.loopStart);
        else if (mode == Mode::LoopRight)
            message = "Loop end: " + formatPosition (project.loopEnd);
        else
            message = "Loop: " + formatPosition (project.loopStart) + " - "
                    + formatPosition (project.loopEnd) + "  ("
                    + juce::String ((project.loopEnd - project.loopStart) / 4.0, 1) + " bars)";

        const auto hint = juce::Rectangle<int> (
            std::clamp (static_cast<int> (lastMouseX) + 12, 4, std::max (4, getWidth() - 274)),
            2, 270, 24);
        g.setColour (theme::panel().withAlpha (0.97f));
        g.fillRoundedRectangle (hint.toFloat(), 5.0f);
        g.setColour (theme::accent());
        g.drawRoundedRectangle (hint.toFloat(), 5.0f, 1.0f);
        g.setColour (theme::text());
        g.setFont (theme::fontOptions (12.0f, juce::Font::bold));
        g.drawText (message, hint.reduced (7, 0), juce::Justification::centredLeft, true);
    }
};

class ArrangementView::TimeRuler final : public juce::Component,
                                         public juce::SettableTooltipClient
{
public:
    explicit TimeRuler (ArrangementView& o) : owner (o)
    {
        setTooltip ("Time ruler (MM:SS) - click or drag to seek");
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::panel().darker (0.12f));
        g.setColour (theme::ThemeColors::border_subtle);
        g.drawHorizontalLine (0, 0.0f, static_cast<float> (getWidth()));

        const double pixelsPerSecond = owner.pixelsPerBeat * owner.bpm / 60.0;
        if (pixelsPerSecond <= 0.0)
            return;

        static constexpr double intervals[] { 1.0, 2.0, 5.0, 10.0, 15.0, 30.0,
                                                60.0, 120.0, 300.0, 600.0,
                                                1200.0, 1800.0, 3600.0 };
        const auto interval = *std::find_if (std::begin (intervals), std::end (intervals),
            [pixelsPerSecond] (double seconds) { return seconds * pixelsPerSecond >= 92.0; });
        const int subdivisions = (interval == 1.0 || interval == 5.0 || interval == 10.0) ? 5
                               : (interval == 2.0 || interval == 60.0 || interval == 120.0) ? 4
                               : (interval == 15.0 || interval == 30.0) ? 3
                               : 4;
        const double subInterval = interval / static_cast<double> (subdivisions);
        const bool drawMinorTicks = subInterval * pixelsPerSecond >= 12.0;

        const auto clip = g.getClipBounds();
        const int firstTick = std::max (0, static_cast<int> (std::floor (
            clip.getX() / (interval * pixelsPerSecond))));
        const int lastTick = static_cast<int> (std::ceil (
            clip.getRight() / (interval * pixelsPerSecond)));

        g.setFont (Fonts::mono (10.5f));
        for (int tick = firstTick; tick <= lastTick; ++tick)
        {
            const double seconds = tick * interval;
            const int x = juce::roundToInt (seconds * pixelsPerSecond);
            g.setColour (theme::border().brighter (0.28f));
            g.drawVerticalLine (x, 2.0f, static_cast<float> (getHeight() - 1));
            g.setColour (theme::textDim());
            g.drawText (formatTimelineTime (seconds), x + 5, 2, 64, getHeight() - 4,
                        juce::Justification::centredLeft, false);

            if (drawMinorTicks && tick < lastTick)
            {
                g.setColour (theme::border().withAlpha (0.55f));
                for (int sub = 1; sub < subdivisions; ++sub)
                {
                    const int subX = juce::roundToInt ((seconds + sub * subInterval) * pixelsPerSecond);
                    g.drawVerticalLine (subX, 1.0f, 6.0f);
                }
            }
        }

        const int playheadX = juce::roundToInt (owner.playhead * owner.pixelsPerBeat);
        g.setColour (theme::playhead().withAlpha (0.85f));
        g.drawVerticalLine (playheadX, 1.0f, static_cast<float> (getHeight() - 1));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        seekToX (e.position.x);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        seekToX (e.position.x);
    }

private:
    void seekToX (float x) const
    {
        if (owner.pixelsPerBeat <= 0.0)
            return;
        const double beat = std::max (0.0, static_cast<double> (x) / owner.pixelsPerBeat);
        if (owner.onSeek)
            owner.onSeek (beat);
        if (owner.onArrangementSeekRequested)
            owner.onArrangementSeekRequested (beat);
    }

    ArrangementView& owner;
};

// ============================================================ Header (track header)

static void drawRecessedDbPill (juce::Graphics& g, juce::Rectangle<int> bounds)
{
    const auto pill = bounds.toFloat();
    if (pill.isEmpty())
        return;

    g.setColour (theme::background().darker (0.20f));
    g.fillRoundedRectangle (pill, 3.5f);
    g.setColour (theme::border().withAlpha (0.8f));
    g.drawRoundedRectangle (pill.reduced (0.5f), 3.5f, 1.0f);
    g.setColour (theme::text().withAlpha (0.06f));
    g.drawHorizontalLine (juce::roundToInt (pill.getBottom() - 1.0f),
                          pill.getX() + 3.0f, pill.getRight() - 3.0f);
}

static void drawChannelHeaderFrame (juce::Graphics& g, juce::Rectangle<int> bounds,
                                    juce::Colour accentColour, bool selected,
                                    bool isMaster, bool isGroup, bool isReturn,
                                    bool collapsed)
{
    const auto area = bounds.toFloat();
    auto base = selected ? theme::panel().interpolatedWith (accentColour, 0.08f)
              : isMaster ? theme::panel().interpolatedWith (accentColour, 0.045f)
              : isGroup  ? theme::panelLight().darker (0.14f)
                         : theme::panel();
    if (isReturn)
        base = base.interpolatedWith (theme::accent(), 0.04f);

    juce::ColourGradient bodyGrad (base.brighter (0.025f), area.getX(), area.getY(),
                                   base.darker (0.055f), area.getX(), area.getBottom(), false);
    g.setGradientFill (bodyGrad);
    g.fillRect (area);

    const float titleBandHeight = collapsed ? area.getHeight() : 26.0f;
    auto titleBand = area.withHeight (titleBandHeight);
    const auto titleOverlay = selected
        ? accentColour.withAlpha (0.11f)
        : (isMaster ? accentColour.withAlpha (0.07f) : theme::text().withAlpha (0.025f));
    g.setColour (titleOverlay);
    g.fillRect (titleBand);

    if (! collapsed)
    {
        g.setColour (theme::border().withAlpha (0.50f));
        g.drawHorizontalLine (juce::roundToInt (titleBand.getBottom()),
                              4.0f, area.getRight());
    }

    g.setColour (selected ? accentColour.brighter (0.24f) : accentColour);
    g.fillRect (0.0f, 0.0f, 4.0f, area.getHeight());

    if (isMaster)
    {
        g.setColour (accentColour.withAlpha (0.55f));
        g.fillRect (0.0f, 0.0f, area.getWidth(), 1.5f);
    }

    g.setColour (theme::border().withAlpha (0.65f));
    g.drawVerticalLine (4, 0.0f, area.getHeight());
    g.setColour (theme::ThemeColors::border_subtle);
    g.drawHorizontalLine (bounds.getBottom() - 1, 0.0f, area.getRight());
}

static void drawMeterBayWell (juce::Graphics& g, juce::Rectangle<int> meterBounds)
{
    if (meterBounds.isEmpty())
        return;

    const auto well = meterBounds.toFloat().expanded (2.5f, 1.5f);
    g.setColour (theme::background().darker (0.18f));
    g.fillRoundedRectangle (well, 3.5f);
    g.setColour (theme::border().withAlpha (0.75f));
    g.drawRoundedRectangle (well.reduced (0.5f), 3.5f, 1.0f);
}

static void drawMasterBusIcon (juce::Graphics& g, juce::Rectangle<float> bounds,
                               juce::Colour colour)
{
    g.setColour (colour.withAlpha (0.16f));
    g.fillRoundedRectangle (bounds, 3.5f);
    g.setColour (colour.withAlpha (0.48f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.5f, 1.0f);

    const auto inner = bounds.reduced (3.5f, 4.0f);
    g.setColour (colour.brighter (0.15f));
    g.fillRect (inner.getX(), inner.getBottom() - inner.getHeight() * 0.55f,
                inner.getWidth() * 0.25f, inner.getHeight() * 0.55f);
    g.fillRect (inner.getCentreX() - inner.getWidth() * 0.125f, inner.getY(),
                inner.getWidth() * 0.25f, inner.getHeight());
    g.fillRect (inner.getRight() - inner.getWidth() * 0.25f,
                inner.getBottom() - inner.getHeight() * 0.75f,
                inner.getWidth() * 0.25f, inner.getHeight() * 0.75f);
}

class ArrangementSendControl final : public juce::Component
{
public:
    ArrangementSendControl (ProjectModel& model, int sourceId, int targetId,
                            juce::String targetName,
                            std::function<void (int, int, double)> onAutomationSelected,
                            std::function<void()> onValueEdited = {})
        : project (model), sourceTrackId (sourceId), targetReturnId (targetId),
          fullTargetName (std::move (targetName)),
          automationSelected (std::move (onAutomationSelected)),
          valueEditedCallback (std::move (onValueEdited))
    {
        const int dash = fullTargetName.indexOfChar ('-');
        shortCodeLabel = dash > 0
            ? fullTargetName.substring (0, dash).trim()
            : fullTargetName.trim();
        if (shortCodeLabel.length() > 3)
            shortCodeLabel = shortCodeLabel.substring (0, 2);
        if (shortCodeLabel.isEmpty())
            shortCodeLabel = "R";

        name.setText ("S " + shortCodeLabel, juce::dontSendNotification);
        name.setFont (Fonts::label (10.0f));
        name.setColour (juce::Label::textColourId, theme::textDim());
        name.setJustificationType (juce::Justification::centredLeft);
        name.setTooltip ("Send destination: " + fullTargetName);
        addAndMakeVisible (name);

        level.setSliderStyle (juce::Slider::LinearHorizontal);
        level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        level.setRange (-60.0, 6.0, 0.1);
        level.setDoubleClickReturnValue (true, 0.0);
        level.setComponentID ("header-fader-send");
        level.setScrollWheelEnabled (true);
        level.textFromValueFunction = [] (double db)
        {
            if (db <= -59.5) return juce::String ("-inf");
            return (db >= 0.05 ? juce::String ("+") : juce::String())
                   + juce::String (db, 0) + "dB";
        };
        level.setColour (juce::Slider::textBoxTextColourId, theme::text());
        level.setColour (juce::Slider::textBoxBackgroundColourId,
                         theme::background().darker (0.55f));
        level.setColour (juce::Slider::textBoxOutlineColourId, theme::border());
        level.setColour (juce::Slider::textBoxHighlightColourId,
                         theme::accent().withAlpha (0.35f));
        level.setPopupDisplayEnabled (true, true, nullptr);
        level.setColour (juce::Slider::trackColourId, theme::ThemeColors::transparent);
        level.setColour (juce::Slider::thumbColourId, theme::accent());
        const juce::String levelTooltip ("Send - double-click to reset");
        level.setTooltip (levelTooltip);
        level.onDragStart = [this, levelTooltip]
        {
            level.setTooltip ({});
            project.beginEdit();
        };
        level.onDragEnd = [this, levelTooltip]
        {
            project.endEdit();
            level.setTooltip (levelTooltip);
        };
        level.onValueChange = [this] { setLevel(); };
        addAndMakeVisible (level);

        amount.setFont (Fonts::mono (10.5f));
        amount.setColour (juce::Label::textColourId, theme::text());
        amount.setColour (juce::Label::backgroundColourId, theme::ThemeColors::transparent);
        amount.setColour (juce::Label::outlineColourId, theme::ThemeColors::transparent);
        amount.setColour (juce::TextEditor::backgroundColourId,
                          theme::background().darker (0.55f));
        amount.setColour (juce::TextEditor::textColourId, theme::text());
        amount.setColour (juce::TextEditor::outlineColourId, theme::border());
        amount.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
        amount.setColour (juce::TextEditor::highlightColourId,
                          theme::accent().withAlpha (0.35f));
        amount.setColour (juce::TextEditor::highlightedTextColourId, theme::text());
        amount.setColour (juce::CaretComponent::caretColourId, theme::text());
        amount.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (amount);
        syncFromProject();
    }

    void paint (juce::Graphics& g) override
    {
        drawRecessedDbPill (g, amount.getBounds());
    }

    void setNameVisible (bool shouldShow)
    {
        if (nameVisible == shouldShow)
            return;
        nameVisible = shouldShow;
        name.setVisible (nameVisible);
        resized();
    }

    void resized() override
    {
        auto area = getLocalBounds();
        if (nameVisible)
        {
            name.setBounds (area.removeFromLeft (28));
            area.removeFromLeft (2);
        }
        else
        {
            name.setBounds ({});
        }
        amount.setBounds (area.removeFromRight (50));
        area.removeFromRight (4);
        level.setBounds (area.withSizeKeepingCentre (
            area.getWidth(), std::min (16, area.getHeight())));
    }

    int targetId() const noexcept { return targetReturnId; }
    const juce::String& getShortCode() const noexcept { return shortCodeLabel; }
    const juce::String& getTargetName() const noexcept { return fullTargetName; }
    bool hasActiveGain() const
    {
        const auto* source = project.track (sourceTrackId);
        if (source == nullptr)
            return false;
        const auto send = std::find_if (source->sends.begin(), source->sends.end(),
            [this] (const roll::TrackSend& item) { return item.targetTrackId == targetReturnId; });
        return send != source->sends.end() && send->enabled && send->gain > 0.0;
    }

    void syncFromProject()
    {
        const auto* source = project.track (sourceTrackId);
        if (source == nullptr)
            return;

        const auto send = std::find_if (source->sends.begin(), source->sends.end(),
            [this] (const roll::TrackSend& item)
            {
                return item.targetTrackId == targetReturnId;
            });
        const double gain = send != source->sends.end() ? send->gain : 0.0;
        const bool active = gain > 0.0;
        level.setValue (gain > 0.0 ? roll::gainToDecibels (static_cast<float> (gain)) : -60.0,
                        juce::dontSendNotification);
        level.setColour (juce::Slider::trackColourId,
                         active ? theme::accent() : theme::ThemeColors::transparent);
        level.setColour (juce::Slider::thumbColourId,
                         active ? theme::accent() : theme::textDim());
        amount.setText (formatDb (gain), juce::dontSendNotification);
        amount.setColour (juce::Label::textColourId, theme::text());
    }

private:
    static juce::String formatDb (double gain)
    {
        if (gain <= 0.001)
            return "-inf";
        const auto db = roll::gainToDecibels (static_cast<float> (gain));
        return (db > 0.05f ? "+" : "") + juce::String (db, 0) + " dB";
    }

    void setLevel()
    {
        const auto* source = project.track (sourceTrackId);
        if (source == nullptr)
            return;
        const double gain = level.getValue() <= -59.9
            ? 0.0 : roll::decibelsToGain (static_cast<float> (level.getValue()));
        const bool enabled = source->type != roll::TrackType::Return || gain > 0.0;
        project.setTrackSend (sourceTrackId, targetReturnId, gain, enabled);
        if (automationSelected)
            automationSelected (sourceTrackId, targetReturnId, gain);
        amount.setText (formatDb (gain), juce::dontSendNotification);
        amount.setColour (juce::Label::textColourId, theme::text());
        level.setColour (juce::Slider::trackColourId,
                         gain > 0.0 ? theme::accent() : theme::ThemeColors::transparent);
        level.setColour (juce::Slider::thumbColourId,
                         gain > 0.0 ? theme::accent() : theme::textDim());
        if (valueEditedCallback)
            valueEditedCallback();
    }

    ProjectModel& project;
    int sourceTrackId = 0, targetReturnId = 0;
    juce::String fullTargetName, shortCodeLabel;
    bool nameVisible = true;
    std::function<void (int, int, double)> automationSelected;
    std::function<void()> valueEditedCallback;
    juce::Label name, amount;
    juce::Slider level;
};

class SendSelectorButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setTextAndState (juce::String text, bool anyOtherActive)
    {
        labelText = std::move (text);
        otherActive = anyOtherActive;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (hovered ? theme::hover() : theme::background().darker (0.28f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (hovered ? theme::accent().withAlpha (0.75f)
                             : theme::ThemeColors::border_subtle.brighter (0.12f));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);

        auto textArea = r.reduced (3.0f, 0.0f);
        if (otherActive)
        {
            g.setColour (theme::accent());
            g.fillEllipse (textArea.getX(), textArea.getCentreY() - 2.0f, 4.0f, 4.0f);
            textArea.removeFromLeft (6.0f);
        }
        g.setColour (hovered ? theme::text() : theme::textDim().brighter (0.15f));
        g.setFont (Fonts::label (9.0f));
        g.drawText (labelText, textArea.toNearestInt(), juce::Justification::centredLeft, false);
        g.drawText (juce::String::fromUTF8 ("\xe2\x96\xbe"), textArea.toNearestInt(),
                    juce::Justification::centredRight, false);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && onClick)
            onClick();
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs (wheel.deltaY) > 0.001f && onWheelStep)
            onWheelStep (wheel.deltaY > 0.0f ? -1 : 1);
    }

    std::function<void()> onClick;
    std::function<void (int)> onWheelStep;

private:
    juce::String labelText { "S A" };
    bool otherActive = false;
    bool hovered = false;
};

class AllReturnsPopup final : public juce::Component
{
public:
    AllReturnsPopup (ProjectModel& model, int sourceId, int initialSelectedReturnId,
                     std::function<void (int, int, double)> onAutomationSelected,
                     std::function<void (int)> onSelectReturn,
                     std::function<void()> onValueEdited)
        : selectedReturnId (initialSelectedReturnId),
          selectReturnCallback (std::move (onSelectReturn)),
          valueEditedCallback (std::move (onValueEdited))
    {
        for (const auto& candidate : model.tracks)
        {
            if (candidate == nullptr || candidate->type != roll::TrackType::Return
                || candidate->id == sourceId)
                continue;

            auto control = std::make_unique<ArrangementSendControl> (
                model, sourceId, candidate->id, candidate->name, onAutomationSelected,
                [this]
                {
                    if (valueEditedCallback)
                        valueEditedCallback();
                });
            control->setNameVisible (false);

            const int targetId = candidate->id;
            auto pill = std::make_unique<juce::TextButton> ("S " + control->getShortCode());
            pill->setTooltip ("Show " + candidate->name + " on track header");
            pill->setMouseClickGrabsKeyboardFocus (false);
            pill->onClick = [this, targetId]
            {
                selectedReturnId = targetId;
                refreshButtonHighlight();
                if (selectReturnCallback)
                    selectReturnCallback (targetId);
            };
            addAndMakeVisible (*pill);
            addAndMakeVisible (*control);
            rows.push_back ({ targetId, std::move (pill), std::move (control) });
        }

        refreshButtonHighlight();
        const int rowCount = static_cast<int> (rows.size());
        setSize (232, std::max (36, rowCount * 24 + 10));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6, 5);
        for (auto& row : rows)
        {
            auto line = area.removeFromTop (20);
            row.selectButton->setBounds (line.removeFromLeft (36));
            line.removeFromLeft (4);
            row.control->setBounds (line);
            area.removeFromTop (4);
        }
    }

private:
    struct Row
    {
        int targetId = 0;
        std::unique_ptr<juce::TextButton> selectButton;
        std::unique_ptr<ArrangementSendControl> control;
    };

    void refreshButtonHighlight()
    {
        for (auto& row : rows)
        {
            const bool selected = row.targetId == selectedReturnId;
            row.selectButton->setColour (juce::TextButton::buttonColourId,
                selected ? theme::accent().withAlpha (0.24f) : theme::control());
            row.selectButton->setColour (juce::TextButton::textColourOffId,
                selected ? theme::text() : theme::textDim());
        }
    }

    int selectedReturnId = 0;
    std::function<void (int)> selectReturnCallback;
    std::function<void()> valueEditedCallback;
    std::vector<Row> rows;
};

class ArrangementView::Header : public juce::Component
{
public:
    Header (ProjectModel& p, ArrangementView& o, int id) : project (p), owner (o), trackId (id)
    {
        auto* t = project.track (trackId);
        addAndMakeVisible (meter);
        addAndMakeVisible (outputMeter);
        for (auto* levelMeter : { &meter, &outputMeter })
        {
            levelMeter->setChannelLabel (0, {});
            levelMeter->setChannelLabel (1, {});
        }
        outputMeter.onReset = [this]
        {
            if (owner.onTrackPeakReset)
                owner.onTrackPeakReset (trackId);
        };
        addAndMakeVisible (name);
        addAndMakeVisible (frozenBadge);
        addAndMakeVisible (foldButton);
        addAndMakeVisible (mute);
        addAndMakeVisible (solo);
        addAndMakeVisible (volume);
        addAndMakeVisible (volumeDb);
        addAndMakeVisible (volumeLabel);
        addAndMakeVisible (panLabel);
        addAndMakeVisible (pan);
        addAndMakeVisible (panValue);
        addAndMakeVisible (routingButton);
        addAndMakeVisible (sendLabel);
        addAndMakeVisible (sendSelectorButton);
        sendSelectorButton.setTooltip ("Click to edit all Return sends; scroll to switch Return");
        sendSelectorButton.onClick = [this] { openAllReturnsPopup(); };
        sendSelectorButton.onWheelStep = [this] (int direction) { stepSelectedReturn (direction); };

        sendLabel.setText ("SEND", juce::dontSendNotification);
        sendLabel.setFont (Fonts::label (11.0f));
        sendLabel.setColour (juce::Label::textColourId, theme::textDim());
        sendLabel.setTooltip ("Parallel send: the source keeps its output routing. "
                              "Use a wet-only effect on the Return to avoid a dry duplicate.");

        foldButton.setMouseClickGrabsKeyboardFocus (false);
        foldButton.onClick = [this] { owner.toggleTrackCollapsed (trackId); };
        updateFoldButton();

        routingButton.setMouseClickGrabsKeyboardFocus (false);
        routingButton.setColour (juce::TextButton::buttonColourId, theme::background());
        routingButton.setColour (juce::TextButton::buttonOnColourId, theme::background());
        routingButton.setColour (juce::TextButton::textColourOffId, theme::text());
        routingButton.setColour (juce::TextButton::textColourOnId, theme::text());
        routingButton.setButtonText ({});
        updateRoutingButton();
        routingButton.onClick = [this]
        {
            const auto* tr = project.track (trackId);
            if (tr == nullptr || tr->type == roll::TrackType::Return)
                return;

            juce::PopupMenu menu;
            menu.addItem (1, theme::ui ("Master"), true,
                          tr->parentGroupId == 0 && tr->outputRouting == roll::TrackOutputRouting::Master);
            menu.addItem (2, theme::ui ("Sends Only"), true,
                          tr->outputRouting == roll::TrackOutputRouting::SendsOnly);
            menu.addItem (3, theme::ui ("Ext. Out"), true,
                          tr->outputRouting == roll::TrackOutputRouting::ExtOut);

            std::vector<std::pair<int, juce::String>> availableGroups;
            if (tr->type != roll::TrackType::Group)
            {
                for (const auto& candidate : project.tracks)
                    if (candidate != nullptr && candidate->type == roll::TrackType::Group)
                        availableGroups.emplace_back (candidate->id, juce::String (candidate->name));
            }
            if (! availableGroups.empty())
            {
                menu.addSeparator();
                menu.addSectionHeader (theme::ui ("Groups"));
                for (std::size_t i = 0; i < availableGroups.size(); ++i)
                {
                    const int groupId = availableGroups[i].first;
                    const juce::String& groupName = availableGroups[i].second;
                    const bool isMemberAndRouted = tr->parentGroupId == groupId
                        && tr->outputRouting == roll::TrackOutputRouting::Master;
                    menu.addItem (100 + static_cast<int> (i),
                                  theme::ui ("Group: ") + groupName,
                                  true, isMemberAndRouted);
                }
            }

            juce::Component::SafePointer<Header> safeThis (this);
            menu.showMenuAsync (
                juce::PopupMenu::Options().withTargetComponent (&routingButton),
                [safeThis, availableGroups] (int result)
                {
                    if (safeThis == nullptr || result <= 0)
                        return;
                    if (result >= 100)
                    {
                        const auto idx = static_cast<std::size_t> (result - 100);
                        if (idx < availableGroups.size())
                        {
                            const int targetGroupId = availableGroups[idx].first;
                            safeThis->project.beginEdit();
                            safeThis->project.setTrackRouting (
                                safeThis->trackId, roll::TrackOutputRouting::Master);
                            safeThis->project.addTrackToGroup (safeThis->trackId, targetGroupId);
                            safeThis->project.endEdit();
                        }
                    }
                    else
                    {
                        const auto routing = result == 2 ? roll::TrackOutputRouting::SendsOnly
                                           : result == 3 ? roll::TrackOutputRouting::ExtOut
                                                         : roll::TrackOutputRouting::Master;
                        safeThis->project.beginEdit();
                        if (result == 1)
                            safeThis->project.removeTrackFromGroup (safeThis->trackId);
                        safeThis->project.setTrackRouting (safeThis->trackId, routing);
                        safeThis->project.endEdit();
                    }
                    safeThis->updateRoutingButton();
                    safeThis->repaint();
                });
        };

        name.setText (ArrangementView::displayNameFor (*t), juce::dontSendNotification);
        name.setEditable (false, true, false);
        name.setColour (juce::Label::textColourId, theme::text());
        name.setFont (Fonts::strong (13.5f));
        name.setMinimumHorizontalScale (0.75f);
        name.setTooltip (theme::ui ("Drag the track name to reorder it; double-click to rename."));
        frozenBadge.setText ("FROZEN", juce::dontSendNotification);
        frozenBadge.setFont (theme::fontOptions (9.0f, juce::Font::bold));
        frozenBadge.setColour (juce::Label::textColourId, theme::accent());
        frozenBadge.setJustificationType (juce::Justification::centred);
        frozenBadge.setTooltip (theme::ui ("This track is frozen. Right-click the track to unfreeze or flatten it."));
        frozenBadge.setVisible (t != nullptr && t->frozen);
        name.addMouseListener (this, false);
        name.onTextChange = [this]
        {
            if (auto* tr = project.track (trackId))
            {
                tr->name = name.getText().toStdString();
                project.sendChangeMessage();
            }
        };

        for (auto* b : { &mute, &solo })
        {
            b->setClickingTogglesState (true);
            b->setMouseClickGrabsKeyboardFocus (false);
        }
        const juce::Component::SafePointer<Header> safeThis (this);
        const auto configureMidiControl = [this, safeThis] (auto& control, MidiMappingTarget target)
        {
            control.mappingInfo = midiMappingInfo (project, trackId, target);
            control.onMidiLearn = [safeThis, target]
            {
                if (safeThis != nullptr && safeThis->owner.onMidiLearnRequested)
                    safeThis->owner.onMidiLearnRequested (safeThis->trackId, target);
            };
            control.onMidiClear = [safeThis, target]
            {
                if (safeThis != nullptr && safeThis->owner.onMidiMappingClearRequested)
                    safeThis->owner.onMidiMappingClearRequested (safeThis->trackId, target);
            };
        };
        configureMidiControl (volume, MidiMappingTarget::TrackVolume);
        configureMidiControl (pan, MidiMappingTarget::TrackPan);
        configureMidiControl (mute, MidiMappingTarget::TrackMute);
        configureMidiControl (solo, MidiMappingTarget::TrackSolo);

        mute.setComponentID ("track-mute");
        solo.setComponentID ("track-solo");
        for (auto* button : { &mute, &solo })
        {
            button->setColour (juce::TextButton::buttonColourId, theme::control());
            button->setColour (juce::TextButton::textColourOffId, theme::textDim());
            button->setColour (juce::TextButton::textColourOnId, theme::text());
        }
        mute.setColour (juce::TextButton::buttonOnColourId, theme::ThemeColors::mute);
        solo.setColour (juce::TextButton::buttonOnColourId, theme::ThemeColors::solo);
        mute.setTooltip (theme::ui ("Track mute: disables MIDI/audio output."));
        solo.setTooltip (theme::ui ("Click for exclusive solo; Ctrl-click to add or remove solo. "
                                    "With multiple tracks selected, click to apply to all."));
        mute.setToggleState (t->mute, juce::dontSendNotification);
        mute.setButtonText ("M");
        solo.setToggleState (t->solo, juce::dontSendNotification);
        mute.onClick = [this]
        {
            if (auto* tr = project.track (trackId))
            {
                project.beginEdit();
                tr->mute = mute.getToggleState();
                mute.setButtonText ("M");
                owner.selectMixerAutomationParameter (
                    trackId, roll::AutomationParameterType::Mute);
                project.notifyMixer();
                project.endEdit();
            }
        };
        solo.onClick = [this]
        {
            const auto modifiers = juce::ModifierKeys::getCurrentModifiers();
            project.setTrackSolo (trackId, solo.getToggleState(),
                                  modifiers.isCtrlDown() || modifiers.isCommandDown());
        };

        panLabel.setText ("PAN", juce::dontSendNotification);
        panLabel.setFont (Fonts::label (9.0f));
        panLabel.setColour (juce::Label::textColourId, theme::textDim());
        panLabel.setJustificationType (juce::Justification::centredLeft);
        panValue.setFont (Fonts::mono (9.5f));
        panValue.setColour (juce::Label::textColourId, theme::text());
        panValue.setColour (juce::Label::backgroundColourId, theme::ThemeColors::transparent);
        panValue.setColour (juce::Label::outlineColourId, theme::ThemeColors::transparent);
        panValue.setColour (juce::TextEditor::backgroundColourId,
                            theme::background().darker (0.55f));
        panValue.setColour (juce::TextEditor::textColourId, theme::text());
        panValue.setColour (juce::TextEditor::outlineColourId, theme::border());
        panValue.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
        panValue.setColour (juce::TextEditor::highlightColourId,
                            theme::accent().withAlpha (0.35f));
        panValue.setColour (juce::TextEditor::highlightedTextColourId, theme::text());
        panValue.setColour (juce::CaretComponent::caretColourId, theme::text());
        panValue.setJustificationType (juce::Justification::centred);
        pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        pan.setComponentID ("header-knob-pan");
        pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        const juce::String panTooltip ("Pan - double-click to center");
        pan.setTooltip (panTooltip);
        pan.textFromValueFunction = [] (double value)
        {
            if (std::abs (value) < 0.005)
                return juce::String ("C");
            return juce::String (value < 0.0 ? "L " : "R ")
                + juce::String (juce::roundToInt (std::abs (value) * 100.0));
        };
        pan.setColour (juce::Slider::textBoxTextColourId, theme::text());
        pan.setColour (juce::Slider::textBoxBackgroundColourId,
                       theme::background().darker (0.55f));
        pan.setColour (juce::Slider::textBoxOutlineColourId, theme::border());
        pan.setColour (juce::Slider::textBoxHighlightColourId,
                       theme::accent().withAlpha (0.35f));
        pan.setRange (-1.0, 1.0, 0.01);
        pan.centreValue = 0.0;
        pan.bipolar = true;
        const auto trackColour = t != nullptr ? ArrangementView::colourFor (*t)
                                              : ArrangementView::colourFor (trackId);
        pan.setValue (t->pan, juce::dontSendNotification);
        pan.setColour (juce::Slider::trackColourId, trackColour);
        pan.setColour (juce::Slider::thumbColourId, theme::accent());
        pan.setMouseClickGrabsKeyboardFocus (false);
        pan.setPopupDisplayEnabled (true, true, nullptr);
        pan.onValueChange = [this]
        {
            if (auto* tr = project.track (trackId))
            {
                tr->pan = pan.getValue();
                updatePanText (tr->pan);
                owner.selectMixerAutomationParameter (
                    trackId, roll::AutomationParameterType::Pan);
                project.notifyMixer();
                repaint();
            }
        };
        pan.setDoubleClickReturnValue (true, 0.0);
        updatePanText (t->pan);

        volume.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        volume.setComponentID ("header-knob-volume");
        volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        const juce::String volumeTooltip ("Volume - double-click to reset");
        volume.setTooltip (volumeTooltip);
        volume.setScrollWheelEnabled (true);
        pan.setScrollWheelEnabled (true);
        volume.setRange (0.0, 1.5, 0.001);
        volume.bipolar = false;
        volume.rotaryFullScaleValue = 1.0;
        volume.setValue (t->volume, juce::dontSendNotification);
        volume.setColour (juce::Slider::trackColourId, trackColour);
        volume.setColour (juce::Slider::thumbColourId, theme::accent());
        volume.setMouseClickGrabsKeyboardFocus (false);
        volume.setPopupDisplayEnabled (true, true, nullptr);
        volume.textFromValueFunction = [] (double v)
        {
            const float db = roll::gainToDecibels (static_cast<float> (v));
            if (db <= -59.5f) return juce::String ("-inf dB");
            if (std::abs (db) < 0.05f) return juce::String ("0.0 dB");
            return (db >= 0.05f ? juce::String ("+") : juce::String()) + juce::String (db, 1) + " dB";
        };
        volumeLabel.setText ("VOL", juce::dontSendNotification);
        volumeLabel.setFont (Fonts::label (9.0f));
        volumeLabel.setColour (juce::Label::textColourId, theme::textDim());
        volumeLabel.setJustificationType (juce::Justification::centredLeft);
        volumeDb.setFont (Fonts::mono (9.5f));
        volumeDb.setColour (juce::Label::textColourId, theme::text());
        volumeDb.setColour (juce::Label::backgroundColourId, theme::ThemeColors::transparent);
        volumeDb.setColour (juce::Label::outlineColourId, theme::ThemeColors::transparent);
        volumeDb.setColour (juce::TextEditor::backgroundColourId,
                            theme::background().darker (0.55f));
        volumeDb.setColour (juce::TextEditor::textColourId, theme::text());
        volumeDb.setColour (juce::TextEditor::outlineColourId, theme::border());
        volumeDb.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
        volumeDb.setColour (juce::TextEditor::highlightColourId,
                            theme::accent().withAlpha (0.35f));
        volumeDb.setColour (juce::TextEditor::highlightedTextColourId, theme::text());
        volumeDb.setColour (juce::CaretComponent::caretColourId, theme::text());
        volumeDb.setJustificationType (juce::Justification::centred);
        volume.setColour (juce::Slider::textBoxTextColourId, theme::text());
        volume.setColour (juce::Slider::textBoxBackgroundColourId,
                          theme::background().darker (0.55f));
        volume.setColour (juce::Slider::textBoxOutlineColourId, theme::border());
        volume.setColour (juce::Slider::textBoxHighlightColourId,
                          theme::accent().withAlpha (0.35f));
        updateVolumeText (t->volume);
        volume.onValueChange = [this]
        {
            if (auto* tr = project.track (trackId))
            {
                tr->volume = volume.getValue();
                updateVolumeText (tr->volume);
                owner.selectMixerAutomationParameter (
                    trackId, roll::AutomationParameterType::Volume);
                project.notifyMixer();
                repaint();
            }
        };
        volume.setDoubleClickReturnValue (true, 1.0);
        volume.onDragStart = [this, volumeTooltip]
        {
            volume.setTooltip ({});
            project.beginEdit();
            owner.selectMixerAutomationParameter (
                trackId, roll::AutomationParameterType::Volume);
        };
        volume.onDragEnd = [this, volumeTooltip]
        {
            project.endEdit();
            volume.setTooltip (volumeTooltip);
        };
        pan.onDragStart = [this, panTooltip]
        {
            pan.setTooltip ({});
            project.beginEdit();
            owner.selectMixerAutomationParameter (
                trackId, roll::AutomationParameterType::Pan);
        };
        pan.onDragEnd = [this, panTooltip]
        {
            project.endEdit();
            pan.setTooltip (panTooltip);
        };

        name.onEditorShow = [this] { project.beginEdit(); };
        name.onEditorHide = [this] { project.endEdit(); };
        refreshSendControls();
    }

    static void drawIdentityIcon (juce::Graphics& g, juce::Rectangle<float> bounds,
                                  roll::TrackType type, juce::Colour colour)
    {
        g.setColour (colour.withAlpha (0.16f));
        g.fillRoundedRectangle (bounds, 3.5f);
        g.setColour (colour.withAlpha (0.45f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 3.5f, 1.0f);

        const auto iconArea = bounds.reduced (2.8f);
        g.setColour (colour.brighter (0.18f));
        if (type == roll::TrackType::Audio)
        {
            juce::Path waveform;
            waveform.startNewSubPath (iconArea.getX(), iconArea.getCentreY());
            waveform.lineTo (iconArea.getX() + iconArea.getWidth() * 0.20f,
                             iconArea.getY() + iconArea.getHeight() * 0.25f);
            waveform.lineTo (iconArea.getX() + iconArea.getWidth() * 0.40f,
                             iconArea.getBottom() - iconArea.getHeight() * 0.18f);
            waveform.lineTo (iconArea.getX() + iconArea.getWidth() * 0.60f,
                             iconArea.getY() + iconArea.getHeight() * 0.12f);
            waveform.lineTo (iconArea.getX() + iconArea.getWidth() * 0.80f,
                             iconArea.getBottom() - iconArea.getHeight() * 0.15f);
            waveform.lineTo (iconArea.getRight(), iconArea.getCentreY());
            g.strokePath (waveform, juce::PathStrokeType (1.35f,
                juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (type == roll::TrackType::Return)
        {
            juce::Path arrow;
            arrow.startNewSubPath (iconArea.getX() + iconArea.getWidth() * 0.12f,
                                   iconArea.getY() + iconArea.getHeight() * 0.22f);
            arrow.lineTo (iconArea.getRight() - iconArea.getWidth() * 0.12f,
                          iconArea.getY() + iconArea.getHeight() * 0.22f);
            arrow.lineTo (iconArea.getRight() - iconArea.getWidth() * 0.12f,
                          iconArea.getBottom() - iconArea.getHeight() * 0.22f);
            arrow.lineTo (iconArea.getX() + iconArea.getWidth() * 0.35f,
                          iconArea.getBottom() - iconArea.getHeight() * 0.22f);
            arrow.lineTo (iconArea.getX() + iconArea.getWidth() * 0.56f,
                          iconArea.getCentreY() + iconArea.getHeight() * 0.08f);
            g.strokePath (arrow, juce::PathStrokeType (1.35f,
                juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (type == roll::TrackType::Group)
        {
            const float lineHeight = 1.5f;
            const float x = iconArea.getX() + 0.5f;
            const float w = iconArea.getWidth() - 1.0f;
            g.fillRoundedRectangle (x, iconArea.getY() + 1.0f, w * 0.55f, lineHeight, 0.75f);
            g.fillRoundedRectangle (x, iconArea.getCentreY() - lineHeight * 0.5f, w, lineHeight, 0.75f);
            g.fillRoundedRectangle (x, iconArea.getBottom() - 2.5f, w, lineHeight, 0.75f);
        }
        else
        {
            const auto keyboard = iconArea.reduced (0.5f, 1.0f);
            g.drawRoundedRectangle (keyboard, 1.2f, 1.0f);
            for (int key = 1; key < 4; ++key)
                g.drawVerticalLine (juce::roundToInt (
                    keyboard.getX() + keyboard.getWidth() * static_cast<float> (key) / 4.0f),
                    keyboard.getY(), keyboard.getBottom());
            g.fillRect (keyboard.getX() + keyboard.getWidth() * 0.21f,
                        keyboard.getY(), 1.4f, keyboard.getHeight() * 0.52f);
            g.fillRect (keyboard.getX() + keyboard.getWidth() * 0.70f,
                        keyboard.getY(), 1.4f, keyboard.getHeight() * 0.52f);
        }
    }

    int id() const { return trackId; }
    void setPeak (float p)
    {
        setStereoPeaks (p, p);
    }

    void setStereoPeaks (float left, float right)
    {
        setStereoLevels (left, right, outputLeftRms, outputRightRms);
    }
    void setStereoRms (float left, float right)
    {
        setStereoLevels (leftPeak, rightPeak, left, right);
    }
    void setStereoLevels (float left, float right, float leftRms, float rightRms)
    {
        const bool playing = owner.playbackStateProvider && owner.playbackStateProvider();
        if (playing && ! playbackWasPlaying)
        {
            meter.clearClipIndicators();
            outputMeter.clearClipIndicators();
        }
        playbackWasPlaying = playing;
        leftPeak = left;
        rightPeak = right;
        outputLeftRms = leftRms;
        outputRightRms = rightRms;
        outputMeter.setLevels (leftPeak, rightPeak, outputLeftRms, outputRightRms);
    }
    void setInputPeaks (ArrangementView::LiveInputValues values)
    {
        const float left = values.active ? values.left : 0.0f;
        const float right = values.active ? values.right : 0.0f;
        if (inputMeterActive != values.active || std::abs (left - inputLeftPeak) > 0.001f
            || std::abs (right - inputRightPeak) > 0.001f)
        {
            inputMeterActive = values.active;
            inputLeftPeak = left;
            inputRightPeak = right;
            updateLevelMeter();
        }
    }
    void setRecordingIndicatorState (ArrangementView::RecordingIndicatorState state)
    {
        if (recordingIndicatorState != state)
        {
            recordingIndicatorState = state;
            updateLevelMeter();
            repaint();
        }
    }
    void refreshText()
    {
        refreshMidiMappingInfo();
        refreshSendControls();
        if (const auto* tr = project.track (trackId))
        {
            const auto trackColour = ArrangementView::colourFor (*tr);
            volume.setColour (juce::Slider::trackColourId, trackColour);
            pan.setColour (juce::Slider::trackColourId, trackColour);
            mute.setToggleState (tr->mute, juce::dontSendNotification);
            mute.setButtonText ("M");
            solo.setToggleState (tr->solo, juce::dontSendNotification);
            volume.setValue (tr->volume, juce::dontSendNotification);
            updateVolumeText (tr->volume);
            pan.setValue (tr->pan, juce::dontSendNotification);
            updatePanText (tr->pan);
        }
        updateRoutingButton();
        resized();
        repaint();
    }

    void refreshMidiMappingInfo()
    {
        volume.mappingInfo = midiMappingInfo (project, trackId, MidiMappingTarget::TrackVolume);
        pan.mappingInfo = midiMappingInfo (project, trackId, MidiMappingTarget::TrackPan);
        mute.mappingInfo = midiMappingInfo (project, trackId, MidiMappingTarget::TrackMute);
        solo.mappingInfo = midiMappingInfo (project, trackId, MidiMappingTarget::TrackSolo);
    }

    void refreshLiveMixerValues (ArrangementView::LiveMixerValues values)
    {
        if (! volume.isMouseButtonDown())
        {
            const double previousVolume = volume.getValue();
            volume.setValue (values.gain, juce::dontSendNotification);
            updateVolumeText (values.gain);
            if (std::abs (previousVolume - values.gain) > 0.0001)
                repaint();
        }
        if (! pan.isMouseButtonDown())
        {
            const double previousPan = pan.getValue();
            pan.setValue (values.pan, juce::dontSendNotification);
            updatePanText (values.pan);
            if (std::abs (previousPan - values.pan) > 0.0001)
                repaint();
        }
        if (! mute.isMouseButtonDown())
        {
            mute.setToggleState (values.muted, juce::dontSendNotification);
            mute.setButtonText ("M");
        }
    }

    void updatePanText (double value)
    {
        const auto amount = juce::roundToInt (std::abs (value) * 100.0);
        const auto text = value < -0.005 ? "L " + juce::String (amount)
                         : value > 0.005 ? "R " + juce::String (amount)
                                         : "C";
        panValue.setText (text, juce::dontSendNotification);
    }

    void refreshSendControls()
    {
        std::vector<std::pair<int, juce::String>> returns;
        for (const auto& candidate : project.tracks)
            if (candidate->type == roll::TrackType::Return && candidate->id != trackId)
                returns.emplace_back (candidate->id, candidate->name);

        bool rebuild = returns.size() != sendControls.size();
        for (std::size_t i = 0; ! rebuild && i < returns.size(); ++i)
            rebuild = sendControls[i]->targetId() != returns[i].first;

        if (rebuild)
        {
            sendControls.clear();
            const juce::Component::SafePointer<Header> safeThis (this);
            for (const auto& [targetId, targetName] : returns)
            {
                auto control = std::make_unique<ArrangementSendControl> (
                    project, trackId, targetId, targetName,
                    [safeThis] (int sourceId, int returnId, double value)
                    {
                        if (safeThis != nullptr)
                            safeThis->owner.selectSendAutomationParameter (
                                sourceId, returnId, value);
                    },
                    [safeThis]
                    {
                        if (safeThis != nullptr)
                            safeThis->updateSendSelectorAppearance();
                    });
                addChildComponent (*control);
                sendControls.push_back (std::move (control));
            }
        }

        for (auto& control : sendControls)
            control->syncFromProject();

        const bool hasSelected = std::any_of (sendControls.begin(), sendControls.end(),
            [this] (const auto& c) { return c->targetId() == selectedReturnId; });
        if (! hasSelected)
        {
            selectedReturnId = 0;
            for (const auto& c : sendControls)
                if (c->hasActiveGain())
                {
                    selectedReturnId = c->targetId();
                    break;
                }
            if (selectedReturnId == 0 && ! sendControls.empty())
                selectedReturnId = sendControls.front()->targetId();
        }

        sendLabel.setVisible (false);
        refreshSendControlBounds();
    }

    void refreshSendControlBounds()
    {
        const auto* track = project.track (trackId);
        const bool collapsed = track != nullptr && track->collapsed;
        const bool showSends = ! collapsed && ! sendControls.empty();
        const bool multiple = sendControls.size() > 1;
        const int sendY = std::max (49, getHeight() - 21);
        sendSelectorButton.setVisible (showSends && multiple);
        if (showSends && multiple)
            sendSelectorButton.setBounds (10, sendY, 36, 16);
        else
            sendSelectorButton.setBounds ({});

        const int controlX = multiple ? 48 : 10;
        const int controlW = std::max (0, controlsRight - controlX);
        for (auto& control : sendControls)
        {
            const bool active = showSends && control->targetId() == selectedReturnId;
            control->setVisible (active);
            control->setNameVisible (! multiple);
            if (active)
                control->setBounds (controlX, sendY, controlW, 16);
        }
        updateSendSelectorAppearance();
    }

    void updateSendSelectorAppearance()
    {
        if (sendControls.empty())
            return;
        juce::String activeCode = "R";
        bool anyOtherActive = false;
        for (const auto& control : sendControls)
        {
            if (control->targetId() == selectedReturnId)
                activeCode = control->getShortCode();
            else if (control->hasActiveGain())
                anyOtherActive = true;
        }
        sendSelectorButton.setTextAndState ("S " + activeCode, anyOtherActive);
    }

    void stepSelectedReturn (int direction)
    {
        if (sendControls.size() < 2)
            return;
        int currentIndex = 0;
        for (int i = 0; i < static_cast<int> (sendControls.size()); ++i)
            if (sendControls[static_cast<std::size_t> (i)]->targetId() == selectedReturnId)
                currentIndex = i;
        const int count = static_cast<int> (sendControls.size());
        const int nextIndex = ((currentIndex + direction) % count + count) % count;
        selectedReturnId = sendControls[static_cast<std::size_t> (nextIndex)]->targetId();
        refreshSendControlBounds();
    }

    void openAllReturnsPopup()
    {
        if (sendControls.empty())
            return;
        const juce::Component::SafePointer<Header> safeThis (this);
        auto popup = std::make_unique<AllReturnsPopup> (
            project, trackId, selectedReturnId,
            [safeThis] (int sourceId, int returnId, double value)
            {
                if (safeThis != nullptr)
                    safeThis->owner.selectSendAutomationParameter (sourceId, returnId, value);
            },
            [safeThis] (int newSelectedReturnId)
            {
                if (safeThis != nullptr)
                {
                    safeThis->selectedReturnId = newSelectedReturnId;
                    safeThis->refreshSendControlBounds();
                }
            },
            [safeThis]
            {
                if (safeThis != nullptr)
                {
                    for (auto& control : safeThis->sendControls)
                        control->syncFromProject();
                    safeThis->updateSendSelectorAppearance();
                }
            });
        juce::CallOutBox::launchAsynchronously (
            std::move (popup), sendSelectorButton.getScreenBounds(), nullptr);
    }

    void updateVolumeText (double gain)
    {
        const float db = roll::gainToDecibels (static_cast<float> (gain));
        const auto text = db <= -59.5f ? juce::String ("-inf dB")
            : std::abs (db) < 0.05f ? juce::String ("0.0 dB")
            : (db >= 0.05f ? "+" : "") + juce::String (db, 1) + " dB";
        volumeDb.setText (text, juce::dontSendNotification);
    }

    void updateRoutingButton()
    {
        if (auto* tr = project.track (trackId))
        {
            if (tr->outputRouting == roll::TrackOutputRouting::ExtOut)
            {
                routingText = "Ext. Out";
                routingButton.setTooltip (theme::ui ("Destination: Ext. Out (Direct - bypasses Master)"));
            }
            else if (tr->outputRouting == roll::TrackOutputRouting::SendsOnly)
            {
                routingText = "Sends Only";
                routingButton.setTooltip (theme::ui (
                    "Destination: Sends Only (feeds Sends and Sidechain triggers only, excluded from Master)"));
            }
            else if (tr->parentGroupId != 0)
            {
                const auto* group = project.track (tr->parentGroupId);
                const juce::String groupName = group != nullptr
                    ? juce::String (group->name) : juce::String ("Group");
                routingText = groupName;
                routingButton.setTooltip (theme::ui ("Destination: Group (") + groupName + ")");
            }
            else
            {
                routingText = "Master";
                routingButton.setTooltip (theme::ui ("Destination: Master (processed by the Master channel)"));
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        const bool sel = project.isTrackSelected (trackId);
        const auto* track = project.track (trackId);
        const bool isGroup = track != nullptr && track->type == roll::TrackType::Group;
        const bool isReturn = track != nullptr && track->type == roll::TrackType::Return;
        const bool collapsed = track != nullptr && track->collapsed;
        const bool firstReturn = isReturn && std::none_of (
            project.tracks.begin(),
            project.tracks.begin() + project.trackIndex (trackId),
            [] (const auto& candidate) { return candidate->type == roll::TrackType::Return; });
        const auto trackColour = track != nullptr ? colourFor (*track) : colourFor (trackId);
        drawChannelHeaderFrame (g, getLocalBounds(), trackColour, sel, false,
                                isGroup, isReturn, collapsed);

        if (volumeDb.isVisible())
            drawRecessedDbPill (g, volumeDb.getBounds());
        if (panValue.isVisible())
            drawRecessedDbPill (g, panValue.getBounds());
        if (! collapsed)
        {
            if (meter.isVisible() && outputMeter.isVisible())
                drawMeterBayWell (g, meter.getBounds().getUnion (outputMeter.getBounds()));
            else if (outputMeter.isVisible())
                drawMeterBayWell (g, outputMeter.getBounds());
        }
        if (frozenBadge.isVisible())
        {
            const auto badge = frozenBadge.getBounds().toFloat();
            g.setColour (theme::accent().withAlpha (0.14f));
            g.fillRoundedRectangle (badge, 3.0f);
            g.setColour (theme::accent().withAlpha (0.45f));
            g.drawRoundedRectangle (badge.reduced (0.5f), 3.0f, 1.0f);
        }
        if (firstReturn)
        {
            g.setColour (theme::accent().withAlpha (0.65f));
            g.fillRect (0, 0, getWidth(), 2);
        }
        if (track != nullptr && track->parentGroupId != 0)
        {
            const int index = project.trackIndex (trackId);
            const bool hasPreviousSibling = index > 0
                && project.tracks[static_cast<std::size_t> (index - 1)]->parentGroupId == track->parentGroupId;
            const bool hasNextSibling = index + 1 < static_cast<int> (project.tracks.size())
                && project.tracks[static_cast<std::size_t> (index + 1)]->parentGroupId == track->parentGroupId;
            const float connectorX = 5.5f;
            const float middleY = static_cast<float> (getHeight()) * 0.5f;
            const auto* parent = project.track (track->parentGroupId);
            g.setColour ((parent != nullptr ? colourFor (*parent) : colourFor (track->parentGroupId))
                         .brighter (0.25f));
            if (hasPreviousSibling)
                g.drawLine (connectorX, 0.0f, connectorX, middleY, 1.5f);
            if (hasNextSibling)
                g.drawLine (connectorX, middleY, connectorX, static_cast<float> (getHeight()), 1.5f);
            g.drawLine (connectorX, middleY, connectorX + 3.5f, middleY, 1.5f);
        }
        if (track != nullptr)
            drawIdentityIcon (g, typeIconBounds.toFloat(), track->type, trackColour);

        if (recordingIndicatorState != ArrangementView::RecordingIndicatorState::None)
        {
            const auto recordingColour = recordingIndicatorState
                    == ArrangementView::RecordingIndicatorState::CountIn
                ? theme::warning() : theme::recording();
            const juce::String statusText = recordingIndicatorState
                    == ArrangementView::RecordingIndicatorState::CountIn
                ? "COUNT-IN"
                : recordingIndicatorState == ArrangementView::RecordingIndicatorState::Midi
                    ? "REC MIDI" : "REC AUDIO";
            if (collapsed)
            {
                g.setColour (recordingColour);
                g.fillEllipse (getWidth() - 9.0f, 5.0f, 6.0f, 6.0f);
            }
            else
            {
                g.setColour (recordingColour.withAlpha (0.18f));
                g.fillRoundedRectangle (10.0f, 29.0f, 78.0f, 15.0f, 3.5f);
                g.setColour (recordingColour.withAlpha (0.5f));
                g.drawRoundedRectangle (10.5f, 29.5f, 77.0f, 14.0f, 3.5f, 1.0f);
                g.setColour (recordingColour);
                g.fillEllipse (15.0f, 33.5f, 6.0f, 6.0f);
                g.setFont (theme::fontOptions (9.0f, juce::Font::bold));
                g.drawText (statusText, 24, 29, 60, 15, juce::Justification::centredLeft, true);
            }
        }
        else if (! collapsed)
        {
            const auto summary = subtitleText();
            if (showSubtitle (summary))
            {
                g.setColour (theme::textDim());
                g.setFont (Fonts::label (10.5f));
                g.drawText (summary, subtitleBounds,
                            juce::Justification::centredLeft, true);
            }
        }

        if (owner.trackReorderSourceId >= 0 && owner.trackReorderGroupTargetId == trackId)
        {
            g.fillAll (theme::accent().withAlpha (0.22f));
            g.setColour (theme::accent());
            g.drawRect (getLocalBounds().reduced (1), 2);
            const auto badge = juce::Rectangle<int> (getWidth() - 102, 4, 94, 18);
            g.setColour (theme::panel().withAlpha (0.95f));
            g.fillRoundedRectangle (badge.toFloat(), 4.0f);
            g.setColour (theme::accent());
            g.drawRoundedRectangle (badge.toFloat(), 4.0f, 1.0f);
            g.setFont (Fonts::label (10.0f));
            g.drawText (theme::ui ("Add to Group"), badge, juce::Justification::centred, false);
        }
        else if (owner.trackReorderSourceId >= 0 && owner.trackReorderDropIndex >= 0)
        {
            const int index = project.trackIndex (trackId);
            if (owner.trackReorderDropIndex == index)
                g.fillAll (theme::accent().withAlpha (0.08f));
            if (owner.trackReorderDropIndex == index
                || owner.trackReorderDropIndex == index + 1)
            {
                g.setColour (theme::accent());
                g.fillRect (0, owner.trackReorderDropIndex == index ? 0 : getHeight() - 3,
                            getWidth(), 3);
            }
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const auto* track = project.track (trackId);
        const bool audio = track != nullptr && track->type == roll::TrackType::Audio;
        const bool compact = track != nullptr && track->collapsed;
        if (audio && meter.isVisible() && ! compact)
        {
            g.setColour (theme::textDim());
            g.setFont (Fonts::label (9.0f));
            g.drawText ("IN", meter.getX() - 2, meter.getBottom() + 3,
                        meter.getWidth() + 4, 12, juce::Justification::centred, false);
        }

        if (outputMeter.isVisible() && ! compact)
        {
            g.setColour (theme::textDim());
            g.setFont (Fonts::label (9.0f));
            g.drawText ("OUT", outputMeter.getX() - 3, outputMeter.getBottom() + 3,
                        outputMeter.getWidth() + 6, 12, juce::Justification::centred, false);
        }

        if (routingButton.isVisible())
        {
            const bool isSendsOnly = track != nullptr
                && track->outputRouting == roll::TrackOutputRouting::SendsOnly;
            const auto buttonBounds = routingButton.getBounds().toFloat().reduced (0.5f);
            g.setColour (routingButton.isMouseOver()
                             ? theme::hover()
                             : (isSendsOnly ? theme::warning().withAlpha (0.16f)
                                            : theme::ThemeColors::pill_inactive_bg));
            g.fillRoundedRectangle (buttonBounds, 3.5f);
            g.setColour (isSendsOnly ? theme::warning().withAlpha (0.65f)
                                     : theme::ThemeColors::pill_inactive_border);
            g.drawRoundedRectangle (buttonBounds, 3.5f, 1.0f);

            auto route = routingButton.getBounds().reduced (6, 0);
            route.removeFromRight (10);
            g.setColour (theme::text());
            g.setFont (Fonts::label (9.5f));
            g.drawFittedText (routingText, route, juce::Justification::centredLeft, 1);

            const auto arrowArea = routingButton.getBounds().removeFromRight (12);
            const float cx = static_cast<float> (arrowArea.getCentreX());
            const float cy = static_cast<float> (arrowArea.getCentreY());
            juce::Path chevron;
            chevron.startNewSubPath (cx - 2.5f, cy - 1.0f);
            chevron.lineTo (cx, cy + 1.5f);
            chevron.lineTo (cx + 2.5f, cy - 1.0f);
            g.setColour (theme::textDim());
            g.strokePath (chevron, juce::PathStrokeType (1.2f,
                juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void resized() override
    {
        const auto* track = project.track (trackId);
        const bool collapsed = track != nullptr && track->collapsed;
        updateFoldButton();
        routingButton.setVisible (! collapsed && track != nullptr
                                  && track->type != roll::TrackType::Return);
        frozenBadge.setVisible (track != nullptr && track->frozen);
        mute.setVisible (track != nullptr);
        solo.setVisible (track != nullptr);
        volume.setVisible (! collapsed);
        volumeDb.setVisible (! collapsed);
        volumeLabel.setVisible (! collapsed);
        panLabel.setVisible (! collapsed);
        pan.setVisible (! collapsed);
        panValue.setVisible (! collapsed);
        const bool showSends = ! collapsed && ! sendControls.empty();
        sendLabel.setVisible (false);
        if (! showSends)
        {
            sendSelectorButton.setVisible (false);
            for (auto& control : sendControls)
                control->setVisible (false);
        }

        if (collapsed)
        {
            constexpr int compactMeterWidth = 18;
            const int rowHeight = std::max (8, getHeight() - 4);
            const int rowY = 2;
            const bool hasInputMeter = track != nullptr
                && track->type == roll::TrackType::Audio;
            outputMeter.setVisible (track != nullptr);
            outputMeter.setBounds (getWidth() - 8 - compactMeterWidth, rowY,
                                   compactMeterWidth, rowHeight);
            meter.setVisible (hasInputMeter);
            if (hasInputMeter)
                meter.setBounds (outputMeter.getX() - 4 - compactMeterWidth, rowY,
                                 compactMeterWidth, rowHeight);
            const int meterLeft = hasInputMeter ? meter.getX() : outputMeter.getX();
            const int buttonsX = meterLeft - 6 - 47;
            controlsRight = buttonsX - 6;
            const int controlY = std::max (0, (getHeight() - 18) / 2);
            foldButton.setBounds (8, std::max (0, (getHeight() - 20) / 2), 20, 20);
            typeIconBounds = { 31, std::max (0, (getHeight() - 14) / 2), 14, 14 };
            mute.setBounds (buttonsX, controlY, 22, 18);
            solo.setBounds (buttonsX + 25, controlY, 22, 18);
            frozenBadge.setVisible (false);
            name.setBounds (48, std::max (0, (getHeight() - 20) / 2),
                            std::max (0, buttonsX - 53), 20);
            subtitleBounds = {};
            return;
        }

        const bool hasInputMeter = track != nullptr && track->type == roll::TrackType::Audio;
        constexpr int meterWidth = 18;
        const int meterTop = 6;
        const int meterHeight = std::max (8, getHeight() - 24);
        outputMeter.setVisible (track != nullptr);
        outputMeter.setBounds (getWidth() - 8 - meterWidth, meterTop, meterWidth, meterHeight);
        meter.setVisible (hasInputMeter);
        if (hasInputMeter)
            meter.setBounds (outputMeter.getX() - 4 - meterWidth, meterTop,
                             meterWidth, meterHeight);
        controlsRight = (hasInputMeter ? meter.getX() : outputMeter.getX()) - 8;

        foldButton.setBounds (8, 3, 20, 20);
        typeIconBounds = { 31, 5, 16, 16 };
        const int muteX = controlsRight - 47;
        mute.setBounds (muteX, 4, 22, 19);
        solo.setBounds (muteX + 25, 4, 22, 19);
        const int titleRight = muteX - 5;
        name.setBounds (50, 3, std::max (0, titleRight - 50), 20);

        constexpr int routeWidth = 76;
        const int routeX = controlsRight - routeWidth;
        routingButton.setBounds (routeX, 28, routeWidth, 18);
        const auto summary = subtitleText();
        const bool hasSubtitle = showSubtitle (summary);
        const bool isFrozen = track != nullptr && track->frozen;
        const int subtitleX = isFrozen ? 62 : 10;
        frozenBadge.setVisible (isFrozen);
        if (isFrozen)
            frozenBadge.setBounds (10, 29, 48, 16);
        if (hasSubtitle)
        {
            subtitleBounds = { subtitleX, 28, std::max (0, (routingButton.isVisible()
                ? routeX : controlsRight) - subtitleX - 6), 18 };
            routingButton.setBounds (routeX, 28, routeWidth, 18);
        }
        else
        {
            subtitleBounds = {};
            if (routingButton.isVisible())
                routingButton.setBounds (isFrozen ? 62 : 10, 28,
                                         std::max (0, controlsRight - (isFrozen ? 62 : 10)), 18);
        }

        const int controlsWidth = std::max (0, controlsRight - 10);
        constexpr int cellGap = 6;
        const int volCellWidth = std::max (0, (controlsWidth - cellGap) / 2);
        const int panCellWidth = std::max (0, controlsWidth - cellGap - volCellWidth);
        const int rowTop = 48;
        const int rowBottom = showSends ? std::max (rowTop + 28, getHeight() - 24)
                                        : std::max (rowTop + 28, getHeight() - 8);
        const int knobRowHeight = std::max (26, rowBottom - rowTop);
        const int knobSize = std::clamp (knobRowHeight - 2, 26, 32);

        const auto layoutKnobCell = [&] (int x, int cellWidth, juce::Slider& knob,
                                         juce::Label& caption, juce::Label& valueField)
        {
            const int knobY = rowTop + (knobRowHeight - knobSize) / 2;
            knob.setBounds (x, knobY, knobSize, knobSize);
            const int textX = x + knobSize + 5;
            const int textW = std::max (0, x + cellWidth - textX);
            const int stackTop = rowTop + std::max (0, (knobRowHeight - 28) / 2);
            caption.setBounds (textX, stackTop, textW, 11);
            valueField.setBounds (textX, stackTop + 12, textW, 16);
        };

        layoutKnobCell (10, volCellWidth, volume, volumeLabel, volumeDb);
        layoutKnobCell (10 + volCellWidth + cellGap, panCellWidth, pan, panLabel, panValue);
        sendLabel.setBounds ({});
        frozenBadge.setVisible (isFrozen && ! collapsed);
        refreshSendControlBounds();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        reorderPending = e.originalComponent == &name && ! e.mods.isPopupMenu();
        reorderDragging = false;

        if (e.originalComponent == &name)
        {
            owner.lanes->clearSelection();
            if (e.mods.isPopupMenu())
            {
                const bool toggleSelection = e.mods.isShiftDown() || e.mods.isCtrlDown()
                                          || e.mods.isCommandDown();
                if (! project.isTrackSelected (trackId))
                    project.selectTrack (trackId, toggleSelection);
                showTrackMenu();
                owner.grabFocus();
                return;
            }
            owner.selectTrackFromHeader (trackId, e.mods);
            owner.grabFocus();
            return;
        }

        if (e.mods.isPopupMenu())
        {
            owner.lanes->clearSelection();
            if (! project.isTrackSelected (trackId))
                project.selectTrack (trackId);
            showTrackMenu();
            owner.grabFocus();
            return;
        }

        owner.lanes->clearSelection();
        owner.selectTrackFromHeader (trackId, e.mods);
        owner.grabFocus();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! reorderPending || e.originalComponent != &name)
            return;
        if (! reorderDragging && e.getDistanceFromDragStart() < 5.0f)
            return;

        reorderDragging = true;
        owner.trackReorderSourceId = trackId;
        updateReorderDropIndex (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! reorderPending || e.originalComponent != &name)
            return;

        reorderPending = false;
        if (! reorderDragging)
            return;

        updateReorderDropIndex (e);
        const int sourceIndex = project.trackIndex (trackId);
        int targetIndex = owner.trackReorderDropIndex;
        const int targetGroupId = owner.trackReorderGroupTargetId;
        owner.trackReorderSourceId = -1;
        owner.trackReorderDropIndex = -1;
        owner.trackReorderGroupTargetId = -1;
        owner.headerHolder.repaint();
        owner.lanes->repaint();
        reorderDragging = false;

        if (targetGroupId > 0)
        {
            project.addTrackToGroup (trackId, targetGroupId);
            return;
        }
        if (sourceIndex < 0 || targetIndex < 0)
            return;
        if (targetIndex > sourceIndex)
            --targetIndex;
        project.moveTrack (trackId, std::clamp (targetIndex, 0,
                                                static_cast<int> (project.tracks.size()) - 1));
    }

    void showTrackMenu()
    {
        juce::PopupMenu m;
        const auto* selected = project.track (trackId);
        juce::Component::SafePointer<Header> safeThis (this);
        m.addItem (
            juce::PopupMenu::Item (theme::ui ("Track Color: Automatic"))
                .setID (10)
                .setTicked (selected != nullptr && selected->colour == 0)
                .setEnabled (selected != nullptr)
                .setAction ([safeThis, trackId = trackId]
                {
                    if (safeThis != nullptr)
                    {
                        safeThis->project.setTrackColour (trackId, 0);
                        safeThis->repaint();
                        safeThis->owner.lanes->repaint();
                    }
                }));
        for (std::size_t i = 0; i < trackColourNames.size(); ++i)
        {
            const auto colour = trackColours[i];
            m.addItem (
                juce::PopupMenu::Item (theme::ui ("Track Color: ") + theme::ui (trackColourNames[i]))
                    .setID (11 + static_cast<int> (i))
                    .setTicked (selected != nullptr && selected->colour == colour)
                    .setEnabled (selected != nullptr)
                    .setAction ([safeThis, trackId = trackId, colour]
                    {
                        if (safeThis != nullptr)
                        {
                            safeThis->project.setTrackColour (trackId, colour);
                            safeThis->repaint();
                            safeThis->owner.lanes->repaint();
                        }
                    }));
        }
        m.addItem (1, theme::ui ("New MIDI Track"));
        m.addItem (3, theme::ui ("New Audio Track"));
        int selectedGroupId = -1;
        int selectedGroupCount = 0;
        bool hasAddableTrackForGroup = false;
        for (const int id : project.selectedTrackIds)
        {
            const auto* candidate = project.track (id);
            if (candidate != nullptr && candidate->type == roll::TrackType::Group)
            {
                selectedGroupId = candidate->id;
                ++selectedGroupCount;
            }
        }
        if (selectedGroupCount == 1 && selectedGroupId > 0)
        {
            hasAddableTrackForGroup = std::any_of (
                project.selectedTrackIds.begin(), project.selectedTrackIds.end(),
                [this, selectedGroupId] (int id)
                {
                    const auto* candidate = project.track (id);
                    return candidate != nullptr && candidate->type != roll::TrackType::Group
                        && candidate->type != roll::TrackType::Return
                        && candidate->parentGroupId != selectedGroupId;
                });
        }
        const bool canCreateGroup = project.selectedTrackIds.size() >= 2
            && std::all_of (project.selectedTrackIds.begin(), project.selectedTrackIds.end(),
                [this] (int id)
                {
                    const auto* selected = project.track (id);
                    return selected != nullptr && selected->type != roll::TrackType::Group
                        && selected->type != roll::TrackType::Return
                        && selected->parentGroupId == 0;
                });
        const bool canAddToGroup = selectedGroupCount == 1 && hasAddableTrackForGroup;
        m.addItem (4, theme::ui (canAddToGroup ? "Add Selected Tracks to Group (Ctrl+G)"
                                               : "Group Selected Tracks (Ctrl+G)"),
                   canCreateGroup || canAddToGroup);
        const bool canLink = project.selectedTrackIds.size() >= 2;
        const bool canUnlink = std::any_of (project.selectedTrackIds.begin(),
            project.selectedTrackIds.end(), [this] (int id)
            {
                const auto* candidate = project.track (id);
                return candidate != nullptr && candidate->linkedGroupId > 0;
            });
        m.addItem (14, theme::ui ("Link Selected Tracks"), canLink);
        m.addItem (15, theme::ui ("Unlink Selected Tracks"), canUnlink);
        const int tid = trackId;
        const bool isGroup = selected != nullptr && selected->type == roll::TrackType::Group;
        const bool isReturn = selected != nullptr && selected->type == roll::TrackType::Return;
        const bool isFrozen = selected != nullptr && selected->frozen;
        if (isGroup)
            m.addItem (5, theme::ui ("Ungroup Track (Ctrl+Shift+G)"));
        else if (isReturn)
            m.addItem (2, theme::ui ("Delete Return Track"), project.tracks.size() > 1);
        else
        {
            if (selected != nullptr && selected->parentGroupId != 0)
                m.addItem (16, theme::ui ("Remove from Group"));
            std::vector<int> tracksToMove;
            if (project.isTrackSelected (tid))
            {
                for (const int selId : project.selectedTrackIds)
                    if (const auto* selTrack = project.track (selId);
                        selTrack != nullptr && selTrack->type != roll::TrackType::Group
                        && selTrack->type != roll::TrackType::Return)
                        tracksToMove.push_back (selId);
            }
            if (tracksToMove.empty())
                tracksToMove.push_back (tid);

            juce::PopupMenu moveGroupMenu;
            int groupMenuCount = 0;
            for (const auto& candidate : project.tracks)
            {
                if (candidate == nullptr || candidate->type != roll::TrackType::Group)
                    continue;
                const bool anyNotInGroup = std::any_of (tracksToMove.begin(), tracksToMove.end(),
                    [&] (int id)
                    {
                        const auto* tr = project.track (id);
                        return tr != nullptr && tr->parentGroupId != candidate->id;
                    });
                if (anyNotInGroup)
                {
                    ++groupMenuCount;
                    moveGroupMenu.addItem (
                        juce::PopupMenu::Item (juce::String (candidate->name))
                            .setAction ([safeThis, tracksToMove, groupId = candidate->id]
                            {
                                if (safeThis != nullptr)
                                    safeThis->project.addTracksToGroup (tracksToMove, groupId);
                            }));
                }
            }
            if (groupMenuCount > 0)
                m.addSubMenu (theme::ui ("Move to Group"), moveGroupMenu);
            m.addItem (6, theme::ui ("Duplicate Track (Ctrl+D)"));
            m.addItem (2, theme::ui ("Delete Track"), project.tracks.size() > 1);
            m.addSeparator();
            if (isFrozen)
            {
                m.addItem (8, theme::ui ("Unfreeze Track"), selected->freezeReversible);
                m.addItem (9, theme::ui ("Flatten Track"), selected->freezeReversible);
            }
            else
                m.addItem (7, theme::ui ("Freeze Track"));
        }
        if (selected != nullptr && ! selected->automation.empty())
        {
            m.addSeparator();
            m.addItem (17, theme::ui ("Clear All Track Automation"));
        }
        auto* proj = &project;
        auto* arrangement = &owner;
        m.showMenuAsync ({}, [proj, arrangement, tid] (int r)
        {
            if (r == 1) proj->addTrack();
            if (r == 2) proj->removeTrack (tid);
            if (r == 3) proj->addTrack (roll::TrackType::Audio);
            if (r == 4)
            {
                if (proj->groupTracks (proj->selectedTrackIds) < 0)
                {
                    int groupTarget = -1, groupCnt = 0;
                    for (const int id : proj->selectedTrackIds)
                        if (const auto* candidate = proj->track (id);
                            candidate != nullptr && candidate->type == roll::TrackType::Group)
                        {
                            groupTarget = candidate->id;
                            ++groupCnt;
                        }
                    if (groupCnt == 1 && groupTarget > 0)
                        proj->addTracksToGroup (proj->selectedTrackIds, groupTarget);
                }
            }
            if (r == 5) proj->ungroupTrack (tid);
            if (r == 14) proj->linkTracks (proj->selectedTrackIds);
            if (r == 15) proj->unlinkTracks (proj->selectedTrackIds);
            if (r == 16) proj->removeTrackFromGroup (tid);
            if (r == 17) proj->clearAllAutomationForTrack (tid);
            if (r == 6 && arrangement->onTrackDuplicateRequested)
                arrangement->onTrackDuplicateRequested (tid);
            if (r == 7 && arrangement->onFreezeTrackRequested)
                arrangement->onFreezeTrackRequested (tid);
            if (r == 8 && arrangement->onUnfreezeTrackRequested)
                arrangement->onUnfreezeTrackRequested (tid);
            if (r == 9 && arrangement->onFlattenTrackRequested)
                arrangement->onFlattenTrackRequested (tid);
        });
    }

private:
    juce::String subtitleText() const
    {
        const auto* track = project.track (trackId);
        const auto device = owner.deviceSummary ? owner.deviceSummary (trackId) : juce::String();
        if (track == nullptr)
            return theme::ui ("No instrument");
        if (track->type == roll::TrackType::Audio)
            return device.isEmpty() ? theme::ui ("Audio Channel") : device;
        if (track->type == roll::TrackType::Return)
            return theme::ui ("Return Channel");
        if (track->type == roll::TrackType::Group)
            return theme::ui ("Group");
        return device.isEmpty() ? theme::ui ("No instrument") : device;
    }

    static bool showSubtitle (const juce::String& text)
    {
        return text != theme::ui ("Audio Channel") && text != theme::ui ("Group");
    }

    void updateFoldButton()
    {
        const auto* track = project.track (trackId);
        const bool collapsed = track != nullptr && track->collapsed;
        foldButton.setCollapsed (collapsed);
        foldButton.setTooltip (theme::ui (collapsed ? "Expand Track" : "Collapse Track"));
    }

    void updateLevelMeter()
    {
        meter.setInputLabelVisible (false);
        meter.setLevels (inputMeterActive ? inputLeftPeak : 0.0f,
                         inputMeterActive ? inputRightPeak : 0.0f);
    }

    void updateReorderDropIndex (const juce::MouseEvent& e)
    {
        const auto position = e.getEventRelativeTo (&owner.headerHolder).position;
        const auto contentY = juce::roundToInt (position.y) + owner.viewport.getViewPositionY();
        owner.trackReorderGroupTargetId = -1;

        const auto* moving = project.track (trackId);
        if (moving != nullptr && moving->type != roll::TrackType::Group
            && moving->type != roll::TrackType::Return)
        {
            const int hoveredRow = owner.rowAt (contentY);
            if (hoveredRow >= 0 && hoveredRow < static_cast<int> (project.tracks.size()))
            {
                const auto* hovered = project.tracks[static_cast<std::size_t> (hoveredRow)].get();
                if (hovered != nullptr && hovered->type == roll::TrackType::Group
                    && moving->parentGroupId != hovered->id)
                {
                    const int top = owner.rowTop (hoveredRow);
                    const int height = owner.rowHeight (hoveredRow);
                    const int edge = std::min (10, height / 4);
                    if (contentY >= top + edge && contentY < top + height - edge)
                    {
                        owner.trackReorderGroupTargetId = hovered->id;
                        owner.trackReorderDropIndex = -1;
                        owner.headerHolder.repaint();
                        owner.lanes->repaint();
                        return;
                    }
                }
            }
        }

        owner.trackReorderDropIndex = owner.rowInsertionIndexAt (contentY);
        owner.headerHolder.repaint();
        owner.lanes->repaint();
    }

    ProjectModel& project;
    ArrangementView& owner;
    int trackId;
    bool reorderPending = false, reorderDragging = false;
    StereoLevelMeter meter { StereoLevelMeter::Density::Compact };
    StereoLevelMeter outputMeter { StereoLevelMeter::Density::Compact };
    juce::Label name, frozenBadge, volumeDb, volumeLabel, panLabel, panValue, sendLabel;
    IconActionButton foldButton { icons::IconId::ChevronDown, "Collapse track" };
    MidiLearnButton mute { "M" }, solo { "S" };
    juce::TextButton routingButton;
    SendSelectorButton sendSelectorButton;
    int selectedReturnId = 0;
    std::vector<std::unique_ptr<ArrangementSendControl>> sendControls;
    MixerKnobSlider volume, pan;
    juce::Rectangle<int> typeIconBounds;
    juce::Rectangle<int> subtitleBounds;
    int controlsRight = 0;
    juce::String routingText;
    float leftPeak = 0.0f, rightPeak = 0.0f;
    float outputLeftRms = 0.0f, outputRightRms = 0.0f;
    float inputLeftPeak = 0.0f, inputRightPeak = 0.0f;
    bool inputMeterActive = false;
    bool playbackWasPlaying = false;
    ArrangementView::RecordingIndicatorState recordingIndicatorState
        = ArrangementView::RecordingIndicatorState::None;
};

// ============================================================ MasterHeader (Master track)

class ArrangementView::MasterHeader : public juce::Component, public juce::DragAndDropTarget
{
public:
    MasterHeader (ProjectModel& p, ArrangementView& o) : project (p), owner (o)
    {
        addAndMakeVisible (meter);
        meter.setChannelLabel (0, {});
        meter.setChannelLabel (1, {});
        addAndMakeVisible (name);
        addAndMakeVisible (foldButton);
        addAndMakeVisible (volume);
        addAndMakeVisible (masterVolumeDbLabel);
        addAndMakeVisible (peakReadout);
        addAndMakeVisible (panLabel);
        addAndMakeVisible (pan);
        addAndMakeVisible (panValue);

        const juce::Component::SafePointer<MasterHeader> safeThis (this);
        volume.onMidiLearn = [safeThis]
        {
            if (safeThis != nullptr && safeThis->owner.onMidiLearnRequested)
                safeThis->owner.onMidiLearnRequested (0, MidiMappingTarget::MasterVolume);
        };
        volume.onMidiClear = [safeThis]
        {
            if (safeThis != nullptr && safeThis->owner.onMidiMappingClearRequested)
                safeThis->owner.onMidiMappingClearRequested (0, MidiMappingTarget::MasterVolume);
        };
        pan.onMidiLearn = [safeThis]
        {
            if (safeThis != nullptr && safeThis->owner.onMidiLearnRequested)
                safeThis->owner.onMidiLearnRequested (0, MidiMappingTarget::MasterPan);
        };
        pan.onMidiClear = [safeThis]
        {
            if (safeThis != nullptr && safeThis->owner.onMidiMappingClearRequested)
                safeThis->owner.onMidiMappingClearRequested (0, MidiMappingTarget::MasterPan);
        };
        refreshMidiMappingInfo();

        name.setText ("MASTER", juce::dontSendNotification);
        name.setTooltip (theme::ui ("Click to select; right-click to choose a color; drag an effect here to add it to Master."));
        name.setInterceptsMouseClicks (false, false);
        name.setFont (Fonts::strong (13.5f));
        name.setMinimumHorizontalScale (0.75f);
        name.setColour (juce::Label::textColourId, theme::text());
        foldButton.setMouseClickGrabsKeyboardFocus (false);
        foldButton.onClick = [this]
        {
            if (project.masterTrack == nullptr)
                return;
            project.beginEdit();
            project.masterTrack->collapsed = ! project.masterTrack->collapsed;
            project.endEdit();
            updateFoldButton();
            owner.updateSizes();
            owner.repaint();
            project.sendChangeMessage();
        };
        updateFoldButton();

        volume.bipolar = false;
        volume.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        volume.setComponentID ("header-knob-volume");
        volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        volume.setRange (-60.0, 6.0, 0.1);
        volume.rotaryFullScaleValue = 0.0;
        volume.textFromValueFunction = [] (double db)
        {
            if (db <= -59.5) return juce::String ("-inf dB");
            if (std::abs (db) < 0.05) return juce::String ("0.0 dB");
            return (db >= 0.05 ? juce::String ("+") : juce::String())
                   + juce::String (db, 1) + " dB";
        };
        volume.setValue (0.0, juce::dontSendNotification);
        volume.setDoubleClickReturnValue (true, 0.0);
        const juce::String volumeTooltip ("Volume - double-click to reset");
        volume.setTooltip (volumeTooltip);
        volume.setScrollWheelEnabled (true);
        volume.setMouseClickGrabsKeyboardFocus (false);
        volume.setPopupDisplayEnabled (true, true, nullptr);
        const auto initialMasterColour = project.masterTrack != nullptr && project.masterTrack->colour != 0
            ? ArrangementView::colourFor (*project.masterTrack) : theme::accent();
        volume.setColour (juce::Slider::textBoxTextColourId, theme::text());
        volume.setColour (juce::Slider::textBoxBackgroundColourId,
                          theme::background().darker (0.55f));
        volume.setColour (juce::Slider::textBoxOutlineColourId, theme::border());
        volume.setColour (juce::Slider::textBoxHighlightColourId,
                          theme::accent().withAlpha (0.35f));
        volume.setColour (juce::Slider::trackColourId, initialMasterColour);
        volume.setColour (juce::Slider::thumbColourId, theme::accent());
        masterVolumeDbLabel.setFont (Fonts::mono (9.5f));
        masterVolumeDbLabel.setColour (juce::Label::textColourId, theme::text());
        masterVolumeDbLabel.setColour (juce::Label::backgroundColourId,
                                       theme::ThemeColors::transparent);
        masterVolumeDbLabel.setColour (juce::Label::outlineColourId,
                                       theme::ThemeColors::transparent);
        masterVolumeDbLabel.setColour (juce::TextEditor::backgroundColourId,
                                       theme::background().darker (0.55f));
        masterVolumeDbLabel.setColour (juce::TextEditor::textColourId, theme::text());
        masterVolumeDbLabel.setColour (juce::TextEditor::outlineColourId, theme::border());
        masterVolumeDbLabel.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
        masterVolumeDbLabel.setColour (juce::TextEditor::highlightColourId,
                                       theme::accent().withAlpha (0.35f));
        masterVolumeDbLabel.setColour (juce::TextEditor::highlightedTextColourId, theme::text());
        masterVolumeDbLabel.setColour (juce::CaretComponent::caretColourId, theme::text());
        masterVolumeDbLabel.setJustificationType (juce::Justification::centred);
        updateMasterVolumeDbText (0.0f);
        volume.onDragStart = [this, volumeTooltip]
        {
            volume.setTooltip ({});
            project.beginEdit();
            owner.selectMixerAutomationParameter (
                0, roll::AutomationParameterType::Volume);
        };
        volume.onDragEnd = [this, volumeTooltip]
        {
            project.endEdit();
            volume.setTooltip (volumeTooltip);
        };

        panLabel.setText ("PAN", juce::dontSendNotification);
        panLabel.setFont (Fonts::label (9.0f));
        panLabel.setColour (juce::Label::textColourId, theme::textDim());
        panLabel.setJustificationType (juce::Justification::centredLeft);
        panValue.setFont (Fonts::mono (9.5f));
        panValue.setColour (juce::Label::textColourId, theme::text());
        panValue.setColour (juce::Label::backgroundColourId,
                            theme::ThemeColors::transparent);
        panValue.setColour (juce::Label::outlineColourId,
                            theme::ThemeColors::transparent);
        panValue.setColour (juce::TextEditor::backgroundColourId,
                            theme::background().darker (0.55f));
        panValue.setColour (juce::TextEditor::textColourId, theme::text());
        panValue.setColour (juce::TextEditor::outlineColourId, theme::border());
        panValue.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
        panValue.setColour (juce::TextEditor::highlightColourId,
                            theme::accent().withAlpha (0.35f));
        panValue.setColour (juce::TextEditor::highlightedTextColourId, theme::text());
        panValue.setColour (juce::CaretComponent::caretColourId, theme::text());
        panValue.setJustificationType (juce::Justification::centred);
        pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        pan.setComponentID ("header-knob-pan");
        pan.centreValue = 0.0;
        pan.bipolar = true;
        pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        pan.setRange (-1.0, 1.0, 0.01);
        pan.setValue (project.masterTrack != nullptr ? project.masterTrack->pan : 0.0,
                      juce::dontSendNotification);
        pan.setColour (juce::Slider::trackColourId, initialMasterColour);
        pan.setColour (juce::Slider::thumbColourId, theme::accent());
        pan.setMouseClickGrabsKeyboardFocus (false);
        const juce::String panTooltip ("Pan - double-click to center");
        pan.setTooltip (panTooltip);
        pan.textFromValueFunction = [] (double value)
        {
            if (std::abs (value) < 0.005)
                return juce::String ("C");
            return juce::String (value < 0.0 ? "L " : "R ")
                + juce::String (juce::roundToInt (std::abs (value) * 100.0));
        };
        pan.setColour (juce::Slider::textBoxTextColourId, theme::text());
        pan.setColour (juce::Slider::textBoxBackgroundColourId,
                       theme::background().darker (0.55f));
        pan.setColour (juce::Slider::textBoxOutlineColourId, theme::border());
        pan.setColour (juce::Slider::textBoxHighlightColourId,
                       theme::accent().withAlpha (0.35f));
        pan.setScrollWheelEnabled (true);
        pan.setPopupDisplayEnabled (true, true, nullptr);
        updatePanText (pan.getValue());
        pan.onDragStart = [this, panTooltip]
        {
            pan.setTooltip ({});
            project.beginEdit();
            owner.selectMixerAutomationParameter (
                0, roll::AutomationParameterType::Pan);
        };
        pan.onDragEnd = [this, panTooltip]
        {
            project.endEdit();
            pan.setTooltip (panTooltip);
        };
        pan.onValueChange = [this]
        {
            if (project.masterTrack != nullptr)
            {
                project.masterTrack->pan = pan.getValue();
                updatePanText (pan.getValue());
                owner.selectMixerAutomationParameter (
                    0, roll::AutomationParameterType::Pan);
                project.notifyMixer();
                repaint();
            }
        };
        pan.onDoubleClick = [this]
        {
            if (project.masterTrack == nullptr || std::abs (project.masterTrack->pan) < 0.005)
                return;
            project.beginEdit();
            pan.setValue (0.0, juce::sendNotificationSync);
            project.endEdit();
        };

        peakReadout.setTooltip (theme::ui ("Master peak; click the meter to reset it."));
        peakReadout.onReset = [this]
        {
            project.selectTrack (0);
            owner.grabFocus();
            if (owner.onMasterPeakReset)
                owner.onMasterPeakReset();
        };
        meter.onReset = [this]
        {
            peakReadout.reset();
            if (owner.onMasterPeakReset)
                owner.onMasterPeakReset();
        };

        volume.onValueChange = [this]
        {
            const float db = static_cast<float> (volume.getValue());
            updateMasterVolumeDbText (db);
            if (project.masterTrack != nullptr)
            {
                project.masterTrack->volume = roll::decibelsToGain (db);
                owner.selectMixerAutomationParameter (
                    0, roll::AutomationParameterType::Volume);
                project.notifyMixer();
            }
            repaint();
        };
    }

    void refreshMidiMappingInfo()
    {
        volume.mappingInfo = midiMappingInfo (project, 0, MidiMappingTarget::MasterVolume);
        pan.mappingInfo = midiMappingInfo (project, 0, MidiMappingTarget::MasterPan);
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        const auto description = details.description.toString();
        return description.startsWith ("plugin:")
            && owner.canAcceptPluginDrop
            && owner.canAcceptPluginDrop (description.substring (7), 0);
    }

    void itemDragEnter (const SourceDetails&) override
    {
        pluginDragOver = true;
        repaint();
    }

    void itemDragMove (const SourceDetails&) override {}

    void itemDragExit (const SourceDetails&) override
    {
        pluginDragOver = false;
        repaint();
    }

    void itemDropped (const SourceDetails& details) override
    {
        pluginDragOver = false;
        repaint();

        const auto description = details.description.toString();
        if (description.startsWith ("plugin:") && owner.onPluginDropped)
            owner.onPluginDropped (description.substring (7), 0, 0.0);
    }

    void setPeak (float p)
    {
        clearClipOnPlaybackStart();
        leftPeak = rightPeak = p;
        meter.setLevels (p, p, leftRms, rightRms);
        peakReadout.updatePeakLevel (p);
    }

    void setStereoPeaks (float left, float right)
    {
        setStereoLevels (left, right, leftRms, rightRms);
    }
    void setStereoRms (float left, float right)
    {
        setStereoLevels (leftPeak, rightPeak, left, right);
    }
    void setStereoLevels (float left, float right, float leftRmsIn, float rightRmsIn)
    {
        clearClipOnPlaybackStart();
        leftPeak = left;
        rightPeak = right;
        leftRms = leftRmsIn;
        rightRms = rightRmsIn;
        meter.setLevels (leftPeak, rightPeak, leftRms, rightRms);
        peakReadout.updatePeakLevel (std::max (left, right));
    }

    void refreshText()
    {
        updateFoldButton();
        refreshMidiMappingInfo();
        const auto masterColour = project.masterTrack != nullptr && project.masterTrack->colour != 0
            ? ArrangementView::colourFor (*project.masterTrack) : theme::accent();
        volume.setColour (juce::Slider::trackColourId, masterColour);
        pan.setColour (juce::Slider::trackColourId, masterColour);
        if (project.masterTrack != nullptr)
        {
            const float db = roll::gainToDecibels (static_cast<float> (project.masterTrack->volume));
            volume.setValue (db, juce::dontSendNotification);
            updateMasterVolumeDbText (db);
            pan.setValue (project.masterTrack->pan, juce::dontSendNotification);
            updatePanText (project.masterTrack->pan);
        }
        repaint();
    }

    void refreshLiveMixerValues (ArrangementView::LiveMixerValues values)
    {
        if (! volume.isMouseButtonDown())
        {
            const double previousVolume = volume.getValue();
            const float db = roll::gainToDecibels (values.gain);
            volume.setValue (db, juce::dontSendNotification);
            updateMasterVolumeDbText (db);
            if (std::abs (previousVolume - db) > 0.0001)
                repaint();
        }
        if (! pan.isMouseButtonDown())
        {
            const double previousPan = pan.getValue();
            pan.setValue (values.pan, juce::dontSendNotification);
            updatePanText (values.pan);
            if (std::abs (previousPan - values.pan) > 0.0001)
                repaint();
        }
    }

    void updatePanText (double value)
    {
        const auto amount = juce::roundToInt (std::abs (value) * 100.0);
        const auto text = value < -0.005 ? juce::String ("L ") + juce::String (amount)
                         : value > 0.005 ? juce::String ("R ") + juce::String (amount)
                                         : juce::String ("C");
        panValue.setText (text, juce::dontSendNotification);
    }

    void updateMasterVolumeDbText (float db)
    {
        const juce::String text = db <= -59.5f
            ? juce::String ("-inf dB")
            : std::abs (db) < 0.05f
                ? juce::String ("0.0 dB")
                : (db >= 0.05f ? juce::String ("+") : juce::String())
                    + juce::String (db, 1) + " dB";
        if (masterVolumeDbLabel.getText() != text)
            masterVolumeDbLabel.setText (text, juce::dontSendNotification);
    }

    void paint (juce::Graphics& g) override
    {
        const bool sel = project.isTrackSelected (0);
        const bool collapsed = project.masterTrack != nullptr && project.masterTrack->collapsed;
        const auto masterColour = project.masterTrack != nullptr && project.masterTrack->colour != 0
            ? ArrangementView::colourFor (*project.masterTrack) : theme::accent();
        drawChannelHeaderFrame (g, getLocalBounds(), masterColour, sel, true,
                                false, false, collapsed);

        if (masterVolumeDbLabel.isVisible())
            drawRecessedDbPill (g, masterVolumeDbLabel.getBounds());
        if (panValue.isVisible())
            drawRecessedDbPill (g, panValue.getBounds());
        if (! collapsed && meter.isVisible())
            drawMeterBayWell (g, meter.getBounds());
        drawMasterBusIcon (g, typeIconBounds.toFloat(), masterColour);

        if (! collapsed)
        {
            g.setColour (theme::textDim());
            g.setFont (Fonts::label (10.5f));
            const juce::String summary = owner.deviceSummary ? owner.deviceSummary (0) : juce::String();
            g.drawText (summary.isEmpty() ? theme::ui ("Master Bus") : summary,
                        10, 28, std::max (0, meter.getX() - 18), 18,
                        juce::Justification::centredLeft, true);
            g.setColour (theme::textDim());
            g.setFont (Fonts::label (9.0f));
            g.drawText ("VOL", volumeLabelBounds, juce::Justification::centredLeft, true);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const bool compact = project.masterTrack != nullptr && project.masterTrack->collapsed;
        if (meter.isVisible() && ! compact)
        {
            g.setColour (theme::textDim());
            g.setFont (Fonts::label (9.0f));
            g.drawText ("OUT", meter.getX() - 3, meter.getBottom() + 3,
                        meter.getWidth() + 6, 12, juce::Justification::centred, false);
        }

        if (! pluginDragOver)
            return;

        g.setColour (theme::accent().withAlpha (0.18f));
        g.fillRect (getLocalBounds());
        g.setColour (theme::accent());
        g.drawRect (getLocalBounds(), 2);
        g.setFont (theme::fontOptions (12.5f, juce::Font::bold));
        g.drawText (theme::ui ("Drop an effect here to add it to Master."),
                    getLocalBounds().reduced (8), juce::Justification::centred, true);
    }

    void resized() override
    {
        const bool collapsed = project.masterTrack != nullptr && project.masterTrack->collapsed;
        constexpr int meterWidth = 22;
        const int meterTop = collapsed ? 2 : 6;
        const int meterHeight = std::max (8, getHeight() - (collapsed ? 4 : 24));
        meter.setVisible (true);
        meter.setBounds (getWidth() - 8 - meterWidth, meterTop, meterWidth, meterHeight);
        const int controlsRight = meter.getX() - 8;

        constexpr int masterNameX = 50;
        constexpr int labelGap = 6;
        constexpr int maximumPeakWidth = 64;
        const int availablePeakWidth = std::max (0, controlsRight - masterNameX - 60 - labelGap);
        const int peakWidth = availablePeakWidth >= 32
            ? std::min (maximumPeakWidth, availablePeakWidth) : 0;
        const int peakX = controlsRight - peakWidth;
        peakReadout.setVisible (peakWidth > 0);

        if (collapsed)
        {
            const int rowY = std::max (0, (getHeight() - 20) / 2);
            foldButton.setBounds (8, rowY, 20, 20);
            typeIconBounds = { 31, std::max (0, (getHeight() - 14) / 2), 14, 14 };
            peakReadout.setBounds (peakX, std::max (0, (getHeight() - 18) / 2), peakWidth, 18);
            name.setBounds (masterNameX, rowY,
                            std::max (40, (peakWidth > 0 ? peakX : controlsRight) - masterNameX - labelGap), 20);
            masterVolumeDbLabel.setBounds ({});
            volumeLabelBounds = {};
            volume.setBounds ({});
            volume.setVisible (false);
            masterVolumeDbLabel.setVisible (false);
            panLabel.setVisible (false);
            pan.setVisible (false);
            panValue.setVisible (false);
            return;
        }

        foldButton.setBounds (8, 3, 20, 20);
        typeIconBounds = { 31, 5, 16, 16 };
        peakReadout.setBounds (peakX, 4, peakWidth, 18);
        name.setBounds (masterNameX, 3,
                        std::max (40, (peakWidth > 0 ? peakX : controlsRight) - masterNameX - labelGap), 20);
        volume.setVisible (true);
        masterVolumeDbLabel.setVisible (true);
        panLabel.setVisible (true);
        pan.setVisible (true);
        panValue.setVisible (true);
        const int controlsWidth = std::max (0, controlsRight - 10);
        constexpr int cellGap = 8;
        const int volCellWidth = std::max (0, (controlsWidth - cellGap) / 2);
        const int panCellWidth = std::max (0, controlsWidth - cellGap - volCellWidth);
        constexpr int rowTop = 50;
        const int knobRowHeight = std::max (28, getHeight() - rowTop - 8);
        const int knobSize = std::clamp (knobRowHeight - 4, 28, 36);

        const int volKnobY = rowTop + (knobRowHeight - knobSize) / 2;
        volume.setBounds (10, volKnobY, knobSize, knobSize);
        const int volTextX = 10 + knobSize + 6;
        const int volTextW = std::max (0, 10 + volCellWidth - volTextX);
        const int volStackTop = rowTop + std::max (0, (knobRowHeight - 28) / 2);
        volumeLabelBounds = { volTextX, volStackTop, volTextW, 11 };
        masterVolumeDbLabel.setBounds (volTextX, volStackTop + 12, volTextW, 16);

        const int panX = 10 + volCellWidth + cellGap;
        const int panKnobY = rowTop + (knobRowHeight - knobSize) / 2;
        pan.setBounds (panX, panKnobY, knobSize, knobSize);
        const int panTextX = panX + knobSize + 6;
        const int panTextW = std::max (0, panX + panCellWidth - panTextX);
        const int panStackTop = rowTop + std::max (0, (knobRowHeight - 28) / 2);
        panLabel.setBounds (panTextX, panStackTop, panTextW, 11);
        panValue.setBounds (panTextX, panStackTop + 12, panTextW, 16);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            project.selectTrack (0);
            owner.grabFocus();
            showTrackMenu();
            return;
        }

        project.selectTrack (0);
        owner.grabFocus();

        if (meter.getBounds().contains (e.getPosition()))
        {
            peakReadout.reset();
            if (owner.onMasterPeakReset)
                owner.onMasterPeakReset();
            repaint();
        }
    }

private:
    void clearClipOnPlaybackStart()
    {
        const bool playing = owner.playbackStateProvider && owner.playbackStateProvider();
        if (playing && ! playbackWasPlaying)
            meter.clearClipIndicators();
        playbackWasPlaying = playing;
    }

    void showTrackMenu()
    {
        juce::PopupMenu menu;
        const auto* selected = project.masterTrack.get();
        juce::Component::SafePointer<MasterHeader> safeThis (this);
        menu.addItem (
            juce::PopupMenu::Item (theme::ui ("Track Color: Automatic"))
                .setID (10)
                .setTicked (selected != nullptr && selected->colour == 0)
                .setEnabled (selected != nullptr)
                .setAction ([safeThis]
                {
                    if (safeThis != nullptr)
                    {
                        safeThis->project.setTrackColour (0, 0);
                        safeThis->repaint();
                    }
                }));
        for (std::size_t i = 0; i < trackColourNames.size(); ++i)
        {
            const auto colour = trackColours[i];
            menu.addItem (
                juce::PopupMenu::Item (theme::ui ("Track Color: ") + theme::ui (trackColourNames[i]))
                    .setID (11 + static_cast<int> (i))
                    .setTicked (selected != nullptr && selected->colour == colour)
                    .setEnabled (selected != nullptr)
                    .setAction ([safeThis, colour]
                    {
                        if (safeThis != nullptr)
                        {
                            safeThis->project.setTrackColour (0, colour);
                            safeThis->repaint();
                        }
                    }));
        }

        menu.showMenuAsync ({}, [] (int) {});
    }

    void updateFoldButton()
    {
        const bool collapsed = project.masterTrack != nullptr && project.masterTrack->collapsed;
        foldButton.setCollapsed (collapsed);
        foldButton.setTooltip (theme::ui (collapsed ?         "Expand Master" : "Collapse Master"));
    }

    ProjectModel& project;
    ArrangementView& owner;
    StereoLevelMeter meter { StereoLevelMeter::Density::Detailed };
    PeakReadoutPill peakReadout;
    juce::Label name, masterVolumeDbLabel, panLabel, panValue;
    IconActionButton foldButton { icons::IconId::ChevronDown, "Collapse Master" };
    MixerKnobSlider volume;
    MixerKnobSlider pan;
    juce::Rectangle<int> volumeLabelBounds;
    juce::Rectangle<int> typeIconBounds;
    float leftPeak = 0.0f, rightPeak = 0.0f, leftRms = 0.0f, rightRms = 0.0f;
    bool pluginDragOver = false, playbackWasPlaying = false;
};

class ArrangementView::Overview final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Overview (ProjectModel& p, ArrangementView& o) : project (p), owner (o)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Drag horizontally to scroll and vertically to zoom; double-click the ruler to fit the arrangement.");
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds();
        g.fillAll (theme::panel().darker (0.25f));

        const double totalBeats = std::max (1.0, project.totalBeats);
        const float beatsToPixels = static_cast<float> (bounds.getWidth() / totalBeats);
        const int rowCount = std::max (1, static_cast<int> (project.tracks.size()));
        const float rowHeight = static_cast<float> (std::max (1, bounds.getHeight() - 4)) / rowCount;

        for (size_t i = 0; i < project.tracks.size(); ++i)
        {
            const auto& track = *project.tracks[i];
            const float y = 2.0f + static_cast<float> (i) * rowHeight;
            const float clipHeight = std::max (2.0f, std::min (rowHeight - 1.0f, 5.0f));
            const float clipY = y + std::max (0.0f, (rowHeight - clipHeight) * 0.5f);
            const auto trackColour = ArrangementView::colourFor (track);

            const auto drawClip = [&] (double start, double length, juce::Colour clipColour)
            {
                if (length <= 0.0 || start + length < 0.0 || start > totalBeats)
                    return;
                const float x = static_cast<float> (std::max (0.0, start) * beatsToPixels);
                const float width = std::max (1.0f, static_cast<float> (
                    (std::min (totalBeats, start + length) - std::max (0.0, start)) * beatsToPixels));
                g.setColour (clipColour);
                g.fillRoundedRectangle (x, clipY, width, clipHeight, 1.5f);
            };

            if (track.frozen)
            {
                if (track.frozenAudioClip != nullptr)
                    drawClip (track.frozenAudioClip->start, track.frozenAudioClip->lengthBeats,
                              track.frozenAudioClip->colour != 0
                                  ? juce::Colour (static_cast<juce::uint32> (
                                        track.frozenAudioClip->colour)) : trackColour);
            }
            else if (track.type == roll::TrackType::Audio)
            {
                for (const auto& clip : track.audioClips)
                    drawClip (clip->start, clip->lengthBeats,
                              clip->colour != 0
                                  ? juce::Colour (static_cast<juce::uint32> (clip->colour))
                                  : trackColour);
            }
            else
            {
                for (const auto& clip : track.clips)
                    drawClip (clip->start, clip->clip.length(),
                              clip->colour != 0
                                  ? juce::Colour (static_cast<juce::uint32> (clip->colour))
                                  : trackColour);
            }
        }

        const auto loopX = static_cast<float> (project.loopStart * beatsToPixels);
        const auto loopWidth = static_cast<float> ((project.loopEnd - project.loopStart) * beatsToPixels);
        g.setColour (theme::accent().withAlpha (0.12f));
        g.fillRect (loopX, 0.0f, loopWidth, static_cast<float> (bounds.getHeight()));

        const auto view = visibleRange();
        g.setColour (theme::accent().withAlpha (0.2f));
        g.fillRect (view);
        g.setColour (theme::accent());
        g.drawRect (view, 1.5f);

        const float playheadX = static_cast<float> (owner.playhead * beatsToPixels);
        g.setColour (theme::ThemeColors::text_primary.withAlpha (0.85f));
        g.drawVerticalLine (static_cast<int> (playheadX), 1.0f,
                            static_cast<float> (bounds.getBottom() - 1));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto currentView = visibleRange();
        const double totalBeats = std::max (1.0, project.totalBeats);
        const double clickedBeat = static_cast<double> (e.position.x / std::max (1, getWidth())) * totalBeats;
        const bool clickedInsideView = currentView.contains (e.position);
        if (! clickedInsideView)
        {
            const double visibleBeats = owner.viewport.getMaximumVisibleWidth() / owner.pixelsPerBeat;
            owner.viewport.setViewPosition (
                std::max (0, static_cast<int> (std::lround ((clickedBeat - visibleBeats * 0.5) * owner.pixelsPerBeat))),
                owner.viewport.getViewPositionY());
            owner.syncPositions();
        }

        lastZoomY = e.position.y;
        lastPanX = e.position.x;
        zoomAnchorBeat = clickedBeat;
        zoomAnchorScreenX = clickedInsideView
            ? static_cast<int> (std::lround (clickedBeat * owner.pixelsPerBeat
                                             - owner.viewport.getViewPositionX()))
            : owner.viewport.getMaximumVisibleWidth() / 2;
        gesture = Gesture::Pending;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (gesture == Gesture::Pending)
        {
            if (e.getDistanceFromDragStart() < 4.0f)
                return;
            gesture = Gesture::PanZoom;
        }

        const float deltaY = e.position.y - lastZoomY;
        if (deltaY != 0.0f)
        {
            lastZoomY = e.position.y;
            owner.zoomAt (std::exp (static_cast<double> (deltaY) * 0.012),
                          zoomAnchorBeat, zoomAnchorScreenX);
        }

        const float deltaX = e.position.x - lastPanX;
        lastPanX = e.position.x;
        if (deltaX != 0.0f)
        {
            const double totalBeats = std::max (1.0, project.totalBeats);
            const double pixelsPerOverviewPixel = totalBeats * owner.pixelsPerBeat
                                                / std::max (1, getWidth());
            const int oldViewX = owner.viewport.getViewPositionX();
            const int newViewX = std::max (0, oldViewX + static_cast<int> (std::lround (
                deltaX * pixelsPerOverviewPixel)));
            if (newViewX != oldViewX)
            {
                owner.viewport.setViewPosition (newViewX, owner.viewport.getViewPositionY());
                zoomAnchorBeat += static_cast<double> (owner.viewport.getViewPositionX() - oldViewX)
                                / owner.pixelsPerBeat;
                owner.syncPositions();
            }
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        gesture = Gesture::Pending;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! visibleRange().contains (e.position))
            return;

        const double totalBeats = std::max (1.0, project.totalBeats);
        const int viewWidth = std::max (1, owner.viewport.getMaximumVisibleWidth());
        const double fitPixelsPerBeat = std::min (600.0, static_cast<double> (viewWidth) / totalBeats);
        owner.zoomAt (fitPixelsPerBeat / owner.pixelsPerBeat, totalBeats * 0.5, viewWidth / 2);
    }

private:
    enum class Gesture { Pending, PanZoom };

    juce::Rectangle<float> visibleRange() const
    {
        const double totalBeats = std::max (1.0, project.totalBeats);
        const float scale = static_cast<float> (getWidth() / totalBeats);
        const double ppb = std::max (1.0e-6, owner.pixelsPerBeat);
        const float x = static_cast<float> (owner.viewport.getViewPositionX() / ppb) * scale;
        const float width = std::min (static_cast<float> (getWidth()),
            static_cast<float> (owner.viewport.getMaximumVisibleWidth() / ppb) * scale);
        return { std::clamp (x, 0.0f, static_cast<float> (getWidth()) - width),
                 1.0f, width, static_cast<float> (std::max (1, getHeight() - 2)) };
    }

    ProjectModel& project;
    ArrangementView& owner;
    float lastPanX = 0.0f;
    float lastZoomY = 0.0f;
    int zoomAnchorScreenX = 0;
    double zoomAnchorBeat = 0.0;
    Gesture gesture = Gesture::Pending;
};

// ============================================================ ArrangementView

ArrangementView::ArrangementView (ProjectModel& p) : project (p)
{
    lastSelectedTrackId = automationTargetTrackId = project.selectedTrackId;
    lanes = std::make_unique<Lanes> (project, *this);
    ruler = std::make_unique<Ruler> (project, *this);
    timeRuler = std::make_unique<TimeRuler> (*this);
    overview = std::make_unique<Overview> (project, *this);
    addAndMakeVisible (viewport);
    addAndMakeVisible (headerHolder);
    addAndMakeVisible (rulerHolder);
    addAndMakeVisible (*overview);
    addAndMakeVisible (timeRulerHolder);
    addAndMakeVisible (timeReadout);
    addAndMakeVisible (headerToggleButton);
    addAndMakeVisible (addTrackButton);
    addAndMakeVisible (addAudioTrackButton);
    addAndMakeVisible (addReturnTrackButton);
    addAndMakeVisible (locatorPreviousButton);
    addAndMakeVisible (locatorSetButton);
    addAndMakeVisible (locatorNextButton);
    addAndMakeVisible (locatorDeleteButton);
    addAndMakeVisible (locatorOverflowButton);
    addAndMakeVisible (automationModeButton);
    addAndMakeVisible (automationTargetButton);
    rulerHolder.addAndMakeVisible (*ruler);

    viewport.setViewedComponent (lanes.get(), false);
    viewport.setScrollBarsShown (true, false);

    addTrackButton.setMouseClickGrabsKeyboardFocus (false);
    addAudioTrackButton.setMouseClickGrabsKeyboardFocus (false);
    headerToggleButton.setMouseClickGrabsKeyboardFocus (false);
    addTrackButton.setTooltip ("Add MIDI Track (Ctrl+Shift+T)");
    addAudioTrackButton.setTooltip ("Add Audio Track (Ctrl+T)");
    headerToggleButton.setColour (juce::TextButton::buttonColourId, theme::control());
    headerToggleButton.setColour (juce::TextButton::textColourOffId, theme::text());
    headerToggleButton.setTooltip ("Hide track headers");
    headerToggleButton.setIcon (icons::IconId::ChevronRight);
    locatorPreviousButton.setMouseClickGrabsKeyboardFocus (false);
    locatorSetButton.setMouseClickGrabsKeyboardFocus (false);
    locatorNextButton.setMouseClickGrabsKeyboardFocus (false);
    locatorDeleteButton.setMouseClickGrabsKeyboardFocus (false);
    locatorOverflowButton.setMouseClickGrabsKeyboardFocus (false);
    automationModeButton.setClickingTogglesState (true);
    automationModeButton.setMouseClickGrabsKeyboardFocus (false);
    automationTargetButton.setMouseClickGrabsKeyboardFocus (false);
    automationStatusLabel.setColour (juce::Label::backgroundColourId, theme::panelLight().darker (0.18f));
    automationStatusLabel.setColour (juce::Label::textColourId, theme::text());
    automationStatusLabel.setFont (theme::fontOptions (10.5f));
    automationStatusLabel.setJustificationType (juce::Justification::centredLeft);
    automationStatusLabel.setMinimumHorizontalScale (0.7f);
    automationStatusLabel.setVisible (false);
    addAndMakeVisible (automationStatusLabel);
    locatorPreviousButton.setTooltip ("Go to Previous Locator");
    locatorSetButton.setTooltip ("Add a locator at the playhead (Ctrl+Shift+M)");
    locatorNextButton.setTooltip ("Go to Next Locator");
    locatorDeleteButton.setTooltip ("Remove the selected locator");
    locatorOverflowButton.setTooltip ("Locator and automation actions");
    automationModeButton.setTooltip ("Toggle Automation Mode (A)");
    automationTargetButton.setTooltip ("Select a parameter to view and edit");
    locatorPreviousButton.onClick = [this] { navigateLocator (false); };
    locatorSetButton.onClick = [this] { addLocatorAtPlayhead(); };
    locatorNextButton.onClick = [this] { navigateLocator (true); };
    locatorDeleteButton.onClick = [this] { deleteSelectedLocator(); };
    locatorOverflowButton.onClick = [this] { showLocatorAutomationMenu(); };
    automationModeButton.onClick = [this]
    {
        setAutomationMode (automationModeButton.getToggleState());
    };
    automationTargetButton.onClick = [this] { showAutomationTargetMenu(); };
    timeRulerHolder.addAndMakeVisible (*timeRuler);
    timeReadout.setColour (juce::Label::backgroundColourId, theme::ThemeColors::transparent);
    timeReadout.setColour (juce::Label::textColourId, theme::text());
    timeReadout.setFont (Fonts::mono (11.5f));
    timeReadout.setJustificationType (juce::Justification::centred);
    timeReadout.setTooltip ("Current project time (MM:SS.ms)");
    timeReadout.setText (formatPlayheadTime (0.0), juce::dontSendNotification);
    headerToggleButton.onClick = [this] { toggleTrackHeaders(); };
    addTrackButton.onClick = [this] { project.addTrack(); };
    addAudioTrackButton.onClick = [this] { project.addTrack (roll::TrackType::Audio); };
    addReturnTrackButton.onClick = [this] { project.addTrack (roll::TrackType::Return); };
    project.addChangeListener (this);
    setAdaptiveGrid (true);
    refresh();
    updateLocatorControls();
    updateAutomationTargetButton();
    startTimerHz (60);
}

ArrangementView::~ArrangementView()
{
    stopTimer();
    project.removeChangeListener (this);
    viewport.setViewedComponent (nullptr, false);
}

void ArrangementView::grabFocus() { lanes->grabKeyboardFocus(); }

void ArrangementView::zoom (double factor)
{
    const auto viewX = viewport.getViewPosition().x;
    const auto anchorScreenX = viewport.getWidth() / 2;
    zoomAt (factor, static_cast<double> (viewX + anchorScreenX) / pixelsPerBeat, anchorScreenX);
}

void ArrangementView::zoomAt (double factor, double anchorBeat, int anchorScreenX)
{
    if (! restoringZoom && factor > 0.0 && std::isfinite (factor)
        && std::abs (factor - 1.0) > 1.0e-9)
    {
        zoomHistory.push_back ({ pixelsPerBeat, viewport.getViewPositionX(),
                                 viewport.getViewPositionY() });
        if (zoomHistory.size() > 32)
            zoomHistory.erase (zoomHistory.begin());
    }

    const double fitScale = static_cast<double> (std::max (1, viewport.getMaximumVisibleWidth()))
                          / std::max (1.0, project.totalBeats);
    pixelsPerBeat = std::clamp (pixelsPerBeat * factor, std::min (4.0, fitScale), 600.0);
    if (adaptiveGridEnabled)
        updateAdaptiveGrid();
    updateSizes (false);
    const auto viewPosition = viewport.getViewPosition();
    viewport.setViewPosition (std::max (0, static_cast<int> (std::lround (anchorBeat * pixelsPerBeat
                                                                          - anchorScreenX))),
                              viewPosition.y);
    syncPositions();
    lanes->repaint();
    ruler->repaint();
}

void ArrangementView::zoomToTimeSelection (double startBeat, double endBeat)
{
    if (endBeat <= startBeat)
    {
        zoomToProject();
        return;
    }
    if (zoomedToTimeSelection)
    {
        zoomToProject();
        zoomedToTimeSelection = false;
        return;
    }

    const int viewWidth = std::max (1, viewport.getMaximumVisibleWidth());
    const double targetScale = static_cast<double> (viewWidth)
                             / std::max (1.0 / 64.0, endBeat - startBeat);
    zoomAt (targetScale / pixelsPerBeat, (startBeat + endBeat) * 0.5, viewWidth / 2);
    zoomedToTimeSelection = true;
}

void ArrangementView::zoomToProject()
{
    const int viewWidth = std::max (1, viewport.getMaximumVisibleWidth());
    const double targetScale = static_cast<double> (viewWidth)
                             / std::max (1.0, project.totalBeats);
    zoomAt (targetScale / pixelsPerBeat, project.totalBeats * 0.5, viewWidth / 2);
    zoomedToTimeSelection = false;
}

void ArrangementView::undoZoom()
{
    if (zoomHistory.empty())
        return;
    const auto previous = zoomHistory.back();
    zoomHistory.pop_back();
    restoringZoom = true;
    pixelsPerBeat = previous.pixelsPerBeat;
    updateSizes (false);
    viewport.setViewPosition (previous.x, previous.y);
    syncPositions();
    lanes->repaint();
    ruler->repaint();
    restoringZoom = false;
    zoomedToTimeSelection = false;
}

double ArrangementView::snapBeat (double beat) const
{
    const double effectiveGrid = gridBeats();
    if (effectiveGrid <= 0.0)
        return std::max (0.0, beat);
    return std::max (0.0, std::round (beat / effectiveGrid) * effectiveGrid);
}

void ArrangementView::toggleTripletGrid()
{
    tripletGridEnabled = ! tripletGridEnabled;
    if (adaptiveGridEnabled)
        updateAdaptiveGrid();
    if (onGridChanged)
        onGridChanged();
}

int ArrangementView::rowTop (int row) const
{
    const int rowCount = static_cast<int> (project.tracks.size());
    const int endRow = std::clamp (row, 0, rowCount);
    int top = 0;
    for (int i = 0; i < endRow; ++i)
        top += rowHeight (i);
    return top;
}

int ArrangementView::rowHeight (int row) const
{
    if (row >= 0 && row < static_cast<int> (project.tracks.size()))
    {
        const auto* track = project.tracks[static_cast<std::size_t> (row)].get();
        if (track->parentGroupId != 0)
        {
            const auto* parent = project.track (track->parentGroupId);
            if (parent != nullptr && parent->type == roll::TrackType::Group && parent->collapsed)
                return 0;
        }
        if (track->collapsed)
            return collapsedTrackHeight;
    }
    return trackHeight;
}

int ArrangementView::masterRowHeight() const noexcept
{
    return project.masterTrack != nullptr && project.masterTrack->collapsed
        ? collapsedTrackHeight : masterArrangementHeight;
}

int ArrangementView::rowAt (int y) const
{
    if (y < 0)
        return -1;

    const int rowCount = static_cast<int> (project.tracks.size());
    for (int row = 0; row < rowCount; ++row)
    {
        const int top = rowTop (row);
        if (y < top + rowHeight (row))
            return row;
    }
    return -1;
}

int ArrangementView::rowInsertionIndexAt (int y) const
{
    const int trackCount = static_cast<int> (project.tracks.size());
    for (int row = 0; row < trackCount; ++row)
        if (y < rowTop (row) + rowHeight (row) / 2)
            return row;
    return trackCount;
}

void ArrangementView::toggleTrackCollapsed (int trackId)
{
    if (auto* track = project.track (trackId))
    {
        project.beginEdit();
        track->collapsed = ! track->collapsed;
        project.endEdit();
        updateSizes();
        lanes->repaint();
        headerHolder.repaint();
        project.sendChangeMessage();
    }
}

void ArrangementView::selectTrackFromHeader (int trackId, juce::ModifierKeys modifiers)
{
    const bool additive = modifiers.isCtrlDown() || modifiers.isCommandDown();
    if (modifiers.isShiftDown())
    {
        int anchor = project.track (trackSelectionAnchorId) != nullptr
            ? trackSelectionAnchorId : project.selectedTrackId;
        if (project.track (anchor) == nullptr)
            anchor = trackId;
        project.selectTrackRange (anchor, trackId, additive);
        if (project.track (trackSelectionAnchorId) == nullptr)
            trackSelectionAnchorId = anchor;
        return;
    }

    project.selectTrack (trackId, additive);
    trackSelectionAnchorId = trackId;
}

void ArrangementView::setAdaptiveGrid (bool enabled)
{
    adaptiveGridEnabled = enabled;
    if (adaptiveGridEnabled)
    {
        updateAdaptiveGrid();
        return;
    }

    lanes->repaint();
}

void ArrangementView::toggleAutomationMode()
{
    setAutomationMode (! automationMode);
}

void ArrangementView::toggleAutomationModeFromKey()
{
    if (automationModeKeyDown)
        return;
    automationModeKeyDown = true;
    toggleAutomationMode();
}

void ArrangementView::setAutomationMode (bool enabled)
{
    if (! enabled && lanes != nullptr)
        lanes->finishPendingAutomationEdit();

    automationMode = enabled;
    automationModeButton.setToggleState (enabled, juce::dontSendNotification);
    automationModeButton.setColour (juce::TextButton::buttonOnColourId, theme::accent());
    automationModeButton.setColour (juce::TextButton::textColourOnId, theme::text());

    if (onAutomationModeChanged)
        onAutomationModeChanged();

    if (enabled && (automationTarget.type == roll::AutomationParameterType::PluginParameter
                    || automationTarget.type == roll::AutomationParameterType::DeviceOn))
    {
        selectPluginAutomationParameter (
            automationTargetTrackId >= 0 ? automationTargetTrackId : project.selectedTrackId,
            automationTarget);
    }

    updateAutomationStatus();
    if (lanes != nullptr)
        lanes->repaint();
}

void ArrangementView::selectMixerAutomationParameter (
    int trackId, roll::AutomationParameterType type)
{
    if (! automationMode
        || type == roll::AutomationParameterType::PluginParameter
        || type == roll::AutomationParameterType::DeviceOn)
        return;

    const auto* track = trackId == 0 ? project.masterTrack.get() : project.track (trackId);
    if (track == nullptr)
        return;

    roll::AutomationTarget target;
    target.type = type;
    switch (type)
    {
        case roll::AutomationParameterType::Volume: target.currentValue = track->volume; break;
        case roll::AutomationParameterType::Pan: target.currentValue = track->pan; break;
        case roll::AutomationParameterType::Mute: target.currentValue = track->mute ? 1.0 : 0.0; break;
        case roll::AutomationParameterType::SendLevel:
        case roll::AutomationParameterType::PluginParameter:
        case roll::AutomationParameterType::DeviceOn: return;
    }

    const bool targetChanged = automationTargetTrackId != trackId || !(automationTarget == target);
    automationTargetTrackId = trackId;
    automationTarget = target;

    bool envelopeCreated = false;
    const auto existing = std::find_if (track->automation.begin(), track->automation.end(),
        [&target] (const auto& envelope) { return envelope.target == target; });
    if (existing == track->automation.end())
    {
        roll::AutomationEnvelope envelope;
        envelope.target = target;
        envelope.points.push_back ({ std::max (0.0, playhead), target.currentValue });
        envelopeCreated = project.setAutomationEnvelope (trackId, std::move (envelope));
        if (! envelopeCreated)
            juce::Logger::writeToLog (
                "ArrangementView: Could not initialize mixer automation.");
    }

    if (targetChanged || envelopeCreated)
    {
        updateAutomationTargetButton();
        updateAutomationStatus();
        lanes->repaint();
    }
}

void ArrangementView::selectSendAutomationParameter (
    int sourceTrackId, int targetReturnId, double value)
{
    if (! automationMode)
        return;
    auto* source = project.track (sourceTrackId);
    const auto* targetReturn = project.track (targetReturnId);
    if (source == nullptr || targetReturn == nullptr
        || targetReturn->type != roll::TrackType::Return
        || (source->type == roll::TrackType::Return && sourceTrackId == targetReturnId))
        return;

    roll::AutomationTarget target;
    target.type = roll::AutomationParameterType::SendLevel;
    target.sendTargetTrackId = targetReturnId;
    target.currentValue = std::clamp (value, 0.0, 2.0);

    const bool targetChanged = automationTargetTrackId != sourceTrackId
        || !(automationTarget == target);
    automationTargetTrackId = sourceTrackId;
    automationTarget = target;

    bool envelopeCreated = false;
    const auto existing = std::find_if (source->automation.begin(), source->automation.end(),
        [&target] (const auto& envelope) { return envelope.target == target; });
    if (existing == source->automation.end())
    {
        roll::AutomationEnvelope envelope;
        envelope.target = target;
        envelope.points.push_back ({ std::max (0.0, playhead), target.currentValue });
        envelopeCreated = project.setAutomationEnvelope (sourceTrackId, std::move (envelope));
        if (! envelopeCreated)
            juce::Logger::writeToLog (
                "ArrangementView: Could not initialize send automation.");
    }

    if (targetChanged || envelopeCreated)
    {
        updateAutomationTargetButton();
        updateAutomationStatus();
        lanes->repaint();
    }
}

void ArrangementView::selectAudioClipAutomationParameter (
    int trackId, int clipId, roll::AutomationParameterType type, double value)
{
    roll::AutomationTarget target;
    target.type = type;
    target.clipId = clipId;
    target.currentValue = value;
    if (trackId > 0 && project.selectedTrackId != trackId)
        project.selectTrack (trackId);
    automationTargetTrackId = trackId;
    automationTarget = target;
    if (automationMode)
    {
        const auto* track = trackId == 0 ? project.masterTrack.get() : project.track (trackId);
        const auto* clip = track != nullptr ? track->findAudioClip (clipId) : nullptr;
        if (clip != nullptr)
        {
            const auto existing = std::find_if (track->automation.begin(), track->automation.end(),
                [this] (const auto& envelope) { return envelope.target == automationTarget; });
            roll::AutomationEnvelope envelope;
            if (existing != track->automation.end())
                envelope = *existing;
            else
            {
                envelope.target = automationTarget;
                envelope.points = { { clip->start, value }, { clip->end(), value } };
            }

            const double beat = std::clamp (playhead, clip->start, clip->end());
            const auto point = std::lower_bound (envelope.points.begin(), envelope.points.end(), beat,
                [] (const roll::AutomationPoint& candidate, double position)
                {
                    return candidate.beat < position;
                });
            if (point != envelope.points.end() && std::abs (point->beat - beat) < 1.0e-9)
                point->value = value;
            else
                envelope.points.insert (point, { beat, value });
            project.setAutomationEnvelope (trackId, std::move (envelope));
        }
    }
    updateAutomationTargetButton();
    updateAutomationStatus();
    lanes->repaint();
}

void ArrangementView::recordTouchedPluginParameter (
    int trackId, const roll::AutomationTarget& target)
{
    if (target.type != roll::AutomationParameterType::PluginParameter
        && target.type != roll::AutomationParameterType::DeviceOn)
        return;

    std::erase_if (recentlyTouchedPluginParameters,
        [trackId, &target] (const auto& entry)
        {
            return entry.first == trackId && entry.second == target;
        });
    recentlyTouchedPluginParameters.insert (
        recentlyTouchedPluginParameters.begin(), { trackId, target });
    if (recentlyTouchedPluginParameters.size() > 16)
        recentlyTouchedPluginParameters.resize (16);
}

void ArrangementView::selectPluginAutomationParameter (
    int trackId, const roll::AutomationTarget& target)
{
    if (target.type != roll::AutomationParameterType::PluginParameter
        && target.type != roll::AutomationParameterType::DeviceOn)
        return;
    const bool targetChanged = automationTargetTrackId != trackId || ! (automationTarget == target);
    const bool valueChanged = std::abs (automationTarget.currentValue - target.currentValue) > 1.0e-6;
    recordTouchedPluginParameter (trackId, target);
    if (trackId > 0 && project.selectedTrackId != trackId)
        project.selectTrack (trackId);
    automationTargetTrackId = trackId;
    automationTarget = target;
    if (targetChanged)
        updateAutomationTargetButton();
    if (targetChanged || valueChanged)
    {
        updateAutomationStatus();
        lanes->repaint();
    }
}

void ArrangementView::showAutomationTargetMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (theme::ui ("[A] = automation exists"));
    const auto hasAutomation = [this] (int targetTrackId, const roll::AutomationTarget& target)
    {
        const auto* targetTrack = targetTrackId == 0
            ? project.masterTrack.get() : project.track (targetTrackId);
        return targetTrack != nullptr
            && std::any_of (targetTrack->automation.begin(), targetTrack->automation.end(),
                [&target] (const auto& envelope) { return envelope.target == target; });
    };
    const int trackId = automationTargetTrackId >= 0
        ? automationTargetTrackId : project.selectedTrackId;
    const auto* track = trackId == 0 ? project.masterTrack.get() : project.track (trackId);
    struct PluginMenuTarget
    {
        int menuId;
        int trackId;
        roll::AutomationTarget target;
    };
    std::vector<PluginMenuTarget> targets;
    int nextId = 100;

    if (! recentlyTouchedPluginParameters.empty())
    {
        bool addedRecentHeader = false;
        for (const auto& [recentTrackId, recentTarget] : recentlyTouchedPluginParameters)
        {
            const auto available = automationParametersProvider
                ? automationParametersProvider (recentTrackId)
                : std::vector<AutomationParameterChoice>();
            const auto match = std::find_if (available.begin(), available.end(),
                [&recentTarget] (const auto& choice) { return choice.target == recentTarget; });
            if (match == available.end())
                continue;
            if (! addedRecentHeader)
            {
                menu.addSectionHeader (theme::ui ("Recently Touched"));
                addedRecentHeader = true;
            }
            const int id = nextId++;
            menu.addItem (id, match->label
                + (hasAutomation (recentTrackId, match->target) ? "  [A]" : ""),
                true, automationTargetTrackId == recentTrackId
                    && automationTarget == match->target);
            targets.push_back ({ id, recentTrackId, match->target });
        }
        if (addedRecentHeader)
            menu.addSeparator();
    }

    menu.addSectionHeader (theme::ui ("Mixer"));
    std::vector<AutomationParameterChoice> choices;
    const auto addMixerChoice = [&] (int id, roll::AutomationParameterType type,
                                     const juce::String& label, double value)
    {
        AutomationParameterChoice choice;
        choice.target.type = type;
        choice.target.currentValue = value;
        choice.label = label;
        const bool selected = automationTarget == choice.target;
        menu.addItem (id, label + (hasAutomation (trackId, choice.target) ? "  [A]" : ""),
                      true, selected);
        choices.push_back (std::move (choice));
    };
    addMixerChoice (1, roll::AutomationParameterType::Volume,
                    theme::ui ("Volume"), track != nullptr ? track->volume : 1.0);
    addMixerChoice (2, roll::AutomationParameterType::Pan,
                    theme::ui ("Pan"), track != nullptr ? track->pan : 0.0);
    addMixerChoice (3, roll::AutomationParameterType::Mute,
                    theme::ui ("Mute"), track != nullptr && track->mute ? 1.0 : 0.0);

    struct SendMenuTarget
    {
        int menuId;
        roll::AutomationTarget target;
    };
    std::vector<SendMenuTarget> sendTargets;
    int nextSendId = 4;
    if (track != nullptr && trackId > 0)
        for (const auto& candidate : project.tracks)
        {
            if (candidate == nullptr || candidate->type != roll::TrackType::Return
                || (track->type == roll::TrackType::Return && candidate->id == trackId))
                continue;

            roll::AutomationTarget target;
            target.type = roll::AutomationParameterType::SendLevel;
            target.sendTargetTrackId = candidate->id;
            const auto send = std::find_if (track->sends.begin(), track->sends.end(),
                [&candidate] (const roll::TrackSend& item)
                {
                    return item.targetTrackId == candidate->id;
                });
            target.currentValue = send != track->sends.end() ? send->gain : 0.0;
            const int id = nextSendId++;
            const auto label = theme::ui ("Send") + " " + juce::String::fromUTF8 (
                candidate->name.c_str());
            menu.addItem (id, label + (hasAutomation (trackId, target) ? "  [A]" : ""),
                          true, automationTargetTrackId == trackId && automationTarget == target);
            sendTargets.push_back ({ id, target });
        }

    const auto addPluginTargets = [&] (int targetTrackId, const juce::String& section)
    {
        if (! automationParametersProvider)
            return;

        auto parameters = automationParametersProvider (targetTrackId);
        if (parameters.empty())
            return;

        menu.addSeparator();
        menu.addSectionHeader (section);
        for (auto& choice : parameters)
        {
            const auto existing = std::find_if (targets.begin(), targets.end(),
                [&choice, targetTrackId] (const auto& current)
                {
                    return current.trackId == targetTrackId && current.target == choice.target;
                });
            if (existing != targets.end())
                continue;

            const int id = nextId++;
            menu.addItem (id, choice.label
                + (hasAutomation (targetTrackId, choice.target) ? "  [A]" : ""),
                true, automationTargetTrackId == targetTrackId
                    && automationTarget == choice.target);
            targets.push_back ({ id, targetTrackId, choice.target });
        }
    };
    if (trackId != 0)
        addPluginTargets (trackId, theme::ui ("Track Plugins and Effects"));
    if (project.selectedTrackId > 0 && project.selectedTrackId != trackId)
        addPluginTargets (project.selectedTrackId, theme::ui ("Selected Track Plugins and Effects"));
    addPluginTargets (0, theme::ui ("Master Effects"));

    const bool hasCurrentEnv = track != nullptr
        && std::any_of (track->automation.begin(), track->automation.end(),
                        [this] (const auto& env) { return env.target == automationTarget; });
    const bool hasTrackAuto = track != nullptr && ! track->automation.empty();
    const bool hasProjectAuto = (project.masterTrack != nullptr && ! project.masterTrack->automation.empty())
        || std::any_of (project.tracks.begin(), project.tracks.end(),
                        [] (const auto& t) { return t != nullptr && ! t->automation.empty(); });
    menu.addSeparator();
    menu.addItem (901, theme::ui ("Clear Current Parameter Automation"), hasCurrentEnv);
    menu.addItem (902, theme::ui ("Clear All Automation on Track"), hasTrackAuto);
    menu.addItem (903, theme::ui ("Clear All Automation in Project"), hasProjectAuto);

    juce::Component::SafePointer<ArrangementView> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&automationTargetButton),
        [safeThis, trackId, choices = std::move (choices),
         sendTargets = std::move (sendTargets),
         targets = std::move (targets)] (int result)
        {
            if (safeThis == nullptr)
                return;
            if (result == 901)
            {
                safeThis->project.removeAutomationEnvelope (trackId, safeThis->automationTarget);
                return;
            }
            if (result == 902)
            {
                safeThis->project.clearAllAutomationForTrack (trackId);
                return;
            }
            if (result == 903)
            {
                safeThis->project.clearAllAutomationInProject();
                return;
            }
            auto selected = std::find_if (choices.begin(), choices.end(),
                [result] (const auto& choice)
                {
                    if (result == 1) return choice.target.type == roll::AutomationParameterType::Volume;
                    if (result == 2) return choice.target.type == roll::AutomationParameterType::Pan;
                    if (result == 3) return choice.target.type == roll::AutomationParameterType::Mute;
                    return false;
                });
            if (selected != choices.end())
            {
                safeThis->automationTargetTrackId = trackId;
                safeThis->automationTarget = selected->target;
            }
            else
            {
                const auto sendTarget = std::find_if (sendTargets.begin(), sendTargets.end(),
                    [result] (const auto& target) { return target.menuId == result; });
                if (sendTarget != sendTargets.end())
                {
                    if (safeThis->project.track (trackId) == nullptr)
                        return;
                    safeThis->automationTargetTrackId = trackId;
                    safeThis->automationTarget = sendTarget->target;
                    safeThis->updateAutomationTargetButton();
                    safeThis->updateAutomationStatus();
                    safeThis->lanes->repaint();
                    return;
                }
                const auto pluginTarget = std::find_if (targets.begin(), targets.end(),
                    [result] (const auto& target) { return target.menuId == result; });
                if (pluginTarget == targets.end())
                    return;
                safeThis->selectPluginAutomationParameter (
                    pluginTarget->trackId, pluginTarget->target);
                return;
            }
            safeThis->updateAutomationTargetButton();
            safeThis->updateAutomationStatus();
            safeThis->lanes->repaint();
        });
}

void ArrangementView::updateAutomationTargetButton()
{
    juce::String label;
    switch (automationTarget.type)
    {
        case roll::AutomationParameterType::Volume: label = theme::ui ("Volume"); break;
        case roll::AutomationParameterType::Pan: label = theme::ui ("Pan"); break;
        case roll::AutomationParameterType::Mute: label = theme::ui ("Mute"); break;
        case roll::AutomationParameterType::SendLevel:
            if (const auto* destination = project.track (automationTarget.sendTargetTrackId))
                label = theme::ui ("Send") + " "
                    + juce::String::fromUTF8 (destination->name.c_str());
            else
                label = theme::ui ("Send");
            break;
        case roll::AutomationParameterType::PluginParameter:
            label = juce::String::fromUTF8 (automationTarget.parameterName.c_str());
            if (label.isEmpty())
                label = theme::ui ("Parameter");
            break;
        case roll::AutomationParameterType::DeviceOn:
            label = juce::String::fromUTF8 (automationTarget.parameterName.c_str());
            if (label.isEmpty())
                label = theme::ui ("Device On");
            break;
    }
    automationTargetButton.setButtonText (label);
    automationTargetButton.setTooltip (
        "Active parameter. Adjusting a plugin control selects it automatically; "
        "click here to choose manually.");
}

void ArrangementView::updateAutomationStatus()
{
    automationStatusLabel.setVisible (automationMode && automationStatusLabel.getWidth() > 80);
    if (! automationMode)
        return;

    const int trackId = automationTargetTrackId >= 0
        ? automationTargetTrackId : project.selectedTrackId;
    const auto* track = trackId == 0 ? project.masterTrack.get() : project.track (trackId);
    const auto choices = track != nullptr && automationParametersProvider
        ? automationParametersProvider (trackId)
        : std::vector<AutomationParameterChoice>();
    juce::String status = "A";

    juce::String targetName;
    double value = automationTarget.currentValue;
    if (automationTarget.type == roll::AutomationParameterType::PluginParameter
        || automationTarget.type == roll::AutomationParameterType::DeviceOn)
    {
        targetName = juce::String::fromUTF8 (automationTarget.parameterName.c_str());
        if (targetName.isEmpty() && automationTarget.type == roll::AutomationParameterType::DeviceOn)
            targetName = "Device On";
        const auto choice = std::find_if (choices.begin(), choices.end(),
            [this] (const auto& item) { return item.target == automationTarget; });
        if (choice != choices.end())
            value = choice->target.currentValue;
    }
    else if (track != nullptr)
    {
        switch (automationTarget.type)
        {
            case roll::AutomationParameterType::Volume:
                targetName = "Volume";
                value = track->volume;
                break;
            case roll::AutomationParameterType::Pan:
                targetName = "Pan";
                value = track->pan;
                break;
            case roll::AutomationParameterType::Mute:
                targetName = "Mute";
                value = track->mute ? 1.0 : 0.0;
                break;
            case roll::AutomationParameterType::SendLevel:
            {
                const auto send = std::find_if (track->sends.begin(), track->sends.end(),
                    [this] (const roll::TrackSend& item)
                    {
                        return item.targetTrackId == automationTarget.sendTargetTrackId;
                    });
                targetName = "Send";
                if (const auto* destination = project.track (automationTarget.sendTargetTrackId))
                    targetName += " " + juce::String::fromUTF8 (destination->name.c_str());
                value = send != track->sends.end() ? send->gain : 0.0;
                break;
            }
            case roll::AutomationParameterType::PluginParameter:
            case roll::AutomationParameterType::DeviceOn:
                break;
        }
    }

    const roll::AutomationEnvelope* activeEnvelope = nullptr;
    if (track != nullptr)
        if (const auto envelope = std::find_if (track->automation.begin(), track->automation.end(),
                [this] (const auto& item) { return item.target == automationTarget; });
            envelope != track->automation.end())
            activeEnvelope = &*envelope;
    if (activeEnvelope != nullptr
        && automationTarget.type != roll::AutomationParameterType::PluginParameter
        && playbackStateProvider && playbackStateProvider())
    {
        value = roll::automationValueAt (*activeEnvelope, playhead, value);
    }

    juce::String valueText;
    switch (automationTarget.type)
    {
        case roll::AutomationParameterType::Volume:
            valueText = juce::String (
                roll::gainToDecibels (static_cast<float> (std::max (0.0, value)), -100.0f), 1)
                + " dB";
            break;
        case roll::AutomationParameterType::Pan:
            valueText = value < -0.01 ? juce::String ("L ") + juce::String (-value * 100.0, 0) + "%"
                : value > 0.01 ? juce::String ("R ") + juce::String (value * 100.0, 0) + "%"
                               : "Center";
            break;
        case roll::AutomationParameterType::Mute:
        case roll::AutomationParameterType::DeviceOn:
            valueText = value >= 0.5 ? "On" : "Off";
            break;
        case roll::AutomationParameterType::SendLevel:
            valueText = value <= 0.001 ? "-inf dB"
                : juce::String (roll::gainToDecibels (static_cast<float> (value)), 1) + " dB";
            break;
        case roll::AutomationParameterType::PluginParameter:
            if (automationParameterValueTextProvider)
                valueText = automationParameterValueTextProvider (trackId, automationTarget, value);
            if (valueText.isEmpty())
                valueText = juce::String (value * 100.0, 1) + "%";
            break;
    }
    if (targetName.isEmpty())
        targetName = "Parameter";
    status += " | " + targetName + (activeEnvelope != nullptr ? " [Automated]: " : " [Available]: ")
            + valueText;
    automationStatusLabel.setText (status, juce::dontSendNotification);
    automationStatusLabel.setTooltip (
        status + " — Click: point | Drag/Click same beat: 90° step | Shift+Drag: freehand draw | Alt: unsnap");
}

void ArrangementView::updateAdaptiveGrid()
{
    const double previousGrid = gridBeat;
    gridBeat = roll::adaptiveGridBeat (pixelsPerBeat, 12.0, tripletGridEnabled);
    lastGridBeat = gridBeat;
    if (std::abs (previousGrid - gridBeat) > 1.0e-9)
    {
        lanes->repaint();
        if (onGridChanged)
            onGridChanged();
    }
}

void ArrangementView::setGridBeat (double beats)
{
    adaptiveGridEnabled = false;
    tripletGridEnabled = false;
    gridBeat = std::max (0.0, beats);
    if (gridBeat > 0.0)
        lastGridBeat = gridBeat;
    lanes->repaint();
    if (onGridChanged) onGridChanged();
}

void ArrangementView::clearInsertMarker()
{
    if (! hasInsertMarker)
        return;
    hasInsertMarker = false;
    insertMarkerBeat = 0.0;
    lanes->repaint();
}

void ArrangementView::setPlayhead (double beats)
{
    const int oldX = static_cast<int> (playhead * pixelsPerBeat);
    lanes->setPlayhead (beats);
    const int newX = static_cast<int> (beats * pixelsPerBeat);
    if (oldX != newX)
    {
        if (std::abs (newX - oldX) <= 5)
        {
            ruler->repaint (std::min (oldX, newX) - 6,
                            0, std::abs (newX - oldX) + 14, rulerHeight);
            timeRuler->repaint (std::min (oldX, newX) - 2,
                                0, std::abs (newX - oldX) + 5, timeRulerHeight);
        }
        else
        {
            ruler->repaint (oldX - 6, 0, 14, rulerHeight);
            ruler->repaint (newX - 6, 0, 14, rulerHeight);
            timeRuler->repaint (oldX - 2, 0, 5, timeRulerHeight);
            timeRuler->repaint (newX - 2, 0, 5, timeRulerHeight);
        }
    }
    timeReadout.setText (formatPlayheadTime (playhead * 60.0 / bpm),
                         juce::dontSendNotification);
    overview->repaint();
    updateAutomationStatus();
}

void ArrangementView::scrollToBeat (double beats)
{
    const int beatX = static_cast<int> (std::lround (std::max (0.0, beats) * pixelsPerBeat));
    const int viewX = viewport.getViewPositionX();
    const int visibleWidth = viewport.getMaximumVisibleWidth();
    constexpr int margin = 24;
    int targetX = viewX;

    if (beatX < viewX)
        targetX = std::max (0, beatX - margin);
    else if (beatX >= viewX + visibleWidth)
        targetX = beatX - visibleWidth + margin;

    if (targetX != viewX)
        viewport.setViewPosition (targetX, viewport.getViewPositionY());
}

void ArrangementView::setBpm (double beatsPerMinute)
{
    if (! std::isfinite (beatsPerMinute) || beatsPerMinute <= 0.0)
        return;

    bpm = beatsPerMinute;
    timeReadout.setText (formatPlayheadTime (playhead * 60.0 / bpm),
                         juce::dontSendNotification);
    timeRuler->repaint();
}

void ArrangementView::setLoopEnabled (bool on)
{
    loopEnabled = on;
    lanes->repaint();
    ruler->repaint();
}

bool ArrangementView::getTimeSelectionStart (double& startBeat) const
{
    return lanes->getTimeSelectionStart (startBeat);
}

bool ArrangementView::getTimeSelectionRange (double& startBeat, double& endBeat) const
{
    return lanes->getTimeSelectionRange (startBeat, endBeat);
}

bool ArrangementView::hasSelectionToDuplicate() const
{
    return lanes != nullptr && lanes->hasSelectionToDuplicate();
}

void ArrangementView::duplicateSelection()
{
    if (lanes != nullptr)
        lanes->duplicateSelection();
}

void ArrangementView::refresh()
{
    for (auto& h : headers) headerHolder.removeChildComponent (h.get());
    headers.clear();
    for (const auto& t : project.tracks)
    {
        headers.push_back (std::make_unique<Header> (project, *this, t->id));
        headerHolder.addAndMakeVisible (*headers.back());
    }
    if (masterHeader == nullptr)
    {
        masterHeader = std::make_unique<MasterHeader> (project, *this);
        headerHolder.addAndMakeVisible (*masterHeader);
    }
    else
    {
        masterHeader->refreshMidiMappingInfo();
    }
    updateSizes();
    resized();
    repaint();
}

void ArrangementView::setTopControlsHeight (int height)
{
    const int nextHeight = std::max (0, height);
    if (topControlsHeight == nextHeight)
        return;
    topControlsHeight = nextHeight;
    resized();
}

void ArrangementView::refreshWaveformAppearance()
{
    if (lanes != nullptr)
        lanes->repaint();
}

void ArrangementView::setAudioDataProvider (
    std::function<std::shared_ptr<const AudioFileData> (const std::string&)> provider)
{
    audioDataProvider = std::move (provider);
    refreshWaveformAppearance();
}

void ArrangementView::refreshMidiMappingInfo()
{
    for (auto& header : headers)
        header->refreshMidiMappingInfo();
    if (masterHeader != nullptr)
        masterHeader->refreshMidiMappingInfo();
}

void ArrangementView::updateSizes (bool sync)
{
    lanes->updateSize();
    ruler->setSize (std::max (1, lanes->getWidth()), rulerHeight);
    timeRuler->setSize (std::max (1, lanes->getWidth()), timeRulerHeight);
    timeRuler->repaint();
    if (sync)
        syncPositions();
}

void ArrangementView::syncPositions()
{
    const auto vp = viewport.getViewPosition();
    ruler->setTopLeftPosition (-vp.x, 0);
    timeRuler->setTopLeftPosition (-vp.x, 0);
    overview->repaint();
    headerHolder.setSize (trackPaneWidth(), viewport.getMaximumVisibleHeight());
    for (size_t i = 0; i < headers.size(); ++i)
    {
        const int height = rowHeight (static_cast<int> (i));
        headers[i]->setVisible (trackHeadersVisible && height > 0);
        headers[i]->setBounds (0, rowTop (static_cast<int> (i)) - vp.y,
                               trackPaneWidth(), height);
    }
    if (masterHeader != nullptr)
    {
        masterHeader->setVisible (trackHeadersVisible);
        masterHeader->setBounds (
            0, rowTop (static_cast<int> (project.tracks.size())) - vp.y,
            trackPaneWidth(), masterRowHeight());
    }
}

void ArrangementView::updateLocatorControls()
{
    const bool anyLocators = ! project.locators.empty();
    locatorPreviousButton.setEnabled (anyLocators);
    locatorNextButton.setEnabled (anyLocators);
    locatorDeleteButton.setEnabled (anyLocators);
}

void ArrangementView::addLocatorAtPlayhead()
{
    project.addLocator (snapBeat (playhead));
}

void ArrangementView::deleteSelectedLocator()
{
    int locatorId = project.locator (project.selectedLocatorId) != nullptr
        ? project.selectedLocatorId : -1;
    if (locatorId < 0 && ! project.locators.empty())
        locatorId = std::max_element (project.locators.begin(), project.locators.end(),
            [] (const auto& a, const auto& b) { return a.id < b.id; })->id;
    if (locatorId >= 0)
        project.removeLocator (locatorId);
}

void ArrangementView::navigateLocator (bool forward)
{
    if (project.locators.empty())
        return;

    auto it = std::find_if (project.locators.begin(), project.locators.end(),
        [this] (const auto& marker) { return marker.id == project.selectedLocatorId; });
    if (it != project.locators.end())
    {
        if (forward)
        {
            if (++it == project.locators.end())
            {
                project.selectLocator (-1);
                if (onSeek) onSeek (project.totalBeats);
                return;
            }
        }
        else
        {
            if (it == project.locators.begin())
            {
                project.selectLocator (-1);
                if (onSeek) onSeek (0.0);
                return;
            }
            --it;
        }
    }
    else if (forward)
    {
        it = std::upper_bound (project.locators.begin(), project.locators.end(), playhead,
            [] (double beat, const auto& marker) { return beat < marker.beat; });
        if (it == project.locators.end())
        {
            if (onSeek) onSeek (project.totalBeats);
            return;
        }
    }
    else
    {
        it = std::lower_bound (project.locators.begin(), project.locators.end(), playhead,
            [] (const auto& marker, double beat) { return marker.beat < beat; });
        if (it == project.locators.begin())
        {
            if (onSeek) onSeek (0.0);
            return;
        }
        --it;
    }

    project.selectLocator (it->id);
    if (onSeek) onSeek (it->beat);
    if (onArrangementSeekRequested) onArrangementSeekRequested (it->beat);
}

void ArrangementView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (lanes != nullptr)
        lanes->rebuildAudioClipIndices();

    if (project.selectedTrackId != lastSelectedTrackId)
    {
        lastSelectedTrackId = project.selectedTrackId;
        automationTargetTrackId = lastSelectedTrackId;
    }

    bool orderChanged = headers.size() != project.tracks.size();
    for (size_t i = 0; ! orderChanged && i < headers.size(); ++i)
        orderChanged = headers[i]->id() != project.tracks[i]->id;

    if (orderChanged) { refresh(); }
    else
    {
        updateSizes();
        for (auto& h : headers) h->refreshText();
        if (masterHeader != nullptr) masterHeader->refreshText();
    }
    updateLocatorControls();
    updateAutomationTargetButton();
    updateAutomationStatus();
    lanes->repaint();
    ruler->repaint();
}

void ArrangementView::timerCallback()
{
    if (! juce::KeyPress::isKeyCurrentlyDown ('A'))
        automationModeKeyDown = false;

    auto vp = viewport.getViewPosition();
    const auto previousViewportPosition = lastViewportPosition;
    if (followPlayback && playbackStateProvider && playbackStateProvider())
    {
        if (followScrollPending && vp == followRequestedPosition)
            followScrollPending = false;
        else if (vp != lastViewportPosition)
            followPlayback = false;

        if (followPlayback)
        {
            const int visibleWidth = viewport.getMaximumVisibleWidth();
            const int playheadX = juce::roundToInt (playhead * pixelsPerBeat);
            const int left = vp.getX();
            const int right = left + visibleWidth;
            if (playheadX < left + 40 || playheadX > right - 80)
            {
                followRequestedPosition = { std::max (0, playheadX - visibleWidth / 2), vp.getY() };
                followScrollPending = true;
                viewport.setViewPosition (followRequestedPosition);
                vp = viewport.getViewPosition();
            }
        }
    }
    lastViewportPosition = vp;
    if (vp != previousViewportPosition)
        syncPositions();

    if (trackStereoPeakProvider)
    {
        for (auto& header : headers)
        {
            const auto [left, right] = trackStereoPeakProvider (header->id());
            if (trackStereoRmsProvider)
            {
                const auto [leftRms, rightRms] = trackStereoRmsProvider (header->id());
                header->setStereoLevels (left, right, leftRms, rightRms);
            }
            else
            {
                header->setStereoPeaks (left, right);
            }
        }
    }
    else if (meterProvider)
    {
        for (auto& header : headers)
            header->setPeak (meterProvider (header->id()));
    }

    if (liveInputProvider)
        for (auto& header : headers)
            header->setInputPeaks (liveInputProvider (header->id()));

    if (recordingIndicatorProvider)
        for (auto& header : headers)
            header->setRecordingIndicatorState (recordingIndicatorProvider (header->id()));

    if (liveMidiRecordingProvider && liveMidiRecordingProvider().active)
        lanes->repaint();

    if (meterProvider)
    {
        if (masterHeader != nullptr) masterHeader->setPeak (meterProvider (0));
    }
    if (masterStereoPeakProvider && masterHeader != nullptr)
    {
        const auto [left, right] = masterStereoPeakProvider();
        if (trackStereoRmsProvider)
        {
            const auto [leftRms, rightRms] = trackStereoRmsProvider (0);
            masterHeader->setStereoLevels (left, right, leftRms, rightRms);
        }
        else
        {
            masterHeader->setStereoPeaks (left, right);
        }
    }
    if (liveMixerProvider)
    {
        for (auto& h : headers)
            h->refreshLiveMixerValues (liveMixerProvider (h->id()));
        if (masterHeader != nullptr)
            masterHeader->refreshLiveMixerValues (liveMixerProvider (0));
    }
    updateAutomationStatus();
}

void ArrangementView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    area.removeFromTop (std::min (topControlsHeight, area.getHeight()));
    if (topControlsHeight > 0)
        area.removeFromTop (std::min (4, area.getHeight()));

    const int paneWidth = trackPaneWidth();
    const int paneX = area.getRight() - paneWidth;
    auto topHeaderBar = juce::Rectangle<int> (
        paneX, area.getY(), paneWidth, overviewHeight + rulerHeight);
    if (! topHeaderBar.isEmpty())
    {
        g.setColour (theme::panel().darker (0.14f));
        g.fillRect (topHeaderBar);
        if (trackHeadersVisible)
        {
            auto capArea = topHeaderBar.withHeight (overviewHeight);
            g.setColour (theme::background().withAlpha (0.28f));
            g.fillRect (capArea);
            g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.65f));
            g.drawHorizontalLine (capArea.getBottom() - 1,
                                  static_cast<float> (capArea.getX()),
                                  static_cast<float> (capArea.getRight()));
            g.setColour (theme::textDim());
            g.setFont (Fonts::label (9.5f));
            const auto trackCount = static_cast<int> (project.tracks.size());
            g.drawText ("CHANNELS (" + juce::String (trackCount) + ")",
                        capArea.reduced (10, 0), juce::Justification::centredLeft, false);
        }
        g.setColour (theme::ThemeColors::border_subtle);
        g.drawHorizontalLine (topHeaderBar.getBottom() - 1,
                              static_cast<float> (topHeaderBar.getX()),
                              static_cast<float> (topHeaderBar.getRight()));
        g.drawVerticalLine (topHeaderBar.getX(),
                            static_cast<float> (topHeaderBar.getY()),
                            static_cast<float> (area.getBottom()));
    }

    if (timeRulerHeight > 0)
    {
        auto readoutBounds = juce::Rectangle<int> (
            paneX, area.getBottom() - timeRulerHeight, paneWidth, timeRulerHeight);
        g.setColour (theme::panel().darker (0.14f));
        g.fillRect (readoutBounds);
        g.setColour (theme::ThemeColors::border_subtle);
        g.drawHorizontalLine (readoutBounds.getY(),
                              static_cast<float> (readoutBounds.getX()),
                              static_cast<float> (readoutBounds.getRight()));
        g.drawVerticalLine (readoutBounds.getX(),
                            static_cast<float> (readoutBounds.getY()),
                            static_cast<float> (readoutBounds.getBottom()));
        if (trackHeadersVisible)
        {
            const auto pill = readoutBounds.reduced (12, 3).toFloat();
            g.setColour (theme::ThemeColors::bg_surface);
            g.fillRoundedRectangle (pill, 4.0f);
            g.setColour (theme::border().withAlpha (0.55f));
            g.drawRoundedRectangle (pill, 4.0f, 1.0f);
        }
    }
}

void ArrangementView::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (std::min (topControlsHeight, area.getHeight()));
    if (topControlsHeight > 0)
        area.removeFromTop (std::min (4, area.getHeight()));
    const int paneWidth = trackPaneWidth();
    auto overviewArea = area.removeFromTop (overviewHeight);
    overviewArea.removeFromRight (paneWidth);
    overview->setBounds (overviewArea);
    auto top = area.removeFromTop (rulerHeight);
    auto addTrackArea = top.removeFromRight (paneWidth).reduced (4);
    constexpr int buttonHeight = 24;
    headerToggleButton.setBounds (addTrackArea.removeFromLeft (24)
                                      .withSizeKeepingCentre (24, buttonHeight));
    if (trackHeadersVisible)
    {
        addTrackArea.removeFromLeft (3);
        constexpr int buttonGap = 3;
        const int buttonWidth = (addTrackArea.getWidth() - buttonGap * 2) / 3;
        addReturnTrackButton.setBounds (addTrackArea.removeFromLeft (buttonWidth)
                                            .withSizeKeepingCentre (buttonWidth, buttonHeight));
        addTrackArea.removeFromLeft (buttonGap);
        addAudioTrackButton.setBounds (addTrackArea.removeFromLeft (buttonWidth)
                                           .withSizeKeepingCentre (buttonWidth, buttonHeight));
        addTrackArea.removeFromLeft (buttonGap);
        addTrackButton.setBounds (addTrackArea.withSizeKeepingCentre (
            addTrackArea.getWidth(), buttonHeight));
    }
    else
    {
        addTrackButton.setBounds ({});
        addAudioTrackButton.setBounds ({});
        addReturnTrackButton.setBounds ({});
    }
    addTrackButton.setVisible (trackHeadersVisible);
    addAudioTrackButton.setVisible (trackHeadersVisible);
    addReturnTrackButton.setVisible (trackHeadersVisible);
    headerHolder.setVisible (trackHeadersVisible);
    timeReadout.setVisible (trackHeadersVisible);
    rulerHolder.setBounds (top);
    updateAutomationStatus();
    auto timeArea = area.removeFromBottom (timeRulerHeight);
    auto right = area.removeFromRight (paneWidth);
    timeArea.removeFromRight (paneWidth);
    viewport.setBounds (area);
    headerHolder.setBounds (right.withHeight (viewport.getMaximumVisibleHeight()));
    timeReadout.setBounds (right.getX(), timeArea.getY(), paneWidth, timeRulerHeight);
    timeRulerHolder.setBounds (timeArea);
    updateSizes();
}

void ArrangementView::toggleTrackHeaders()
{
    trackHeadersVisible = ! trackHeadersVisible;
    if (masterHeader != nullptr)
        masterHeader->setVisible (trackHeadersVisible);
    headerToggleButton.setIcon (trackHeadersVisible
        ? icons::IconId::ChevronRight : icons::IconId::ChevronLeft);
    headerToggleButton.setTooltip (
        trackHeadersVisible ? "Hide track headers" : "Show track headers");
    resized();
}

void ArrangementView::showLocatorAutomationMenu()
{
    juce::PopupMenu menu;
    const bool hasLocators = ! project.locators.empty();
    const int trackId = automationTargetTrackId >= 0
        ? automationTargetTrackId : project.selectedTrackId;
    const auto* track = trackId == 0 ? project.masterTrack.get() : project.track (trackId);
    const bool hasCurrentEnv = track != nullptr
        && std::any_of (track->automation.begin(), track->automation.end(),
                        [this] (const auto& env) { return env.target == automationTarget; });
    const bool hasTrackAuto = track != nullptr && ! track->automation.empty();
    const bool hasProjectAuto = (project.masterTrack != nullptr && ! project.masterTrack->automation.empty())
        || std::any_of (project.tracks.begin(), project.tracks.end(),
                        [] (const auto& t) { return t != nullptr && ! t->automation.empty(); });

    menu.addItem (1, "Go to Previous Locator", hasLocators);
    menu.addItem (2, "Add Locator at Playhead");
    menu.addItem (3, "Go to Next Locator", hasLocators);
    menu.addItem (4, "Remove Selected Locator", hasLocators);
    menu.addSeparator();
    menu.addItem (5, "Automation Mode", true, automationMode);
    menu.addItem (6, "Select Automation Parameter");
    menu.addSeparator();
    menu.addItem (7, "Clear Current Parameter Automation", hasCurrentEnv);
    menu.addItem (8, "Clear All Automation on Track", hasTrackAuto);
    menu.addItem (9, "Clear All Automation in Project", hasProjectAuto);

    juce::Component::SafePointer<ArrangementView> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&locatorOverflowButton),
        [safeThis, trackId] (int result)
        {
            if (safeThis == nullptr)
                return;
            switch (result)
            {
                case 1: safeThis->navigateLocator (false); break;
                case 2: safeThis->addLocatorAtPlayhead(); break;
                case 3: safeThis->navigateLocator (true); break;
                case 4: safeThis->deleteSelectedLocator(); break;
                case 5: safeThis->setAutomationMode (! safeThis->automationMode); break;
                case 6: safeThis->showAutomationTargetMenu(); break;
                case 7:
                    if (trackId >= 0)
                        safeThis->project.removeAutomationEnvelope (trackId, safeThis->automationTarget);
                    break;
                case 8:
                    if (trackId >= 0)
                        safeThis->project.clearAllAutomationForTrack (trackId);
                    break;
                case 9:
                    safeThis->project.clearAllAutomationInProject();
                    break;
                default: break;
            }
        });
}
