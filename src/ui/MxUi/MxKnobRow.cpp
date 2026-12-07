#include "MxKnobRow.h"

namespace mx
{
MxKnobRow::MxKnobRow (int columnCount)
    : knobs (static_cast<std::size_t> (
        juce::jlimit (1, MxLayoutTokens::maximumMainKnobs, columnCount)))
{
}

void MxKnobRow::setKnob (int column, MxKnob* knob)
{
    if (column < 0 || column >= getColumnCount())
        return;

    auto& slot = knobs[static_cast<std::size_t> (column)];
    if (slot.getComponent() == knob)
        return;

    if (slot != nullptr)
        removeChildComponent (slot.getComponent());
    slot = knob;
    if (knob != nullptr)
        addAndMakeVisible (*knob);
    resized();
}

juce::Rectangle<int> MxKnobRow::getColumnBounds (int column) const noexcept
{
    if (column < 0 || column >= getColumnCount())
        return {};

    const auto gap = getColumnGap();
    const auto groupWidth = getColumnCount() * cellWidth
                          + juce::jmax (0, getColumnCount() - 1) * gap;
    const auto startX = (getWidth() - groupWidth) / 2;
    return { startX + column * (cellWidth + gap), 0, cellWidth, getHeight() };
}

int MxKnobRow::getColumnGap() const noexcept
{
    const auto gapCount = getColumnCount() - 1;
    if (gapCount <= 0)
        return 0;

    const auto availableForGaps = juce::jmax (
        0, getWidth() - getColumnCount() * cellWidth);
    return juce::jmin (MxLayoutTokens::maxKnobGap, availableForGaps / gapCount);
}

void MxKnobRow::resized()
{
    for (int column = 0; column < getColumnCount(); ++column)
    {
        auto* knob = knobs[static_cast<std::size_t> (column)].getComponent();
        if (knob == nullptr)
            continue;

        const auto bounds = getColumnBounds (column);
        const auto knobHeight = juce::jmin (getHeight(), knob->getPreferredHeight());
        knob->setBounds (bounds.getX(), (getHeight() - knobHeight) / 2,
                         bounds.getWidth(), knobHeight);
    }
}
}
