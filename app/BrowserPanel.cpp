#include "BrowserPanel.h"
#include "DrumRackProcessor.h"
#include "SampleMasterProcessor.h"
#include "FavoriteColorPalette.h"
#include "PluginFolderGrouping.h"
#include "Icons.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

void BrowserPanel::VstTabButton::paintButton (juce::Graphics& g,
                                               bool isMouseOverButton,
                                               bool isButtonDown)
{
    juce::TextButton::paintButton (g, isMouseOverButton, isButtonDown);

    const bool active = getToggleState() || isButtonDown;
    if (const auto* vstIcon = icons::get (
            icons::Icon::Vst,
            active ? theme::ThemeColors::pill_active_fg
                   : theme::ThemeColors::pill_inactive_fg, 16))
    {
        vstIcon->drawWithin (g, getLocalBounds().reduced (5, 5).removeFromLeft (22).toFloat(),
                             juce::RectanglePlacement::centred, 1.0f);
    }
}

class BrowserPanel::TreeItem : public juce::TreeViewItem
{
public:
    TreeItem (BrowserPanel& p, juce::String label, int itemCount, juce::String key,
              int color = -1)
        : owner (p), text (std::move (label)), uniqueKey (std::move (key)),
          count (itemCount), favoriteColor (color), isFolder (true) {}

    TreeItem (BrowserPanel& p, const juce::PluginDescription& d)
        : owner (p), description (d), text (d.name) {}

    bool mightContainSubItems() override { return isFolder; }

    juce::String getUniqueName() const override
    {
        return isFolder ? "folder:" + uniqueKey
                        : "plugin:" + description.createIdentifierString();
    }

    juce::String getTooltip() override
    {
        return isFolder ? text + " (" + juce::String (count) + ")"
                        : description.name + " - " + description.manufacturerName
                            + " (" + description.pluginFormatName + "); right-click to add to Favorites";
    }

    juce::var getDragSourceDescription() override
    {
        return isFolder ? juce::var()
                        : juce::var ("plugin:" + description.createIdentifierString());
    }

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        if (isSelected())
        {
            const auto pill = juce::Rectangle<float> (
                1.0f, 1.0f, static_cast<float> (std::max (0, width - 2)),
                static_cast<float> (std::max (0, height - 2)));
            g.setColour (theme::accent().withAlpha (0.16f));
            g.fillRoundedRectangle (pill, 4.0f);
            g.setColour (theme::accent().withAlpha (0.34f));
            g.drawRoundedRectangle (pill.reduced (0.5f), 4.0f, 1.0f);
        }

        g.setColour (theme::text());
        g.setFont (theme::fontOptions (isFolder && getParentItem() == nullptr ? 13.0f : 12.0f,
                                      isFolder ? juce::Font::bold : juce::Font::plain));

        if (isFolder)
        {
            const int textX = favoriteColor >= 0 ? 22 : 4;
            if (favoriteColor >= 0)
            {
                g.setColour (favoriteColorPalette::colors[static_cast<std::size_t> (favoriteColor)]);
                g.fillRoundedRectangle (5.0f, static_cast<float> (height / 2 - 5),
                                        10.0f, 10.0f, 2.0f);
            }
            g.drawText (text + " (" + juce::String (count) + ")", textX, 0,
                        std::max (0, width - textX - 5), height,
                        juce::Justification::centredLeft, true);
            return;
        }

        const int pluginColor = owner.pluginFavoriteColor (description);
        const int nameX = pluginColor >= 0 ? 20 : 4;
        if (pluginColor >= 0)
        {
            g.setColour (favoriteColorPalette::colors[static_cast<std::size_t> (pluginColor)]);
            g.fillRoundedRectangle (5.0f, static_cast<float> (height / 2 - 5),
                                    10.0f, 10.0f, 2.0f);
        }
        g.setColour (theme::text());
        g.drawText (description.name, nameX, 0, std::max (0, width - nameX - 150), height,
                    juce::Justification::centredLeft, true);
        g.setColour (theme::textDim());
        g.setFont (theme::fontOptions (12.0f));
        g.drawText (description.manufacturerName, std::max (0, width - 140), 0, 84, height,
                    juce::Justification::centredRight, true);
        g.drawText (description.pluginFormatName, std::max (0, width - 70), 0, 40, height,
                    juce::Justification::centredRight, true);

        if (! description.isInstrument)
        {
            g.setColour (theme::accentHover());
            g.fillRoundedRectangle (static_cast<float> (width - 25), 4.0f, 3.0f,
                                    static_cast<float> (height - 8), 1.5f);
        }

        juce::Path star;
        const float centreX = static_cast<float> (width - 12);
        const float centreY = static_cast<float> (height) * 0.5f;
        for (int point = 0; point < 10; ++point)
        {
            const float angle = -juce::MathConstants<float>::halfPi
                              + static_cast<float> (point) * juce::MathConstants<float>::pi / 5.0f;
            const float radius = point % 2 == 0 ? 5.5f : 2.5f;
            const float x = centreX + std::cos (angle) * radius;
            const float starY = centreY + std::sin (angle) * radius;
            if (point == 0)
                star.startNewSubPath (x, starY);
            else
                star.lineTo (x, starY);
        }
        star.closeSubPath();
        if (pluginColor >= 0)
        {
            g.setColour (favoriteColorPalette::colors[static_cast<std::size_t> (pluginColor)]);
            g.fillPath (star);
        }
        else
        {
            g.setColour (theme::textDim());
            g.strokePath (star, juce::PathStrokeType (1.2f));
        }
    }

    void itemDoubleClicked (const juce::MouseEvent& event) override
    {
        if (isFolder)
            juce::TreeViewItem::itemDoubleClicked (event);
        else
            owner.load (description);
    }

    void itemClicked (const juce::MouseEvent& event) override
    {
        if (isFolder)
            return;
        if (event.mods.isPopupMenu())
        {
            owner.showPluginMenu (description, event.getScreenPosition());
            return;
        }

        if (event.x >= getItemPosition (false).getWidth() - 24)
            owner.togglePluginFavorite (description);
    }

    void itemOpennessChanged (bool) override
    {
        if (isFolder)
            owner.saveTreeState();
    }

    bool isPlugin() const { return ! isFolder; }
    const juce::PluginDescription& plugin() const { return description; }

private:
    BrowserPanel& owner;
    juce::PluginDescription description;
    juce::String text, uniqueKey;
    int count = 0, favoriteColor = -1;
    bool isFolder = false;
};

class BrowserPanel::PluginTree : public juce::TreeView
{
public:
    explicit PluginTree (BrowserPanel& p) : owner (p) {}

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::returnKey && owner.loadSelectedPlugin())
            return true;

        return juce::TreeView::keyPressed (key);
    }

private:
    BrowserPanel& owner;
};

