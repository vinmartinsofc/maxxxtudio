#include "Icons.h"
#include <BinaryData.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>

namespace icons
{
namespace
{
constexpr std::array<const char*, 44> resourceNames
{
    "play_svg", "pause_svg", "stop_svg", "record_svg", "rewind_svg", "fastforward_svg",
    "loop_svg", "metronome_svg", "pointer_svg", "pencil_svg", "eraser_svg", "cut_svg",
    "copy_svg", "move_svg", "selectregion_svg", "split_svg", "mixer_svg", "volume_svg",
    "mute_svg", "pan_svg", "levelmeter_svg", "automation_svg", "keyboard_svg", "waveform_svg",
    "fadein_svg", "fadeout_svg", "resize_svg", "computerkeyboard_svg", "pianoroll_svg",
    "openwindow_svg", "power_svg", "close_svg", "folder_svg", "settings_svg",
    "audiofile_svg", "favorites_svg", "plugins_svg", "vst_svg", "cpu_svg", "follow_svg",
    "zoomin_svg", "zoomout_svg", "spectrum_svg", "eqcurve_svg"
};

using CacheKey = std::tuple<Icon, std::uint32_t, int>;

std::map<CacheKey, std::unique_ptr<juce::Drawable>>& cache()
{
    static std::map<CacheKey, std::unique_ptr<juce::Drawable>> drawables;
    return drawables;
}

void replaceAll (std::string& text, const std::string& from, const std::string& to)
{
    std::size_t position = 0;
    while ((position = text.find (from, position)) != std::string::npos)
    {
        text.replace (position, from.size(), to);
        position += to.size();
    }
}

juce::Path makeSettingsPath()
{
    juce::Path path;
    constexpr auto centre = 12.0f;
    constexpr auto innerRadius = 7.4f;
    constexpr auto outerRadius = 9.2f;
    constexpr auto pointsPerTooth = 4;
    constexpr auto toothCount = 8;

    for (int point = 0; point < pointsPerTooth * toothCount; ++point)
    {
        const auto angle = -juce::MathConstants<float>::halfPi
            + juce::MathConstants<float>::twoPi * static_cast<float> (point)
                / static_cast<float> (pointsPerTooth * toothCount);
        const auto step = point % pointsPerTooth;
        const auto radius = step == 1 || step == 2 ? outerRadius : innerRadius;
        const juce::Point<float> position (centre + std::cos (angle) * radius,
                                           centre + std::sin (angle) * radius);
        if (point == 0)
            path.startNewSubPath (position);
        else
            path.lineTo (position);
    }

    path.closeSubPath();
    path.addEllipse (8.5f, 8.5f, 7.0f, 7.0f);
    return path;
}

juce::Path makeStarPath()
{
    juce::Path path;
    constexpr auto centre = 12.0f;
    constexpr auto outerRadius = 9.0f;
    constexpr auto innerRadius = 4.1f;

    for (int point = 0; point < 10; ++point)
    {
        const auto angle = -juce::MathConstants<float>::halfPi
            + juce::MathConstants<float>::twoPi * static_cast<float> (point) / 10.0f;
        const auto radius = point % 2 == 0 ? outerRadius : innerRadius;
        const juce::Point<float> position (centre + std::cos (angle) * radius,
                                           centre + std::sin (angle) * radius);
        if (point == 0)
            path.startNewSubPath (position);
        else
            path.lineTo (position);
    }

    path.closeSubPath();
    return path;
}

juce::Path scaleToBounds (juce::Path path, juce::Rectangle<float> bounds)
{
    const auto scale = std::min (bounds.getWidth(), bounds.getHeight()) / 24.0f;
    const auto offsetX = bounds.getCentreX() - 12.0f * scale;
    const auto offsetY = bounds.getCentreY() - 12.0f * scale;
    path.applyTransform (juce::AffineTransform::scale (scale).translated (offsetX, offsetY));
    return path;
}

void strokeIconPath (juce::Graphics& graphics, const juce::Path& path,
                     juce::Colour colour, float thickness)
{
    graphics.setColour (colour);
    graphics.strokePath (path, juce::PathStrokeType (
        thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void fillIconPath (juce::Graphics& graphics, const juce::Path& path, juce::Colour colour,
                   float edgeThickness)
{
    graphics.setColour (colour);
    graphics.fillPath (path);
    graphics.strokePath (path, juce::PathStrokeType (
        edgeThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
}

const juce::Drawable* get (Icon icon, juce::Colour colour, int size)
{
    const auto index = static_cast<std::size_t> (icon);
    if (index >= resourceNames.size())
        return nullptr;

    size = std::max (1, size);
    const CacheKey key { icon, colour.getARGB(), size };
    auto& drawables = cache();
    if (const auto found = drawables.find (key); found != drawables.end())
        return found->second.get();

    int dataSize = 0;
    const auto* data = BinaryData::getNamedResource (resourceNames[index], dataSize);
    if (data == nullptr || dataSize <= 0)
        return nullptr;
    std::string svg (data, static_cast<std::size_t> (dataSize));
    replaceAll (svg, "currentColor", "#" + colour.toDisplayString (false).toStdString());
    auto drawable = juce::Drawable::createFromImageData (svg.data(), svg.size());
    if (drawable == nullptr)
        return nullptr;

    const auto* result = drawable.get();
    drawables.emplace (key, std::move (drawable));
    return result;
}

juce::Image appIcon()
{
    int dataSize = 0;
    const auto* data = BinaryData::getNamedResource ("maxxxtudio_png", dataSize);
    if (data == nullptr || dataSize <= 0)
        return {};

    auto image = juce::ImageFileFormat::loadFrom (data, static_cast<std::size_t> (dataSize));
    return image;
}

juce::Path getPath (IconId id)
{
    juce::Path path;
    switch (id)
    {
        case IconId::ProjectMenu:
            path.startNewSubPath (5.5f, 3.5f);
            path.lineTo (14.5f, 3.5f);
            path.lineTo (18.5f, 7.5f);
            path.lineTo (18.5f, 20.5f);
            path.lineTo (5.5f, 20.5f);
            path.closeSubPath();
            path.startNewSubPath (14.5f, 3.5f);
            path.lineTo (14.5f, 7.5f);
            path.lineTo (18.5f, 7.5f);
            path.startNewSubPath (8.0f, 10.5f);
            path.lineTo (15.5f, 10.5f);
            path.startNewSubPath (8.0f, 13.5f);
            path.lineTo (14.0f, 13.5f);
            path.startNewSubPath (14.0f, 16.0f);
            path.lineTo (16.0f, 18.0f);
            path.lineTo (18.0f, 16.0f);
            break;

        case IconId::Settings:
            return makeSettingsPath();

        case IconId::Follow:
            path.startNewSubPath (7.0f, 8.0f);
            path.lineTo (7.0f, 21.0f);
            path.startNewSubPath (13.5f, 9.5f);
            path.lineTo (17.0f, 12.0f);
            path.lineTo (13.5f, 14.5f);
            break;

        case IconId::MidiKeyboard:
            path.addRoundedRectangle (2.5f, 7.0f, 19.0f, 14.0f, 1.8f);
            for (const auto x : { 7.25f, 12.0f, 16.75f })
            {
                path.startNewSubPath (x, 8.0f);
                path.lineTo (x, 20.0f);
            }
            break;

        case IconId::PianoRoll:
            path.addRoundedRectangle (2.5f, 2.5f, 19.0f, 19.0f, 1.7f);
            path.startNewSubPath (7.0f, 3.0f);
            path.lineTo (7.0f, 21.0f);
            for (const auto y : { 7.0f, 10.5f, 14.0f, 17.5f })
            {
                path.startNewSubPath (7.5f, y);
                path.lineTo (21.0f, y);
            }
            break;

        case IconId::Favorites:
            return makeStarPath();

        case IconId::FileBrowser:
            path.startNewSubPath (3.0f, 8.0f);
            path.lineTo (3.0f, 20.5f);
            path.lineTo (21.0f, 20.5f);
            path.lineTo (21.0f, 9.0f);
            path.lineTo (12.0f, 9.0f);
            path.lineTo (10.0f, 6.0f);
            path.lineTo (4.0f, 6.0f);
            path.closeSubPath();
            path.startNewSubPath (11.0f, 10.5f);
            path.lineTo (11.0f, 17.5f);
            path.startNewSubPath (11.0f, 12.5f);
            path.lineTo (16.0f, 12.5f);
            path.startNewSubPath (11.0f, 16.0f);
            path.lineTo (16.0f, 16.0f);
            break;

        case IconId::VstPlugins:
            path.addRoundedRectangle (7.0f, 9.0f, 10.0f, 7.0f, 1.7f);
            path.startNewSubPath (9.5f, 4.0f);
            path.lineTo (9.5f, 9.0f);
            path.startNewSubPath (14.5f, 4.0f);
            path.lineTo (14.5f, 9.0f);
            path.startNewSubPath (12.0f, 16.0f);
            path.lineTo (12.0f, 18.0f);
            path.cubicTo (12.0f, 21.0f, 20.0f, 21.0f, 20.0f, 17.5f);
            break;

        case IconId::Rewind:
            path.startNewSubPath (2.5f, 12.0f);
            path.lineTo (10.3f, 6.4f);
            path.lineTo (10.3f, 17.6f);
            path.closeSubPath();
            path.startNewSubPath (12.6f, 12.0f);
            path.lineTo (20.4f, 6.4f);
            path.lineTo (20.4f, 17.6f);
            path.closeSubPath();
            break;

        case IconId::Forward:
            path.startNewSubPath (21.5f, 12.0f);
            path.lineTo (13.7f, 6.4f);
            path.lineTo (13.7f, 17.6f);
            path.closeSubPath();
            path.startNewSubPath (11.4f, 12.0f);
            path.lineTo (3.6f, 6.4f);
            path.lineTo (3.6f, 17.6f);
            path.closeSubPath();
            break;

        case IconId::Play:
            path.startNewSubPath (8.0f, 5.5f);
            path.lineTo (19.0f, 12.0f);
            path.lineTo (8.0f, 18.5f);
            path.closeSubPath();
            break;

        case IconId::Pause:
            path.addRoundedRectangle (7.0f, 5.5f, 4.0f, 13.0f, 1.0f);
            path.addRoundedRectangle (13.0f, 5.5f, 4.0f, 13.0f, 1.0f);
            break;

        case IconId::Record:
            path.addEllipse (5.5f, 5.5f, 13.0f, 13.0f);
            break;

        case IconId::Stop:
            path.addRoundedRectangle (5.85f, 5.85f, 12.3f, 12.3f, 2.7f);
            break;

        case IconId::Loop:
            path.startNewSubPath (4.5f, 11.5f);
            path.cubicTo (4.5f, 9.0f, 6.5f, 7.0f, 9.0f, 7.0f);
            path.lineTo (19.5f, 7.0f);
            path.startNewSubPath (16.5f, 4.0f);
            path.lineTo (19.5f, 7.0f);
            path.lineTo (16.5f, 10.0f);
            path.startNewSubPath (19.5f, 12.5f);
            path.cubicTo (19.5f, 15.0f, 17.5f, 17.0f, 15.0f, 17.0f);
            path.lineTo (4.5f, 17.0f);
            path.startNewSubPath (7.5f, 14.0f);
            path.lineTo (4.5f, 17.0f);
            path.lineTo (7.5f, 20.0f);
            break;

        case IconId::Metronome:
            path.startNewSubPath (7.5f, 20.5f);
            path.lineTo (9.8f, 4.5f);
            path.lineTo (14.2f, 4.5f);
            path.lineTo (16.5f, 20.5f);
            path.closeSubPath();
            path.startNewSubPath (12.0f, 16.5f);
            path.lineTo (15.5f, 8.0f);
            break;

        case IconId::Cpu:
            path.addRoundedRectangle (5.5f, 5.5f, 13.0f, 13.0f, 3.0f);
            for (const auto y : { 9.5f, 14.5f })
            {
                path.startNewSubPath (2.5f, y);
                path.lineTo (5.5f, y);
                path.startNewSubPath (18.5f, y);
                path.lineTo (21.5f, y);
            }
            for (const auto x : { 9.5f, 14.5f })
            {
                path.startNewSubPath (x, 2.5f);
                path.lineTo (x, 5.5f);
                path.startNewSubPath (x, 18.5f);
                path.lineTo (x, 21.5f);
            }
            break;

        case IconId::ChevronDown:
            path.startNewSubPath (6.5f, 9.5f);
            path.lineTo (12.0f, 15.0f);
            path.lineTo (17.5f, 9.5f);
            break;

        case IconId::ChevronLeft:
            path.startNewSubPath (14.5f, 6.5f);
            path.lineTo (9.0f, 12.0f);
            path.lineTo (14.5f, 17.5f);
            break;

        case IconId::ChevronRight:
            path.startNewSubPath (9.5f, 6.5f);
            path.lineTo (15.0f, 12.0f);
            path.lineTo (9.5f, 17.5f);
            break;

        case IconId::Plus:
            path.startNewSubPath (12.0f, 5.5f);
            path.lineTo (12.0f, 18.5f);
            path.startNewSubPath (5.5f, 12.0f);
            path.lineTo (18.5f, 12.0f);
            break;
    }

    return path;
}

void draw (juce::Graphics& graphics, IconId id, juce::Rectangle<float> bounds,
           juce::Colour stroke, juce::Colour accent, bool active)
{
    const auto scale = std::min (bounds.getWidth(), bounds.getHeight()) / 24.0f;
    if (scale <= 0.0f)
        return;

    const auto scaled = [] (juce::Path path, float iconScale, juce::Rectangle<float> area)
    {
        const auto offsetX = area.getCentreX() - 12.0f * iconScale;
        const auto offsetY = area.getCentreY() - 12.0f * iconScale;
        path.applyTransform (juce::AffineTransform::scale (iconScale).translated (offsetX, offsetY));
        return path;
    };
    const auto path = scaled (getPath (id), scale, bounds);
    const auto lineWidth = std::max ((id == IconId::Cpu ? 2.2f : 1.75f) * scale, 1.25f);

    switch (id)
    {
        case IconId::ProjectMenu:
        case IconId::Settings:
        case IconId::FileBrowser:
        case IconId::VstPlugins:
        case IconId::Loop:
        case IconId::ChevronDown:
        case IconId::ChevronLeft:
        case IconId::ChevronRight:
        case IconId::Plus:
            strokeIconPath (graphics, path, stroke, lineWidth);
            if (id == IconId::FileBrowser)
            {
                const auto marker = scaled ([] {
                    juce::Path shape;
                    shape.addEllipse (9.9f, 11.4f, 2.2f, 2.2f);
                    shape.addEllipse (14.9f, 11.4f, 2.2f, 2.2f);
                    shape.addEllipse (14.9f, 14.9f, 2.2f, 2.2f);
                    return shape;
                }(), scale, bounds);
                graphics.setColour (stroke);
                graphics.fillPath (marker);
            }
            break;

        case IconId::Follow:
        {
            juce::Path playhead;
            playhead.startNewSubPath (7.0f, 8.0f);
            playhead.lineTo (7.0f, 21.0f);
            strokeIconPath (graphics, scaled (playhead, scale, bounds), stroke, lineWidth);

            juce::Path triangle;
            triangle.startNewSubPath (7.0f, 3.0f);
            triangle.lineTo (3.5f, 8.0f);
            triangle.lineTo (10.5f, 8.0f);
            triangle.closeSubPath();
            const auto followColour = active ? accent : stroke;
            fillIconPath (graphics, scaled (triangle, scale, bounds), followColour, lineWidth);

            juce::Path chevron;
            chevron.startNewSubPath (13.5f, 9.5f);
            chevron.lineTo (17.0f, 12.0f);
            chevron.lineTo (13.5f, 14.5f);
            strokeIconPath (graphics, scaled (chevron, scale, bounds), followColour, lineWidth);
            break;
        }

        case IconId::MidiKeyboard:
        {
            strokeIconPath (graphics, path, stroke, lineWidth);
            juce::Path blackKeys;
            blackKeys.addRoundedRectangle (7.6f, 7.3f, 2.2f, 5.8f, 0.65f);
            blackKeys.addRoundedRectangle (14.3f, 7.3f, 2.2f, 5.8f, 0.65f);
            graphics.setColour (stroke);
            graphics.fillPath (scaled (blackKeys, scale, bounds));

            const auto ledCentre = juce::Point<float> (19.0f, 4.0f);
            if (active)
            {
                juce::Path halo;
                halo.addEllipse (ledCentre.x - 2.2f, ledCentre.y - 2.2f, 4.4f, 4.4f);
                graphics.setColour (accent.withAlpha (0.18f));
                graphics.fillPath (scaled (halo, scale, bounds));
            }
            juce::Path led;
            led.addEllipse (ledCentre.x - 1.0f, ledCentre.y - 1.0f, 2.0f, 2.0f);
            graphics.setColour (active ? accent : stroke);
            graphics.fillPath (scaled (led, scale, bounds));
            break;
        }

        case IconId::PianoRoll:
        {
            strokeIconPath (graphics, path, stroke, lineWidth);
            juce::Path notes;
            notes.addRoundedRectangle (9.0f, 16.2f, 4.0f, 1.8f, 0.55f);
            notes.addRoundedRectangle (13.4f, 12.7f, 4.5f, 1.8f, 0.55f);
            notes.addRoundedRectangle (17.4f, 9.2f, 3.0f, 1.8f, 0.55f);
            graphics.setColour (stroke);
            graphics.fillPath (scaled (notes, scale, bounds));
            break;
        }

        case IconId::Favorites:
            if (active)
            {
                graphics.setColour (accent);
                graphics.fillPath (path);
            }
            else
            {
                strokeIconPath (graphics, path, stroke, lineWidth);
            }
            break;

        case IconId::Rewind:
        case IconId::Forward:
        case IconId::Play:
        case IconId::Pause:
        case IconId::Stop:
            fillIconPath (graphics, path, stroke, lineWidth);
            break;

        case IconId::Record:
            if (active)
            {
                juce::Path ring;
                ring.addEllipse (2.5f, 2.5f, 19.0f, 19.0f);
                strokeIconPath (graphics, scaled (ring, scale, bounds),
                                stroke.withAlpha (0.45f), lineWidth);
            }
            graphics.setColour (stroke);
            graphics.fillPath (path);
            break;

        case IconId::Metronome:
        {
            strokeIconPath (graphics, path, stroke, lineWidth);
            juce::Path weight;
            weight.addEllipse (13.1f, 9.6f, 2.4f, 2.4f);
            graphics.setColour (stroke);
            graphics.fillPath (scaled (weight, scale, bounds));
            break;
        }

        case IconId::Cpu:
        {
            strokeIconPath (graphics, path, stroke, lineWidth);
            juce::Path core;
            core.addRoundedRectangle (9.5f, 9.5f, 5.0f, 5.0f, 1.0f);
            strokeIconPath (graphics, scaled (core, scale, bounds), stroke, lineWidth);
            break;
        }
    }
}
}
