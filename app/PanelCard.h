#pragma once

#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>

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
                    juce::Component* trailingComponent = nullptr)
    {
        headerTitle = std::move (title);
        headerSubtitle = std::move (subtitle);
        headerSlot = trailingComponent;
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
        juce::ColourGradient gradient (theme::token::cardTop, bounds.getX(), bounds.getY(),
                                       theme::token::cardBottom, bounds.getX(),
                                       bounds.getBottom(), false);
        g.setGradientFill (gradient);
        g.fillPath (surface);
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.drawLine (bounds.getX() + theme::cardRadius, bounds.getY() + 0.5f,
                    bounds.getRight() - theme::cardRadius, bounds.getY() + 0.5f, 0.7f);
        g.setColour (theme::border().withAlpha (0.78f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), theme::cardRadius, 1.0f);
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

        headerSlot->setBounds (std::max (0, getWidth() - 28), 4, 20, 18);
    }

    BackgroundTimer backgroundTimer;
    juce::Image background;
    bool backgroundValid = false;
    juce::String headerTitle, headerSubtitle;
    juce::Component::SafePointer<juce::Component> headerSlot;
    juce::Colour accentLineColour;
};