void BrowserPanel::NativeToolCard::drawBadgeIcon (juce::Graphics& g, juce::Rectangle<float> box,
                                                  juce::Colour strokeColour) const
{
    g.setColour (strokeColour);
    const auto inner = box.reduced (5.0f);
    const float x = inner.getX();
    const float y = inner.getY();
    const float w = inner.getWidth();
    const float h = inner.getHeight();
    const float cy = inner.getCentreY();

    switch (icon)
    {
        case NativeIconKind::Drum:
        {
            const float gap = 2.0f;
            const float cw = (w - gap * 2.0f) / 3.0f;
            const float ch = (h - gap * 2.0f) / 3.0f;
            for (int r = 0; r < 3; ++r)
            {
                for (int c = 0; c < 3; ++c)
                {
                    const bool lit = (r == 0 && c == 0) || (r == 1 && c == 2) || (r == 2 && c == 1);
                    g.setColour (strokeColour.withAlpha (lit ? 0.95f : 0.42f));
                    g.fillRoundedRectangle (x + static_cast<float> (c) * (cw + gap),
                                            y + static_cast<float> (r) * (ch + gap),
                                            cw, ch, 1.0f);
                }
            }
            break;
        }
        case NativeIconKind::Sample:
        {
            juce::Path p;
            const std::array<float, 9> amps { 0.15f, 0.45f, 0.90f, 0.65f, 0.80f, 0.42f, 0.30f, 0.18f, 0.10f };
            for (int i = 0; i < static_cast<int> (amps.size()); ++i)
            {
                const float bx = x + static_cast<float> (i) * (w / static_cast<float> (amps.size()));
                const float bh = std::max (2.0f, h * amps[static_cast<std::size_t> (i)]);
                g.fillRoundedRectangle (bx, cy - bh * 0.5f, 1.6f, bh, 0.8f);
            }
            break;
        }
        case NativeIconKind::Volume:
        {
            for (int i = 0; i < 3; ++i)
            {
                const float fx = x + 2.0f + static_cast<float> (i) * ((w - 4.0f) * 0.5f);
                g.setColour (strokeColour.withAlpha (0.45f));
                g.drawLine (fx, y + 1.0f, fx, y + h - 1.0f, 1.1f);
                const float ky = y + h * (i == 0 ? 0.35f : i == 1 ? 0.65f : 0.25f);
                g.setColour (strokeColour);
                g.fillRoundedRectangle (fx - 2.0f, ky - 1.5f, 4.0f, 3.0f, 1.0f);
            }
            break;
        }
        case NativeIconKind::Harmonic:
        {
            juce::Path p;
            for (int i = 0; i <= 16; ++i)
            {
                const float t = static_cast<float> (i) / 16.0f;
                const float v = std::tanh ((t * 2.0f - 1.0f) * 2.1f);
                const float px = x + t * w;
                const float py = cy - v * (h * 0.44f);
                if (i == 0) p.startNewSubPath (px, py);
                else        p.lineTo (px, py);
            }
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
        case NativeIconKind::Comp:
        {
            juce::Path p;
            p.startNewSubPath (x + 1.0f, y + h - 2.0f);
            p.lineTo (x + w * 0.45f, y + h * 0.35f);
            p.lineTo (x + w - 1.0f, y + h * 0.22f);
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (strokeColour.withAlpha (0.45f));
            g.fillEllipse (x + w * 0.45f - 1.5f, y + h * 0.35f - 1.5f, 3.0f, 3.0f);
            break;
        }
        case NativeIconKind::Chain:
        {
            juce::Path p;
            p.startNewSubPath (x + 1.0f, y + 2.0f);
            p.quadraticTo (x + w * 0.25f, y + h - 1.0f, x + w * 0.55f, y + h * 0.35f);
            p.lineTo (x + w - 1.0f, y + 2.0f);
            g.strokePath (p, juce::PathStrokeType (1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
        case NativeIconKind::Chorus:
        {
            juce::Path p1, p2;
            for (int i = 0; i <= 18; ++i)
            {
                const float t = static_cast<float> (i) / 18.0f;
                const float px = x + t * w;
                const float py1 = cy - std::sin (t * juce::MathConstants<float>::twoPi * 1.5f) * (h * 0.34f);
                const float py2 = cy - std::sin (t * juce::MathConstants<float>::twoPi * 1.5f + 0.85f) * (h * 0.26f);
                if (i == 0) { p1.startNewSubPath (px, py1); p2.startNewSubPath (px, py2); }
                else        { p1.lineTo (px, py1); p2.lineTo (px, py2); }
            }
            g.setColour (strokeColour.withAlpha (0.45f));
            g.strokePath (p2, juce::PathStrokeType (1.1f));
            g.setColour (strokeColour);
            g.strokePath (p1, juce::PathStrokeType (1.45f));
            break;
        }
        case NativeIconKind::Eq:
        {
            juce::Path p;
            for (int i = 0; i <= 18; ++i)
            {
                const float t = static_cast<float> (i) / 18.0f;
                const float bell = std::exp (-std::pow ((t - 0.52f) * 5.0f, 2.0f));
                const float px = x + t * w;
                const float py = y + h * 0.72f - bell * (h * 0.52f);
                if (i == 0) p.startNewSubPath (px, py);
                else        p.lineTo (px, py);
            }
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
        case NativeIconKind::Delay:
        case NativeIconKind::Echo:
        {
            for (int i = 0; i < 4; ++i)
            {
                const float amp = 1.0f - static_cast<float> (i) * 0.22f;
                const float bx = x + 1.5f + static_cast<float> (i) * ((w - 4.0f) / 3.0f);
                const float bh = h * amp;
                g.setColour (strokeColour.withAlpha (1.0f - static_cast<float> (i) * 0.18f));
                g.fillRoundedRectangle (bx, y + (h - bh), 2.2f, bh, 1.0f);
            }
            break;
        }
        case NativeIconKind::Reverb:
        {
            juce::Path p;
            for (int i = 0; i <= 16; ++i)
            {
                const float t = static_cast<float> (i) / 16.0f;
                const float amp = std::exp (-t * 2.6f);
                const float px = x + t * w;
                const float py = y + h - 1.5f - amp * (h - 3.0f);
                if (i == 0) p.startNewSubPath (px, py);
                else        p.lineTo (px, py);
            }
            g.strokePath (p, juce::PathStrokeType (1.5f));
            break;
        }
        case NativeIconKind::Filter:
        {
            juce::Path p;
            for (int i = 0; i <= 16; ++i)
            {
                const float t = static_cast<float> (i) / 16.0f;
                const float pass = t < 0.5f ? 0.6f : 0.6f * std::exp (-(t - 0.5f) * 8.0f);
                const float peak = 0.35f * std::exp (-std::pow ((t - 0.5f) * 10.0f, 2.0f));
                const float px = x + t * w;
                const float py = y + h - 1.5f - std::clamp (pass + peak, 0.05f, 0.95f) * (h - 3.0f);
                if (i == 0) p.startNewSubPath (px, py);
                else        p.lineTo (px, py);
            }
            g.strokePath (p, juce::PathStrokeType (1.5f));
            break;
        }
        case NativeIconKind::Meter:
        {
            const std::array<float, 3> heights { 0.85f, 0.72f, 0.48f };
            for (int i = 0; i < 3; ++i)
            {
                const float bx = x + 2.0f + static_cast<float> (i) * ((w - 6.0f) / 2.0f);
                const float bh = h * heights[static_cast<std::size_t> (i)];
                g.setColour (strokeColour.withAlpha (i == 2 ? 0.55f : 0.90f));
                g.fillRoundedRectangle (bx, y + h - bh, 2.5f, bh, 1.0f);
            }
            break;
        }
        case NativeIconKind::Scope:
        {
            juce::Path p;
            for (int i = 0; i <= 18; ++i)
            {
                const float t = static_cast<float> (i) / 18.0f;
                const float px = x + t * w;
                const float py = cy - std::sin (t * juce::MathConstants<float>::twoPi * 2.0f) * (h * 0.38f);
                if (i == 0) p.startNewSubPath (px, py);
                else        p.lineTo (px, py);
            }
            g.strokePath (p, juce::PathStrokeType (1.4f));
            break;
        }
        case NativeIconKind::Reference:
        {
            g.drawEllipse (inner.reduced (1.5f), 1.3f);
            g.fillEllipse (inner.getCentreX() - 2.0f, inner.getCentreY() - 2.0f, 4.0f, 4.0f);
            break;
        }
    }
}

void BrowserPanel::CategoryPillButton::paintButton (juce::Graphics& g,
                                                    bool isMouseOverButton,
                                                    bool isButtonDown)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool active = getToggleState();
    const float radius = r.getHeight() * 0.5f;

    const auto fill = active
        ? theme::accent().withAlpha (isButtonDown ? 0.34f : 0.24f)
        : (isButtonDown ? theme::pressed()
                        : isMouseOverButton ? theme::hover() : theme::background().darker (0.14f));
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);

    g.setColour (active ? theme::accent().withAlpha (0.85f)
                        : (isMouseOverButton ? theme::border().brighter (0.25f)
                                             : theme::ThemeColors::border_subtle));
    g.drawRoundedRectangle (r, radius, 1.0f);

    g.setColour (active ? theme::text()
                        : (isMouseOverButton ? theme::text() : theme::textDim()));
    g.setFont (theme::fontOptions (10.5f, active ? juce::Font::bold : juce::Font::plain));
    g.drawText (getButtonText(), r.toNearestInt(), juce::Justification::centred, true);
}

BrowserPanel::NativeToolCard::NativeToolCard (const juce::String& name,
                                               const juce::String& description,
                                               const juce::String& sourceDescription,
                                               NativeCategory cardCategory,
                                               juce::String badgeText,
                                               NativeIconKind iconKind)
    : juce::TextButton (name), detail (description), dragDescription (sourceDescription),
      category (cardCategory), badge (std::move (badgeText)), icon (iconKind)
{
    setMouseClickGrabsKeyboardFocus (false);
    setTooltip ("Click to add to the selected channel or drag to a track.");
}

void BrowserPanel::NativeToolCard::mouseDown (const juce::MouseEvent& event)
{
    dragStarted = false;
    juce::TextButton::mouseDown (event);
}

void BrowserPanel::NativeToolCard::mouseDrag (const juce::MouseEvent& event)
{
    if (! dragStarted && event.mods.isLeftButtonDown() && event.getDistanceFromDragStart() >= 6)
    {
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            const auto image = juce::ScaledImage (createComponentSnapshot (getLocalBounds()));
            container->startDragging (dragDescription, this, image, true, nullptr, &event.source);
            dragStarted = true;
            setState (juce::Button::buttonNormal);
            return;
        }
    }

    if (! dragStarted)
        juce::TextButton::mouseDrag (event);
}

void BrowserPanel::NativeToolCard::mouseUp (const juce::MouseEvent& event)
{
    if (dragStarted)
        setState (juce::Button::buttonNormal);
    else
        juce::TextButton::mouseUp (event);
    dragStarted = false;
}

void BrowserPanel::NativeToolCard::paintButton (juce::Graphics& graphics,
                                                bool isMouseOverButton,
                                                bool isButtonDown)
{
    const auto bounds = getLocalBounds().toFloat();
    const bool enabled = isEnabled();
    const float alpha = enabled ? 1.0f : 0.4f;

    auto baseFill = isButtonDown ? theme::pressed()
                  : isMouseOverButton ? theme::hover()
                                      : theme::panelLight().darker (0.04f);
    juce::ColourGradient grad (baseFill.brighter (0.03f), bounds.getX(), bounds.getY(),
                               baseFill.darker (0.07f), bounds.getX(), bounds.getBottom(), false);
    graphics.setGradientFill (grad);
    graphics.fillRoundedRectangle (bounds, 5.0f);

    graphics.setColour ((isMouseOverButton ? theme::accent().withAlpha (0.75f)
                                           : theme::ThemeColors::border_subtle)
                            .withMultipliedAlpha (alpha));
    graphics.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);

    // Left 28x28 dark icon badge
    const float iconSize = 28.0f;
    const auto iconRect = juce::Rectangle<float> (
        bounds.getX() + 8.0f, bounds.getCentreY() - iconSize * 0.5f, iconSize, iconSize);
    graphics.setColour (theme::background().darker (0.22f).withMultipliedAlpha (alpha));
    graphics.fillRoundedRectangle (iconRect, 4.5f);
    graphics.setColour (theme::ThemeColors::border_subtle.withAlpha (0.9f * alpha));
    graphics.drawRoundedRectangle (iconRect, 4.5f, 1.0f);
    drawBadgeIcon (graphics, iconRect,
                   (isMouseOverButton ? theme::accent().brighter (0.30f)
                                      : theme::accent().brighter (0.10f)).withMultipliedAlpha (alpha));

    // Subtle 6-dot drag grip on far right
    const float gripX = bounds.getRight() - 13.0f;
    const float gripY = bounds.getCentreY() - 5.0f;
    graphics.setColour (theme::textDim().withAlpha ((isMouseOverButton ? 0.78f : 0.38f) * alpha));
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 2; ++col)
            graphics.fillEllipse (gripX + static_cast<float> (col) * 3.5f,
                                  gripY + static_cast<float> (row) * 3.8f, 1.7f, 1.7f);

    // Category tag badge pill next to drag grip
    const int badgeW = std::clamp (badge.length() * 6 + 10, 26, 56);
    const auto badgeRect = juce::Rectangle<float> (
        gripX - 6.0f - static_cast<float> (badgeW),
        bounds.getCentreY() - 8.5f,
        static_cast<float> (badgeW), 17.0f);
    graphics.setColour (theme::background().darker (0.24f).withMultipliedAlpha (alpha));
    graphics.fillRoundedRectangle (badgeRect, 3.0f);
    graphics.setColour (theme::ThemeColors::border_subtle.withAlpha (0.85f * alpha));
    graphics.drawRoundedRectangle (badgeRect, 3.0f, 0.8f);
    graphics.setColour (theme::textDim().withAlpha (0.90f * alpha));
    graphics.setFont (Fonts::mono (8.5f));
    graphics.drawText (badge, badgeRect.toNearestInt(), juce::Justification::centred, false);

    // Title and crisp single-line subtitle
    auto textArea = juce::Rectangle<int> (
        juce::roundToInt (iconRect.getRight()) + 9,
        6,
        std::max (20, juce::roundToInt (badgeRect.getX()) - (juce::roundToInt (iconRect.getRight()) + 15)),
        getHeight() - 12);
    graphics.setColour (theme::text().withMultipliedAlpha (alpha));
    graphics.setFont (theme::fontOptions (12.8f, juce::Font::bold));
    graphics.drawText (getButtonText(), textArea.removeFromTop (16),
                       juce::Justification::centredLeft, true);
    graphics.setColour (theme::textDim().withMultipliedAlpha (alpha));
    graphics.setFont (theme::fontOptions (10.5f));
    graphics.drawText (detail, textArea, juce::Justification::centredLeft, true);
}

