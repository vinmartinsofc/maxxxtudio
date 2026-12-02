#pragma once

#include <juce_graphics/juce_graphics.h>

namespace Fonts
{
void initialise();

juce::FontOptions body (float size);
juce::FontOptions label (float size);
juce::FontOptions heading (float size);
juce::FontOptions strong (float size);
juce::FontOptions mono (float size);
}
