#pragma once

#include "MxKnob.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace mx
{
class MxKnobRow final : public juce::Component
{
public:
    explicit MxKnobRow (int columnCount);

    void setKnob (int column, MxKnob* knob);
    juce::Rectangle<int> getColumnBounds (int column) const noexcept;
    int getColumnCount() const noexcept { return static_cast<int> (knobs.size()); }
    int getColumnGap() const noexcept;
    void resized() override;

private:
    int cellWidth = MxLayoutTokens::knobCellWidth;
    std::vector<juce::Component::SafePointer<MxKnob>> knobs;
};
}
