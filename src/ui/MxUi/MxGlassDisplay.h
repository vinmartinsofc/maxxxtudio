#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <optional>
#include <vector>

namespace mx
{
class MxGlassDisplay final : public juce::Component,
                             private juce::ChangeListener
{
public:
    using ContentPainter = std::function<void (juce::Graphics&, juce::Rectangle<float>)>;
    using MouseCallback = std::function<void (const juce::MouseEvent&)>;
    using MouseWheelCallback = std::function<void (
        const juce::MouseEvent&, const juce::MouseWheelDetails&)>;

    MxGlassDisplay();
    ~MxGlassDisplay() override;

    void setSkin (MxSkin);
    void setContentPainter (ContentPainter);
    const MxSkin& getSkin() const noexcept { return skin; }
    MouseCallback onMouseDown;
    MouseCallback onMouseDrag;
    MouseCallback onMouseUp;
    MouseWheelCallback onMouseWheelMove;
    juce::Rectangle<float> getContentBounds() const noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void drawBackground (juce::Graphics&, juce::Rectangle<float>) const;
    void rebuildBackground (bool force = false);

    MxSkin skin;
    ContentPainter contentPainter;
    juce::Image backgroundCache;
    int cachedWidth = 0;
    int cachedHeight = 0;
    float cachedScaleFactor = 0.0f;
    bool backgroundCacheKeyValid = false;
};

void drawLavaCurve (juce::Graphics&, juce::Rectangle<float>,
                    const std::vector<float>& samples, const MxSkin&,
                    float strokeWidth = 2.0f, float opacity = 1.0f);
void drawLavaSpectrum (juce::Graphics&, juce::Rectangle<float>,
                       const std::vector<float>& samples, const MxSkin&);
void drawLavaCurveDisplay (juce::Graphics&, juce::Rectangle<float>,
                           const std::vector<float>& samples, const MxSkin&,
                           std::optional<juce::Point<float>> marker = std::nullopt,
                           float opacity = 1.0f);
}