BrowserPanel::BrowserPanel (PluginScanner& s)
    : scanner (s), tree (std::make_unique<PluginTree> (*this)),
      drumRackCard ("Drum Master", "Drag to MIDI channel",
                    "plugin:" + juce::String (DrumRackProcessor::pluginIdentifier),
                    NativeCategory::Inst, "INST", NativeIconKind::Drum),
      sampleMasterCard ("Sample Master", "Pitch, scale lock & ADSR",
                        "plugin:" + juce::String (SampleMasterProcessor::pluginIdentifier),
                        NativeCategory::Inst, "INST", NativeIconKind::Sample),
      utilityCard ("Volume Master", "Gain, stereo & phase",
                   "plugin:" + juce::String ("MaXXXtudio.Utility"),
                   NativeCategory::Meter, "UTIL", NativeIconKind::Volume),
      harmonicMasterCard ("Harmonic Master", "Warmth, curve & split",
                          "plugin:MaXXXtudio.HarmonicMaster",
                          NativeCategory::Dyn, "SAT", NativeIconKind::Harmonic),
      compMasterCard ("Comp Master", "Compressor & GR meter",
                      "plugin:MaXXXtudio.CompMaster",
                      NativeCategory::Dyn, "DYN", NativeIconKind::Comp),
      chainMasterCard ("Chain Master", "Sidechain & envelope",
                       "plugin:MaXXXtudio.ChainMaster",
                       NativeCategory::Dyn, "DYN", NativeIconKind::Chain),
      chorusMasterCard ("Chorus Master", "Ensemble & vibrato",
                        "plugin:MaXXXtudio.ChorusMaster",
                        NativeCategory::Space, "MOD", NativeIconKind::Chorus),
      eqMasterCard ("EQ Master", "8-band parametric EQ",
                    "plugin:MaXXXtudio.EqMaster",
                    NativeCategory::Eq, "EQ", NativeIconKind::Eq),
      delayMasterCard ("Delay Master", "Tempo & stereo delay",
                       "plugin:MaXXXtudio.DelayMaster",
                       NativeCategory::Space, "TIME", NativeIconKind::Delay),
      echoMasterCard ("Echo Master", "Ping-pong rhythm echo",
                      "plugin:MaXXXtudio.EchoMaster",
                      NativeCategory::Space, "TIME", NativeIconKind::Echo),
      reverbMasterCard ("Reverb Master", "Room, plate & hall space",
                        "plugin:MaXXXtudio.ReverbMaster",
                        NativeCategory::Space, "TIME", NativeIconKind::Reverb),
      scopeMasterCard ("Scope Master", "Real-time waveform",
                       "plugin:MaXXXtudio.ScopeMaster",
                       NativeCategory::Meter, "SCOPE", NativeIconKind::Scope),
      filterMasterCard ("Filter Master", "Filter & spectrum",
                        "plugin:MaXXXtudio.FilterMaster",
                        NativeCategory::Eq, "FILTER", NativeIconKind::Filter),
      meterMasterCard ("Meter Master", "Peak, RMS, DR & corr",
                       "plugin:MaXXXtudio.MeterMaster",
                       NativeCategory::Meter, "METER", NativeIconKind::Meter),
      referenceCard ("Reference Master", "Reference A/B & spectrum",
                     "tool:reference-master",
                     NativeCategory::Meter, "REF", NativeIconKind::Reference)
{
    juce::PropertiesFile::Options options;
    options.applicationName = "MaXXXtudioPluginFavorites";
    options.filenameSuffix = ".settings";
    options.folderName = "MaXXXtudio";
    options.osxLibrarySubFolder = "Application Support";
    pluginFavoriteProperties.setStorageParameters (options);
    pluginFavoriteSettings = pluginFavoriteProperties.getUserSettings();
    loadPluginFavorites();

    title.setFont (theme::fontOptions (14.5f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, theme::text());
    title.setJustificationType (juce::Justification::centredLeft);
    addChildComponent (title);

    for (auto* tab : std::array<juce::TextButton*, 2> { &vstTab, &maXXXtudioTab })
    {
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (4710);
        tab->setComponentID ("workspace-tab");
        tab->setColour (juce::TextButton::buttonOnColourId, theme::accent());
        tab->setColour (juce::TextButton::textColourOnId, theme::text());
        tab->setColour (juce::TextButton::buttonColourId, theme::control());
        tab->setColour (juce::TextButton::textColourOffId, theme::text());
        addChildComponent (tab);
    }
    vstTab.setToggleState (true, juce::dontSendNotification);
    vstTab.onClick = [this] { setMaXXXtudioTab (false); };
    maXXXtudioTab.onClick = [this] { setMaXXXtudioTab (true); };

    search.setTextToShowWhenEmpty ("Search (name or vendor)", theme::textDim());
    search.setColour (juce::TextEditor::backgroundColourId, theme::background().darker (0.15f));
    search.setColour (juce::TextEditor::textColourId, theme::text());
    search.setColour (juce::TextEditor::outlineColourId, theme::ThemeColors::border_subtle);
    search.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
    search.onTextChange = [this]
    {
        if (showingMaXXXtudioTools)
            layoutNativeCards();
        else
            refresh();
    };
    search.addKeyListener (this);
    addAndMakeVisible (search);

    for (auto* b : { &nativeFilterAll, &nativeFilterInst, &nativeFilterDyn,
                     &nativeFilterEq, &nativeFilterSpace, &nativeFilterMeter })
    {
        b->setRadioGroupId (4712);
        addAndMakeVisible (b);
    }
    nativeFilterAll.setToggleState (true, juce::dontSendNotification);
    nativeFilterAll.onClick   = [this] { setNativeCategory (NativeCategory::All); };
    nativeFilterInst.onClick  = [this] { setNativeCategory (NativeCategory::Inst); };
    nativeFilterDyn.onClick   = [this] { setNativeCategory (NativeCategory::Dyn); };
    nativeFilterEq.onClick    = [this] { setNativeCategory (NativeCategory::Eq); };
    nativeFilterSpace.onClick = [this] { setNativeCategory (NativeCategory::Space); };
    nativeFilterMeter.onClick = [this] { setNativeCategory (NativeCategory::Meter); };

    tree->setColour (juce::TreeView::backgroundColourId, theme::panel());
    tree->setRootItemVisible (true);
    tree->setIndentSize (16);
    tree->addKeyListener (this);
    addAndMakeVisible (*tree);

    toolsViewport.setScrollBarsShown (true, false);
    toolsViewport.setScrollBarThickness (10);
    toolsViewport.setViewedComponent (&toolsContent, false);
    addAndMakeVisible (toolsViewport);

    for (auto* b : { &allButton, &instrumentsButton, &effectsButton, &favoritesButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4711);
        b->setMouseClickGrabsKeyboardFocus (false);
        b->setColour (juce::TextButton::buttonOnColourId, theme::accent());
        b->setColour (juce::TextButton::textColourOnId, theme::text());
        b->setColour (juce::TextButton::buttonColourId, theme::control());
        b->setColour (juce::TextButton::textColourOffId, theme::text());
        addAndMakeVisible (b);
    }
    allButton.setToggleState (true, juce::dontSendNotification);
    allButton.setTooltip ("All Plugins");
    instrumentsButton.setTooltip ("Instruments");
    effectsButton.setTooltip ("Effects");
    favoritesButton.setTooltip (
        "Ctrl-click or Shift-click to select multiple favorites; "
        "right-click to change the color or remove");
    allButton.onClick         = [this] { setFilter (Filter::All); };
    instrumentsButton.onClick = [this] { setFilter (Filter::Instruments); };
    effectsButton.onClick     = [this] { setFilter (Filter::Effects); };
    favoritesButton.onClick   = [this] { setFilter (Filter::Favorites); };

    status.setFont (theme::fontOptions (12.5f));
    status.setColour (juce::Label::textColourId, theme::textDim());
    addAndMakeVisible (status);

    maXXXtudioDescription.setVisible (false);
    drumRackCard.onClick = [this]
    {
        if (onAddDrumRackRequested)
            setStatus (onAddDrumRackRequested());
    };
    sampleMasterCard.onClick = [this]
    {
        if (onAddSampleMasterRequested)
            setStatus (onAddSampleMasterRequested());
    };
    utilityCard.onClick = [this]
    {
        if (onAddUtilityRequested)
            setStatus (onAddUtilityRequested());
    };
    harmonicMasterCard.onClick = [this]
    {
        if (onAddHarmonicMasterRequested)
            setStatus (onAddHarmonicMasterRequested());
    };
    compMasterCard.onClick = [this]
    {
        if (onAddCompMasterRequested)
            setStatus (onAddCompMasterRequested());
    };
    chainMasterCard.onClick = [this]
    {
        if (onAddChainMasterRequested)
            setStatus (onAddChainMasterRequested());
    };
    chorusMasterCard.onClick = [this]
    {
        if (onAddChorusMasterRequested)
            setStatus (onAddChorusMasterRequested());
    };
    eqMasterCard.onClick = [this]
    {
        if (onAddEqMasterRequested)
            setStatus (onAddEqMasterRequested());
    };
    delayMasterCard.onClick = [this]
    {
        if (onAddDelayMasterRequested)
            setStatus (onAddDelayMasterRequested());
    };
    echoMasterCard.onClick = [this]
    {
        if (onAddEchoMasterRequested)
            setStatus (onAddEchoMasterRequested());
    };
    reverbMasterCard.onClick = [this]
    {
        if (onAddReverbMasterRequested)
            setStatus (onAddReverbMasterRequested());
    };
    scopeMasterCard.onClick = [this]
    {
        if (onAddScopeMasterRequested)
            setStatus (onAddScopeMasterRequested());
    };
    filterMasterCard.onClick = [this]
    {
        if (onAddFilterMasterRequested)
            setStatus (onAddFilterMasterRequested());
    };
    meterMasterCard.onClick = [this]
    {
        if (onAddMeterMasterRequested)
            setStatus (onAddMeterMasterRequested());
    };
    referenceCard.onClick = [this]
    {
        if (onOpenReferenceRequested)
            setStatus (onOpenReferenceRequested());
    };
    addAndMakeVisible (drumRackCard);
    addAndMakeVisible (sampleMasterCard);
    addAndMakeVisible (utilityCard);
    addAndMakeVisible (harmonicMasterCard);
    addAndMakeVisible (compMasterCard);
    addAndMakeVisible (chainMasterCard);
    addAndMakeVisible (chorusMasterCard);
    addAndMakeVisible (eqMasterCard);
    addAndMakeVisible (delayMasterCard);
    addAndMakeVisible (echoMasterCard);
    addAndMakeVisible (reverbMasterCard);
    addAndMakeVisible (scopeMasterCard);
    addAndMakeVisible (filterMasterCard);
    addAndMakeVisible (meterMasterCard);
    addAndMakeVisible (referenceCard);
    for (auto* card : { &drumRackCard, &sampleMasterCard, &utilityCard, &harmonicMasterCard,
                        &compMasterCard, &chainMasterCard, &chorusMasterCard, &eqMasterCard,
                        &delayMasterCard, &echoMasterCard, &reverbMasterCard, &scopeMasterCard,
                        &filterMasterCard, &meterMasterCard, &referenceCard })
    {
        card->addKeyListener (this);
        toolsContent.addAndMakeVisible (*card);
    }
    maXXXtudioDescription.setVisible (false);
    setMaXXXtudioTab (false);

    scanner.list().addChangeListener (this);
    refresh();
}

BrowserPanel::~BrowserPanel()
{
    saveTreeState();
    scanner.list().removeChangeListener (this);
    toolsViewport.setViewedComponent (nullptr, false);
}

void BrowserPanel::grabFocus()
{
    if (showingMaXXXtudioTools)
        drumRackCard.grabKeyboardFocus();
    else
        tree->grabKeyboardFocus();
}

bool BrowserPanel::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (showingMaXXXtudioTools)
    {
        const int keyCode = key.getKeyCode();
        if (keyCode == juce::KeyPress::upKey || keyCode == juce::KeyPress::downKey)
        {
            const int direction = keyCode == juce::KeyPress::upKey ? -1 : 1;
            const int maxY = std::max (0, toolsContent.getHeight() - toolsViewport.getHeight());
            toolsViewport.setViewPosition (0, std::clamp (
                toolsViewport.getViewPositionY() + direction * 32, 0, maxY));
            return true;
        }
    }

    if (! showingMaXXXtudioTools && key.getModifiers().isCommandDown()
        && juce::CharacterFunctions::toLowerCase (key.getKeyCode()) == 'f')
    {
        search.grabKeyboardFocus();
        return true;
    }
    return false;
}

