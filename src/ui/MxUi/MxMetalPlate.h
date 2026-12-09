#pragma once

#include "MxSkin.h"

namespace mx
{
struct MxNineSliceInsets
{
    float top;
    float right;
    float bottom;
    float left;
};

void drawNineSliceImage (juce::Graphics&, const juce::Image&,
                         juce::Rectangle<float>, float sourceLogicalWidth,
                         float sourceLogicalHeight, MxNineSliceInsets);
void drawMetalPlate (juce::Graphics&, juce::Rectangle<float>, const MxSkin&);
void drawMetalPlate (juce::Graphics&, juce::Rectangle<float>, const MxSkin&,
                     const juce::Image& texture);
void drawMetalPlate (juce::Graphics&, juce::Rectangle<float>, const MxSkin&,
                     const juce::Image& texture, juce::Point<int> textureAnchor);
void drawMetalPlate (juce::Graphics&, juce::Rectangle<float>, const MxSkin&,
                     const juce::Image& texture, juce::Point<int> textureAnchor,
                     bool inset, bool drawScrews = false);
void drawMetalPlate (juce::Graphics&, juce::Rectangle<float>);
}
