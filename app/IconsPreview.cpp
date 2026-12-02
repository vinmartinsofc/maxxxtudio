#include "IconsPreview.h"
#include "Icons.h"
#include "Theme.h"
#include <array>

namespace
{
constexpr std::array<icons::IconId, 21> iconIds {
    icons::IconId::ProjectMenu, icons::IconId::Settings, icons::IconId::Follow,
    icons::IconId::MidiKeyboard, icons::IconId::PianoRoll, icons::IconId::Favorites,
    icons::IconId::FileBrowser, icons::IconId::VstPlugins, icons::IconId::Rewind,
    icons::IconId::Forward, icons::IconId::Play, icons::IconId::Pause,
    icons::IconId::Record, icons::IconId::Stop, icons::IconId::Loop,
    icons::IconId::Metronome, icons::IconId::Cpu, icons::IconId::ChevronDown,
    icons::IconId::ChevronLeft, icons::IconId::ChevronRight, icons::IconId::Plus
};

constexpr std::array<const char*, 21> iconNames {
    "Project menu", "Settings", "Follow", "MIDI keyboard", "Piano roll", "Favorites",
    "File browser", "VST plugins", "Rewind", "Forward", "Play", "Pause",
    "Record", "Stop", "Loop", "Metronome", "CPU", "Chevron down",
    "Chevron left", "Chevron right", "Plus"
};

constexpr std::array<const char*, 4> stateNames { "Rest", "Hover", "Active", "Disabled" };
constexpr std::array<float, 5> iconSizes { 12.0f, 14.0f, 16.0f, 24.0f, 32.0f };
constexpr int labelWidth = 122;
constexpr int cellWidth = 56;
constexpr int groupWidth = cellWidth * static_cast<int> (iconSizes.size());
constexpr int headerHeight = 42;
constexpr int rowHeight = 40;
constexpr int contentWidth = labelWidth + groupWidth * static_cast<int> (stateNames.size());
constexpr int contentHeight = headerHeight + rowHeight * static_cast<int> (iconIds.size());

class IconPreviewContent final : public juce::Component
{
public:
    IconPreviewContent()
    {
        setSize (contentWidth, contentHeight);
    }

    void paint (juce::Graphics& graphics) override
    {
        graphics.fillAll (theme::background());
        graphics.setFont (Fonts::label (12.0f));
        graphics.setColour (theme::text());

        for (std::size_t state = 0; state < stateNames.size(); ++state)
        {
            const auto groupX = labelWidth + static_cast<int> (state) * groupWidth;
            graphics.drawText (stateNames[state], groupX, 2, groupWidth, 18,
                               juce::Justification::centred);
            for (std::size_t size = 0; size < iconSizes.size(); ++size)
            {
                const auto x = groupX + static_cast<int> (size) * cellWidth;
                graphics.setColour (theme::textDim());
                graphics.drawText (juce::String (static_cast<int> (iconSizes[size])) + " px",
                                   x, 20, cellWidth, 18, juce::Justification::centred);
                graphics.setColour (theme::border());
                graphics.drawVerticalLine (x, 0.0f, static_cast<float> (contentHeight));
            }
        }

        for (std::size_t row = 0; row < iconIds.size(); ++row)
        {
            const int y = headerHeight + static_cast<int> (row) * rowHeight;
            graphics.setColour (row % 2 == 0 ? theme::panel() : theme::background());
            graphics.fillRect (0, y, contentWidth, rowHeight);
            graphics.setColour (theme::text());
            graphics.setFont (Fonts::label (12.0f));
            graphics.drawText (iconNames[row], 8, y, labelWidth - 12, rowHeight,
                               juce::Justification::centredLeft);

            for (std::size_t state = 0; state < stateNames.size(); ++state)
            {
                const bool disabled = state == 3;
                const bool hovered = state == 1;
                const bool active = state == 2;
                for (std::size_t size = 0; size < iconSizes.size(); ++size)
                {
                    const int x = labelWidth + static_cast<int> (state) * groupWidth
                                + static_cast<int> (size) * cellWidth;
                    const auto cell = juce::Rectangle<float> (
                        static_cast<float> (x), static_cast<float> (y),
                        static_cast<float> (cellWidth), static_cast<float> (rowHeight));
                    if (hovered)
                    {
                        graphics.setColour (theme::hover());
                        graphics.fillRoundedRectangle (cell.reduced (3.0f), theme::toolbarButtonRadius);
                    }
                    else if (active && ! disabled)
                    {
                        graphics.setColour (theme::accent().withAlpha (0.12f));
                        graphics.fillRoundedRectangle (cell.reduced (3.0f), theme::toolbarButtonRadius);
                    }

                    const auto icon = iconIds[row];
                    auto stroke = disabled ? theme::textTertiary()
                        : hovered ? theme::text() : theme::textDim();
                    const bool playIcon = icon == icons::IconId::Play
                                       || icon == icons::IconId::Pause;
                    const bool recordIcon = icon == icons::IconId::Record;
                    if (playIcon)
                        stroke = disabled ? theme::textTertiary() : theme::emerald();
                    else if (recordIcon)
                        stroke = disabled ? theme::textTertiary() : theme::recording();
                    else if (active && ! disabled)
                        stroke = theme::accent();
                    if (! disabled && hovered && (playIcon || recordIcon))
                        stroke = stroke.brighter (0.18f);

                    if (active && ! disabled)
                    {
                        const auto activeFill = playIcon ? theme::emerald()
                            : recordIcon ? theme::recording() : theme::accent();
                        graphics.setColour (activeFill.withAlpha (0.16f));
                        graphics.fillRoundedRectangle (cell.reduced (3.0f), theme::toolbarButtonRadius);
                    }

                    const auto iconBounds = cell.withSizeKeepingCentre (
                        iconSizes[size], iconSizes[size]);
                    icons::draw (graphics, icon, iconBounds, stroke, theme::accent(), active);
                }
            }
        }

        graphics.setColour (theme::border());
        graphics.drawHorizontalLine (headerHeight, 0.0f, static_cast<float> (contentWidth));
    }
};
}

IconPreviewWindow::IconPreviewWindow()
    : juce::DocumentWindow ("MaXXXtudio Icon Preview", theme::background(),
                            juce::DocumentWindow::closeButton)
{
    setUsingNativeTitleBar (true);
    setResizable (true, true);
    setContentOwned (new juce::Viewport ("Icon preview"), true);
    auto* viewport = dynamic_cast<juce::Viewport*> (getContentComponent());
    jassert (viewport != nullptr);
    viewport->setViewedComponent (new IconPreviewContent(), true);
    centreWithSize (std::min (contentWidth + 24, 1100), 780);
}

void IconPreviewWindow::closeButtonPressed()
{
    setVisible (false);
}