void BrowserPanel::setFilter (Filter f)
{
    filter = f;
    tree->setMultiSelectEnabled (f == Filter::Favorites);
    if (f != Filter::Favorites)
        tree->clearSelectedItems();
    refresh();
}

void BrowserPanel::setMaXXXtudioTab (bool showTools)
{
    showingMaXXXtudioTools = showTools;
    vstTab.setToggleState (! showTools, juce::dontSendNotification);
    maXXXtudioTab.setToggleState (showTools, juce::dontSendNotification);
    title.setText (showTools ? "MaXXXtudio Tools" : "VST Plugins",
                   juce::dontSendNotification);
    search.setVisible (true);
    search.setTextToShowWhenEmpty (showTools ? "Search native tools" : "Search (name or vendor)",
                                   theme::textDim());
    allButton.setVisible (! showTools);
    instrumentsButton.setVisible (! showTools);
    effectsButton.setVisible (! showTools);
    favoritesButton.setVisible (! showTools);
    for (auto* b : { &nativeFilterAll, &nativeFilterInst, &nativeFilterDyn,
                     &nativeFilterEq, &nativeFilterSpace, &nativeFilterMeter })
        b->setVisible (showTools);
    tree->setVisible (! showTools);
    toolsViewport.setVisible (showTools);
    maXXXtudioDescription.setVisible (false);
    resized();
    if (showTools)
        drumRackCard.grabKeyboardFocus();
}

