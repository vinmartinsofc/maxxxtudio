#pragma once

#include "NativeEffectProcessors.h"
#include "MxCompCurve.h"
#include "MxGlassDisplay.h"
#include "MxGrMeter.h"
#include "MxGrHistory.h"

class CompStage2aDisplay final : public juce::Component
{
public:
    explicit CompStage2aDisplay (CompMasterProcessor&);

    void setSkin (mx::MxSkin);
    void refresh();
    void resized() override;

private:
    static void drawCaption (juce::Graphics&, juce::Rectangle<float>,
                             const juce::String&, const mx::MxSkin&);

    CompMasterProcessor& compressor;
    mx::MxGlassDisplay transferPanel;
    mx::MxCompCurve compCurve;
    mx::MxGlassDisplay historyPanel;
    mx::MxGrHistory grHistory;
    mx::MxGrMeter grMeter;
    mx::MxSkin skin;
};
