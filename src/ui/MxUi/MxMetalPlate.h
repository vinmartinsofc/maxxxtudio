#pragma once

#include "MxSkin.h"

namespace mx
{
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