void BrowserPanel::setNativeCategory (NativeCategory category)
{
    selectedNativeCategory = category;
    layoutNativeCards();
}

juce::File BrowserPanel::treeStateFile (Filter stateFilter) const
{
    auto directory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                         .getChildFile ("MaXXXtudio");
    directory.createDirectory();
    juce::String filename = "plugin-tree-state";
    switch (stateFilter)
    {
        case Filter::All:         break;
        case Filter::Instruments: filename += "-instruments"; break;
        case Filter::Effects:     filename += "-effects"; break;
        case Filter::Favorites:   filename += "-favorites"; break;
    }
    return directory.getChildFile (filename + ".xml");
}

void BrowserPanel::saveTreeState()
{
    if (searchActive || rebuildingTree || tree == nullptr || tree->getRootItem() == nullptr)
        return;

    if (auto state = tree->getOpennessState (true))
        state->writeTo (treeStateFile (renderedFilter));
}

void BrowserPanel::refresh()
{
    const auto query = search.getText().trim();
    const bool searching = query.isNotEmpty();
    const bool wasSearching = searchActive;

    if (searching && ! wasSearching)
        opennessBeforeSearch = tree->getOpennessState (true);
    else if (! searching && ! wasSearching)
        saveTreeState();

    searchActive = searching;
    rebuildingTree = true;

    struct FolderGroup
    {
        juce::String name;
        std::vector<juce::PluginDescription> plugins;
    };

    struct FormatGroup
    {
        juce::String name;
        std::vector<juce::File> roots;
        std::vector<juce::PluginDescription> loosePlugins;
        std::vector<FolderGroup> folders;
    };
    std::vector<FormatGroup> formats;
    std::array<std::vector<juce::PluginDescription>, favoriteColorPalette::colors.size()> favoritesByColor;

    for (const auto& description : scanner.list().getTypes())
    {
        if (! scanner.supportsPluginFormat (description.pluginFormatName))
            continue;

        const bool kindMatches = filter == Filter::All
                              || (filter == Filter::Instruments && description.isInstrument)
                              || (filter == Filter::Effects && ! description.isInstrument)
                              || (filter == Filter::Favorites && isPluginFavorite (description));
        const bool textMatches = query.isEmpty()
                              || description.name.containsIgnoreCase (query)
                              || description.manufacturerName.containsIgnoreCase (query);
        if (! kindMatches || ! textMatches)
            continue;

        if (filter == Filter::Favorites)
        {
            const int color = pluginFavoriteColor (description);
            if (color >= 0)
                favoritesByColor[static_cast<std::size_t> (color)].push_back (description);
            continue;
        }

        const auto formatName = description.pluginFormatName;
        const auto displayFormat = formatName;
        auto format = std::find_if (formats.begin(), formats.end(), [&displayFormat] (const auto& group)
        {
            return group.name == displayFormat;
        });
        if (format == formats.end())
        {
            formats.push_back ({ displayFormat, scanner.searchRoots (formatName), {}, {} });
            format = std::prev (formats.end());
        }

        juce::String folder;
        const roll::PluginPath path { description.name.toStdString(),
                                      description.fileOrIdentifier.toStdString() };
        for (const auto& root : format->roots)
        {
            const auto grouped = roll::groupPluginsByFolder ({ path }, root.getFullPathName().toStdString());
            if (! grouped.empty() && ! grouped.front().folder.empty())
            {
                folder = juce::String::fromUTF8 (grouped.front().folder.c_str());
                break;
            }
        }

        if (folder.isEmpty())
        {
            folder = description.manufacturerName.trim();
            if (folder.isEmpty())
            {
                format->loosePlugins.push_back (description);
                continue;
            }
        }

        auto it = std::find_if (format->folders.begin(), format->folders.end(), [&folder] (const auto& group)
        {
            return group.name.compareIgnoreCase (folder) == 0;
        });
        if (it == format->folders.end())
        {
            format->folders.push_back ({ folder, {} });
            it = std::prev (format->folders.end());
        }
        it->plugins.push_back (description);
    }

    const auto byPluginName = [] (const auto& a, const auto& b)
    {
        return a.name.compareIgnoreCase (b.name) < 0;
    };
    std::sort (formats.begin(), formats.end(), [] (const auto& a, const auto& b)
    {
        return a.name.compareIgnoreCase (b.name) < 0;
    });
    for (auto& favorites : favoritesByColor)
        std::sort (favorites.begin(), favorites.end(), byPluginName);

    const bool showingFavorites = filter == Filter::Favorites;
    int totalPluginCount = 0;
    if (showingFavorites)
    {
        for (const auto& favorites : favoritesByColor)
            totalPluginCount += static_cast<int> (favorites.size());
    }
    else
    {
        for (const auto& format : formats)
        {
            totalPluginCount += static_cast<int> (format.loosePlugins.size());
            for (const auto& group : format.folders)
                totalPluginCount += static_cast<int> (group.plugins.size());
        }
    }

    auto root = std::make_unique<TreeItem> (
        *this, showingFavorites ? "Favorites" : "Plugins", totalPluginCount,
        showingFavorites ? "favorites" : "root");
    auto* rootPointer = root.get();
    if (showingFavorites)
    {
        for (std::size_t color = 0; color < favoritesByColor.size(); ++color)
        {
            const auto& favorites = favoritesByColor[color];
            auto category = std::make_unique<TreeItem> (
                *this, favoriteColorPalette::names[color], static_cast<int> (favorites.size()),
                "favorite-color-" + juce::String (static_cast<int> (color)),
                static_cast<int> (color));
            auto* categoryPointer = category.get();
            for (const auto& description : favorites)
                category->addSubItem (new TreeItem (*this, description));
            root->addSubItem (category.release());
            if (searching)
                categoryPointer->setOpen (true);
        }
    }
    else
    {
        for (auto& format : formats)
        {
            std::sort (format.loosePlugins.begin(), format.loosePlugins.end(), byPluginName);
            int formatPluginCount = static_cast<int> (format.loosePlugins.size());
            for (auto& group : format.folders)
            {
                std::sort (group.plugins.begin(), group.plugins.end(), byPluginName);
                formatPluginCount += static_cast<int> (group.plugins.size());
            }
            std::sort (format.folders.begin(), format.folders.end(), [] (const auto& a, const auto& b)
            {
                return a.name.compareIgnoreCase (b.name) < 0;
            });

            auto formatItem = std::make_unique<TreeItem> (
                *this, format.name, formatPluginCount, "format:" + format.name);
            auto* formatPointer = formatItem.get();
            for (const auto& description : format.loosePlugins)
                formatItem->addSubItem (new TreeItem (*this, description));

            for (auto& group : format.folders)
            {
                auto folder = std::make_unique<TreeItem> (
                    *this, group.name, static_cast<int> (group.plugins.size()),
                    "folder:" + format.name + ":" + group.name);
                auto* folderPointer = folder.get();
                for (const auto& description : group.plugins)
                    folder->addSubItem (new TreeItem (*this, description));
                formatItem->addSubItem (folder.release());
                if (searching)
                    folderPointer->setOpen (true);
            }

            root->addSubItem (formatItem.release());
            formatPointer->setOpen (true);
        }
    }

    tree->setRootItem (root.release());
    tree->setRootItemVisible (true);
    if (searching)
    {
        rootPointer->setOpen (true);
    }
    else if (wasSearching && opennessBeforeSearch != nullptr)
    {
        tree->restoreOpennessState (*opennessBeforeSearch, false);
        opennessBeforeSearch.reset();
    }
    else if (auto savedState = juce::XmlDocument::parse (treeStateFile (filter)))
    {
        tree->restoreOpennessState (*savedState, false);
    }
    else
    {
        rootPointer->setOpen (true);
    }

    if (showingFavorites && favoriteTreeStateAfterRefresh != nullptr)
    {
        tree->restoreOpennessState (*favoriteTreeStateAfterRefresh, true);
        favoriteTreeStateAfterRefresh.reset();
    }
    if (showingFavorites)
    {
        for (const int color : favoriteColorsToOpenAfterRefresh)
            if (auto* category = rootPointer->getSubItem (color))
                category->setOpen (true);
        favoriteColorsToOpenAfterRefresh.clear();
    }

    renderedFilter = filter;
    rebuildingTree = false;
    tree->repaint();
}

