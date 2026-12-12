#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace mx
{
class MxEqSpectrum final : public juce::Component,
                          private juce::ChangeListener
{
public:
    enum class DisplayMode
    {
        pre,
        post,
        preAndPost
    };

    MxEqSpectrum();
    ~MxEqSpectrum() override;

    void setSkin (MxSkin);
    void setDisplayMode (DisplayMode);
    void setAnalyzerData (const float* preBins, const float* postBins, int binCount,
                          float sampleRate, float elapsedSeconds);
    void resetPeakHold();
    void setGraphSize (int width, int height);
    float getMaximumDb() const noexcept { return maximumDb; }
    void drawInto (juce::Graphics&, juce::Rectangle<float>);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int maximumColumns = 512;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildGrid();
    void rebuildPaths();
    void updateBand (const float* bins, std::array<float, maximumColumns>& smoothed,
                     std::array<float, maximumColumns>& peak,
                     std::array<float, maximumColumns>& hold,
                     int binCount, float sampleRate, float elapsedSeconds);
    void buildCurve (const std::array<float, maximumColumns>& values,
                     juce::Path& curve, juce::Path& fill, bool dashed = false) const;

    MxSkin skin;
    juce::Image gridCache;
    juce::Path preCurve, postCurve, preFill, postFill, peakCurve;
    std::array<float, maximumColumns> preDb {}, postDb {};
    std::array<float, maximumColumns> prePeakDb {}, postPeakDb {};
    std::array<float, maximumColumns> prePeakHold {}, postPeakHold {};
    std::array<float, maximumColumns> combinedPeakDb {};
    DisplayMode displayMode = DisplayMode::pre;
    int columnCount = 0;
    float maximumDb = -90.0f;
    bool hasAnalyzerFrame = false;
};
}
