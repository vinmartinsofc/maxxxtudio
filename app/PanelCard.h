#pragma once

#include "Icons.h"
#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

class PanelCard : public juce::Component
{
    class BackgroundTimer final : private juce::Timer
    {
    public:
        explicit BackgroundTimer (PanelCard& ownerIn) : owner (ownerIn) {}

        void start() { startTimer (120); }
        void stop() { stopTimer(); }

    private:
        void timerCallback() override
        {
            stopTimer();
            owner.rebuildBackground();
            owner.repaint();
        }

        PanelCard& owner;
    };

public:
    PanelCard() : backgroundTimer (*this) {}
    ~PanelCard() override { backgroundTimer.stop(); }

    void setHeader (juce::String title, juce::String subtitle = {},
                    juce::Component* trailingComponent = nullptr,
                    std::optional<icons::Icon> leadingIcon = {})
    {
        headerTitle = std::move (title);
        headerSubtitle = std::move (subtitle);
        headerSlot = trailingComponent;
        headerIcon = leadingIcon;
        layoutHeaderSlot();
        repaint();
    }

    void setAccentLine (juce::Colour colour = theme::accent())
    {
        accentLineColour = colour;
        repaint();
    }

    void clearAccentLine()
    {
        accentLineColour = {};
        repaint();
    }

    void refreshThemeColors (const theme::ThemeColors::Palette& previous,
                             const theme::ThemeColors::Palette& current)
    {
        if (accentLineColour.withAlpha (1.0f) == previous.accent_neutral.withAlpha (1.0f))
            accentLineColour = current.accent_neutral.withAlpha (accentLineColour.getFloatAlpha());

        backgroundValid = false;
        rebuildBackground();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        paintCardSurface (g);
        paintHeader (g);
    }

    void resized() override
    {
        backgroundValid = false;
        backgroundTimer.start();
        layoutHeaderSlot();
    }

    void parentHierarchyChanged() override
    {
        backgroundValid = false;
        backgroundTimer.start();
    }

protected:
    void paintCardSurface (juce::Graphics& g) const
    {
        if (! backgroundValid || background.isNull())
        {
            drawBackground (g, getLocalBounds().toFloat());
        }
        else
        {
            g.drawImageAt (background, 0, 0);
        }

        if (accentLineColour.isOpaque())
        {
            g.setColour (accentLineColour);
            g.fillRect (0.0f, 0.0f, static_cast<float> (getWidth()), 2.0f);
        }
    }

private:
    static void drawBackground (juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        if (bounds.isEmpty())
            return;

        g.setColour (theme::panel());
        g.fillRect (bounds);

        juce::Path surface;
        surface.addRoundedRectangle (bounds.reduced (0.5f), theme::cardRadius);
        juce::ColourGradient gradient (theme::ThemeColors::bg_panel, bounds.getX(), bounds.getY(),
                                       theme::ThemeColors::bg_surface, bounds.getX(),
                                       bounds.getBottom(), false);
        g.setGradientFill (gradient);
        g.fillPath (surface);
    }

    void rebuildBackground()
    {
        const auto bounds = getLocalBounds();
        if (bounds.isEmpty())
        {
            background = {};
            backgroundValid = false;
            return;
        }

        background = juce::Image (juce::Image::RGB, bounds.getWidth(), bounds.getHeight(), true);
        juce::Graphics imageGraphics (background);
        drawBackground (imageGraphics, bounds.toFloat());
        backgroundValid = true;
    }

    void paintHeader (juce::Graphics& g) const
    {
        if (headerTitle.isEmpty())
            return;

        auto bounds = getLocalBounds().reduced (10, 7).toFloat();
        const float titleHeight = headerSubtitle.isEmpty() ? 18.0f : 15.0f;
        if (headerIcon)
        {
            if (const auto* drawable = icons::get (*headerIcon, theme::textDim(), 14))
                drawable->drawWithin (g, bounds.withSizeKeepingCentre (14.0f, 14.0f),
                                      juce::RectanglePlacement::centred, 1.0f);
            bounds.removeFromLeft (19.0f);
        }
        g.setColour (theme::text());
        g.setFont (theme::fontOptions (11.5f, juce::Font::bold));
        g.drawText (headerTitle, bounds.removeFromTop (titleHeight),
                    juce::Justification::centredLeft, true);

        if (headerSubtitle.isNotEmpty())
        {
            g.setColour (theme::textDim());
            g.setFont (theme::fontOptions (9.5f));
            g.drawText (headerSubtitle, bounds.removeFromTop (13.0f),
                        juce::Justification::centredLeft, true);
        }
    }

    void layoutHeaderSlot()
    {
        if (headerSlot == nullptr)
            return;

        headerSlot->setBounds (std::max (0, getWidth() - 30), 2, 24, 24);
    }

    BackgroundTimer backgroundTimer;
    juce::Image background;
    bool backgroundValid = false;
    juce::String headerTitle, headerSubtitle;
    std::optional<icons::Icon> headerIcon;
    juce::Component::SafePointer<juce::Component> headerSlot;
    juce::Colour accentLineColour;
};