bool BrowserPanel::loadSelectedPlugin()
{
    auto* item = dynamic_cast<TreeItem*> (tree->getSelectedItem (0));
    if (item == nullptr || ! item->isPlugin())
        return false;
    load (item->plugin());
    return true;
}

void BrowserPanel::load (const juce::PluginDescription& description)
{
    if (onLoadRequested)
        onLoadRequested (description);
}

void BrowserPanel::showPluginMenu (const juce::PluginDescription& description,
                                   juce::Point<int> screenPosition)
{
    if (filter == Filter::Favorites)
    {
        auto selected = selectedFavoritePlugins();
        if (selected.size() > 1)
        {
            showFavoriteSelectionMenu (selected, screenPosition);
            return;
        }
    }

    const bool favorite = isPluginFavorite (description);
    const int currentColor = pluginFavoriteColor (description);
    juce::PopupMenu colors;
    for (std::size_t color = 0; color < favoriteColorPalette::names.size(); ++color)
        colors.addItem (static_cast<int> (color + 1),
                        theme::ui (favoriteColorPalette::names[color]), true,
                        currentColor == static_cast<int> (color));

    juce::PopupMenu menu;
    menu.addSubMenu (theme::ui (favorite ? "Change Favorite Color" : "Add to Favorites"),
                     colors);
    if (favorite)
        menu.addItem (20, theme::ui ("Remove from Favorites"));

    juce::Component::SafePointer<BrowserPanel> safeThis (this);
    menu.showMenuAsync (
        juce::PopupMenu::Options().withTargetScreenArea (
            { screenPosition.x, screenPosition.y, 1, 1 }),
        [safeThis, description] (int result)
        {
            if (safeThis == nullptr)
                return;
            if (result >= 1 && result <= static_cast<int> (favoriteColorPalette::names.size()))
                safeThis->setPluginFavorite (description, result - 1);
            else if (result == 20)
                safeThis->removePluginFavorite (description);
        });
}

