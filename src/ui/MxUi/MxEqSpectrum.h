#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

namespace mx
{
class MxEqSpectrum final : public juce::Component,
                          private juce::ChangeListener
{
public:
    static constexpr float frequencyPlotLeftInset = 32.0f;

    enum class DisplayMode
    {
        pre,
        post,
        preAndPost
    };

    MxEqSpectrum();
    ~MxEqSpectrum() override;

    void setSkin (MxSkin);
    void setDisplayMode (DisplayMode, bool renderAnalyzerImage = true);
    void setDeviceScaleFactor (float);
    void setAnalyzerImage (std::shared_ptr<const juce::Image>);
    void setAnalyzerData (const float* preBins, const float* postBins, int binCount,
                          float sampleRate, float elapsedSeconds);
    bool addAnalyzerData (const float* preBins, const float* postBins, int binCount,
                          float sampleRate, float elapsedSeconds);
    bool publishAnalyzerData();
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
    void renderAnalyzerImage();
    bool updateBand (const float* bins, std::array<float, maximumColumns>& smoothed,
                     std::array<float, maximumColumns>& peak,
                     std::array<float, maximumColumns>& hold,
                     int binCount, float sampleRate, float elapsedSeconds);
    void buildCurve (const std::array<float, maximumColumns>& values,
                     juce::Path& curve, juce::Path& fill, bool dashed = false) const;

    MxSkin skin;
    juce::Image gridCache;
    std::shared_ptr<const juce::Image> analyzerImage;
    juce::Path preCurve, postCurve, preFill, postFill, peakCurve;
    std::array<float, maximumColumns> preDb {}, postDb {};
    std::array<float, maximumColumns> prePeakDb {}, postPeakDb {};
    std::array<float, maximumColumns> prePeakHold {}, postPeakHold {};
    std::array<float, maximumColumns> combinedPeakDb {};
    DisplayMode displayMode = DisplayMode::pre;
    int columnCount = 0;
    float deviceScaleFactor = 1.0f;
    float maximumDb = -90.0f;
    bool analyzerDataNeedsPublish = false;
};
}