void BrowserPanel::showFavoriteSelectionMenu (
    const std::vector<juce::PluginDescription>& descriptions,
    juce::Point<int> screenPosition)
{
    const auto count = juce::String (static_cast<int> (descriptions.size()));
    juce::PopupMenu colors;
    for (std::size_t color = 0; color < favoriteColorPalette::names.size(); ++color)
        colors.addItem (static_cast<int> (color + 1),
                        theme::ui (favoriteColorPalette::names[color]));

    juce::PopupMenu menu;
    menu.addSubMenu (theme::ui ("Change color of ") + count + theme::ui (" favorites"), colors);
    menu.addItem (20, theme::ui ("Remove ") + count + theme::ui (" favorites"));

    juce::Component::SafePointer<BrowserPanel> safeThis (this);
    menu.showMenuAsync (
        juce::PopupMenu::Options().withTargetScreenArea (
            { screenPosition.x, screenPosition.y, 1, 1 }),
        [safeThis, descriptions] (int result)
        {
            if (safeThis == nullptr)
                return;
            if (result >= 1 && result <= static_cast<int> (favoriteColorPalette::names.size()))
                safeThis->setPluginFavorites (descriptions, result - 1);
            else if (result == 20)
                safeThis->removePluginFavorites (descriptions);
        });
}

std::vector<juce::PluginDescription> BrowserPanel::selectedFavoritePlugins() const
{
    std::vector<juce::PluginDescription> selected;
    for (int i = 0; i < tree->getNumSelectedItems(); ++i)
    {
        auto* item = dynamic_cast<TreeItem*> (tree->getSelectedItem (i));
        if (item != nullptr && item->isPlugin() && isPluginFavorite (item->plugin()))
            selected.push_back (item->plugin());
    }
    return selected;
}

bool BrowserPanel::isPluginFavorite (const juce::PluginDescription& description) const
{
    return favoritePluginColors.find (description.createIdentifierString()) != favoritePluginColors.end();
}

int BrowserPanel::pluginFavoriteColor (const juce::PluginDescription& description) const
{
    const auto favorite = favoritePluginColors.find (description.createIdentifierString());
    return favorite != favoritePluginColors.end() ? favorite->second : -1;
}

void BrowserPanel::togglePluginFavorite (const juce::PluginDescription& description)
{
    if (isPluginFavorite (description))
        removePluginFavorite (description);
    else
        setPluginFavorite (description, 4);
}

void BrowserPanel::setPluginFavorite (const juce::PluginDescription& description, int color)
{
    setPluginFavorites ({ description }, color);
}

void BrowserPanel::removePluginFavorite (const juce::PluginDescription& description)
{
    removePluginFavorites ({ description });
}

void BrowserPanel::setPluginFavorites (
    const std::vector<juce::PluginDescription>& descriptions, int color)
{
    if (color < 0 || color >= static_cast<int> (favoriteColorPalette::colors.size()))
        return;

    bool changed = false;
    for (const auto& description : descriptions)
    {
        const auto identifier = description.createIdentifierString();
        const auto current = favoritePluginColors.find (identifier);
        if (current == favoritePluginColors.end() || current->second != color)
        {
            favoritePluginColors[identifier] = color;
            changed = true;
        }
    }
    if (! changed)
        return;

    savePluginFavorites();
    refreshFavoriteTreeAfterChange (color);
}

void BrowserPanel::removePluginFavorites (
    const std::vector<juce::PluginDescription>& descriptions)
{
    bool changed = false;
    for (const auto& description : descriptions)
        changed = favoritePluginColors.erase (description.createIdentifierString()) > 0 || changed;
    if (! changed)
        return;

    savePluginFavorites();
    refreshFavoriteTreeAfterChange();
}

void BrowserPanel::refreshFavoriteTreeAfterChange (int colorToOpen)
{
    if (filter != Filter::Favorites)
    {
        tree->repaint();
        return;
    }

    favoriteTreeStateAfterRefresh = tree->getOpennessState (true);
    if (colorToOpen >= 0)
        favoriteColorsToOpenAfterRefresh.insert (colorToOpen);

    juce::Component::SafePointer<BrowserPanel> safeThis (this);
    juce::MessageManager::callAsync ([safeThis]
    {
        if (safeThis != nullptr && safeThis->filter == Filter::Favorites)
            safeThis->refresh();
    });
}

void BrowserPanel::loadPluginFavorites()
{
    favoritePluginColors.clear();
    if (pluginFavoriteSettings == nullptr)
        return;

    const auto xml = juce::parseXML (pluginFavoriteSettings->getValue ("pluginFavorites"));
    if (xml == nullptr || ! xml->hasTagName ("PluginFavorites"))
        return;

    const auto root = juce::ValueTree::fromXml (*xml);
    for (int i = 0; i < root.getNumChildren(); ++i)
    {
        const auto item = root.getChild (i);
        const auto identifier = item.getProperty ("identifier").toString();
        const int color = static_cast<int> (item.getProperty ("color", 4));
        if (identifier.isNotEmpty()
            && color >= 0 && color < static_cast<int> (favoriteColorPalette::colors.size()))
            favoritePluginColors[identifier] = color;
    }
}

void BrowserPanel::savePluginFavorites()
{
    if (pluginFavoriteSettings == nullptr)
        return;

    juce::ValueTree root ("PluginFavorites");
    for (const auto& [identifier, color] : favoritePluginColors)
    {
        juce::ValueTree item ("Plugin");
        item.setProperty ("identifier", identifier, nullptr);
        item.setProperty ("color", color, nullptr);
        root.appendChild (item, nullptr);
    }
    pluginFavoriteSettings->setValue ("pluginFavorites", root.toXmlString());
    pluginFavoriteSettings->saveIfNeeded();
}

void BrowserPanel::paint (juce::Graphics& g)
{
    theme::drawChromeSurface (g, getLocalBounds().toFloat(), theme::cardRadius, theme::panel());
}

void BrowserPanel::layoutNativeCards()
{
    const int contentWidth = std::max (1, toolsViewport.getWidth() - toolsViewport.getScrollBarThickness());
    const auto query = search.getText().trim();
    int y = 2;
    maXXXtudioDescription.setBounds ({});
    int visibleCount = 0;
    for (auto* card : { &drumRackCard, &sampleMasterCard, &utilityCard, &harmonicMasterCard,
                        &compMasterCard, &chainMasterCard, &chorusMasterCard, &eqMasterCard,
                        &delayMasterCard, &echoMasterCard, &reverbMasterCard, &scopeMasterCard,
                        &filterMasterCard, &meterMasterCard, &referenceCard })
    {
        const bool categoryMatch = selectedNativeCategory == NativeCategory::All
            || card->nativeCategory() == selectedNativeCategory;
        const bool textMatch = query.isEmpty()
            || card->getButtonText().containsIgnoreCase (query)
            || card->cardDetail().containsIgnoreCase (query)
            || card->cardBadge().containsIgnoreCase (query);
        const bool visible = showingMaXXXtudioTools && categoryMatch && textMatch;
        card->setVisible (visible);
        if (categoryMatch && textMatch)
        {
            card->setBounds (0, y, contentWidth, 44);
            y += 49;
            ++visibleCount;
        }
    }
    toolsContent.setSize (contentWidth, std::max (y, 1));
    if (showingMaXXXtudioTools)
    {
        const int totalPlugins = scanner.list().getTypes().size();
        status.setText (query.isEmpty() && selectedNativeCategory == NativeCategory::All
                            ? (juce::String (totalPlugins) + " plugins found")
                            : (juce::String (visibleCount) + " native tools found"),
                        juce::dontSendNotification);
    }
}

void BrowserPanel::resized()
{
    auto area = getLocalBounds().reduced (8);
    search.setBounds (area.removeFromTop (28));
    area.removeFromTop (6);
    auto tabs = area.removeFromTop (22);

    if (showingMaXXXtudioTools)
    {
        const std::array<CategoryPillButton*, 6> pills {
            &nativeFilterAll, &nativeFilterInst, &nativeFilterDyn,
            &nativeFilterEq, &nativeFilterSpace, &nativeFilterMeter
        };
        const int gap = 4;
        const int totalGap = gap * 5;
        const int availW = std::max (60, tabs.getWidth() - totalGap);
        const std::array<int, 6> weights { 14, 16, 15, 13, 21, 21 };
        int x = tabs.getX();
        for (int i = 0; i < 6; ++i)
        {
            const int pw = (i == 5) ? (tabs.getRight() - x) : (availW * weights[static_cast<std::size_t> (i)]) / 100;
            pills[static_cast<std::size_t> (i)]->setBounds (x, tabs.getY(), pw, tabs.getHeight());
            x += pw + gap;
        }
        area.removeFromTop (6);
        status.setBounds (area.removeFromBottom (20));
        toolsViewport.setBounds (area);
        layoutNativeCards();
    }
    else
    {
        toolsViewport.setBounds ({});
        const bool compactFilters = tabs.getWidth() < 360;
        instrumentsButton.setButtonText (compactFilters ? "Inst." : "Instruments");
        effectsButton.setButtonText (compactFilters ? "FX" : "Effects");
        favoritesButton.setButtonText (compactFilters ? "Fav." : "Favorites");
        const int gap = 3;
        const int buttonWidth = (tabs.getWidth() - gap * 3) / 4;
        allButton.setBounds (tabs.removeFromLeft (buttonWidth));
        tabs.removeFromLeft (gap);
        instrumentsButton.setBounds (tabs.removeFromLeft (buttonWidth));
        tabs.removeFromLeft (gap);
        effectsButton.setBounds (tabs.removeFromLeft (buttonWidth));
        tabs.removeFromLeft (gap);
        favoritesButton.setBounds (tabs);
        area.removeFromTop (6);
        status.setBounds (area.removeFromBottom (20));
        tree->setBounds (area);
    }

    if (showingMaXXXtudioTools)
        tree->setBounds ({});
}
