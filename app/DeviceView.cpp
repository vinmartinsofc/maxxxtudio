#include "DeviceView.h"
#include "IconActionButton.h"
#include "Icons.h"
#include "MxTactileKnobPainter.h"
#include "PeakReadoutPill.h"
#include "ScopeWaveformPainter.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
float readParamNormalized (const DeviceParameterBridge& bridge, const juce::String& paramId,
                           float fallback = 0.0f)
{
    return bridge.getNormalized ? bridge.getNormalized (paramId, fallback) : fallback;
}

bool isNativeIdentifier (const juce::String& id)
{
    return id.startsWith ("MaXXXtudio.");
}

struct SecondaryKnobSpec
{
    const char* id;
    const char* label;
    bool bipolar = false;
};

struct SecondaryToggleSpec
{
    const char* id;
    const char* label;
};

const std::vector<SecondaryKnobSpec>& nativeSecondaryKnobs (const juce::String& id)
{
    static const std::vector<SecondaryKnobSpec> compSpecs {
        { "knee", "Knee", false },
        { "mix", "Mix", false },
        { "makeup", "Makeup", false }
    };
    static const std::vector<SecondaryKnobSpec> filterSpecs {
        { "gain", "Shelf", true },
        { "output_gain_db", "Out", true }
    };
    static const std::vector<SecondaryKnobSpec> reverbSpecs {
        { "predelay_ms", "PreDly", false },
        { "damping", "Damp", false },
        { "width", "Width", false }
    };
    static const std::vector<SecondaryKnobSpec> delaySpecs {
        { "delay_right_ms", "Time R", false },
        { "hp_hz", "HPF", false },
        { "lp_hz", "LPF", false },
        { "mod_depth", "Mod", false },
        { "output_db", "Out", true }
    };
    static const std::vector<SecondaryKnobSpec> echoSpecs {
        { "saturation", "Sat", false },
        { "low_cut_hz", "LCut", false },
        { "high_cut_hz", "HCut", false },
        { "width", "Width", false },
        { "wobble_depth_ms", "Wobble", false },
        { "diffusion_amount", "Diff", false }
    };
    static const std::vector<SecondaryKnobSpec> chorusSpecs {
        { "delay", "Delay", false },
        { "width", "Width", false },
        { "feedback", "Fback", false }
    };
    static const std::vector<SecondaryKnobSpec> chainSpecs {
        { "low_freq", "Low Hz", false },
        { "high_freq", "High Hz", false }
    };
    static const std::vector<SecondaryKnobSpec> utilitySpecs {
        { "pan_amount", "PanAmt", false },
        { "pan_rate", "Rate", false },
        { "pan_phase", "Phase", false }
    };
    static const std::vector<SecondaryKnobSpec> sampleMasterSpecs {
        { "attack_ms", "Attack", false },
        { "decay_ms", "Decay", false },
        { "sustain", "Sustain", false },
        { "release_ms", "Release", false },
        { "filter_cutoff", "Cutoff", false },
        { "filter_res", "Res", false }
    };
    static const std::vector<SecondaryKnobSpec> emptySpecs;

    if (id == AudioEngine::sampleMasterPluginIdentifier)  return sampleMasterSpecs;

    if (id == AudioEngine::compMasterPluginIdentifier)    return compSpecs;
    if (id == AudioEngine::filterMasterPluginIdentifier)  return filterSpecs;
    if (id == AudioEngine::reverbMasterPluginIdentifier)  return reverbSpecs;
    if (id == AudioEngine::delayMasterPluginIdentifier)   return delaySpecs;
    if (id == AudioEngine::echoMasterPluginIdentifier)    return echoSpecs;
    if (id == AudioEngine::chorusMasterPluginIdentifier)  return chorusSpecs;
    if (id == AudioEngine::chainMasterPluginIdentifier)   return chainSpecs;
    if (id == AudioEngine::utilityPluginIdentifier)       return utilitySpecs;
    return emptySpecs;
}

const std::vector<SecondaryToggleSpec>& nativeSecondaryToggles (const juce::String& id)
{
    static const std::vector<SecondaryToggleSpec> utilityToggles {
        { "mono", "Mono" },
        { "bass_mono", "Bass M" },
        { "invert_phase", "Phase" }
    };
    static const std::vector<SecondaryToggleSpec> chainToggles {
        { "band_enabled", "Band" }
    };
    static const std::vector<SecondaryToggleSpec> sampleMasterToggles {
        { "scale_lock", "Scale" },
        { "loop_enabled", "Loop" },
        { "reverse", "Rev" },
        { "filter_enabled", "Filter" }
    };
    static const std::vector<SecondaryToggleSpec> emptyToggles;
    if (id == AudioEngine::sampleMasterPluginIdentifier)
        return sampleMasterToggles;
    if (id == AudioEngine::utilityPluginIdentifier)
        return utilityToggles;
    if (id == AudioEngine::chainMasterPluginIdentifier)
        return chainToggles;
    return emptyToggles;
}

class DevicePinStore final
{
public:
    static constexpr int maxPinnedCount = 8;

    static std::vector<juce::String> loadPinnedIds (const juce::String& pluginIdentifier)
    {
        if (pluginIdentifier.isEmpty())
            return {};
        auto& map = ensureLoaded();
        const auto it = map.find (pluginIdentifier);
        return it != map.end() ? it->second : std::vector<juce::String> {};
    }

    static void savePinnedIds (const juce::String& pluginIdentifier, const std::vector<juce::String>& ids)
    {
        if (pluginIdentifier.isEmpty())
            return;
        auto& map = ensureLoaded();
        if (ids.empty())
            map.erase (pluginIdentifier);
        else
            map[pluginIdentifier] = ids;

        auto root = std::make_unique<juce::DynamicObject>();
        for (const auto& [key, list] : map)
        {
            juce::Array<juce::var> array;
            for (const auto& item : list)
                array.add (item);
            root->setProperty (key, array);
        }
        const auto file = storeFile();
        file.getParentDirectory().createDirectory();
        file.replaceWithText (juce::JSON::toString (juce::var (root.release()), true));
    }

private:
    static juce::File storeFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("MaXXXtudio")
            .getChildFile ("device_pinned_parameters.json");
    }

    static std::map<juce::String, std::vector<juce::String>>& ensureLoaded()
    {
        static bool initialized = false;
        static std::map<juce::String, std::vector<juce::String>> entries;
        if (initialized)
            return entries;
        initialized = true;
        const auto file = storeFile();
        if (! file.existsAsFile())
            return entries;
        const auto parsed = juce::JSON::parse (file);
        if (const auto* obj = parsed.getDynamicObject())
        {
            for (const auto& prop : obj->getProperties())
            {
                if (! prop.value.isArray())
                    continue;
                std::vector<juce::String> ids;
                for (const auto& elem : *prop.value.getArray())
                    if (elem.toString().isNotEmpty()
                        && std::find (ids.begin(), ids.end(), elem.toString()) == ids.end()
                        && static_cast<int> (ids.size()) < maxPinnedCount)
                        ids.push_back (elem.toString());
                if (! ids.empty())
                    entries[prop.name.toString()] = std::move (ids);
            }
        }
        return entries;
    }
};

class MiniTextBadgeButton final : public juce::TextButton
{
public:
    enum class Style { Header, Segment, Pager, ActionWarm };

    MiniTextBadgeButton (juce::String text, Style styleToUse, juce::String tooltip = {})
        : juce::TextButton (text), style (styleToUse)
    {
        if (tooltip.isNotEmpty())
            setTooltip (tooltip);
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool toggled = getToggleState();

        juce::Colour bg = theme::control();
        juce::Colour border = theme::ThemeColors::border_subtle;
        juce::Colour fg = theme::textDim();

        if (style == Style::Segment)
        {
            bg = toggled ? theme::panelLight().brighter (0.14f) : juce::Colours::transparentBlack;
            border = toggled ? theme::ThemeColors::border_subtle : juce::Colours::transparentBlack;
            fg = toggled ? theme::text() : (over ? theme::text() : theme::textDim());
        }
        else if (style == Style::ActionWarm)
        {
            bg = toggled ? theme::warning().withAlpha (0.24f) : (over ? theme::hover() : theme::control());
            border = toggled ? theme::warning().withAlpha (0.85f) : theme::ThemeColors::border_subtle;
            fg = toggled ? theme::warning().brighter (0.35f) : (over ? theme::text() : theme::textDim());
        }
        else if (style == Style::Header)
        {
            bg = toggled ? theme::accent().withAlpha (0.22f)
               : down ? theme::pressed()
               : over ? theme::hover() : theme::control().withAlpha (0.72f);
            border = toggled ? theme::accent().withAlpha (0.8f) : theme::ThemeColors::border_subtle;
            fg = toggled ? theme::accent().brighter (0.35f) : (over ? theme::text() : theme::textDim());
        }
        else // Pager
        {
            bg = down ? theme::pressed() : (over ? theme::hover() : theme::control());
            fg = over ? theme::text() : theme::textDim();
        }

        if (! bg.isTransparent())
        {
            g.setColour (bg);
            g.fillRoundedRectangle (b, 4.0f);
        }
        if (! border.isTransparent())
        {
            g.setColour (border);
            g.drawRoundedRectangle (b, 4.0f, 1.0f);
        }
        g.setColour (fg);
        g.setFont (theme::fontOptions (style == Style::Pager ? 10.0f : 10.5f,
                                        toggled ? juce::Font::bold : juce::Font::plain));
        g.drawText (getButtonText(), b.toNearestInt(), juce::Justification::centred, false);
    }

private:
    Style style;
};

class MiniUnpinBadgeButton final : public juce::TextButton
{
public:
    MiniUnpinBadgeButton()
        : juce::TextButton ("x")
    {
        setTooltip ("Remove parameter from device card");
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (down ? juce::Colour (0xff7f1d1d) : over ? juce::Colour (0xff991b1b) : juce::Colour (0xff451a1a));
        g.fillEllipse (b);
        g.setColour (juce::Colour (0xfff87171));
        g.drawEllipse (b, 1.0f);
        g.setColour (juce::Colour (0xfffecaca));
        g.setFont (theme::fontOptions (9.5f, juce::Font::bold));
        g.drawText ("x", b.toNearestInt(), juce::Justification::centred, false);
    }
};

class EmptyPinSlotButton final : public juce::TextButton
{
public:
    EmptyPinSlotButton()
        : juce::TextButton ("+")
    {
        setTooltip ("Click to choose and pin a parameter to this slot");
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (3.0f);
        const auto strokeColour = (over || down) ? theme::accent() : theme::ThemeColors::border_subtle;
        g.setColour (over ? theme::accent().withAlpha (0.08f) : theme::background().withAlpha (0.28f));
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (strokeColour);
        juce::Path borderPath;
        borderPath.addRoundedRectangle (b, 5.0f);
        const float dashes[] { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (borderPath, borderPath, dashes, 2);
        g.fillPath (borderPath);
        g.setColour ((over || down) ? theme::accent() : theme::textDim().withAlpha (0.65f));
        g.setFont (theme::fontOptions (14.0f, juce::Font::bold));
        g.drawText ("+", b.toNearestInt(), juce::Justification::centred, false);
    }
};

class ParameterPickerPopup final : public juce::Component,
                                   private juce::ListBoxModel,
                                   private juce::TextEditor::Listener
{
public:
    ParameterPickerPopup (std::vector<DeviceInfo::Parameter> parameters,
                          std::vector<juce::String> pinnedParameterIds,
                          DeviceParameterBridge paramBridge,
                          bool pinFull,
                          std::function<void (const juce::String& parameterId, bool alreadyPinned)> onPicked)
        : allParameters (std::move (parameters)),
          pinnedIds (std::move (pinnedParameterIds)),
          bridge (std::move (paramBridge)),
          pinsFull (pinFull),
          pickedCallback (std::move (onPicked))
    {
        setSize (276, 286);
        addAndMakeVisible (searchBox);
        searchBox.setTextToShowWhenEmpty ("Search parameter...", theme::textDim());
        searchBox.setColour (juce::TextEditor::backgroundColourId, theme::background());
        searchBox.setColour (juce::TextEditor::textColourId, theme::text());
        searchBox.setColour (juce::TextEditor::outlineColourId, theme::ThemeColors::border_subtle);
        searchBox.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
        searchBox.addListener (this);

        addAndMakeVisible (hintLabel);
        hintLabel.setFont (theme::fontOptions (10.0f));
        hintLabel.setColour (juce::Label::textColourId, theme::textDim());
        hintLabel.setText (pinsFull
            ? "Click to jump to bank or unpin (*) before pinning a new one."
            : "Click a parameter to pin or open it on the device card.",
            juce::dontSendNotification);

        addAndMakeVisible (listBox);
        listBox.setModel (this);
        listBox.setRowHeight (24);
        listBox.setColour (juce::ListBox::backgroundColourId, theme::background().darker (0.12f));
        listBox.setColour (juce::ListBox::outlineColourId, theme::ThemeColors::border_subtle);
        listBox.setOutlineThickness (1);
        rebuildFilter();
    }

    ~ParameterPickerPopup() override { searchBox.removeListener (this); }

    void parentHierarchyChanged() override
    {
        if (isShowing())
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::TextEditor> (&searchBox)]
            {
                if (safe != nullptr && safe->isShowing())
                    safe->grabKeyboardFocus();
            });
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::panel());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (8);
        searchBox.setBounds (b.removeFromTop (24));
        b.removeFromTop (4);
        hintLabel.setBounds (b.removeFromTop (15));
        b.removeFromTop (4);
        listBox.setBounds (b);
    }

private:
    void textEditorTextChanged (juce::TextEditor&) override { rebuildFilter(); }

    void rebuildFilter()
    {
        const auto query = searchBox.getText().trim().toLowerCase();
        filtered.clear();
        for (const auto& p : allParameters)
            if (query.isEmpty() || p.name.toLowerCase().contains (query) || p.id.toLowerCase().contains (query))
                filtered.push_back (p);
        listBox.updateContent();
        listBox.repaint();
    }

    int getNumRows() override { return static_cast<int> (filtered.size()); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (row < 0 || row >= static_cast<int> (filtered.size()))
            return;
        const auto& param = filtered[static_cast<std::size_t> (row)];
        const bool isPinned = std::find (pinnedIds.begin(), pinnedIds.end(), param.id) != pinnedIds.end();
        if (selected)
        {
            g.setColour (theme::accent().withAlpha (0.20f));
            g.fillRect (0, 0, width, height);
        }
        else if (row % 2 == 1)
        {
            g.setColour (theme::panelLight().withAlpha (0.24f));
            g.fillRect (0, 0, width, height);
        }

        const auto valueText = bridge.getValueText ? bridge.getValueText (param.id) : juce::String();
        g.setColour (isPinned ? theme::warning().brighter (0.2f) : theme::text());
        g.setFont (theme::fontOptions (11.0f, isPinned ? juce::Font::bold : juce::Font::plain));
        g.drawText ((isPinned ? "* " : "") + param.name, 8, 0, width - 82, height,
                    juce::Justification::centredLeft, true);

        g.setColour (theme::textDim());
        g.setFont (theme::fontOptions (10.0f));
        g.drawText (valueText, width - 78, 0, 70, height, juce::Justification::centredRight, true);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row < 0 || row >= static_cast<int> (filtered.size()))
            return;
        const auto& param = filtered[static_cast<std::size_t> (row)];
        const bool isPinned = std::find (pinnedIds.begin(), pinnedIds.end(), param.id) != pinnedIds.end();
        if (pickedCallback)
            pickedCallback (param.id, isPinned);
        if (auto* callout = findParentComponentOfClass<juce::CallOutBox>())
            callout->dismiss();
    }

    std::vector<DeviceInfo::Parameter> allParameters, filtered;
    std::vector<juce::String> pinnedIds;
    DeviceParameterBridge bridge;
    bool pinsFull = false;
    std::function<void (const juce::String&, bool)> pickedCallback;
    juce::TextEditor searchBox;
    juce::Label hintLabel;
    juce::ListBox listBox;
};

juce::Colour precisionCurveAccent()
{
    return juce::Colour (0xff38bdf8);
}

void drawPrecisionDeviceMeter (juce::Graphics& g, juce::Rectangle<float> bounds, float amount)
{
    if (bounds.isEmpty())
        return;

    const float clamped = juce::jlimit (0.0f, 1.0f, amount);
    const bool overZeroDb = amount > 1.0f;
    const int segmentCount = std::clamp (static_cast<int> (bounds.getHeight() / 3.2f), 10, 24);
    constexpr float gap = 1.0f;
    const float segH = std::max (1.2f, (bounds.getHeight() - gap * static_cast<float> (segmentCount - 1))
                                       / static_cast<float> (segmentCount));
    const int activeSegments = clamped > 0.0f
        ? std::clamp (static_cast<int> (std::ceil (clamped * static_cast<float> (segmentCount))), 1, segmentCount)
        : 0;

    for (int i = 0; i < segmentCount; ++i)
    {
        const float y = bounds.getBottom() - static_cast<float> (i + 1) * segH - static_cast<float> (i) * gap;
        const auto seg = juce::Rectangle<float> (bounds.getX(), y, bounds.getWidth(), segH);
        const float level = (static_cast<float> (i) + 0.5f) / static_cast<float> (segmentCount);
        juce::Colour colour (0xff1d2128);
        if (i < activeSegments)
        {
            if (overZeroDb && i == segmentCount - 1)
                colour = juce::Colour (0xfff43f5e);
            else if (level > 0.88f)
                colour = juce::Colour (0xfff59e0b);
            else
                colour = level > 0.55f ? juce::Colour (0xff34d399) : juce::Colour (0xff22c55e);
        }
        g.setColour (colour);
        g.fillRoundedRectangle (seg, 0.8f);
    }
}

juce::File extractAudioDropFile (const juce::String& description)
{
    if (! description.startsWith ("audio:"))
        return {};
    const juce::File f (description.substring (6));
    return f.existsAsFile() ? f : juce::File();
}

const std::array<juce::Colour, 8>& eqBandPalette()
{
    static const std::array<juce::Colour, 8> colours {
        juce::Colour::fromRGB (92, 168, 255),
        juce::Colour::fromRGB (96, 210, 170),
        juce::Colour::fromRGB (145, 215, 108),
        juce::Colour::fromRGB (240, 200, 88),
        juce::Colour::fromRGB (245, 146, 86),
        juce::Colour::fromRGB (235, 104, 134),
        juce::Colour::fromRGB (194, 132, 245),
        juce::Colour::fromRGB (122, 198, 245)
    };
    return colours;
}

float eqFrequencyHz (float fNorm)
{
    return 20.0f * std::pow (1000.0f, std::clamp (fNorm, 0.0f, 1.0f));
}

float eqGainDb (float gNorm)
{
    return std::clamp (gNorm, 0.0f, 1.0f) * 36.0f - 18.0f;
}

float eqQualityValue (float qNorm)
{
    return 0.1f * std::pow (100.0f, std::clamp (qNorm, 0.0f, 1.0f));
}

float evaluateInlineBandGainDb (int filterType, float t, float fNorm, float gainDb, float qNorm)
{
    const float q = eqQualityValue (qNorm);
    const float dist = (t - fNorm) * (2.4f + std::sqrt (q) * 3.8f);
    switch (filterType)
    {
        case 0: // Bell
            return gainDb * std::exp (-dist * dist);
        case 1: // Low Shelf
        {
            const float s = 1.0f / (1.0f + std::exp ((t - fNorm) * 14.0f));
            return gainDb * s;
        }
        case 2: // High Shelf
        {
            const float s = 1.0f / (1.0f + std::exp ((fNorm - t) * 14.0f));
            return gainDb * s;
        }
        case 3: // HPF
        {
            if (t >= fNorm)
                return 0.0f;
            const float drop = (fNorm - t) * 42.0f;
            return -std::min (24.0f, drop * drop * 0.55f);
        }
        case 4: // LPF
        {
            if (t <= fNorm)
                return 0.0f;
            const float drop = (t - fNorm) * 42.0f;
            return -std::min (24.0f, drop * drop * 0.55f);
        }
        default:
            return 0.0f;
    }
}

class InlineKnob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    InlineKnob (DeviceParameterBridge paramBridge, juce::String paramId, juce::String labelText,
                bool bipolarArc = false, std::function<void()> onEdited = {},
                std::function<void (juce::ModifierKeys)> onSelect = {},
                std::function<void (juce::Point<int>)> onContextMenu = {})
        : bridge (std::move (paramBridge)), parameterId (std::move (paramId)),
          caption (std::move (labelText)), bipolar (bipolarArc),
          editedCallback (std::move (onEdited)),
          selectCallback (std::move (onSelect)),
          contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        refreshTooltip();
    }

    void setParameter (juce::String newParamId, juce::String newCaption, bool newBipolar)
    {
        if (parameterId == newParamId && caption == newCaption && bipolar == newBipolar)
            return;
        parameterId = std::move (newParamId);
        caption = std::move (newCaption);
        bipolar = newBipolar;
        refreshTooltip();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        const float labelH = 13.0f;
        auto labelArea = area.removeFromBottom (labelH);
        const float maxKnob = std::min ({ area.getWidth() - 4.0f, area.getHeight() - 2.0f, 44.0f });
        if (maxKnob < 16.0f)
            return;

        const auto knobBounds = area.withSizeKeepingCentre (maxKnob, maxKnob);
        const float value = std::clamp (readParamNormalized (bridge, parameterId, 0.5f), 0.0f, 1.0f);
        mx::drawTactileAnodizedKnob (g, knobBounds, value, bipolar ? 0.5f : 0.0f,
                                     true, hovered || dragging);

        g.setColour (hovered || dragging ? theme::text() : theme::textDim());
        g.setFont (theme::fontOptions (10.5f));
        g.drawText (caption, labelArea.toNearestInt(), juce::Justification::centred, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectCallback)
            selectCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;
        if (bridge.hasParameter && bridge.hasParameter (parameterId))
        {
            dragging = true;
            dragStartY = e.position.y;
            dragStartValue = readParamNormalized (bridge, parameterId, 0.5f);
            if (bridge.beginGesture)
                bridge.beginGesture (parameterId);
            refreshTooltip();
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;
        if (bridge.setNormalized)
        {
            const float sensitivity = e.mods.isShiftDown() ? 420.0f : 140.0f;
            const float delta = (dragStartY - e.position.y) / sensitivity;
            const float next = std::clamp (dragStartValue + delta, 0.0f, 1.0f);
            bridge.setNormalized (parameterId, next);
            refreshTooltip();
            repaint();
            if (editedCallback)
                editedCallback();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
            return;
        }
        if (! dragging)
            return;
        dragging = false;
        if (bridge.endGesture)
            bridge.endGesture (parameterId);
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (bridge.hasParameter && bridge.hasParameter (parameterId)
            && bridge.getDefaultNormalized && bridge.setNormalized)
        {
            if (bridge.beginGesture)
                bridge.beginGesture (parameterId);
            bridge.setNormalized (parameterId, bridge.getDefaultNormalized (parameterId));
            if (bridge.endGesture)
                bridge.endGesture (parameterId);
            refreshTooltip();
            repaint();
            if (editedCallback)
                editedCallback();
        }
    }

private:
    void refreshTooltip()
    {
        if (bridge.getValueText)
        {
            const auto valueText = bridge.getValueText (parameterId);
            if (valueText.isNotEmpty())
            {
                setTooltip (caption + ": " + valueText);
                return;
            }
        }
        setTooltip (caption);
    }

    DeviceParameterBridge bridge;
    juce::String parameterId, caption;
    bool bipolar = false;
    std::function<void()> editedCallback;
    std::function<void (juce::ModifierKeys)> selectCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    bool hovered = false, dragging = false, popupRequested = false;
    float dragStartY = 0.0f, dragStartValue = 0.0f;
};

class InlineTogglePill final : public juce::Component, public juce::SettableTooltipClient
{
public:
    InlineTogglePill (DeviceParameterBridge paramBridge, juce::String paramId, juce::String labelText,
                      std::function<void()> onEdited = {},
                      std::function<void (juce::ModifierKeys)> onSelect = {},
                      std::function<void (juce::Point<int>)> onContextMenu = {})
        : bridge (std::move (paramBridge)), parameterId (std::move (paramId)),
          caption (std::move (labelText)), editedCallback (std::move (onEdited)),
          selectCallback (std::move (onSelect)), contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        setTooltip (caption);
    }

    void setParameter (juce::String newParamId, juce::String newCaption)
    {
        parameterId = std::move (newParamId);
        caption = std::move (newCaption);
        setTooltip (caption);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool active = readParamNormalized (bridge, parameterId, 0.0f) >= 0.5f;
        const auto accent = precisionCurveAccent();
        g.setColour (active ? accent.withAlpha (hovered ? 0.28f : 0.20f)
                            : juce::Colour (0xff121419).withAlpha (hovered ? 0.96f : 0.88f));
        g.fillRoundedRectangle (r, 3.5f);
        g.setColour (active ? accent.withAlpha (0.85f)
                            : (hovered ? theme::border().brighter (0.35f)
                                       : theme::ThemeColors::border_subtle.brighter (0.15f)));
        g.drawRoundedRectangle (r, 3.5f, 1.0f);
        g.setColour (active ? juce::Colours::white : theme::textDim().brighter (0.15f));
        g.setFont (theme::fontOptions (9.0f, juce::Font::bold));
        g.drawText (caption, r.toNearestInt(), juce::Justification::centred, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectCallback)
            selectCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;
        if (bridge.hasParameter && bridge.hasParameter (parameterId) && bridge.setNormalized)
        {
            const bool next = readParamNormalized (bridge, parameterId, 0.0f) < 0.5f;
            if (bridge.beginGesture)
                bridge.beginGesture (parameterId);
            bridge.setNormalized (parameterId, next ? 1.0f : 0.0f);
            if (bridge.endGesture)
                bridge.endGesture (parameterId);
            repaint();
            if (editedCallback)
                editedCallback();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
        }
    }

private:
    DeviceParameterBridge bridge;
    juce::String parameterId, caption;
    std::function<void()> editedCallback;
    std::function<void (juce::ModifierKeys)> selectCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    bool hovered = false, popupRequested = false;
};

class EqInlineDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    EqInlineDisplay (DeviceParameterBridge paramBridge,
                     std::function<int()> getSelectedBand,
                     std::function<void (int)> onSelectBand,
                     std::function<void()> onEdited,
                     std::function<void (juce::ModifierKeys)> onSelectBox,
                     std::function<void (juce::Point<int>)> onContextMenu)
        : bridge (std::move (paramBridge)),
          selectedBandGetter (std::move (getSelectedBand)),
          selectBandCallback (std::move (onSelectBand)),
          editedCallback (std::move (onEdited)),
          selectBoxCallback (std::move (onSelectBox)),
          contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        setTooltip ("Drag node: Freq/Gain | Scroll: Q | Ctrl+Click: On/Off");
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat();
        g.setColour (theme::background().darker (0.22f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.85f));
        g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);

        // Log-freq and 0 dB hairlines
        g.setColour (theme::gridLine().withAlpha (0.30f));
        for (float fHz : { 50.0f, 100.0f, 500.0f, 1000.0f, 5000.0f, 10000.0f })
        {
            const float fNorm = std::clamp (std::log10 (fHz / 20.0f) / 3.0f, 0.0f, 1.0f);
            const float gx = box.getX() + 4.0f + fNorm * (box.getWidth() - 8.0f);
            g.drawVerticalLine (juce::roundToInt (gx), box.getY() + 2.0f, box.getBottom() - 2.0f);
        }
        g.drawHorizontalLine (juce::roundToInt (box.getCentreY()), box.getX() + 2.0f, box.getRight() - 2.0f);

        g.saveState();
        g.reduceClipRegion (box.reduced (1.5f).toNearestInt());

        const int selectedBand = selectedBandGetter ? selectedBandGetter() : 0;
        const int steps = 72;
        juce::Path curve, fillPath, selectedCurve;

        struct BandState { bool enabled; float fNorm; float gNorm; float qNorm; int type; };
        std::array<BandState, 8> bands {};
        static constexpr std::array<float, 8> defaultPos { 0.08f, 0.20f, 0.34f, 0.48f, 0.62f, 0.76f, 0.86f, 0.94f };
        for (int b = 0; b < 8; ++b)
        {
            const auto p = "band" + juce::String (b + 1) + "_";
            bands[static_cast<std::size_t> (b)] = {
                readParamNormalized (bridge, p + "enabled", 1.0f) >= 0.5f,
                readParamNormalized (bridge, p + "frequency", defaultPos[static_cast<std::size_t> (b)]),
                readParamNormalized (bridge, p + "gain", 0.5f),
                readParamNormalized (bridge, p + "quality", 0.5f),
                std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4)
            };
        }

        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (steps);
            float dbSum = 0.0f;
            float selDb = 0.0f;
            for (int b = 0; b < 8; ++b)
            {
                const auto& st = bands[static_cast<std::size_t> (b)];
                if (! st.enabled)
                    continue;
                const float bandDb = evaluateInlineBandGainDb (st.type, t, st.fNorm, eqGainDb (st.gNorm), st.qNorm);
                dbSum += bandDb;
                if (b == selectedBand)
                    selDb = bandDb;
            }
            const float normY = std::clamp (dbSum / 18.0f, -1.0f, 1.0f);
            const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
            const float py = box.getCentreY() - normY * (box.getHeight() * 0.41f);
            const float selY = box.getCentreY() - std::clamp (selDb / 18.0f, -1.0f, 1.0f) * (box.getHeight() * 0.41f);
            if (i == 0)
            {
                curve.startNewSubPath (px, py);
                selectedCurve.startNewSubPath (px, selY);
                fillPath.startNewSubPath (px, box.getCentreY());
                fillPath.lineTo (px, py);
            }
            else
            {
                curve.lineTo (px, py);
                selectedCurve.lineTo (px, selY);
                fillPath.lineTo (px, py);
            }
        }
        fillPath.lineTo (box.getRight() - 4.0f, box.getCentreY());
        fillPath.closeSubPath();
        g.setColour (precisionCurveAccent().withAlpha (0.18f));
        g.fillPath (fillPath);

        if (bands[static_cast<std::size_t> (selectedBand)].enabled)
        {
            g.setColour (eqBandPalette()[static_cast<std::size_t> (selectedBand)].withAlpha (0.45f));
            g.strokePath (selectedCurve, juce::PathStrokeType (1.2f));
        }

        g.setColour (precisionCurveAccent().withAlpha (0.94f));
        g.strokePath (curve, juce::PathStrokeType (1.7f));

        // 8 Band handles
        const auto& colours = eqBandPalette();
        for (int b = 0; b < 8; ++b)
        {
            const auto& st = bands[static_cast<std::size_t> (b)];
            const auto pt = nodePointFor (b, st.fNorm, st.gNorm, st.type);
            const bool sel = (b == selectedBand);
            const float radius = sel ? 4.8f : 3.5f;
            const auto c = colours[static_cast<std::size_t> (b)];
            if (sel)
            {
                g.setColour (c.withAlpha (0.28f));
                g.fillEllipse (pt.x - radius - 2.5f, pt.y - radius - 2.5f, (radius + 2.5f) * 2.0f, (radius + 2.5f) * 2.0f);
            }
            g.setColour (st.enabled ? c : theme::background());
            g.fillEllipse (pt.x - radius, pt.y - radius, radius * 2.0f, radius * 2.0f);
            g.setColour (sel ? juce::Colours::white : (st.enabled ? c.brighter (0.25f) : theme::textDim()));
            g.drawEllipse (pt.x - radius, pt.y - radius, radius * 2.0f, radius * 2.0f, sel ? 1.3f : 0.9f);
        }

        // Readout badge for active band
        const auto& activeSt = bands[static_cast<std::size_t> (selectedBand)];
        const float hz = eqFrequencyHz (activeSt.fNorm);
        const juce::String freqTxt = hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (hz)) + "Hz";
        const juce::String gainTxt = activeSt.type <= 2 ? (" " + juce::String (eqGainDb (activeSt.gNorm), 1) + "dB") : juce::String();
        g.setColour (theme::textDim());
        g.setFont (Fonts::mono (8.5f));
        g.drawText ("B" + juce::String (selectedBand + 1) + " " + freqTxt + gainTxt,
                    box.reduced (5.0f, 2.0f).toNearestInt(), juce::Justification::topRight, true);

        g.restoreState();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectBoxCallback)
            selectBoxCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;

        int nearestBand = findNearestBand (e.position, 14.0f);
        if (nearestBand < 0)
            nearestBand = findNearestBand (e.position, 1000.0f);
        if (nearestBand < 0)
            return;

        if (selectBandCallback)
            selectBandCallback (nearestBand);

        const auto p = "band" + juce::String (nearestBand + 1) + "_";
        if (e.mods.isCtrlDown() || e.mods.isCommandDown())
        {
            const bool nextEnabled = readParamNormalized (bridge, p + "enabled", 1.0f) < 0.5f;
            if (bridge.setNormalized)
                bridge.setNormalized (p + "enabled", nextEnabled ? 1.0f : 0.0f);
            repaint();
            if (editedCallback)
                editedCallback();
            return;
        }

        draggedBand = nearestBand;
        if (bridge.beginGesture)
        {
            bridge.beginGesture (p + "frequency");
            bridge.beginGesture (p + "gain");
        }
        updateBandFromPosition (e.position);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (draggedBand >= 0)
            updateBandFromPosition (e.position);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
            return;
        }
        if (draggedBand >= 0)
        {
            const auto p = "band" + juce::String (draggedBand + 1) + "_";
            if (bridge.endGesture)
            {
                bridge.endGesture (p + "frequency");
                bridge.endGesture (p + "gain");
            }
            draggedBand = -1;
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int b = findNearestBand (e.position, 14.0f);
        if (b < 0 || ! bridge.setNormalized)
            return;
        if (selectBandCallback)
            selectBandCallback (b);
        const auto p = "band" + juce::String (b + 1) + "_";
        if (bridge.beginGesture)
            bridge.beginGesture (p + "gain");
        bridge.setNormalized (p + "gain", 0.5f);
        if (bridge.endGesture)
            bridge.endGesture (p + "gain");
        repaint();
        if (editedCallback)
            editedCallback();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs (wheel.deltaY) < 0.0001f || ! bridge.setNormalized)
            return;
        const int b = selectedBandGetter ? selectedBandGetter() : 0;
        const auto p = "band" + juce::String (b + 1) + "_";
        const float nextQ = std::clamp (readParamNormalized (bridge, p + "quality", 0.5f) + wheel.deltaY * 0.14f, 0.0f, 1.0f);
        bridge.setNormalized (p + "quality", nextQ);
        repaint();
        if (editedCallback)
            editedCallback();
    }

private:
    juce::Point<float> nodePointFor (int, float fNorm, float gNorm, int type) const
    {
        const auto box = getLocalBounds().toFloat();
        const float px = box.getX() + 6.0f + std::clamp (fNorm, 0.0f, 1.0f) * std::max (1.0f, box.getWidth() - 12.0f);
        const float effectiveGain = (type <= 2) ? (std::clamp (gNorm, 0.0f, 1.0f) - 0.5f) * 2.0f : 0.0f;
        const float py = box.getCentreY() - effectiveGain * std::max (1.0f, box.getHeight() * 0.41f);
        return { px, py };
    }

    int findNearestBand (juce::Point<float> pos, float maxDist) const
    {
        static constexpr std::array<float, 8> defaultPos { 0.08f, 0.20f, 0.34f, 0.48f, 0.62f, 0.76f, 0.86f, 0.94f };
        int best = -1;
        float bestDistSq = maxDist * maxDist;
        for (int b = 0; b < 8; ++b)
        {
            const auto p = "band" + juce::String (b + 1) + "_";
            const float fNorm = readParamNormalized (bridge, p + "frequency", defaultPos[static_cast<std::size_t> (b)]);
            const float gNorm = readParamNormalized (bridge, p + "gain", 0.5f);
            const int type = std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4);
            const float dSq = pos.getDistanceSquaredFrom (nodePointFor (b, fNorm, gNorm, type));
            if (dSq <= bestDistSq)
            {
                bestDistSq = dSq;
                best = b;
            }
        }
        return best;
    }

    void updateBandFromPosition (juce::Point<float> pos)
    {
        if (draggedBand < 0 || ! bridge.setNormalized)
            return;
        const auto box = getLocalBounds().toFloat();
        const float fNorm = std::clamp ((pos.x - (box.getX() + 6.0f)) / std::max (1.0f, box.getWidth() - 12.0f), 0.0f, 1.0f);
        const float gainNorm = std::clamp (0.5f - (pos.y - box.getCentreY()) / std::max (1.0f, box.getHeight() * 0.82f), 0.0f, 1.0f);
        const auto p = "band" + juce::String (draggedBand + 1) + "_";
        bridge.setNormalized (p + "frequency", fNorm);
        const int type = std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4);
        if (type <= 2)
            bridge.setNormalized (p + "gain", gainNorm);
        repaint();
        if (editedCallback)
            editedCallback();
    }

    DeviceParameterBridge bridge;
    std::function<int()> selectedBandGetter;
    std::function<void (int)> selectBandCallback;
    std::function<void()> editedCallback;
    std::function<void (juce::ModifierKeys)> selectBoxCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    int draggedBand = -1;
    bool popupRequested = false;
};

class EqInlineBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    EqInlineBar (DeviceParameterBridge paramBridge,
                 std::function<int()> getSelectedBand,
                 std::function<void (int)> onSelectBand,
                 std::function<void()> onEdited,
                 std::function<void (juce::ModifierKeys)> onSelectBox,
                 std::function<void (juce::Point<int>)> onContextMenu)
        : bridge (std::move (paramBridge)),
          selectedBandGetter (std::move (getSelectedBand)),
          selectBandCallback (std::move (onSelectBand)),
          editedCallback (std::move (onEdited)),
          selectBoxCallback (std::move (onSelectBox)),
          contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        setTooltip ("1-8: Select band | Double-click band: On/Off | Type: Cycle filter");
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const int selectedBand = selectedBandGetter ? selectedBandGetter() : 0;
        const auto& colours = eqBandPalette();

        auto typeRect = r.withLeft (r.getRight() - 48.0f).reduced (1.0f);
        auto onRect = typeRect.translated (-32.0f, 0.0f).withWidth (30.0f);
        auto bandsArea = r.withRight (onRect.getX() - 4.0f);
        const float cellW = bandsArea.getWidth() / 8.0f;

        for (int b = 0; b < 8; ++b)
        {
            const auto cell = juce::Rectangle<float> (
                bandsArea.getX() + static_cast<float> (b) * cellW + 1.0f,
                bandsArea.getY() + 1.0f,
                std::max (8.0f, cellW - 2.0f),
                bandsArea.getHeight() - 2.0f);
            const auto p = "band" + juce::String (b + 1) + "_";
            const bool enabled = readParamNormalized (bridge, p + "enabled", 1.0f) >= 0.5f;
            const bool sel = (b == selectedBand);
            const auto c = colours[static_cast<std::size_t> (b)];

            g.setColour (sel ? c.withAlpha (0.28f)
                             : (enabled ? theme::background().darker (0.12f)
                                        : theme::background().darker (0.28f)));
            g.fillRoundedRectangle (cell, 3.0f);
            g.setColour (sel ? c : (enabled ? c.withAlpha (0.45f) : theme::ThemeColors::border_subtle));
            g.drawRoundedRectangle (cell, 3.0f, 1.0f);
            g.setColour (enabled ? (sel ? juce::Colours::white : theme::text()) : theme::textDim().withAlpha (0.55f));
            g.setFont (theme::fontOptions (9.5f, sel ? juce::Font::bold : juce::Font::plain));
            g.drawText (juce::String (b + 1), cell.toNearestInt(), juce::Justification::centred);
        }

        const auto p = "band" + juce::String (selectedBand + 1) + "_";
        const bool bandOn = readParamNormalized (bridge, p + "enabled", 1.0f) >= 0.5f;
        g.setColour (bandOn ? theme::accent().withAlpha (0.25f) : theme::background().darker (0.2f));
        g.fillRoundedRectangle (onRect, 3.0f);
        g.setColour (bandOn ? theme::accent().withAlpha (0.8f) : theme::ThemeColors::border_subtle);
        g.drawRoundedRectangle (onRect, 3.0f, 1.0f);
        g.setColour (bandOn ? theme::text() : theme::textDim());
        g.setFont (theme::fontOptions (9.0f, juce::Font::bold));
        g.drawText ("ON", onRect.toNearestInt(), juce::Justification::centred);

        const int filterType = std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4);
        static constexpr std::array<const char*, 5> shortNames { "Bell", "LSh", "HSh", "HPF", "LPF" };
        g.setColour (theme::background().darker (0.15f));
        g.fillRoundedRectangle (typeRect, 3.0f);
        g.setColour (theme::ThemeColors::border_subtle);
        g.drawRoundedRectangle (typeRect, 3.0f, 1.0f);
        g.setColour (theme::text());
        g.drawText (shortNames[static_cast<std::size_t> (filterType)], typeRect.toNearestInt(), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectBoxCallback)
            selectBoxCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;

        const auto r = getLocalBounds().toFloat();
        auto typeRect = r.withLeft (r.getRight() - 48.0f);
        auto onRect = typeRect.translated (-32.0f, 0.0f).withWidth (30.0f);
        auto bandsArea = r.withRight (onRect.getX() - 4.0f);
        const int selectedBand = selectedBandGetter ? selectedBandGetter() : 0;
        const auto p = "band" + juce::String (selectedBand + 1) + "_";

        if (typeRect.contains (e.position) && bridge.setNormalized)
        {
            const int cur = std::clamp (static_cast<int> (std::lround (readParamNormalized (bridge, p + "type", 0.0f) * 4.0f)), 0, 4);
            const int next = (cur + 1) % 5;
            if (bridge.beginGesture)
                bridge.beginGesture (p + "type");
            bridge.setNormalized (p + "type", static_cast<float> (next) / 4.0f);
            if (bridge.endGesture)
                bridge.endGesture (p + "type");
            repaint();
            if (editedCallback)
                editedCallback();
            return;
        }
        if (onRect.contains (e.position) && bridge.setNormalized)
        {
            const bool nextOn = readParamNormalized (bridge, p + "enabled", 1.0f) < 0.5f;
            if (bridge.beginGesture)
                bridge.beginGesture (p + "enabled");
            bridge.setNormalized (p + "enabled", nextOn ? 1.0f : 0.0f);
            if (bridge.endGesture)
                bridge.endGesture (p + "enabled");
            repaint();
            if (editedCallback)
                editedCallback();
            return;
        }
        if (bandsArea.contains (e.position))
        {
            const int b = std::clamp (static_cast<int> ((e.position.x - bandsArea.getX()) / (bandsArea.getWidth() / 8.0f)), 0, 7);
            if (selectBandCallback)
                selectBandCallback (b);
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto r = getLocalBounds().toFloat();
        auto bandsArea = r.withRight (r.getRight() - 84.0f);
        if (! bandsArea.contains (e.position) || ! bridge.setNormalized)
            return;
        const int b = std::clamp (static_cast<int> ((e.position.x - bandsArea.getX()) / (bandsArea.getWidth() / 8.0f)), 0, 7);
        const auto p = "band" + juce::String (b + 1) + "_";
        const bool nextOn = readParamNormalized (bridge, p + "enabled", 1.0f) < 0.5f;
        bridge.setNormalized (p + "enabled", nextOn ? 1.0f : 0.0f);
        repaint();
        if (editedCallback)
            editedCallback();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
        }
    }

private:
    DeviceParameterBridge bridge;
    std::function<int()> selectedBandGetter;
    std::function<void (int)> selectBandCallback;
    std::function<void()> editedCallback;
    std::function<void (juce::ModifierKeys)> selectBoxCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    bool popupRequested = false;
};

class InlineDrumGrid final : public juce::Component,
                             public juce::DragAndDropTarget,
                             public juce::FileDragAndDropTarget,
                             public juce::SettableTooltipClient
{
public:
    InlineDrumGrid (std::function<void (int pad)> onTrigger,
                    std::function<bool (int pad, const juce::File&)> onLoadSample,
                    std::function<void (juce::ModifierKeys)> onSelectBox,
                    std::function<void (juce::Point<int>)> onContextMenu)
        : triggerCallback (std::move (onTrigger)),
          loadSampleCallback (std::move (onLoadSample)),
          selectBoxCallback (std::move (onSelectBox)),
          contextMenuCallback (std::move (onContextMenu))
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (false);
        setTooltip ("Click pad to trigger | Drop audio sample to load pad");
    }

    void updateFromTelemetry (const DeviceTelemetry& t)
    {
        loadedMask = t.drumLoadedMask;
        padNames = t.drumPadNames;
        bool changed = false;
        for (int pad = 0; pad < 15; ++pad)
        {
            const auto idx = static_cast<std::size_t> (pad);
            const auto seq = t.drumTriggerSeq[idx];
            if (seqInitialised && seq != lastTriggerSeq[idx])
            {
                padFlashAlpha[idx] = 1.0f;
                changed = true;
            }
            else if (padFlashAlpha[idx] > 0.0f)
            {
                padFlashAlpha[idx] = std::max (0.0f, padFlashAlpha[idx] - 0.16f);
                changed = true;
            }
            lastTriggerSeq[idx] = seq;
        }
        seqInitialised = true;
        if (changed)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        for (int slot = 0; slot < 14; ++slot)
        {
            const int pad = slotPads[static_cast<std::size_t> (slot)];
            const auto cell = cellBoundsForSlot (slot);
            const auto idx = static_cast<std::size_t> (pad);
            const bool loaded = (loadedMask & (1u << pad)) != 0;
            const float flash = padFlashAlpha[idx];
            const bool hovered = (hoveredPad == pad);
            const bool dropTarget = (dropTargetPad == pad);

            auto fill = loaded ? theme::accent().withAlpha (0.24f) : theme::background().darker (0.20f);
            if (hovered && ! dropTarget)
                fill = fill.brighter (0.12f);
            if (flash > 0.01f)
                fill = fill.interpolatedWith (theme::accent().brighter (0.35f), flash * 0.85f);
            if (dropTarget)
                fill = theme::accent().withAlpha (0.42f);

            g.setColour (fill);
            g.fillRoundedRectangle (cell, 4.0f);
            g.setColour (dropTarget ? juce::Colours::white
                                    : (flash > 0.1f || loaded ? theme::accent().withAlpha (0.78f)
                                                              : theme::ThemeColors::border_subtle));
            g.drawRoundedRectangle (cell, 4.0f, dropTarget ? 1.5f : 1.0f);

            g.setColour (flash > 0.3f ? juce::Colours::white : (loaded ? theme::text() : theme::textDim()));
            g.setFont (Fonts::mono (10.0f));
            const auto inner = cell.reduced (3.0f, 2.0f);
            if (loaded && padNames[idx].isNotEmpty())
            {
                g.drawText (slotKeys[static_cast<std::size_t> (slot)], inner.toNearestInt(),
                            juce::Justification::topLeft, false);
                g.setFont (theme::fontOptions (8.5f));
                g.setColour (flash > 0.3f ? juce::Colours::white : theme::textDim().brighter (0.2f));
                g.drawText (padNames[idx], inner.toNearestInt(),
                            juce::Justification::bottomLeft, true);
            }
            else
            {
                g.drawText (slotKeys[static_cast<std::size_t> (slot)], inner.toNearestInt(),
                            juce::Justification::centred, false);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int pad = padAt (e.position);
        if (pad != hoveredPad)
        {
            hoveredPad = pad;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (hoveredPad >= 0)
        {
            hoveredPad = -1;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (selectBoxCallback)
            selectBoxCallback (e.mods);
        if (e.mods.isPopupMenu())
        {
            popupRequested = true;
            return;
        }
        popupRequested = false;
        const int pad = padAt (e.position);
        if (pad >= 0)
        {
            padFlashAlpha[static_cast<std::size_t> (pad)] = 1.0f;
            repaint();
            if (triggerCallback)
                triggerCallback (pad);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (popupRequested)
        {
            popupRequested = false;
            if (contextMenuCallback)
                contextMenuCallback (e.getScreenPosition());
        }
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        return extractAudioDropFile (details.description.toString()).existsAsFile();
    }

    void itemDragEnter (const SourceDetails& details) override { updateDropPad (details.localPosition.toFloat()); }
    void itemDragMove (const SourceDetails& details) override { updateDropPad (details.localPosition.toFloat()); }
    void itemDragExit (const SourceDetails&) override { clearDropPad(); }

    void itemDropped (const SourceDetails& details) override
    {
        const int pad = padAt (details.localPosition.toFloat());
        clearDropPad();
        const auto file = extractAudioDropFile (details.description.toString());
        if (pad >= 0 && file.existsAsFile() && loadSampleCallback)
            loadSampleCallback (pad, file);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return ! files.isEmpty() && juce::File (files[0]).existsAsFile();
    }

    void fileDragEnter (const juce::StringArray&, int x, int y) override { updateDropPad ({ static_cast<float> (x), static_cast<float> (y) }); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { updateDropPad ({ static_cast<float> (x), static_cast<float> (y) }); }
    void fileDragExit (const juce::StringArray&) override { clearDropPad(); }

    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        const int pad = padAt ({ static_cast<float> (x), static_cast<float> (y) });
        clearDropPad();
        if (pad >= 0 && ! files.isEmpty() && loadSampleCallback)
            loadSampleCallback (pad, juce::File (files[0]));
    }

private:
    static constexpr std::array<int, 14> slotPads { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14 };
    static constexpr std::array<const char*, 14> slotKeys {
        "A", "W", "S", "E", "D", "F", "T", "G", "Y", "H", "U", "K", "O", "L"
    };

    juce::Rectangle<float> cellBoundsForSlot (int slot) const
    {
        const auto bounds = getLocalBounds().toFloat();
        const int cols = 7, rows = 2;
        const float gap = 4.0f;
        const float cellW = (bounds.getWidth() - gap * (cols - 1)) / cols;
        const float cellH = (bounds.getHeight() - gap * (rows - 1)) / rows;
        const int r = slot / cols;
        const int c = slot % cols;
        return { bounds.getX() + static_cast<float> (c) * (cellW + gap),
                 bounds.getY() + static_cast<float> (r) * (cellH + gap),
                 cellW, cellH };
    }

    int padAt (juce::Point<float> pos) const
    {
        for (int slot = 0; slot < 14; ++slot)
            if (cellBoundsForSlot (slot).contains (pos))
                return slotPads[static_cast<std::size_t> (slot)];
        return -1;
    }

    void updateDropPad (juce::Point<float> pos)
    {
        const int next = padAt (pos);
        if (next != dropTargetPad)
        {
            dropTargetPad = next;
            repaint();
        }
    }

    void clearDropPad()
    {
        if (dropTargetPad >= 0)
        {
            dropTargetPad = -1;
            repaint();
        }
    }

    std::function<void (int)> triggerCallback;
    std::function<bool (int, const juce::File&)> loadSampleCallback;
    std::function<void (juce::ModifierKeys)> selectBoxCallback;
    std::function<void (juce::Point<int>)> contextMenuCallback;
    std::uint32_t loadedMask = 0;
    std::array<juce::String, 15> padNames {};
    std::array<std::uint32_t, 15> lastTriggerSeq {};
    std::array<float, 15> padFlashAlpha {};
    bool seqInitialised = false, popupRequested = false;
    int hoveredPad = -1, dropTargetPad = -1;
};
} // namespace

class DeviceView::Box : public juce::Component, public juce::DragAndDropTarget
{
    class IconButton final : public juce::TextButton
    {
    public:
        IconButton (icons::Icon icon, juce::String tooltip, bool invertActiveState = false)
            : juce::TextButton (), icon (icon), invertActiveState (invertActiveState)
        {
            setTooltip (tooltip);
            setName (tooltip);
            setMouseClickGrabsKeyboardFocus (false);
            setWantsKeyboardFocus (false);
        }

        void setPillMode (bool enabled)
        {
            pillMode = enabled;
            repaint();
        }

        void setSubtleHeader (bool enabled)
        {
            subtleHeader = enabled;
            if (enabled)
                headerPlate = false;
            repaint();
        }

        void setHeaderPlate (bool enabled)
        {
            headerPlate = enabled;
            if (enabled)
                subtleHeader = false;
            repaint();
        }

        void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
        {
            const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
            const auto active = invertActiveState ? ! getToggleState() : getToggleState();
            if (pillMode)
            {
                const float r = bounds.getHeight() * 0.5f;
                const auto trackFill = active
                    ? theme::ThemeColors::transport_play.withAlpha (isMouseOver ? 0.95f : 0.85f)
                    : theme::background().darker (isButtonDown ? 0.25f : 0.15f);
                g.setColour (trackFill);
                g.fillRoundedRectangle (bounds, r);
                g.setColour (active ? theme::ThemeColors::transport_play.brighter (0.15f)
                                    : theme::ThemeColors::border_subtle);
                g.drawRoundedRectangle (bounds, r, 1.0f);
                const float knobSize = std::max (6.0f, bounds.getHeight() - 4.0f);
                const float knobX = active ? bounds.getRight() - knobSize - 2.0f
                                           : bounds.getX() + 2.0f;
                g.setColour (active ? juce::Colours::white : theme::textDim());
                g.fillEllipse (knobX, bounds.getCentreY() - knobSize * 0.5f, knobSize, knobSize);
                return;
            }

            if (headerPlate)
            {
                const auto plate = getLocalBounds().toFloat().reduced (0.5f);
                const auto fill = isButtonDown ? theme::pressed()
                                : active ? theme::accent().withAlpha (0.20f)
                                : isMouseOver ? theme::hover()
                                : theme::control().withAlpha (0.86f);
                const auto border = isButtonDown || active ? theme::accent().withAlpha (0.80f)
                                  : isMouseOver ? theme::accent().withAlpha (0.55f)
                                  : theme::ThemeColors::border_subtle;
                g.setColour (fill);
                g.fillRoundedRectangle (plate, 4.0f);
                g.setColour (border);
                g.drawRoundedRectangle (plate, 4.0f, 1.0f);

                const int iconPx = getHeight() >= 28 ? 16 : 12;
                const auto iconColour = (isMouseOver || isButtonDown ? theme::text()
                                        : active ? theme::accent()
                                        : theme::textDim().brighter (0.30f));
                if (const auto* drawable = icons::get (icon, iconColour, iconPx))
                    drawable->drawWithin (g, plate.reduced (getHeight() >= 28 ? 7.0f : 3.0f),
                                          juce::RectanglePlacement::centred, 1.0f);
                return;
            }

            if (subtleHeader)
            {
                const bool cardHovered = getParentComponent() != nullptr
                                         && getParentComponent()->isMouseOver (true);
                if (isMouseOver || isButtonDown)
                {
                    g.setColour (isButtonDown ? theme::pressed() : theme::hover());
                    g.fillRoundedRectangle (bounds, 4.0f);
                }
                const float iconAlpha = (isMouseOver || isButtonDown) ? 0.95f
                                      : (cardHovered ? 0.72f : 0.28f);
                const auto iconColour = (isMouseOver || isButtonDown ? theme::text()
                                        : active ? theme::accent() : theme::textDim())
                                            .withAlpha (iconAlpha);
                if (const auto* drawable = icons::get (icon, iconColour, 14))
                    drawable->drawWithin (g, getLocalBounds().reduced (3).toFloat(),
                                          juce::RectanglePlacement::centred, 1.0f);
                return;
            }

            const auto fill = isButtonDown ? theme::pressed()
                            : active ? theme::panel().interpolatedWith (theme::accent(), 0.12f)
                            : isMouseOver ? theme::hover() : theme::control();
            g.setColour (fill);
            g.fillRoundedRectangle (bounds, 5.0f);
            if (const auto* drawable = icons::get (
                    icon, isMouseOver || isButtonDown ? theme::text() :
                    active ? theme::accent() : theme::textDim(), 18))
                drawable->drawWithin (g, getLocalBounds().reduced (5).toFloat(),
                                      juce::RectanglePlacement::centred, 1.0f);
        }

    private:
        icons::Icon icon;
        bool invertActiveState;
        bool pillMode = false;
        bool subtleHeader = false;
        bool headerPlate = false;
    };

public:
    Box (const DeviceInfo& d, DeviceView& o, bool canMoveLeft, bool canMoveRight,
         DeviceParameterBridge paramBridge)
        : info (d), owner (o), bridge (std::move (paramBridge)),
          nativePlugin (isNativeIdentifier (d.pluginIdentifier))
    {
        addAndMakeVisible (openButton);
        addAndMakeVisible (bypassButton);
        addAndMakeVisible (moveLeftButton);
        addAndMakeVisible (moveRightButton);
        addAndMakeVisible (removeButton);
        addAndMakeVisible (foldButton);
        foldButton.setVisible (false);
        moveLeftButton.setEnabled (canMoveLeft);
        moveRightButton.setEnabled (canMoveRight);
        openButton.setTooltip ("Open or restore the plugin window");
        openButton.setName ("Open or restore the plugin window");
        bypassButton.setName (info.isBypassed ? "Plugin Bypassed" : "Active Plugin");
        removeButton.setName ("Remove Plugin");
        moveLeftButton.setTooltip (theme::ui ("Move this plugin one position to the left"));
        moveRightButton.setTooltip (theme::ui ("Move this plugin one position to the right"));
        openButton.onClick = [this] { if (owner.onOpen) owner.onOpen (owner.trackId, info.id); };
        bypassButton.setClickingTogglesState (true);
        bypassButton.setToggleState (info.isBypassed, juce::dontSendNotification);
        bypassButton.setTooltip (info.isBypassed ? "Enable Plugin" : "Bypass Plugin");
        removeButton.setTooltip ("Remove Plugin");
        bypassButton.onClick = [this]
        {
            const int tid = owner.trackId, did = info.id;
            const bool bypassed = bypassButton.getToggleState();
            setBypassed (bypassed);
            if (owner.onBypass)
                owner.onBypass (tid, did, bypassed);
        };
        removeButton.onClick = [this]
        {
            const int tid = owner.trackId, did = info.id;
            auto cb = owner.onRemove;                                // The box will be destroyed in the callback.
            juce::MessageManager::callAsync ([cb, tid, did] { if (cb) cb (tid, did); });
        };
        const auto requestMove = [this] (int direction)
        {
            const int tid = owner.trackId, did = info.id;
            auto cb = owner.onMove;
            juce::MessageManager::callAsync ([cb, tid, did, direction]
            {
                if (cb) cb (tid, did, direction);
            });
        };
        moveLeftButton.onClick = [requestMove] { requestMove (-1); };
        moveRightButton.onClick = [requestMove] { requestMove (1); };
        foldButton.onClick = [this]
        {
            if (info.groupId > 0)
                owner.toggleGroupCollapse (info.groupId);
        };
        openButton.setMouseClickGrabsKeyboardFocus (false);
        bypassButton.setMouseClickGrabsKeyboardFocus (false);
        moveLeftButton.setMouseClickGrabsKeyboardFocus (false);
        moveRightButton.setMouseClickGrabsKeyboardFocus (false);
        removeButton.setMouseClickGrabsKeyboardFocus (false);
        foldButton.setMouseClickGrabsKeyboardFocus (false);
        openButton.setWantsKeyboardFocus (false);
        bypassButton.setWantsKeyboardFocus (false);
        moveLeftButton.setWantsKeyboardFocus (false);
        moveRightButton.setWantsKeyboardFocus (false);
        removeButton.setWantsKeyboardFocus (false);
        foldButton.setWantsKeyboardFocus (false);
        setWantsKeyboardFocus (false);

        if (nativePlugin)
            buildInlineControls();
        else
            buildVstControls();
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        dragStarted = false;
        popupMenuRequested = event.mods.isPopupMenu();
        if (! popupMenuRequested || ! owner.isDeviceSelected (info.id))
            owner.selectDevice (info, event.mods);
        else
            owner.grabKeyboardFocus();
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (dragStarted || ! event.mods.isLeftButtonDown() || event.getDistanceFromDragStart() < 6)
            return;

        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            const auto image = juce::ScaledImage (createComponentSnapshot (getLocalBounds()));
            const bool copy = event.mods.isCtrlDown() || event.mods.isCommandDown();
            container->startDragging (dragSourceDescription (copy), this, image, false, nullptr,
                                      &event.source);
            dragStarted = true;
        }
    }

    void mouseUp (const juce::MouseEvent& event) override
    {
        dragStarted = false;
        if (popupMenuRequested)
            owner.showDeviceContextMenu (info.id, event.getScreenPosition());
        popupMenuRequested = false;
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
            return owner.isInterestedInDragSource (details);

        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        if (! owner.draggedDevice (details, sourceTrackId, sourceDeviceId, copy))
            return false;
        if (sourceTrackId == owner.trackId)
            return ! copy && details.description.toString().startsWith ("device-order:")
                && info.groupId == 0 && ! info.isInstrument && sourceDeviceId != info.id;
        return owner.canAcceptDeviceTransfer
            && owner.canAcceptDeviceTransfer (sourceTrackId, sourceDeviceId, owner.trackId, copy);
    }

    void itemDragEnter (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
            owner.itemDragEnter (detailsInOwner (details));
        else
            updateDropTarget (details);
    }

    void itemDragMove (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
            owner.itemDragMove (detailsInOwner (details));
        else
            updateDropTarget (details);
    }

    void itemDragExit (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
        {
            owner.itemDragExit (detailsInOwner (details));
            return;
        }

        dropAfterTarget = false;
        dropHighlight = false;
        repaint();
    }

    void itemDropped (const SourceDetails& details) override
    {
        if (details.description.toString().startsWith ("plugin:"))
        {
            owner.itemDropped (detailsInOwner (details));
            return;
        }

        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        if (! owner.draggedDevice (details, sourceTrackId, sourceDeviceId, copy))
            return;

        const bool afterTarget = details.localPosition.x >= getWidth() / 2;
        const int targetDeviceId = info.id;
        auto cb = owner.onReorder;
        dropHighlight = false;
        repaint();
        if (sourceTrackId == owner.trackId && ! copy
            && details.description.toString().startsWith ("device-order:"))
            juce::MessageManager::callAsync ([cb, sourceTrackId, sourceDeviceId,
                                               targetDeviceId, afterTarget]
            {
                if (cb) cb (sourceTrackId, sourceDeviceId, targetDeviceId, afterTarget);
            });
        else if (owner.onDeviceTransferRequested)
        {
            const int targetTrackId = owner.trackId;
            const int insertionIndex = owner.insertionIndexAt (
                owner.getLocalPoint (this, details.localPosition).x);
            auto transfer = owner.onDeviceTransferRequested;
            juce::MessageManager::callAsync ([transfer, sourceTrackId, sourceDeviceId,
                                              targetTrackId, insertionIndex, copy]
            {
                transfer (sourceTrackId, sourceDeviceId, targetTrackId, insertionIndex, copy);
            });
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool selected = owner.isDeviceSelected (info.id);
        const bool hovered = isMouseOver (true);
        const bool bypassed = info.isBypassed;

        const auto base = theme::panelLight();
        juce::ColourGradient bodyGrad (base.brighter (0.04f), r.getX(), r.getY(),
                                       base.darker (0.08f), r.getX(), r.getBottom(), false);
        g.setGradientFill (bodyGrad);
        g.fillRoundedRectangle (r, 7.0f);
        if (selected)
        {
            g.setColour (theme::accent().withAlpha (0.08f));
            g.fillRoundedRectangle (r, 7.0f);
        }

        if (! nativePlugin)
        {
            const auto stripColour = selected ? theme::accent()
                : bypassed ? theme::textDim().withAlpha (0.35f)
                : info.isInstrument ? theme::midiTrack()
                                    : theme::audioTrack();
            g.saveState();
            juce::Path cardShape;
            cardShape.addRoundedRectangle (r, 7.0f);
            g.reduceClipRegion (cardShape);
            g.setColour (stripColour);
            g.fillRect (r.withHeight (4.0f));
            g.restoreState();
        }

        // 6-dot drag grip on top-right.
        const float gripX = r.getRight() - 15.0f;
        const float gripY = r.getY() + 10.0f;
        g.setColour (theme::textDim().withAlpha (hovered ? 0.72f : 0.38f));
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 2; ++col)
                g.fillEllipse (gripX + static_cast<float> (col) * 3.5f,
                               gripY + static_cast<float> (row) * 3.5f, 1.8f, 1.8f);

        if (nativePlugin && ! rackCollapsed)
        {
            paintNativeHeaderAndBody (g, r, bypassed);
        }
        else if (! nativePlugin && ! rackCollapsed && ! info.automatableParameters.empty())
        {
            paintVstHeaderAndSubbar (g, r, bypassed);
        }
        else
        {
            const auto led = juce::Rectangle<float> (r.getX() + 9.0f, r.getY() + 10.0f, 6.0f, 6.0f);
            if (! bypassed)
            {
                g.setColour (theme::ThemeColors::transport_play.withAlpha (0.28f));
                g.fillEllipse (led.expanded (2.0f));
                g.setColour (theme::ThemeColors::transport_play);
                g.fillEllipse (led);
            }
            else
            {
                g.setColour (theme::background().darker (0.25f));
                g.fillEllipse (led);
                g.setColour (theme::border());
                g.drawEllipse (led, 0.8f);
            }

            if (rackCollapsed)
            {
                g.setColour (theme::text());
                g.setFont (theme::fontOptions (14.5f, juce::Font::bold));
                g.drawText ("Rack (" + juce::String (rackSize) + ")",
                            getLocalBounds().reduced (10, 0).withTrimmedLeft (10).withTrimmedTop (14).withHeight (32),
                            juce::Justification::centredLeft, true);
                g.setColour (theme::textDim());
                g.setFont (theme::fontOptions (11.5f));
                g.drawText (theme::ui ("Serial Chain"), 10, 46, getWidth() - 20, 16,
                            juce::Justification::centredLeft);
            }
            else
            {
                g.setColour (bypassed ? theme::textDim() : theme::text());
                g.setFont (theme::fontOptions (14.0f, juce::Font::bold));
                auto title = getLocalBounds().reduced (10, 0).withTrimmedLeft (10).withTrimmedRight (16)
                                             .withTrimmedTop (14).withHeight (32);
                if (rackHeader)
                    title = title.withTrimmedRight (16);
                g.drawText (info.name, title, juce::Justification::centredLeft, true);
                g.setColour (theme::textDim());
                g.setFont (theme::fontOptions (11.5f));
                g.drawText (bypassed ? theme::ui ("Bypassed")
                                     : (info.isInstrument ? theme::ui ("VST3 Instrument") : theme::ui ("VST3 Effect")),
                            10, 46, getWidth() - 20, 16, juce::Justification::centredLeft);
            }
        }

        g.setColour (selected ? theme::accent().withAlpha (0.85f)
                              : (hovered ? theme::border().brighter (0.32f)
                                         : theme::ThemeColors::border_subtle));
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (! dropHighlight)
            return;
        g.setColour (theme::accent());
        g.fillRect (dropAfterTarget ? getWidth() - 4 : 0, 0, 4, getHeight());
    }

    void resized() override
    {
        if (nativePlugin)
        {
            const auto r = getLocalBounds().reduced (2);
            bypassButton.setBounds (r.getX() + 10, r.getY() + 8, 28, 16);
            int rightX = layoutHeaderButtons (r, 7);
            if (expandButton != nullptr)
            {
                rightX -= 46;
                expandButton->setBounds (rightX, r.getY() + 7, 43, 18);
            }

            layoutInlineControls (r);
            return;
        }

        if (rackCollapsed || info.automatableParameters.empty())
        {
            if (searchButton != nullptr) searchButton->setBounds ({});
            if (configureButton != nullptr) configureButton->setBounds ({});
            if (pinnedTabButton != nullptr) pinnedTabButton->setBounds ({});
            if (banksTabButton != nullptr) banksTabButton->setBounds ({});
            if (prevBankButton != nullptr) prevBankButton->setBounds ({});
            if (nextBankButton != nullptr) nextBankButton->setBounds ({});
            foldButton.setBounds (getWidth() - 30, 6, 24, 24);
            auto a = getLocalBounds().reduced (10).removeFromBottom (34);
            removeButton.setBounds (a.removeFromRight (22));
            a.removeFromRight (3);
            moveRightButton.setBounds (a.removeFromRight (24));
            a.removeFromRight (3);
            moveLeftButton.setBounds (a.removeFromRight (24));
            a.removeFromRight (3);
            bypassButton.setBounds (a.removeFromRight (34));
            a.removeFromRight (3);
            openButton.setBounds (a.removeFromRight (34));
            return;
        }

        const auto r = getLocalBounds().reduced (2);
        bypassButton.setBounds (r.getX() + 10, r.getY() + 9, 28, 16);
        int rightX = layoutHeaderButtons (r, 8);
        if (configureButton != nullptr)
        {
            rightX -= 46;
            configureButton->setBounds (rightX, r.getY() + 8, 43, 18);
        }
        if (searchButton != nullptr)
        {
            rightX -= 26;
            searchButton->setBounds (rightX, r.getY() + 8, 24, 18);
        }

        layoutVstControls (r);
    }

    int preferredWidth() const noexcept
    {
        if (rackCollapsed)
            return 190;
        if (! nativePlugin)
        {
            const auto paramCount = info.automatableParameters.size();
            if (paramCount == 0)
                return 190;
            if (paramCount <= 3)
                return 236;
            return 296;
        }
        int baseWidth = 286;
        const auto& id = info.pluginIdentifier;
        if (id == AudioEngine::meterMasterPluginIdentifier)
            baseWidth = 236;
        else if (id == AudioEngine::harmonicMasterPluginIdentifier)
            baseWidth = 292;
        else if (id == AudioEngine::compMasterPluginIdentifier
              || id == AudioEngine::chainMasterPluginIdentifier
              || id == AudioEngine::sampleMasterPluginIdentifier)
            baseWidth = 316;
        else if (id == AudioEngine::drumRackPluginIdentifier)
            baseWidth = 328;
        else if (id == AudioEngine::eqMasterPluginIdentifier)
            baseWidth = 344;
        return baseWidth + extraSectionWidth();
    }

    bool isNativeDevice() const noexcept { return nativePlugin; }
    bool hasInlineParameters() const noexcept
    {
        return ! inlineKnobs.empty() || ! inlineToggles.empty()
            || ! extraKnobs.empty() || ! extraToggles.empty();
    }
    bool isConfiguring() const noexcept
    {
        const auto it = owner.deviceUiStates.find (info.id);
        return it != owner.deviceUiStates.end() && it->second.configuring;
    }
    bool isParameterPinned (const juce::String& paramId) const
    {
        return std::find (pinnedIds.begin(), pinnedIds.end(), paramId) != pinnedIds.end();
    }
    bool pinParameter (const juce::String& paramId)
    {
        if (paramId.isEmpty() || info.automatableParameters.size() <= 8)
            return false;
        const bool exists = std::any_of (info.automatableParameters.begin(), info.automatableParameters.end(),
            [&paramId] (const auto& candidate) { return candidate.id == paramId; });
        if (! exists || isParameterPinned (paramId)
            || static_cast<int> (pinnedIds.size()) >= DevicePinStore::maxPinnedCount)
            return false;
        pinnedIds.push_back (paramId);
        DevicePinStore::savePinnedIds (info.pluginIdentifier, pinnedIds);
        auto& uiState = owner.deviceUiStates[info.id];
        uiState.vstTab = DeviceView::DeviceBoxUiState::VstTab::Pinned;
        uiState.tabInitialized = true;
        rebuildVstSlots();
        resized();
        repaint();
        return true;
    }
    void refreshParameterDisplays()
    {
        for (auto& knob : inlineKnobs)
            knob->repaint();
        for (auto& toggle : inlineToggles)
            toggle->repaint();
        for (auto& knob : extraKnobs)
            knob->repaint();
        for (auto& toggle : extraToggles)
            toggle->repaint();
    }

    void updateTelemetry (const DeviceTelemetry& nextTelemetry)
    {
        telemetry = nextTelemetry;
        if (info.isBypassed)
        {
            smoothedOutLeft *= 0.5f;
            smoothedOutRight *= 0.5f;
            smoothedGr *= 0.5f;
        }
        else
        {
            smoothedOutLeft = std::max (telemetry.outputLeft, smoothedOutLeft * 0.78f);
            smoothedOutRight = std::max (telemetry.outputRight, smoothedOutRight * 0.78f);
            smoothedGr = std::max (std::abs (telemetry.gainReductionDb), smoothedGr * 0.80f);
        }
        if (scopePeakReadout != nullptr)
        {
            if (info.isBypassed)
                scopePeakReadout->reset();
            else
                scopePeakReadout->updatePeakLevel (std::max (telemetry.outputLeft, telemetry.outputRight));
        }
        if (inlineDrumGrid != nullptr)
            inlineDrumGrid->updateFromTelemetry (nextTelemetry);
        if (filterModeBadgeButton != nullptr)
        {
            const auto nextLabel = filterBadgeText();
            if (filterModeBadgeButton->getButtonText() != nextLabel)
                filterModeBadgeButton->setButtonText (nextLabel);
        }
        for (auto& knob : inlineKnobs)
            knob->repaint();
        for (auto& toggle : inlineToggles)
            toggle->repaint();
        for (auto& knob : extraKnobs)
            knob->repaint();
        for (auto& toggle : extraToggles)
            toggle->repaint();
        if (eqDisplay != nullptr)
            eqDisplay->repaint();
        if (eqBar != nullptr)
            eqBar->repaint();
        repaint();
    }

    int groupId() const noexcept { return info.groupId; }
    const DeviceInfo& deviceInfo() const noexcept { return info; }
    bool canMoveLeft() const noexcept { return moveLeftButton.isEnabled(); }
    bool canMoveRight() const noexcept { return moveRightButton.isEnabled(); }
    void setBypassed (bool bypassed)
    {
        if (info.isBypassed == bypassed)
            return;
        info.isBypassed = bypassed;
        bypassButton.setToggleState (bypassed, juce::dontSendNotification);
        bypassButton.setTooltip (bypassed ? "Enable Plugin" : "Bypass Plugin");
        bypassButton.setName (bypassed ? "Plugin Bypassed" : "Active Plugin");
        bypassButton.repaint();
        repaint();
    }

    void setRackState (bool isHeader, bool collapsed, int size)
    {
        rackHeader = isHeader;
        rackCollapsed = isHeader && collapsed;
        rackSize = size;
        foldButton.setVisible (isHeader);
        foldButton.setCollapsed (collapsed);
        foldButton.setTooltip (collapsed ? theme::ui ("Expand Rack") : theme::ui ("Collapse Rack"));
        openButton.setVisible (! rackCollapsed);
        bypassButton.setVisible (! rackCollapsed);
        moveLeftButton.setVisible (! rackCollapsed);
        moveRightButton.setVisible (! rackCollapsed);
        removeButton.setVisible (! rackCollapsed);
        for (auto& knob : inlineKnobs)
            knob->setVisible (! rackCollapsed);
        for (auto& toggle : inlineToggles)
            toggle->setVisible (! rackCollapsed);
        const bool showExtra = ! rackCollapsed && isNativeExpanded();
        for (auto& knob : extraKnobs)
            knob->setVisible (showExtra);
        for (auto& toggle : extraToggles)
            toggle->setVisible (showExtra);
        if (expandButton != nullptr)
            expandButton->setVisible (! rackCollapsed);
        if (searchButton != nullptr)
            searchButton->setVisible (! rackCollapsed);
        if (configureButton != nullptr)
            configureButton->setVisible (! rackCollapsed);
        if (pinnedTabButton != nullptr)
            pinnedTabButton->setVisible (! rackCollapsed);
        if (banksTabButton != nullptr)
            banksTabButton->setVisible (! rackCollapsed);
        if (prevBankButton != nullptr)
            prevBankButton->setVisible (! rackCollapsed);
        if (nextBankButton != nullptr)
            nextBankButton->setVisible (! rackCollapsed);
        for (auto& b : unpinButtons)
            b->setVisible (! rackCollapsed);
        for (auto& b : emptyPinSlots)
            b->setVisible (! rackCollapsed);
        if (scopePeakReadout != nullptr)
            scopePeakReadout->setVisible (! rackCollapsed);
        for (auto& knob : extraKnobs)
            knob->repaint();
        for (auto& toggle : extraToggles)
            toggle->repaint();
        if (eqDisplay != nullptr)
            eqDisplay->setVisible (! rackCollapsed);
        if (eqBar != nullptr)
            eqBar->setVisible (! rackCollapsed);
        if (inlineDrumGrid != nullptr)
            inlineDrumGrid->setVisible (! rackCollapsed);
        repaint();
    }

private:
    int layoutHeaderButtons (juce::Rectangle<int> r, int topOffset)
    {
        int rightX = r.getRight() - 22;
        const int y = r.getY() + topOffset;
        if (rackHeader)
        {
            foldButton.setBounds (rightX - 18, y, 18, 18);
            rightX -= 20;
        }
        else
        {
            foldButton.setBounds ({});
        }
        removeButton.setBounds (rightX - 18, y, 18, 18);
        rightX -= 20;
        openButton.setBounds (rightX - 20, y, 20, 18);
        rightX -= 23;
        moveRightButton.setBounds (rightX - 16, y, 16, 18);
        rightX -= 17;
        moveLeftButton.setBounds (rightX - 16, y, 16, 18);
        rightX -= 17;
        return rightX;
    }

    int headerTitleRightLimit (int cardRight) const noexcept
    {
        int limit = cardRight - 22;
        const auto clampTo = [&limit] (const juce::Component& c)
        {
            if (c.isVisible() && c.getWidth() > 0)
                limit = std::min (limit, c.getX());
        };
        clampTo (removeButton);
        clampTo (openButton);
        clampTo (moveRightButton);
        clampTo (moveLeftButton);
        if (expandButton != nullptr) clampTo (*expandButton);
        if (configureButton != nullptr) clampTo (*configureButton);
        if (searchButton != nullptr) clampTo (*searchButton);
        return limit - 6;
    }

    void selectEqBand (int band)
    {
        selectedEqBand = std::clamp (band, 0, 7);
        if (info.pluginIdentifier == AudioEngine::eqMasterPluginIdentifier && inlineKnobs.size() >= 3)
        {
            const auto p = "band" + juce::String (selectedEqBand + 1) + "_";
            inlineKnobs[0]->setParameter (p + "frequency", "Freq", false);
            inlineKnobs[1]->setParameter (p + "gain", "Gain", true);
            inlineKnobs[2]->setParameter (p + "quality", "Q", false);
        }
        for (auto& knob : extraKnobs)
            knob->repaint();
        for (auto& toggle : extraToggles)
            toggle->repaint();
        if (eqDisplay != nullptr)
            eqDisplay->repaint();
        if (eqBar != nullptr)
            eqBar->repaint();
    }

    void buildInlineControls()
    {
        bypassButton.setPillMode (true);
        openButton.setHeaderPlate (true);
        removeButton.setSubtleHeader (true);

        const auto onChildSelect = [this] (juce::ModifierKeys mods)
        {
            owner.selectDevice (info, mods);
        };
        const auto onChildContextMenu = [this] (juce::Point<int> screenPos)
        {
            owner.showDeviceContextMenu (info.id, screenPos);
        };
        const auto onEdited = [this] { repaint(); };

        const auto addKnob = [this, &onEdited, &onChildSelect, &onChildContextMenu] (
            const juce::String& paramId, const juce::String& label, bool bipolar = false)
        {
            auto knob = std::make_unique<InlineKnob> (
                bridge, paramId, label, bipolar, onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*knob);
            inlineKnobs.push_back (std::move (knob));
        };

        const auto addToggle = [this, &onEdited, &onChildSelect, &onChildContextMenu] (
            const juce::String& paramId, const juce::String& label)
        {
            auto pill = std::make_unique<InlineTogglePill> (
                bridge, paramId, label, onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*pill);
            inlineToggles.push_back (std::move (pill));
        };

        const auto& id = info.pluginIdentifier;
        if (id == AudioEngine::harmonicMasterPluginIdentifier)
        {
            addKnob ("input_db", "Input", true);
            addKnob ("effect", "Effect");
            addKnob ("curve", "Curve", true);
            addKnob ("output_db", "Output", true);
            addToggle ("band_split", "3-Band");
            addToggle ("clip_0db", "Clip 0dB");
        }
        else if (id == AudioEngine::compMasterPluginIdentifier)
        {
            addKnob ("threshold", "Thresh");
            addKnob ("ratio", "Ratio");
            addKnob ("attack", "Attack");
            addKnob ("release", "Release");
            addKnob ("output_gain", "Out", true);
        }
        else if (id == AudioEngine::eqMasterPluginIdentifier)
        {
            eqDisplay = std::make_unique<EqInlineDisplay> (
                bridge,
                [this] { return selectedEqBand; },
                [this] (int band) { selectEqBand (band); },
                onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*eqDisplay);

            eqBar = std::make_unique<EqInlineBar> (
                bridge,
                [this] { return selectedEqBand; },
                [this] (int band) { selectEqBand (band); },
                onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*eqBar);

            addKnob ("band1_frequency", "Freq", false);
            addKnob ("band1_gain", "Gain", true);
            addKnob ("band1_quality", "Q", false);
            addKnob ("output_gain", "Out", true);
            selectEqBand (0);
        }
        else if (id == AudioEngine::drumRackPluginIdentifier)
        {
            const int tid = owner.trackId;
            const int did = info.id;
            inlineDrumGrid = std::make_unique<InlineDrumGrid> (
                [this, tid, did] (int pad)
                {
                    if (owner.onTriggerDrumPad)
                        owner.onTriggerDrumPad (tid, did, pad);
                },
                [this, tid, did] (int pad, const juce::File& file)
                {
                    return owner.onLoadDrumPadSample && owner.onLoadDrumPadSample (tid, did, pad, file);
                },
                onChildSelect, onChildContextMenu);
            addAndMakeVisible (*inlineDrumGrid);
        }
        else if (id == AudioEngine::chainMasterPluginIdentifier)
        {
            addKnob ("mix", "Mix");
            addKnob ("trim_db", "Trim", true);
            addKnob ("smooth", "Smooth");
            addKnob ("division", "Sync");

            sidechainBadgeButton = std::make_unique<MiniTextBadgeButton> (
                sidechainBadgeText(), MiniTextBadgeButton::Style::ActionWarm,
                "Select sidechain trigger track or Sync");
            sidechainBadgeButton->setClickingTogglesState (false);
            sidechainBadgeButton->setToggleState (currentSidechainId() > 0, juce::dontSendNotification);
            sidechainBadgeButton->onClick = [this] { showSidechainMenu(); };
            addAndMakeVisible (*sidechainBadgeButton);
        }
        else if (id == AudioEngine::utilityPluginIdentifier)
        {
            addKnob ("gain", "Gain", true);
            addKnob ("width", "Width");
            addKnob ("balance", "Pan", true);
        }
        else if (id == AudioEngine::sampleMasterPluginIdentifier)
        {
            addKnob ("gain_db", "Gain", true);
            addKnob ("root_note", "Root");
            addKnob ("transpose", "Transp", true);
            addKnob ("fine_cents", "Fine", true);
        }
        else if (id == AudioEngine::chorusMasterPluginIdentifier)
        {
            addKnob ("rate", "Rate");
            addKnob ("depth", "Depth");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::delayMasterPluginIdentifier)
        {
            addKnob ("delay_ms", "Time");
            addKnob ("feedback", "Feedback");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::echoMasterPluginIdentifier)
        {
            addKnob ("delay_ms", "Echo");
            addKnob ("feedback", "Feedback");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::reverbMasterPluginIdentifier)
        {
            addKnob ("decay_s", "Decay");
            addKnob ("size", "Size");
            addKnob ("mix", "Mix");
        }
        else if (id == AudioEngine::filterMasterPluginIdentifier)
        {
            addKnob ("cutoff", "Cutoff");
            addKnob ("q", "Res");
            addKnob ("mix", "Mix");

            filterModeBadgeButton = std::make_unique<MiniTextBadgeButton> (
                filterBadgeText(), MiniTextBadgeButton::Style::ActionWarm,
                "Select filter type and slope");
            filterModeBadgeButton->setClickingTogglesState (false);
            filterModeBadgeButton->onClick = [this] { showFilterModeMenu(); };
            addAndMakeVisible (*filterModeBadgeButton);
        }
        else if (id == AudioEngine::scopeMasterPluginIdentifier)
        {
            scopePeakReadout = std::make_unique<PeakReadoutPill>();
            scopePeakReadout->setInterceptsMouseClicks (false, false);
            addAndMakeVisible (*scopePeakReadout);
        }

        const auto& extraKnobSpecs = nativeSecondaryKnobs (id);
        const auto& extraToggleSpecs = nativeSecondaryToggles (id);
        for (const auto& spec : extraKnobSpecs)
        {
            auto knob = std::make_unique<InlineKnob> (
                bridge, spec.id, spec.label, spec.bipolar, onEdited, onChildSelect, onChildContextMenu);
            addChildComponent (*knob);
            extraKnobs.push_back (std::move (knob));
        }
        for (const auto& spec : extraToggleSpecs)
        {
            auto pill = std::make_unique<InlineTogglePill> (
                bridge, spec.id, spec.label, onEdited, onChildSelect, onChildContextMenu);
            addChildComponent (*pill);
            extraToggles.push_back (std::move (pill));
        }
        if (! extraKnobs.empty() || ! extraToggles.empty())
        {
            const bool expanded = isNativeExpanded();
            expandButton = std::make_unique<MiniTextBadgeButton> (
                expanded ? "< Less" : "> More", MiniTextBadgeButton::Style::Header,
                "Show or hide extra parameters for this device");
            expandButton->setClickingTogglesState (false);
            expandButton->setToggleState (expanded, juce::dontSendNotification);
            expandButton->onClick = [this]
            {
                auto& state = owner.deviceUiStates[info.id];
                state.nativeExpanded = ! state.nativeExpanded;
                expandButton->setButtonText (state.nativeExpanded ? "< Less" : "> More");
                expandButton->setToggleState (state.nativeExpanded, juce::dontSendNotification);
                owner.resized();
                owner.repaint();
            };
            addAndMakeVisible (*expandButton);
        }
    }

    bool isNativeExpanded() const noexcept
    {
        if (extraKnobs.empty() && extraToggles.empty())
            return false;
        const auto it = owner.deviceUiStates.find (info.id);
        return it != owner.deviceUiStates.end() && it->second.nativeExpanded;
    }

    int extraSectionWidth() const noexcept
    {
        if (! isNativeExpanded())
            return 0;
        const int totalItems = static_cast<int> (extraKnobs.size() + extraToggles.size());
        const int cols = totalItems <= 3 ? std::min (2, std::max (1, totalItems))
                       : (totalItems <= 4 ? 2 : 3);
        return cols * 58 + 16;
    }

    int totalBankCount() const noexcept
    {
        const int count = static_cast<int> (info.automatableParameters.size());
        return std::max (1, (count + 7) / 8);
    }

    void buildVstControls()
    {
        bypassButton.setPillMode (true);
        openButton.setHeaderPlate (true);
        removeButton.setSubtleHeader (true);
        if (info.automatableParameters.empty())
            return;

        auto& uiState = owner.deviceUiStates[info.id];
        if (info.automatableParameters.size() > 8)
        {
            const auto stored = DevicePinStore::loadPinnedIds (info.pluginIdentifier);
            for (const auto& pid : stored)
            {
                const bool exists = std::any_of (info.automatableParameters.begin(),
                                                 info.automatableParameters.end(),
                    [&pid] (const auto& candidate) { return candidate.id == pid; });
                if (exists && ! isParameterPinned (pid))
                    pinnedIds.push_back (pid);
            }
            if (! uiState.tabInitialized)
            {
                uiState.vstTab = pinnedIds.empty()
                    ? DeviceView::DeviceBoxUiState::VstTab::Banks
                    : DeviceView::DeviceBoxUiState::VstTab::Pinned;
                uiState.tabInitialized = true;
            }
            uiState.bankIndex = std::clamp (uiState.bankIndex, 0, totalBankCount() - 1);

            searchButton = std::make_unique<MiniTextBadgeButton> (
                "Find", MiniTextBadgeButton::Style::Header,
                "Search and pin a plugin parameter");
            searchButton->onClick = [this] { showParameterPicker(); };
            addAndMakeVisible (*searchButton);

            configureButton = std::make_unique<MiniTextBadgeButton> (
                "Cfg", MiniTextBadgeButton::Style::ActionWarm,
                "Configure mode: touch controls in the plugin window to pin them here");
            configureButton->setToggleState (uiState.configuring, juce::dontSendNotification);
            configureButton->onClick = [this]
            {
                auto& state = owner.deviceUiStates[info.id];
                state.configuring = ! state.configuring;
                configureButton->setToggleState (state.configuring, juce::dontSendNotification);
                if (state.configuring)
                {
                    state.vstTab = DeviceView::DeviceBoxUiState::VstTab::Pinned;
                    state.tabInitialized = true;
                }
                rebuildVstSlots();
                resized();
                repaint();
            };
            addAndMakeVisible (*configureButton);

            pinnedTabButton = std::make_unique<MiniTextBadgeButton> (
                "Pinned", MiniTextBadgeButton::Style::Segment,
                "Show pinned parameters on the device card");
            pinnedTabButton->onClick = [this]
            {
                auto& state = owner.deviceUiStates[info.id];
                state.vstTab = DeviceView::DeviceBoxUiState::VstTab::Pinned;
                state.tabInitialized = true;
                rebuildVstSlots();
                resized();
                repaint();
            };
            addAndMakeVisible (*pinnedTabButton);

            banksTabButton = std::make_unique<MiniTextBadgeButton> (
                "Banks", MiniTextBadgeButton::Style::Segment,
                "Browse all parameters in banks of 8");
            banksTabButton->onClick = [this]
            {
                auto& state = owner.deviceUiStates[info.id];
                state.vstTab = DeviceView::DeviceBoxUiState::VstTab::Banks;
                state.tabInitialized = true;
                rebuildVstSlots();
                resized();
                repaint();
            };
            addAndMakeVisible (*banksTabButton);

            prevBankButton = std::make_unique<MiniTextBadgeButton> (
                "<", MiniTextBadgeButton::Style::Pager, "Previous bank");
            prevBankButton->onClick = [this]
            {
                auto& state = owner.deviceUiStates[info.id];
                state.vstTab = DeviceView::DeviceBoxUiState::VstTab::Banks;
                state.tabInitialized = true;
                const int total = totalBankCount();
                state.bankIndex = (state.bankIndex - 1 + total) % total;
                rebuildVstSlots();
                resized();
                repaint();
            };
            addAndMakeVisible (*prevBankButton);

            nextBankButton = std::make_unique<MiniTextBadgeButton> (
                ">", MiniTextBadgeButton::Style::Pager, "Next bank");
            nextBankButton->onClick = [this]
            {
                auto& state = owner.deviceUiStates[info.id];
                state.vstTab = DeviceView::DeviceBoxUiState::VstTab::Banks;
                state.tabInitialized = true;
                const int total = totalBankCount();
                state.bankIndex = (state.bankIndex + 1) % total;
                rebuildVstSlots();
                resized();
                repaint();
            };
            addAndMakeVisible (*nextBankButton);
        }

        rebuildVstSlots();
    }

    void rebuildVstSlots()
    {
        for (auto& knob : inlineKnobs)
            removeChildComponent (knob.get());
        for (auto& btn : unpinButtons)
            removeChildComponent (btn.get());
        for (auto& slot : emptyPinSlots)
            removeChildComponent (slot.get());
        inlineKnobs.clear();
        unpinButtons.clear();
        emptyPinSlots.clear();

        if (info.automatableParameters.empty())
            return;

        const auto onChildSelect = [this] (juce::ModifierKeys mods)
        {
            owner.selectDevice (info, mods);
        };
        const auto onChildContextMenu = [this] (juce::Point<int> screenPos)
        {
            owner.showDeviceContextMenu (info.id, screenPos);
        };
        const auto onEdited = [this] { repaint(); };

        const auto addVstKnob = [this, &onEdited, &onChildSelect, &onChildContextMenu] (
            const DeviceInfo::Parameter& param)
        {
            auto knob = std::make_unique<InlineKnob> (
                bridge, param.id, param.name, false, onEdited, onChildSelect, onChildContextMenu);
            addAndMakeVisible (*knob);
            inlineKnobs.push_back (std::move (knob));
        };

        if (info.automatableParameters.size() <= 8)
        {
            for (const auto& param : info.automatableParameters)
                addVstKnob (param);
            return;
        }

        const auto& uiState = owner.deviceUiStates[info.id];
        if (pinnedTabButton != nullptr && banksTabButton != nullptr)
        {
            const bool isPinnedTab = uiState.vstTab == DeviceView::DeviceBoxUiState::VstTab::Pinned;
            pinnedTabButton->setToggleState (isPinnedTab, juce::dontSendNotification);
            banksTabButton->setToggleState (! isPinnedTab, juce::dontSendNotification);
        }
        if (configureButton != nullptr)
            configureButton->setToggleState (uiState.configuring, juce::dontSendNotification);

        if (uiState.vstTab == DeviceView::DeviceBoxUiState::VstTab::Pinned)
        {
            for (const auto& pid : pinnedIds)
            {
                const auto found = std::find_if (info.automatableParameters.begin(),
                                                 info.automatableParameters.end(),
                    [&pid] (const auto& candidate) { return candidate.id == pid; });
                if (found == info.automatableParameters.end())
                    continue;
                addVstKnob (*found);
                if (uiState.configuring)
                {
                    auto unpin = std::make_unique<MiniUnpinBadgeButton>();
                    unpin->onClick = [this, pid]
                    {
                        std::erase (pinnedIds, pid);
                        DevicePinStore::savePinnedIds (info.pluginIdentifier, pinnedIds);
                        rebuildVstSlots();
                        resized();
                        repaint();
                    };
                    addAndMakeVisible (*unpin);
                    unpin->toFront (false);
                    unpinButtons.push_back (std::move (unpin));
                }
            }
            const int filled = static_cast<int> (inlineKnobs.size());
            for (int slot = filled; slot < DevicePinStore::maxPinnedCount; ++slot)
            {
                auto emptySlot = std::make_unique<EmptyPinSlotButton>();
                emptySlot->onClick = [this] { showParameterPicker(); };
                addAndMakeVisible (*emptySlot);
                emptyPinSlots.push_back (std::move (emptySlot));
            }
        }
        else
        {
            const int start = std::clamp (uiState.bankIndex, 0, totalBankCount() - 1) * 8;
            const int end = std::min (start + 8, static_cast<int> (info.automatableParameters.size()));
            for (int i = start; i < end; ++i)
                addVstKnob (info.automatableParameters[static_cast<std::size_t> (i)]);
        }
    }

    void showParameterPicker()
    {
        if (info.automatableParameters.empty())
            return;
        auto* anchor = searchButton != nullptr ? static_cast<juce::Component*> (searchButton.get())
                                               : static_cast<juce::Component*> (this);
        const bool full = static_cast<int> (pinnedIds.size()) >= DevicePinStore::maxPinnedCount;
        auto popup = std::make_unique<ParameterPickerPopup> (
            info.automatableParameters, pinnedIds, bridge, full,
            [safe = juce::Component::SafePointer<Box> (this)] (const juce::String& pid, bool alreadyPinned)
            {
                if (safe == nullptr)
                    return;
                auto& uiState = safe->owner.deviceUiStates[safe->info.id];
                if (alreadyPinned)
                {
                    uiState.vstTab = DeviceView::DeviceBoxUiState::VstTab::Pinned;
                    uiState.tabInitialized = true;
                }
                else if (static_cast<int> (safe->pinnedIds.size()) < DevicePinStore::maxPinnedCount)
                {
                    safe->pinnedIds.push_back (pid);
                    DevicePinStore::savePinnedIds (safe->info.pluginIdentifier, safe->pinnedIds);
                    uiState.vstTab = DeviceView::DeviceBoxUiState::VstTab::Pinned;
                    uiState.tabInitialized = true;
                }
                else
                {
                    const auto found = std::find_if (safe->info.automatableParameters.begin(),
                                                     safe->info.automatableParameters.end(),
                        [&pid] (const auto& candidate) { return candidate.id == pid; });
                    if (found != safe->info.automatableParameters.end())
                    {
                        const int index = static_cast<int> (
                            std::distance (safe->info.automatableParameters.begin(), found));
                        uiState.vstTab = DeviceView::DeviceBoxUiState::VstTab::Banks;
                        uiState.bankIndex = index / 8;
                        uiState.tabInitialized = true;
                    }
                }
                safe->rebuildVstSlots();
                safe->resized();
                safe->repaint();
            });
        juce::CallOutBox::launchAsynchronously (
            std::move (popup), anchor->getScreenBounds(), nullptr);
    }

    void layoutVstControls (juce::Rectangle<int> cardBounds)
    {
        auto body = cardBounds.reduced (10, 6).withTrimmedTop (28);
        if (body.isEmpty())
            return;

        if (info.automatableParameters.size() > 8)
        {
            vstSubbarBounds = body.removeFromTop (20);
            body.removeFromTop (4);
            auto sub = vstSubbarBounds;
            if (pinnedTabButton != nullptr)
                pinnedTabButton->setBounds (sub.removeFromLeft (54));
            sub.removeFromLeft (3);
            if (banksTabButton != nullptr)
                banksTabButton->setBounds (sub.removeFromLeft (50));
            if (nextBankButton != nullptr)
                nextBankButton->setBounds (sub.removeFromRight (18));
            sub.removeFromRight (38);
            if (prevBankButton != nullptr)
                prevBankButton->setBounds (sub.removeFromRight (18));
        }
        else
        {
            vstSubbarBounds = {};
        }

        vstGridBounds = body;
        const int totalSlots = static_cast<int> (inlineKnobs.size() + emptyPinSlots.size());
        if (totalSlots <= 0)
            return;

        const int cols = info.automatableParameters.size() > 8
            ? 4
            : std::clamp (totalSlots, 1, 4);
        const int rows = totalSlots > cols ? 2 : 1;
        const int cellW = body.getWidth() / std::max (1, cols);
        const int cellH = std::max (36, body.getHeight() / rows);

        int slotIndex = 0;
        for (std::size_t i = 0; i < inlineKnobs.size(); ++i, ++slotIndex)
        {
            const int row = slotIndex / cols;
            const int col = slotIndex % cols;
            const auto cell = juce::Rectangle<int> (
                body.getX() + col * cellW, body.getY() + row * cellH, cellW, cellH);
            inlineKnobs[i]->setBounds (cell);
            if (i < unpinButtons.size())
            {
                unpinButtons[i]->setBounds (cell.getRight() - 15, cell.getY() + 1, 14, 14);
                unpinButtons[i]->toFront (false);
            }
        }
        for (std::size_t i = 0; i < emptyPinSlots.size(); ++i, ++slotIndex)
        {
            const int row = slotIndex / cols;
            const int col = slotIndex % cols;
            const auto cell = juce::Rectangle<int> (
                body.getX() + col * cellW, body.getY() + row * cellH, cellW, cellH);
            emptyPinSlots[i]->setBounds (cell.reduced (4, 6));
        }
    }

    void paintVstHeaderAndSubbar (juce::Graphics& g, juce::Rectangle<float> r, bool bypassed)
    {
        g.setColour (bypassed ? theme::textDim() : theme::text());
        g.setFont (theme::fontOptions (12.5f, juce::Font::bold));
        const int titleLeft = static_cast<int> (r.getX()) + 44;
        const int titleRight = std::max (titleLeft + 24,
                                         headerTitleRightLimit (static_cast<int> (r.getRight())));
        g.drawText (info.name, titleLeft, static_cast<int> (r.getY()) + 8,
                    titleRight - titleLeft, 18, juce::Justification::centredLeft, true);

        g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.65f));
        g.drawHorizontalLine (juce::roundToInt (r.getY() + 31.0f), r.getX() + 8.0f, r.getRight() - 8.0f);

        if (! vstSubbarBounds.isEmpty() && info.automatableParameters.size() > 8)
        {
            const auto& uiState = owner.deviceUiStates[info.id];
            const auto readout = uiState.vstTab == DeviceView::DeviceBoxUiState::VstTab::Pinned
                ? juce::String (pinnedIds.size()) + "/8"
                : juce::String (uiState.bankIndex + 1) + "/" + juce::String (totalBankCount());
            const auto textBox = juce::Rectangle<int> (
                vstSubbarBounds.getRight() - 56, vstSubbarBounds.getY(), 38, vstSubbarBounds.getHeight());
            g.setColour (uiState.configuring ? theme::warning() : theme::textDim());
            g.setFont (theme::fontOptions (10.5f, uiState.configuring ? juce::Font::bold : juce::Font::plain));
            g.drawText (readout, textBox, juce::Justification::centred, false);
        }
    }

    void layoutInlineControls (juce::Rectangle<int> cardBounds)
    {
        auto body = cardBounds.reduced (10, 8).withTrimmedTop (26);
        const auto& id = info.pluginIdentifier;
        extraDividerX = 0.0f;
        const int extraW = extraSectionWidth();
        if (extraW > 0 && body.getWidth() > extraW + 80)
        {
            auto extraArea = body.removeFromRight (extraW);
            extraDividerX = static_cast<float> (extraArea.getX() + 2);
            extraArea.removeFromLeft (10);
            body.removeFromRight (6);

            const int toggleCount = static_cast<int> (extraToggles.size());
            if (toggleCount > 0)
            {
                auto toggleRow = extraArea.removeFromBottom (20);
                extraArea.removeFromBottom (4);
                const int pillW = toggleRow.getWidth() / std::max (1, toggleCount);
                for (int i = 0; i < toggleCount; ++i)
                {
                    extraToggles[static_cast<std::size_t> (i)]->setVisible (true);
                    extraToggles[static_cast<std::size_t> (i)]->setBounds (
                        juce::Rectangle<int> (toggleRow.getX() + i * pillW, toggleRow.getY(),
                                              pillW, 18).reduced (2, 0));
                }
            }
            const int knobCount = static_cast<int> (extraKnobs.size());
            const int cols = knobCount <= 3 ? std::min (2, std::max (1, knobCount))
                           : (knobCount <= 4 ? 2 : 3);
            const int rows = knobCount > cols ? 2 : 1;
            const int cellW = extraArea.getWidth() / std::max (1, cols);
            const int cellH = std::max (36, extraArea.getHeight() / std::max (1, rows));
            for (int i = 0; i < knobCount; ++i)
            {
                extraKnobs[static_cast<std::size_t> (i)]->setVisible (true);
                const int row = i / cols;
                const int col = i % cols;
                extraKnobs[static_cast<std::size_t> (i)]->setBounds (
                    extraArea.getX() + col * cellW, extraArea.getY() + row * cellH, cellW, cellH);
            }
        }
        else
        {
            for (auto& knob : extraKnobs)
                knob->setVisible (false);
            for (auto& toggle : extraToggles)
                toggle->setVisible (false);
        }
        if (body.isEmpty())
        {
            displayBounds = {};
            meterBounds = {};
            return;
        }

        if (id == AudioEngine::meterMasterPluginIdentifier)
        {
            displayBounds = {};
            meterBounds = body.toFloat();
            return;
        }

        if (id == AudioEngine::drumRackPluginIdentifier)
        {
            displayBounds = {};
            meterBounds = body.removeFromRight (22).toFloat();
            body.removeFromRight (6);
            if (inlineDrumGrid != nullptr)
                inlineDrumGrid->setBounds (body);
            return;
        }

        const bool isComp = id == AudioEngine::compMasterPluginIdentifier;
        const bool hasMeter = id == AudioEngine::harmonicMasterPluginIdentifier
                           || id == AudioEngine::eqMasterPluginIdentifier
                           || isComp
                           || id == AudioEngine::chainMasterPluginIdentifier
                           || id == AudioEngine::utilityPluginIdentifier
                           || id == AudioEngine::chorusMasterPluginIdentifier
                           || id == AudioEngine::delayMasterPluginIdentifier
                           || id == AudioEngine::echoMasterPluginIdentifier
                           || id == AudioEngine::reverbMasterPluginIdentifier
                           || id == AudioEngine::filterMasterPluginIdentifier
                           || id == AudioEngine::scopeMasterPluginIdentifier
                           || id == AudioEngine::sampleMasterPluginIdentifier;
        if (hasMeter)
        {
            meterBounds = body.removeFromRight (isComp ? 40 : 20).toFloat();
            body.removeFromRight (6);
        }
        else
        {
            meterBounds = {};
        }

        if (id == AudioEngine::eqMasterPluginIdentifier && eqDisplay != nullptr && eqBar != nullptr)
        {
            const int knobAreaH = std::clamp (body.getHeight() / 3, 46, 54);
            auto knobRow = body.removeFromBottom (knobAreaH);
            body.removeFromBottom (4);
            auto barRow = body.removeFromBottom (18);
            body.removeFromBottom (4);
            eqDisplay->setBounds (body);
            eqBar->setBounds (barRow);
            displayBounds = {};

            const int count = static_cast<int> (inlineKnobs.size());
            const int colW = knobRow.getWidth() / std::max (1, count);
            for (int i = 0; i < count; ++i)
                inlineKnobs[static_cast<std::size_t> (i)]->setBounds (
                    knobRow.getX() + i * colW, knobRow.getY(), colW, knobRow.getHeight());
            return;
        }

        if (inlineKnobs.empty())
        {
            if (id == AudioEngine::scopeMasterPluginIdentifier && scopePeakReadout != nullptr)
            {
                auto peakRow = body.removeFromTop (18);
                body.removeFromTop (4);
                const int pillW = std::min (62, peakRow.getWidth());
                scopePeakLabelBounds = peakRow.withTrimmedRight (pillW + 4);
                scopePeakReadout->setBounds (peakRow.removeFromRight (pillW).withHeight (17));
            }
            else
            {
                scopePeakLabelBounds = {};
            }
            displayBounds = body.toFloat();
            return;
        }

        const int knobAreaH = std::clamp (body.getHeight() / 2, 50, 58);
        auto knobRow = body.removeFromBottom (knobAreaH);
        body.removeFromBottom (6);

        displayBounds = body.toFloat();
        if (id == AudioEngine::harmonicMasterPluginIdentifier && inlineToggles.size() == 2)
        {
            const int pillX = body.getX() + 5;
            const int pillY = body.getY() + 5;
            inlineToggles[0]->setBounds (pillX, pillY, 46, 16);
            inlineToggles[1]->setBounds (pillX + 50, pillY, 52, 16);
            inlineToggles[0]->toFront (false);
            inlineToggles[1]->toFront (false);
        }
        else if (id == AudioEngine::chainMasterPluginIdentifier && sidechainBadgeButton != nullptr)
        {
            const int badgeW = std::clamp (body.getWidth() - 16, 68, 108);
            sidechainBadgeButton->setBounds (body.getX() + 5, body.getY() + 5, badgeW, 17);
            sidechainBadgeButton->toFront (false);
        }
        else if (id == AudioEngine::filterMasterPluginIdentifier && filterModeBadgeButton != nullptr)
        {
            const int badgeW = std::clamp (body.getWidth() - 16, 64, 86);
            filterModeBadgeButton->setBounds (body.getX() + 5, body.getY() + 5, badgeW, 17);
            filterModeBadgeButton->toFront (false);
        }
        const int count = static_cast<int> (inlineKnobs.size());
        const int colW = knobRow.getWidth() / std::max (1, count);
        for (int i = 0; i < count; ++i)
            inlineKnobs[static_cast<std::size_t> (i)]->setBounds (
                knobRow.getX() + i * colW, knobRow.getY(), colW, knobRow.getHeight());
    }

    void paintNativeHeaderAndBody (juce::Graphics& g, juce::Rectangle<float> r, bool bypassed)
    {
        g.setColour (bypassed ? theme::textDim() : theme::text());
        g.setFont (theme::fontOptions (13.5f, juce::Font::bold));
        const int titleLeft = static_cast<int> (r.getX()) + 44;
        const int titleRight = std::max (titleLeft + 20,
                                         headerTitleRightLimit (static_cast<int> (r.getRight())));
        g.drawText (info.name, titleLeft, static_cast<int> (r.getY()) + 6,
                    titleRight - titleLeft, 20, juce::Justification::centredLeft, true);

        g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.65f));
        g.drawHorizontalLine (juce::roundToInt (r.getY() + 30.0f), r.getX() + 8.0f, r.getRight() - 8.0f);
        if (extraDividerX > 0.0f)
        {
            g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.75f));
            for (float y = r.getY() + 36.0f; y < r.getBottom() - 8.0f; y += 7.0f)
                g.drawVerticalLine (juce::roundToInt (extraDividerX), y, std::min (y + 4.0f, r.getBottom() - 8.0f));
        }

        const auto& id = info.pluginIdentifier;
        if (id == AudioEngine::meterMasterPluginIdentifier)
        {
            paintMeterMasterCard (g, r.reduced (10.0f, 8.0f).withTrimmedTop (28.0f));
            return;
        }

        if (! displayBounds.isEmpty() && displayBounds.getHeight() > 14.0f)
            paintDisplayArea (g, displayBounds);

        if (id == AudioEngine::scopeMasterPluginIdentifier && ! scopePeakLabelBounds.isEmpty())
        {
            g.setColour (theme::textDim());
            g.setFont (Fonts::label (9.0f));
            g.drawText ("L / R  PEAK", scopePeakLabelBounds,
                        juce::Justification::centredLeft, false);
        }

        if (id == AudioEngine::compMasterPluginIdentifier)
        {
            paintCompMeters (g, meterBounds);
            return;
        }

        if (! meterBounds.isEmpty())
            paintStereoMeter (g, meterBounds, smoothedOutLeft, smoothedOutRight);
    }

    void paintDisplayWell (juce::Graphics& g, juce::Rectangle<float> box)
    {
        g.setColour (theme::background().darker (0.20f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.85f));
        g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (theme::gridLine().withAlpha (0.30f));
        for (int i = 1; i < 4; ++i)
        {
            const float x = box.getX() + box.getWidth() * static_cast<float> (i) * 0.25f;
            g.drawVerticalLine (juce::roundToInt (x), box.getY() + 2.0f, box.getBottom() - 2.0f);
        }
        for (int i = 1; i < 3; ++i)
        {
            const float y = box.getY() + box.getHeight() * static_cast<float> (i) / 3.0f;
            g.drawHorizontalLine (juce::roundToInt (y), box.getX() + 2.0f, box.getRight() - 2.0f);
        }
    }

    void paintDisplayArea (juce::Graphics& g, juce::Rectangle<float> box)
    {
        paintDisplayWell (g, box);
        g.saveState();
        g.reduceClipRegion (box.reduced (1.5f).toNearestInt());

        const auto& id = info.pluginIdentifier;
        const auto curveAccent = precisionCurveAccent();
        juce::Path curve;
        const int steps = 48;
        if (id == AudioEngine::harmonicMasterPluginIdentifier)
        {
            const float drive = 0.8f + readParamNormalized (bridge, "input_db", 0.5f) * 2.8f;
            const float density = readParamNormalized (bridge, "effect", 0.0f);
            const float bias = (readParamNormalized (bridge, "curve", 0.5f) - 0.5f) * 1.4f;
            juce::Path fillPath;
            for (int i = 0; i <= steps; ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (steps);
                const float xNorm = t * 2.0f - 1.0f;
                const float shaped = std::tanh (xNorm * (drive + density * 2.0f) + bias) * 0.82f;
                const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
                const float py = box.getCentreY() - shaped * (box.getHeight() * 0.42f);
                if (i == 0)
                {
                    curve.startNewSubPath (px, py);
                    fillPath.startNewSubPath (px, box.getBottom() - 2.0f);
                    fillPath.lineTo (px, py);
                }
                else
                {
                    curve.lineTo (px, py);
                    fillPath.lineTo (px, py);
                }
            }
            fillPath.lineTo (box.getRight() - 4.0f, box.getBottom() - 2.0f);
            fillPath.closeSubPath();
            g.setColour (curveAccent.withAlpha (0.14f));
            g.fillPath (fillPath);
            g.setColour (curveAccent.withAlpha (0.92f));
            g.strokePath (curve, juce::PathStrokeType (1.8f));
        }
        else if (id == AudioEngine::compMasterPluginIdentifier)
        {
            const float threshNorm = std::clamp (readParamNormalized (bridge, "threshold", 0.55f), 0.12f, 0.88f);
            const float ratioNorm = std::clamp (readParamNormalized (bridge, "ratio", 0.35f), 0.0f, 1.0f);
            const float slope = 1.0f / (1.0f + ratioNorm * 8.0f);
            g.setColour (theme::textDim().withAlpha (0.24f));
            g.drawLine (box.getX() + 4.0f, box.getBottom() - 4.0f,
                        box.getRight() - 4.0f, box.getY() + 4.0f, 1.0f);
            juce::Path fillPath;
            for (int i = 0; i <= steps; ++i)
            {
                const float x = static_cast<float> (i) / static_cast<float> (steps);
                const float excess = x - threshNorm;
                const float softKnee = 0.08f;
                float y = x;
                if (excess > softKnee)
                    y = threshNorm + excess * slope;
                else if (excess > -softKnee)
                {
                    const float k = (excess + softKnee) / (2.0f * softKnee);
                    y = x - (1.0f - slope) * k * k * softKnee * 0.5f;
                }
                const float px = box.getX() + 4.0f + x * (box.getWidth() - 8.0f);
                const float py = box.getBottom() - 4.0f - std::clamp (y, 0.0f, 1.0f) * (box.getHeight() - 8.0f);
                if (i == 0)
                {
                    curve.startNewSubPath (px, py);
                    fillPath.startNewSubPath (px, box.getBottom() - 4.0f);
                    fillPath.lineTo (px, py);
                }
                else
                {
                    curve.lineTo (px, py);
                    fillPath.lineTo (px, py);
                }
            }
            fillPath.lineTo (box.getRight() - 4.0f, box.getBottom() - 4.0f);
            fillPath.closeSubPath();
            g.setColour (curveAccent.withAlpha (0.14f));
            g.fillPath (fillPath);
            g.setColour (curveAccent.withAlpha (0.94f));
            g.strokePath (curve, juce::PathStrokeType (1.8f));
        }
        else if (id == AudioEngine::compMasterPluginIdentifier)
        {
            const float threshNorm = std::clamp (readParamNormalized (bridge, "threshold", 0.55f), 0.12f, 0.88f);
            const float ratioNorm = std::clamp (readParamNormalized (bridge, "ratio", 0.35f), 0.0f, 1.0f);
            const float slope = 1.0f / (1.0f + ratioNorm * 8.0f);
            g.setColour (theme::textDim().withAlpha (0.24f));
            g.drawLine (box.getX() + 4.0f, box.getBottom() - 4.0f,
                        box.getRight() - 4.0f, box.getY() + 4.0f, 1.0f);
            juce::Path fillPath;
            for (int i = 0; i <= steps; ++i)
            {
                const float x = static_cast<float> (i) / static_cast<float> (steps);
                const float excess = x - threshNorm;
                const float softKnee = 0.08f;
                float y = x;
                if (excess > softKnee)
                    y = threshNorm + excess * slope;
                else if (excess > -softKnee)
                {
                    const float k = (excess + softKnee) / (2.0f * softKnee);
                    y = x - (1.0f - slope) * k * k * softKnee * 0.5f;
                }
                const float px = box.getX() + 4.0f + x * (box.getWidth() - 8.0f);
                const float py = box.getBottom() - 4.0f - std::clamp (y, 0.0f, 1.0f) * (box.getHeight() - 8.0f);
                if (i == 0)
                {
                    curve.startNewSubPath (px, py);
                    fillPath.startNewSubPath (px, box.getBottom() - 4.0f);
                    fillPath.lineTo (px, py);
                }
                else
                {
                    curve.lineTo (px, py);
                    fillPath.lineTo (px, py);
                }
            }
            fillPath.lineTo (box.getRight() - 4.0f, box.getBottom() - 4.0f);
            fillPath.closeSubPath();
            g.setColour (curveAccent.withAlpha (0.14f));
            g.fillPath (fillPath);
            g.setColour (curveAccent.withAlpha (0.94f));
            g.strokePath (curve, juce::PathStrokeType (1.8f));
        }
        else if (id == AudioEngine::chainMasterPluginIdentifier)
        {
            for (int i = 0; i < 32; ++i)
            {
                const float t = static_cast<float> (i) / 31.0f;
                const float val = telemetry.traceCount == 32 ? telemetry.trace[static_cast<std::size_t> (i)] : t;
                const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
                const float py = box.getBottom() - 4.0f - std::clamp (val, 0.0f, 1.0f) * (box.getHeight() - 8.0f);
                if (i == 0) curve.startNewSubPath (px, py);
                else        curve.lineTo (px, py);
            }
            g.setColour (curveAccent);
            g.strokePath (curve, juce::PathStrokeType (1.8f));
            if (telemetry.phase > 0.0f)
            {
                const float phaseX = box.getX() + 4.0f + std::clamp (telemetry.phase, 0.0f, 1.0f) * (box.getWidth() - 8.0f);
                g.setColour (theme::text().withAlpha (0.75f));
                g.drawVerticalLine (juce::roundToInt (phaseX), box.getY() + 2.0f, box.getBottom() - 2.0f);
            }
        }
        else if (id == AudioEngine::filterMasterPluginIdentifier)
        {
            const float cutoff = readParamNormalized (bridge, "cutoff", 0.7f);
            const float res = readParamNormalized (bridge, "q", 0.25f);
            const int filterType = std::clamp (static_cast<int> (
                std::lround (readParamNormalized (bridge, "type", 0.0f) * 5.0f)), 0, 5);
            const float shelfOffset = (readParamNormalized (bridge, "gain", 0.5f) - 0.5f) * 0.72f;
            for (int i = 0; i <= steps; ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (steps);
                float val = 0.58f;
                switch (filterType)
                {
                    case 0: // Low Pass
                    {
                        const float slope = t <= cutoff ? 1.0f : std::exp (-(t - cutoff) * 14.0f);
                        const float bump = res * 0.42f * std::exp (-std::pow ((t - cutoff) * 16.0f, 2.0f));
                        val = slope * 0.62f + bump;
                        break;
                    }
                    case 1: // High Pass
                    {
                        const float slope = t >= cutoff ? 1.0f : std::exp (-(cutoff - t) * 14.0f);
                        const float bump = res * 0.42f * std::exp (-std::pow ((t - cutoff) * 16.0f, 2.0f));
                        val = slope * 0.62f + bump;
                        break;
                    }
                    case 2: // Band Pass
                    {
                        const float width = std::max (0.04f, 0.22f - res * 0.14f);
                        const float dist = (t - cutoff) / width;
                        val = 0.12f + (0.64f + res * 0.2f) * std::exp (-dist * dist);
                        break;
                    }
                    case 3: // Notch
                    {
                        const float width = std::max (0.03f, 0.16f - res * 0.10f);
                        const float dist = (t - cutoff) / width;
                        val = 0.62f - 0.52f * std::exp (-dist * dist);
                        break;
                    }
                    case 4: // Low Shelf
                    {
                        const float shape = 1.0f / (1.0f + std::exp ((t - cutoff) * 18.0f));
                        val = 0.52f + shelfOffset * shape;
                        break;
                    }
                    case 5: // High Shelf
                    {
                        const float shape = 1.0f / (1.0f + std::exp (-(t - cutoff) * 18.0f));
                        val = 0.52f + shelfOffset * shape;
                        break;
                    }
                    default:
                        break;
                }
                val = std::clamp (val, 0.05f, 0.95f);
                const float px = box.getX() + 3.0f + t * (box.getWidth() - 6.0f);
                const float py = box.getBottom() - 4.0f - val * (box.getHeight() - 8.0f);
                if (i == 0) curve.startNewSubPath (px, py);
                else        curve.lineTo (px, py);
            }
            g.setColour (curveAccent);
            g.strokePath (curve, juce::PathStrokeType (1.8f));
        }
        else if (id == AudioEngine::reverbMasterPluginIdentifier)
        {
            const float decay = 0.2f + readParamNormalized (bridge, "decay_s", 0.3f) * 0.8f;
            const float size = readParamNormalized (bridge, "size", 0.55f);
            juce::Path fillPath;
            for (int i = 0; i <= steps; ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (steps);
                const float amp = std::exp (-t * (4.2f - decay * 2.8f)) * (0.45f + 0.50f * size);
                const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
                const float py = box.getBottom() - 4.0f - amp * (box.getHeight() - 10.0f);
                if (i == 0)
                {
                    curve.startNewSubPath (px, py);
                    fillPath.startNewSubPath (px, box.getBottom() - 4.0f);
                    fillPath.lineTo (px, py);
                }
                else
                {
                    curve.lineTo (px, py);
                    fillPath.lineTo (px, py);
                }
            }
            fillPath.lineTo (box.getRight() - 4.0f, box.getBottom() - 4.0f);
            fillPath.closeSubPath();
            g.setColour (curveAccent.withAlpha (0.18f));
            g.fillPath (fillPath);
            g.setColour (curveAccent.withAlpha (0.90f));
            g.strokePath (curve, juce::PathStrokeType (1.7f));
        }
        else if (id == AudioEngine::delayMasterPluginIdentifier
                 || id == AudioEngine::echoMasterPluginIdentifier)
        {
            const float fb = readParamNormalized (bridge, "feedback", 0.35f);
            const int taps = 6;
            for (int i = 0; i < taps; ++i)
            {
                const float amp = std::pow (std::clamp (fb * 0.88f + 0.12f, 0.15f, 0.92f),
                                            static_cast<float> (i));
                const float tx = box.getX() + 14.0f + static_cast<float> (i) * (box.getWidth() - 28.0f) / static_cast<float> (taps - 1);
                const float th = amp * (box.getHeight() - 12.0f);
                g.setColour (curveAccent.withAlpha (0.85f - 0.10f * static_cast<float> (i)));
                g.fillRoundedRectangle (tx - 3.0f, box.getBottom() - 4.0f - th, 6.0f, th, 2.0f);
            }
        }
        else if (id == AudioEngine::scopeMasterPluginIdentifier)
        {
            scopePlot::drawPlotGrid (g, box, nullptr, nullptr, scopePlot::ChannelView::Both, false);
            if (telemetry.scopeEnvCount > 1)
            {
                const int points = telemetry.scopeEnvCount;
                scopePlot::drawEnvelopeCurve (
                    g, box, points,
                    [this] (int i) -> scopePlot::EnvelopeSample
                    {
                        const float v = telemetry.scopeRightEnv[static_cast<std::size_t> (i)];
                        return { v, -v };
                    },
                    juce::Colour (0xffa8b2c1).withAlpha (0.34f),
                    juce::Colour (0xffe2e8f0).withAlpha (0.82f), 1.0f);
                scopePlot::drawEnvelopeCurve (
                    g, box, points,
                    [this] (int i) -> scopePlot::EnvelopeSample
                    {
                        const float v = telemetry.scopeLeftEnv[static_cast<std::size_t> (i)];
                        return { v, -v };
                    },
                    juce::Colour (0xff38bdf8).withAlpha (0.28f),
                    juce::Colour (0xff7dd3fc).withAlpha (0.90f), 1.05f);
            }
            scopePlot::drawChannelLegend (g, box, scopePlot::ChannelView::Both, false);
        }
        else
        {
            const float phaseOffset = telemetry.phase * juce::MathConstants<float>::twoPi;
            const float depth = id == AudioEngine::chorusMasterPluginIdentifier
                ? readParamNormalized (bridge, "depth", 0.5f)
                : std::max (0.25f, readParamNormalized (bridge, "width", 0.5f));
            for (int i = 0; i <= steps; ++i)
            {
                const float t = static_cast<float> (i) / static_cast<float> (steps);
                const float y = std::sin (t * juce::MathConstants<float>::twoPi * 2.0f + phaseOffset)
                              * (0.22f + 0.65f * depth);
                const float px = box.getX() + 4.0f + t * (box.getWidth() - 8.0f);
                const float py = box.getCentreY() - y * (box.getHeight() * 0.36f);
                if (i == 0) curve.startNewSubPath (px, py);
                else        curve.lineTo (px, py);
            }
            g.setColour (curveAccent);
            g.strokePath (curve, juce::PathStrokeType (1.7f));
        }
        g.restoreState();
    }

    void paintStereoMeter (juce::Graphics& g, juce::Rectangle<float> bounds,
                           float leftPeak, float rightPeak)
    {
        if (bounds.isEmpty())
            return;
        auto barArea = bounds;
        juce::Rectangle<float> labelArea;
        if (barArea.getHeight() > 36.0f)
        {
            labelArea = barArea.removeFromBottom (11.0f);
            barArea.removeFromBottom (2.0f);
        }
        const float gap = 2.5f;
        const float colW = std::clamp ((barArea.getWidth() - gap) * 0.5f, 3.5f, 6.0f);
        const float totalW = colW * 2.0f + gap;
        const float startX = barArea.getCentreX() - totalW * 0.5f;
        auto leftRect = juce::Rectangle<float> (startX, barArea.getY(), colW, barArea.getHeight());
        auto rightRect = juce::Rectangle<float> (startX + colW + gap, barArea.getY(), colW, barArea.getHeight());
        drawPrecisionDeviceMeter (g, leftRect, theme::meterAmount (leftPeak));
        drawPrecisionDeviceMeter (g, rightRect, theme::meterAmount (rightPeak));
        if (! labelArea.isEmpty())
        {
            g.setColour (theme::textDim());
            g.setFont (Fonts::mono (7.5f));
            g.drawText ("OUT", labelArea.expanded (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, false);
        }
    }

    void paintCompMeters (juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        if (bounds.isEmpty())
            return;
        auto labels = bounds.removeFromBottom (11.0f);
        bounds.removeFromBottom (2.0f);
        auto grArea = bounds.removeFromLeft (bounds.getWidth() * 0.36f);
        bounds.removeFromLeft (4.0f);
        auto outArea = bounds;

        const float grAmount = std::clamp (smoothedGr / 24.0f, 0.0f, 1.0f);
        drawPrecisionDeviceMeter (
            g,
            grArea.withWidth (std::min (6.0f, grArea.getWidth())).withCentre ({ grArea.getCentreX(), grArea.getCentreY() }),
            grAmount);
        const float outGap = 2.5f;
        const float outW = std::clamp ((outArea.getWidth() - outGap) * 0.5f, 3.5f, 6.0f);
        const float outStartX = outArea.getCentreX() - (outW * 2.0f + outGap) * 0.5f;
        drawPrecisionDeviceMeter (g, { outStartX, outArea.getY(), outW, outArea.getHeight() },
                                  theme::meterAmount (smoothedOutLeft));
        drawPrecisionDeviceMeter (g, { outStartX + outW + outGap, outArea.getY(), outW, outArea.getHeight() },
                                  theme::meterAmount (smoothedOutRight));

        g.setColour (theme::textDim());
        g.setFont (Fonts::mono (7.5f));
        g.drawText ("GR", labels.withWidth (grArea.getWidth()).expanded (2.0f, 0.0f).toNearestInt(),
                    juce::Justification::centred, false);
        g.drawText ("OUT", labels.withLeft (outArea.getX()).expanded (2.0f, 0.0f).toNearestInt(),
                    juce::Justification::centred, false);
    }

    void paintMeterMasterCard (juce::Graphics& g, juce::Rectangle<float> bounds)
    {
        paintDisplayWell (g, bounds);
        auto inner = bounds.reduced (8.0f, 6.0f);
        auto bottomRow = inner.removeFromBottom (16.0f);
        auto drRow = inner.removeFromBottom (16.0f);
        auto labelRow = inner.removeFromBottom (12.0f);
        inner.removeFromBottom (3.0f);

        const float meterW = std::max (6.0f, (inner.getWidth() - 18.0f) / 4.0f);
        const std::array<float, 4> levels {
            theme::meterAmount (smoothedOutLeft),
            theme::meterAmount (smoothedOutRight),
            theme::meterAmount (info.isBypassed ? 0.0f : telemetry.rmsLeft),
            theme::meterAmount (info.isBypassed ? 0.0f : telemetry.rmsRight)
        };
        static constexpr std::array<const char*, 4> names { "PK L", "PK R", "RMS L", "RMS R" };
        g.setFont (Fonts::mono (8.0f));
        for (int i = 0; i < 4; ++i)
        {
            auto col = juce::Rectangle<float> (
                inner.getX() + static_cast<float> (i) * (meterW + 6.0f),
                inner.getY(), meterW, inner.getHeight());
            drawPrecisionDeviceMeter (
                g, col.withWidth (std::min (8.0f, col.getWidth())).withCentre ({ col.getCentreX(), col.getCentreY() }),
                levels[static_cast<std::size_t> (i)]);
            g.setColour (theme::textDim());
            g.drawText (names[static_cast<std::size_t> (i)],
                        juce::Rectangle<int> (juce::roundToInt (col.getX() - 3.0f), juce::roundToInt (labelRow.getY()),
                                              juce::roundToInt (col.getWidth() + 6.0f), juce::roundToInt (labelRow.getHeight())),
                        juce::Justification::centred, false);
        }

        const float avgDr = 0.5f * (telemetry.dynamicRangeLeft + telemetry.dynamicRangeRight);
        g.setColour (theme::text());
        g.setFont (Fonts::mono (10.5f));
        g.drawText ("DR " + juce::String (avgDr, 1) + " dB",
                    drRow.toNearestInt(), juce::Justification::centredLeft);

        g.setColour (theme::textDim());
        g.setFont (Fonts::mono (9.0f));
        g.drawText ("CORR " + juce::String (telemetry.correlation, 2),
                    bottomRow.toNearestInt(), juce::Justification::centredLeft);

        g.setColour (telemetry.over ? theme::recording() : theme::textDim().withAlpha (0.45f));
        g.drawText ("OVER", bottomRow.toNearestInt(), juce::Justification::centredRight);
    }

    juce::var dragSourceDescription (bool copy) const
    {
        const auto source = juce::String (owner.trackId) + ":" + juce::String (info.id);
        if (! copy && ! info.isInstrument && info.groupId == 0)
            return "device-order:" + source;
        return juce::String (copy ? "device-copy:" : "device-move:") + source;
    }

    void updateDropTarget (const SourceDetails& details)
    {
        dropAfterTarget = details.localPosition.x >= getWidth() / 2;
        dropHighlight = true;
        repaint();
    }

    juce::String filterBadgeText() const
    {
        static constexpr const char* shortTypes[] { "LPF", "HPF", "BPF", "Notch", "LShelf", "HShelf" };
        static constexpr const char* shortSlopes[] { "6dB", "12dB", "24dB", "48dB" };
        const int typeIdx = std::clamp (static_cast<int> (
            std::lround (readParamNormalized (bridge, "type", 0.0f) * 5.0f)), 0, 5);
        int slopeIdx = std::clamp (static_cast<int> (
            std::lround (readParamNormalized (bridge, "slope", 1.0f / 3.0f) * 3.0f)), 0, 3);
        if ((typeIdx == 2 || typeIdx == 3) && slopeIdx == 0)
            slopeIdx = 1;
        if (typeIdx >= 4)
            return shortTypes[typeIdx];
        return juce::String (shortTypes[typeIdx]) + " " + shortSlopes[slopeIdx];
    }

    void showFilterModeMenu()
    {
        const int currentType = std::clamp (static_cast<int> (
            std::lround (readParamNormalized (bridge, "type", 0.0f) * 5.0f)), 0, 5);
        const int currentSlope = std::clamp (static_cast<int> (
            std::lround (readParamNormalized (bridge, "slope", 1.0f / 3.0f) * 3.0f)), 0, 3);

        juce::PopupMenu menu;
        menu.addSectionHeader ("Filter Type");
        static constexpr const char* typeNames[] {
            "Low Pass", "High Pass", "Band Pass", "Notch", "Low Shelf", "High Shelf"
        };
        for (int i = 0; i < 6; ++i)
            menu.addItem (100 + i, typeNames[i], true, currentType == i);

        if (currentType < 4)
        {
            menu.addSeparator();
            menu.addSectionHeader ("Slope");
            static constexpr const char* slopeNames[] {
                "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct"
            };
            const int startSlope = (currentType == 2 || currentType == 3) ? 1 : 0;
            for (int s = startSlope; s < 4; ++s)
                menu.addItem (200 + s, slopeNames[s], true, currentSlope == s);
        }

        menu.showMenuAsync (
            juce::PopupMenu::Options().withTargetComponent (filterModeBadgeButton.get()),
            [safe = juce::Component::SafePointer<Box> (this)] (int picked)
            {
                if (safe == nullptr || picked <= 0 || safe->bridge.setNormalized == nullptr)
                    return;
                if (picked >= 100 && picked < 106)
                {
                    if (safe->bridge.beginGesture != nullptr) safe->bridge.beginGesture ("type");
                    safe->bridge.setNormalized ("type", static_cast<float> (picked - 100) / 5.0f);
                    if (safe->bridge.endGesture != nullptr) safe->bridge.endGesture ("type");
                }
                else if (picked >= 200 && picked < 204)
                {
                    if (safe->bridge.beginGesture != nullptr) safe->bridge.beginGesture ("slope");
                    safe->bridge.setNormalized ("slope", static_cast<float> (picked - 200) / 3.0f);
                    if (safe->bridge.endGesture != nullptr) safe->bridge.endGesture ("slope");
                }
                if (safe->filterModeBadgeButton != nullptr)
                    safe->filterModeBadgeButton->setButtonText (safe->filterBadgeText());
                safe->repaint();
            });
    }

    int currentSidechainId() const
    {
        return owner.chainSidechainProvider != nullptr
            ? owner.chainSidechainProvider (owner.trackId, info.id)
            : 0;
    }

    juce::String sidechainBadgeText() const
    {
        const int sourceId = currentSidechainId();
        if (sourceId > 0 && owner.sidechainSourcesProvider != nullptr)
        {
            for (const auto& [srcId, srcName] : owner.sidechainSourcesProvider (owner.trackId))
                if (srcId == sourceId)
                    return "SC: " + srcName;
        }
        return "SC: Sync";
    }

    void showSidechainMenu()
    {
        if (owner.onChainSidechainSelected == nullptr)
            return;
        const int selectedId = currentSidechainId();
        juce::PopupMenu menu;
        menu.addItem (1, "None (Tempo Sync)", true, selectedId == 0);
        std::vector<int> sourceTrackIds;
        if (owner.sidechainSourcesProvider != nullptr)
        {
            const auto sources = owner.sidechainSourcesProvider (owner.trackId);
            if (! sources.empty())
                menu.addSeparator();
            for (const auto& [srcId, srcName] : sources)
            {
                const int itemId = static_cast<int> (sourceTrackIds.size()) + 2;
                sourceTrackIds.push_back (srcId);
                menu.addItem (itemId, "Track: " + srcName, true, selectedId == srcId);
            }
        }
        menu.showMenuAsync (
            juce::PopupMenu::Options().withTargetComponent (sidechainBadgeButton.get()),
            [safe = juce::Component::SafePointer<Box> (this), sourceTrackIds] (int picked)
            {
                if (safe == nullptr || picked <= 0 || safe->owner.onChainSidechainSelected == nullptr)
                    return;
                const int nextSourceId = picked == 1
                    ? 0
                    : sourceTrackIds[static_cast<std::size_t> (picked - 2)];
                safe->owner.onChainSidechainSelected (safe->owner.trackId, safe->info.id, nextSourceId);
                if (safe->sidechainBadgeButton != nullptr)
                {
                    safe->sidechainBadgeButton->setButtonText (safe->sidechainBadgeText());
                    safe->sidechainBadgeButton->setToggleState (nextSourceId > 0, juce::dontSendNotification);
                }
                safe->repaint();
            });
    }

    SourceDetails detailsInOwner (const SourceDetails& details) const
    {
        auto ownerDetails = details;
        ownerDetails.localPosition = owner.getLocalPoint (this, details.localPosition);
        return ownerDetails;
    }

    DeviceInfo info;
    DeviceView& owner;
    DeviceParameterBridge bridge;
    bool nativePlugin = false;
    std::vector<std::unique_ptr<InlineKnob>> inlineKnobs, extraKnobs;
    std::vector<std::unique_ptr<InlineTogglePill>> inlineToggles, extraToggles;
    std::unique_ptr<MiniTextBadgeButton> expandButton, searchButton, configureButton,
        pinnedTabButton, banksTabButton, prevBankButton, nextBankButton,
        sidechainBadgeButton, filterModeBadgeButton;
    std::vector<std::unique_ptr<MiniUnpinBadgeButton>> unpinButtons;
    std::vector<std::unique_ptr<EmptyPinSlotButton>> emptyPinSlots;
    std::vector<juce::String> pinnedIds;
    juce::Rectangle<int> vstSubbarBounds, vstGridBounds;
    float extraDividerX = 0.0f;
    std::unique_ptr<EqInlineDisplay> eqDisplay;
    std::unique_ptr<EqInlineBar> eqBar;
    std::unique_ptr<InlineDrumGrid> inlineDrumGrid;
    std::unique_ptr<PeakReadoutPill> scopePeakReadout;
    int selectedEqBand = 0;
    juce::Rectangle<int> scopePeakLabelBounds;
    juce::Rectangle<float> displayBounds, meterBounds;
    DeviceTelemetry telemetry {};
    float smoothedOutLeft = 0.0f, smoothedOutRight = 0.0f, smoothedGr = 0.0f;
    bool rackHeader = false, rackCollapsed = false;
    int rackSize = 0;
    bool dragStarted = false, dropHighlight = false, dropAfterTarget = false, popupMenuRequested = false;
    IconButton openButton { icons::Icon::OpenWindow, "Open or restore the plugin window" };
    IconButton bypassButton { icons::Icon::Power, "Enable or bypass plugin", true };
    IconActionButton moveLeftButton { icons::IconId::ChevronLeft, "Move plugin left" },
                     moveRightButton { icons::IconId::ChevronRight, "Move plugin right" };
    IconButton removeButton { icons::Icon::Close, "Remove Plugin" };
    IconActionButton foldButton { icons::IconId::ChevronDown, "Collapse rack" };
};

DeviceView::DeviceView (TaskRegistry& taskRegistry) : registry (taskRegistry)
{
    setWantsKeyboardFocus (true);
    horizontalScrollBar.setAutoHide (false);
    horizontalScrollBar.setSingleStepSize (96.0);
    horizontalScrollBar.setColour (juce::ScrollBar::backgroundColourId, theme::panel());
    horizontalScrollBar.setColour (juce::ScrollBar::trackColourId, theme::border());
    horizontalScrollBar.setColour (juce::ScrollBar::thumbColourId, theme::accent());
    horizontalScrollBar.setWantsKeyboardFocus (true);
    horizontalScrollBar.addListener (this);
    horizontalScrollBar.addKeyListener (this);
    horizontalScrollBar.setMouseClickGrabsKeyboardFocus (true);
    registry.addListener (*this);
}

DeviceView::~DeviceView()
{
    stopTimer();
    horizontalScrollBar.removeListener (this);
    horizontalScrollBar.removeKeyListener (this);
    registry.removeListener (*this);
}

void DeviceView::timerCallback()
{
    if (! isVisible() || ! telemetryProvider)
        return;
    for (auto& box : boxes)
    {
        if (! box->isVisible())
            continue;
        const auto telemetry = telemetryProvider (trackId, box->deviceInfo().id);
        box->setBypassed (telemetry.bypassed);
        if (box->isNativeDevice())
            box->updateTelemetry (telemetry);
        else if (box->hasInlineParameters())
            box->refreshParameterDisplays();
    }
}

bool DeviceView::handleExternalParameterTouch (
    int targetTrackId, int deviceId, const juce::String& parameterId)
{
    if (targetTrackId != trackId || parameterId.isEmpty())
        return false;
    for (auto& box : boxes)
    {
        if (box->deviceInfo().id != deviceId)
            continue;
        if (box->isConfiguring() && ! box->isParameterPinned (parameterId))
            return box->pinParameter (parameterId);
        return false;
    }
    return false;
}

bool DeviceView::keyPressed (const juce::KeyPress& key)
{
    if (key.isKeyCode (juce::KeyPress::leftKey)
        || key.isKeyCode (juce::KeyPress::rightKey))
    {
        horizontalScrollBar.moveScrollbarInSteps (
            key.isKeyCode (juce::KeyPress::leftKey) ? -1 : 1, juce::sendNotification);
        return true;
    }

    if (key.isKeyCode (juce::KeyPress::deleteKey)
        || key.isKeyCode (juce::KeyPress::backspaceKey))
    {
        const auto selected = selectedDevicesInOrder();
        if (! selected.empty() && onRemove)
        {
            const int targetTrackId = trackId;
            for (const int id : selected)
                onRemove (targetTrackId, id);
            return true;
        }
        return false;
    }

    const bool ctrl = key.getModifiers().isCtrlDown() || key.getModifiers().isCommandDown();
    const auto keyCode = juce::CharacterFunctions::toUpperCase (static_cast<juce::juce_wchar> (key.getKeyCode()));
    if (ctrl && keyCode == 'C')
    {
        const auto selected = selectedDevicesInOrder();
        if (! selected.empty() && onCopyDevices)
            onCopyDevices (trackId, selected);
        return true;
    }
    if (ctrl && keyCode == 'V')
    {
        if (canPasteDevices && canPasteDevices() && onPasteDevices)
            onPasteDevices (trackId);
        return true;
    }
    if (! ctrl || keyCode != 'G')
        return false;

    const auto selected = selectedDevicesInOrder();
    if (key.getModifiers().isShiftDown())
    {
        if (onUngroupRequested)
            onUngroupRequested (trackId, selected);
    }
    else if (onGroupRequested)
    {
        onGroupRequested (trackId, selected);
    }
    return true;
}

bool DeviceView::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    return keyPressed (key);
}

bool DeviceView::isInterestedInDragSource (const SourceDetails& details)
{
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
        return extractAudioDropFile (description).existsAsFile();
    if (description.startsWith ("plugin:"))
        return canAcceptPluginDrop
            && canAcceptPluginDrop (trackId, description.substring (7));

    int sourceTrackId = -1, sourceDeviceId = -1;
    bool copy = false;
    return draggedDevice (details, sourceTrackId, sourceDeviceId, copy)
        && sourceTrackId != trackId && canAcceptDeviceTransfer
        && canAcceptDeviceTransfer (sourceTrackId, sourceDeviceId, trackId, copy);
}

void DeviceView::itemDragEnter (const SourceDetails& details)
{
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
    {
        if (onAudioDropHover)
            onAudioDropHover (extractAudioDropFile (description),
                              localPointToGlobal (details.localPosition), true);
        return;
    }
    int sourceTrackId = -1, sourceDeviceId = -1;
    bool copy = false;
    const bool isDeviceTransfer = draggedDevice (details, sourceTrackId, sourceDeviceId, copy);
    setMouseCursor (isDeviceTransfer && ! copy ? juce::MouseCursor::DraggingHandCursor
                                               : juce::MouseCursor::CopyingCursor);
    updatePluginDrop (details);
}

void DeviceView::itemDragMove (const SourceDetails& details)
{
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
    {
        if (onAudioDropHover)
            onAudioDropHover (extractAudioDropFile (description),
                              localPointToGlobal (details.localPosition), true);
        return;
    }
    int sourceTrackId = -1, sourceDeviceId = -1;
    bool copy = false;
    const bool isDeviceTransfer = draggedDevice (details, sourceTrackId, sourceDeviceId, copy);
    setMouseCursor (isDeviceTransfer && ! copy ? juce::MouseCursor::DraggingHandCursor
                                               : juce::MouseCursor::CopyingCursor);
    updatePluginDrop (details);
}

void DeviceView::itemDragExit (const SourceDetails& details)
{
    if (details.description.toString().startsWith ("audio:"))
    {
        if (onAudioDropHover)
            onAudioDropHover ({}, localPointToGlobal (details.localPosition), false);
        return;
    }
    setMouseCursor (juce::MouseCursor::NormalCursor);
    pluginDragOver = false;
    pluginDropIndex = -1;
    repaint();
}

void DeviceView::itemDropped (const SourceDetails& details)
{
    const auto description = details.description.toString();
    if (description.startsWith ("audio:"))
    {
        const auto screenPos = localPointToGlobal (details.localPosition);
        const auto file = extractAudioDropFile (description);
        if (onAudioDropHover)
            onAudioDropHover ({}, screenPos, false);
        if (onAudioDropIntercept && file.existsAsFile())
            onAudioDropIntercept (file, screenPos);
        return;
    }

    const int insertionIndex = insertionIndexAt (details.localPosition.x);
    const int targetTrackId = trackId;
    auto callback = onPluginDropped;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    pluginDragOver = false;
    pluginDropIndex = -1;
    repaint();
    if (description.startsWith ("plugin:"))
    {
        const auto identifier = description.substring (7);
        juce::MessageManager::callAsync ([callback, targetTrackId, identifier, insertionIndex]
        {
            if (callback) callback (targetTrackId, identifier, insertionIndex);
        });
    }
    else
    {
        int sourceTrackId = -1, sourceDeviceId = -1;
        bool copy = false;
        if (draggedDevice (details, sourceTrackId, sourceDeviceId, copy)
            && sourceTrackId != targetTrackId && onDeviceTransferRequested)
        {
            auto transfer = onDeviceTransferRequested;
            juce::MessageManager::callAsync ([transfer, sourceTrackId, sourceDeviceId,
                                              targetTrackId, insertionIndex, copy]
            {
                transfer (sourceTrackId, sourceDeviceId, targetTrackId, insertionIndex, copy);
            });
        }
    }
}

bool DeviceView::isInterestedInFileDrag (const juce::StringArray& files)
{
    return ! files.isEmpty() && juce::File (files[0]).existsAsFile();
}

void DeviceView::fileDragEnter (const juce::StringArray& files, int x, int y)
{
    if (onAudioDropHover && ! files.isEmpty())
        onAudioDropHover (juce::File (files[0]), localPointToGlobal (juce::Point<int> (x, y)), true);
}

void DeviceView::fileDragMove (const juce::StringArray& files, int x, int y)
{
    if (onAudioDropHover && ! files.isEmpty())
        onAudioDropHover (juce::File (files[0]), localPointToGlobal (juce::Point<int> (x, y)), true);
}

void DeviceView::fileDragExit (const juce::StringArray&)
{
    if (onAudioDropHover)
        onAudioDropHover ({}, {}, false);
}

void DeviceView::filesDropped (const juce::StringArray& files, int x, int y)
{
    const auto screenPos = localPointToGlobal (juce::Point<int> (x, y));
    if (onAudioDropHover)
        onAudioDropHover ({}, screenPos, false);
    if (onAudioDropIntercept && ! files.isEmpty())
        onAudioDropIntercept (juce::File (files[0]), screenPos);
}

void DeviceView::mouseUp (const juce::MouseEvent& event)
{
    if (popupMenuRequested)
        showDeviceContextMenu (-1, event.getScreenPosition());
    popupMenuRequested = false;
}

void DeviceView::mouseDown (const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    popupMenuRequested = event.mods.isPopupMenu();
}

int DeviceView::insertionIndexAt (int x) const
{
    for (std::size_t i = 0; i < boxes.size();)
    {
        const int groupId = boxes[i]->groupId();
        if (groupId == 0)
        {
            if (x < boxes[i]->getX() + boxes[i]->getWidth() / 2)
                return static_cast<int> (i);
            ++i;
            continue;
        }

        std::size_t last = i;
        while (last + 1 < boxes.size() && boxes[last + 1]->groupId() == groupId)
            ++last;
        const int midpoint = collapsedGroupIds.contains (groupId)
            ? boxes[i]->getX() + boxes[i]->getWidth() / 2
            : boxes[i]->getX() + (boxes[last]->getRight() - boxes[i]->getX()) / 2;
        if (x < midpoint)
            return static_cast<int> (i);
        i = last + 1;
    }
    return static_cast<int> (boxes.size());
}

bool DeviceView::draggedDevice (const SourceDetails& details, int& sourceTrackId,
                                int& sourceDeviceId, bool& copy) const
{
    copy = false;
    const auto description = details.description.toString();
    const auto prefix = description.startsWith ("device-order:") ? juce::String ("device-order:")
        : description.startsWith ("device-move:") ? juce::String ("device-move:")
        : description.startsWith ("device-copy:") ? juce::String ("device-copy:")
        : juce::String();
    if (prefix.isEmpty())
        return false;

    const auto payload = description.substring (prefix.length());
    const int separator = payload.indexOfChar (':');
    if (separator <= 0)
        return false;

    sourceTrackId = payload.substring (0, separator).getIntValue();
    sourceDeviceId = payload.substring (separator + 1).getIntValue();
    copy = description.startsWith ("device-copy:");
    return sourceTrackId >= 0 && sourceDeviceId > 0;
}

void DeviceView::updatePluginDrop (const SourceDetails& details)
{
    pluginDragOver = true;
    pluginDropIndex = insertionIndexAt (details.localPosition.x);
    repaint();
}

void DeviceView::setDevices (int id, const juce::String& name, const std::vector<DeviceInfo>& devices)
{
    if (trackId != id)
    {
        selectedDeviceIds.clear();
        collapsedGroupIds.clear();
        horizontalScrollOffset = 0;
        anchorDeviceId = -1;
    }
    trackId = id;
    trackName = name;

    std::set<int> deviceIds, groupIds;
    for (const auto& device : devices)
    {
        deviceIds.insert (device.id);
        if (device.groupId > 0)
            groupIds.insert (device.groupId);
    }
    for (auto it = selectedDeviceIds.begin(); it != selectedDeviceIds.end();)
        if (! deviceIds.contains (*it))
            it = selectedDeviceIds.erase (it);
        else
            ++it;
    for (auto it = collapsedGroupIds.begin(); it != collapsedGroupIds.end();)
        if (! groupIds.contains (*it))
            it = collapsedGroupIds.erase (it);
        else
            ++it;

    boxes.clear();
    removeAllChildren();
    bool needsTimer = false;
    for (std::size_t i = 0; i < devices.size(); ++i)
    {
        const bool canMoveLeft = i > 0 && ! devices[i].isInstrument && ! devices[i - 1].isInstrument
                              && devices[i].groupId == 0 && devices[i - 1].groupId == 0;
        const bool canMoveRight = i + 1 < devices.size() && ! devices[i].isInstrument
                               && ! devices[i + 1].isInstrument && devices[i].groupId == 0
                               && devices[i + 1].groupId == 0;
        auto bridge = parameterBridgeProvider
            ? parameterBridgeProvider (trackId, devices[i].id)
            : DeviceParameterBridge {};
        boxes.push_back (std::make_unique<Box> (devices[i], *this, canMoveLeft, canMoveRight, std::move (bridge)));
        if (boxes.back()->isNativeDevice() || boxes.back()->hasInlineParameters())
            needsTimer = true;
        addAndMakeVisible (*boxes.back());
    }
    if (needsTimer && telemetryProvider)
        startTimerHz (30);
    else
        stopTimer();
    addAndMakeVisible (horizontalScrollBar);
    resized();
    refreshLoadingIndicators();
    repaint();
}

void DeviceView::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    const auto newOffset = static_cast<int> (newRangeStart);
    if (horizontalScrollOffset == newOffset)
        return;
    horizontalScrollOffset = newOffset;
    resized();
    repaint();
}

void DeviceView::taskRegistryChanged()
{
    refreshLoadingIndicators();
}

void DeviceView::refreshLoadingIndicators()
{
    std::set<std::string> activeTargets;
    if (trackId >= 0)
    {
        const auto prefix = "track:" + juce::String (trackId) + ":plugin";
        for (const auto& task : registry.tasksForTarget (prefix))
        {
            // The target suffix identifies the slot that will receive the plugin.
            if (! task.target.startsWith (prefix + ":"))
                continue;

            const auto slotText = task.target.substring (prefix.length() + 1);
            const int slot = slotText.getIntValue();
            if (slot < 0 || juce::String (slot) != slotText)
                continue;

            const auto key = task.target.toStdString();
            activeTargets.insert (key);
            auto [indicator, inserted] = loadingIndicators.try_emplace (key);
            if (inserted)
                indicator->second.indicator = std::make_unique<ActivityIndicator> (registry, task.target);

            indicator->second.slot = slot;
            if (indicator->second.indicator->getParentComponent() != this)
                addChildComponent (*indicator->second.indicator);
        }
    }

    for (auto indicator = loadingIndicators.begin(); indicator != loadingIndicators.end();)
    {
        if (! activeTargets.contains (indicator->first))
        {
            removeChildComponent (indicator->second.indicator.get());
            indicator = loadingIndicators.erase (indicator);
        }
        else
        {
            ++indicator;
        }
    }

    resized();
    repaint();
}

void DeviceView::positionLoadingIndicators()
{
    for (auto& [target, loading] : loadingIndicators)
    {
        juce::ignoreUnused (target);
        juce::Component* anchor = nullptr;

        if (loading.slot >= 0 && loading.slot < static_cast<int> (boxes.size()))
        {
            auto* candidate = boxes[static_cast<std::size_t> (loading.slot)].get();
            if (candidate->isVisible())
            {
                anchor = candidate;
            }
            else if (candidate->groupId() > 0)
            {
                for (std::size_t index = 0; index <= static_cast<std::size_t> (loading.slot); ++index)
                    if (boxes[index]->groupId() == candidate->groupId())
                    {
                        anchor = boxes[index].get();
                        break;
                    }
            }
        }

        if (anchor != nullptr)
        {
            loading.indicator->setBounds (anchor->getX() + anchor->getWidth() - 28,
                                          anchor->getY() + 4, 24, 24);
        }
        else
        {
            int right = 8;
            for (const auto& box : boxes)
                if (box->isVisible())
                    right = std::max (right, box->getRight() + 6);
            const int x = std::min (right, std::max (8, getWidth() - 30));
            loading.indicator->setBounds (x, 8, 24, 24);
        }
    }
}

void DeviceView::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel());
    theme::drawChromeSurface (g, getLocalBounds().toFloat(), theme::cardRadius, theme::panel());

    for (std::size_t i = 0; i < boxes.size();)
    {
        const int groupId = boxes[i]->groupId();
        if (groupId == 0 || collapsedGroupIds.contains (groupId))
        {
            ++i;
            continue;
        }

        std::size_t last = i;
        while (last + 1 < boxes.size() && boxes[last + 1]->groupId() == groupId)
            ++last;

        const float left = static_cast<float> (boxes[i]->getX() - 4);
        const float right = static_cast<float> (boxes[last]->getRight() + 4);
        const float bottom = static_cast<float> (boxes[last]->getBottom() + 4);
        const auto rackRect = juce::Rectangle<float> (left, 2.0f, right - left, std::max (20.0f, bottom - 2.0f));
        g.setColour (theme::background().darker (0.14f));
        g.fillRoundedRectangle (rackRect, 8.0f);
        g.setColour (theme::accent().withAlpha (0.32f));
        g.drawRoundedRectangle (rackRect, 8.0f, 1.0f);

        const int rackCount = static_cast<int> (last - i + 1);
        const auto label = juce::Rectangle<float> (left + 8.0f, 3.0f, 76.0f, 14.0f);
        g.setColour (theme::accent().brighter (0.25f));
        g.setFont (theme::fontOptions (10.5f, juce::Font::bold));
        g.drawText ("RACK (" + juce::String (rackCount) + ")", label.toNearestInt(),
                    juce::Justification::centredLeft, true);
        i = last + 1;
    }

    for (std::size_t i = 0; i + 1 < boxes.size(); ++i)
    {
        if (! boxes[i]->isVisible() || ! boxes[i + 1]->isVisible())
            continue;
        const float cx = static_cast<float> (boxes[i]->getRight() + boxes[i + 1]->getX()) * 0.5f;
        const float cy = static_cast<float> (boxes[i]->getY() + boxes[i]->getBottom()) * 0.5f;
        juce::Path arrow;
        arrow.addTriangle (cx - 2.0f, cy - 3.5f, cx - 2.0f, cy + 3.5f, cx + 2.5f, cy);
        g.setColour (theme::textDim().withAlpha (0.65f));
        g.fillPath (arrow);
    }

    g.setColour (theme::textDim());
    g.setFont (theme::fontOptions (13.5f));
    if (boxes.empty())
    {
        if (trackId == 0)
            g.drawFittedText (theme::ui ("The Master track has no effects.\nDouble-click a plugin in the list to add mastering effects.\n(The Master track only accepts effects.)"),
                              getLocalBounds().reduced (20), juce::Justification::centred, 4);
        else
            g.drawFittedText (theme::ui ("Track \"") + trackName + theme::ui ("\" has no devices.\nDouble-click a plugin in the list to add it.\n(The instrument goes first; effects are added after it.)"),
                              getLocalBounds().reduced (20), juce::Justification::centred, 4);
    }
}

void DeviceView::paintOverChildren (juce::Graphics& g)
{
    if (! pluginDragOver)
        return;

    g.setColour (theme::accent());
    if (boxes.empty())
    {
        g.drawFittedText (theme::ui ("Drop a plugin here to add it"),
                          getLocalBounds().reduced (20), juce::Justification::centred, 1);
        return;
    }

    int x = 0;
    if (pluginDropIndex >= static_cast<int> (boxes.size()))
    {
        for (std::size_t i = 0; i < boxes.size();)
        {
            const int groupId = boxes[i]->groupId();
            if (groupId > 0 && collapsedGroupIds.contains (groupId))
            {
                x = boxes[i]->getRight();
                while (i + 1 < boxes.size() && boxes[i + 1]->groupId() == groupId)
                    ++i;
            }
            else
            {
                x = boxes[i]->getRight();
            }
            ++i;
        }
        x += 2;
    }
    else
    {
        x = boxes[static_cast<std::size_t> (pluginDropIndex)]->getX() - 3;
    }
    g.fillRect (x - 1, 4, 3, getHeight() - 8);
}

void DeviceView::resized()
{
    constexpr int gap = 10;
    const auto boxStride = [] (int w) { return w + 6; };
    int totalWidth = 8;
    for (std::size_t i = 0; i < boxes.size();)
    {
        const int groupId = boxes[i]->groupId();
        if (groupId == 0)
        {
            const int w = boxes[i]->preferredWidth();
            totalWidth += boxes[i]->isNativeDevice() ? (w + gap) : boxStride (w);
            ++i;
            continue;
        }

        std::size_t last = i;
        while (last + 1 < boxes.size() && boxes[last + 1]->groupId() == groupId)
            ++last;
        if (collapsedGroupIds.contains (groupId))
        {
            totalWidth += boxStride (190);
        }
        else
        {
            for (std::size_t j = i; j <= last; ++j)
            {
                const int w = boxes[j]->preferredWidth();
                totalWidth += boxes[j]->isNativeDevice() ? (w + gap) : boxStride (w);
            }
        }
        i = last + 1;
    }
    totalWidth += 8;

    const int maximumOffset = std::max (0, totalWidth - getWidth());
    horizontalScrollOffset = std::clamp (horizontalScrollOffset, 0, maximumOffset);
    const bool needsScrollbar = maximumOffset > 0;
    horizontalScrollBar.setVisible (needsScrollbar);
    horizontalScrollBar.setRangeLimits (0.0, static_cast<double> (std::max (1, totalWidth)),
                                        juce::dontSendNotification);
    horizontalScrollBar.setCurrentRange (static_cast<double> (horizontalScrollOffset),
                                         static_cast<double> (std::max (1, getWidth())),
                                         juce::dontSendNotification);

    const int cardBottom = needsScrollbar ? getHeight() - 28 : getHeight() - 8;
    int x = 8;
    for (std::size_t i = 0; i < boxes.size();)
    {
        const int groupId = boxes[i]->groupId();
        if (groupId == 0)
        {
            boxes[i]->setRackState (false, false, 0);
            boxes[i]->setVisible (true);
            const int w = boxes[i]->preferredWidth();
            boxes[i]->setBounds (x - horizontalScrollOffset, 8, w,
                                 std::max (1, cardBottom - 8));
            x += boxes[i]->isNativeDevice() ? (w + gap) : boxStride (w);
            ++i;
            continue;
        }

        std::size_t last = i;
        while (last + 1 < boxes.size() && boxes[last + 1]->groupId() == groupId)
            ++last;

        const int count = static_cast<int> (last - i + 1);
        const bool collapsed = collapsedGroupIds.contains (groupId);
        if (collapsed)
        {
            boxes[i]->setRackState (true, true, count);
            boxes[i]->setVisible (true);
            boxes[i]->setBounds (x - horizontalScrollOffset, 8, 190,
                                 std::max (1, cardBottom - 8));
            for (std::size_t j = i + 1; j <= last; ++j)
            {
                boxes[j]->setVisible (false);
                boxes[j]->setBounds ({});
            }
            x += boxStride (190);
        }
        else
        {
            for (std::size_t j = i; j <= last; ++j)
            {
                boxes[j]->setRackState (j == i, false, count);
                boxes[j]->setVisible (true);
                const int w = boxes[j]->preferredWidth();
                boxes[j]->setBounds (x - horizontalScrollOffset, 20, w,
                                     std::max (1, cardBottom - 20));
                x += boxes[j]->isNativeDevice() ? (w + gap) : boxStride (w);
            }
        }
        i = last + 1;
    }

    if (needsScrollbar)
    {
        const int scrollbarWidth = std::min (280, std::max (1, getWidth() - 16));
        horizontalScrollBar.setBounds (getWidth() - scrollbarWidth - 8,
                                       getHeight() - 20, scrollbarWidth, 14);
    }

    positionLoadingIndicators();
}

void DeviceView::selectDevice (const DeviceInfo& device, juce::ModifierKeys modifiers)
{
    grabKeyboardFocus();
    if (modifiers.isShiftDown() && anchorDeviceId >= 0)
    {
        int startIdx = -1, endIdx = -1;
        for (int i = 0; i < static_cast<int> (boxes.size()); ++i)
        {
            if (boxes[static_cast<std::size_t> (i)]->deviceInfo().id == anchorDeviceId)
                startIdx = i;
            if (boxes[static_cast<std::size_t> (i)]->deviceInfo().id == device.id)
                endIdx = i;
        }
        if (startIdx >= 0 && endIdx >= 0)
        {
            if (startIdx > endIdx)
                std::swap (startIdx, endIdx);
            if (! (modifiers.isCtrlDown() || modifiers.isCommandDown()))
                selectedDeviceIds.clear();
            for (int i = startIdx; i <= endIdx; ++i)
            {
                const int gId = boxes[static_cast<std::size_t> (i)]->groupId();
                if (gId > 0)
                {
                    for (const auto& box : boxes)
                        if (box->groupId() == gId)
                            selectedDeviceIds.insert (box->deviceInfo().id);
                }
                else
                {
                    selectedDeviceIds.insert (boxes[static_cast<std::size_t> (i)]->deviceInfo().id);
                }
            }
            grabKeyboardFocus();
            repaint();
            return;
        }
    }

    std::vector<int> targets;
    if (device.groupId > 0)
    {
        for (const auto& box : boxes)
            if (box->groupId() == device.groupId)
                targets.push_back (box->deviceInfo().id);
    }
    else
    {
        targets.push_back (device.id);
    }

    const bool additive = modifiers.isCtrlDown() || modifiers.isCommandDown();
    if (! additive)
        selectedDeviceIds.clear();

    const bool allSelected = std::all_of (targets.begin(), targets.end(),
        [this] (int id) { return selectedDeviceIds.contains (id); });
    for (const auto id : targets)
        if (additive && allSelected)
            selectedDeviceIds.erase (id);
        else
            selectedDeviceIds.insert (id);

    anchorDeviceId = device.id;
    grabKeyboardFocus();
    repaint();
}

std::vector<int> DeviceView::selectedDevicesInOrder() const
{
    std::vector<int> selected;
    for (const auto& box : boxes)
        if (selectedDeviceIds.contains (box->deviceInfo().id))
            selected.push_back (box->deviceInfo().id);
    return selected;
}

bool DeviceView::isDeviceSelected (int deviceId) const
{
    return selectedDeviceIds.contains (deviceId);
}

bool DeviceView::canGroupSelection() const
{
    const auto selected = selectedDevicesInOrder();
    if (selected.size() < 2)
        return false;

    const std::set<int> selectedSet (selected.begin(), selected.end());
    std::vector<std::size_t> indices;
    for (std::size_t i = 0; i < boxes.size(); ++i)
        if (selectedSet.contains (boxes[i]->deviceInfo().id))
            indices.push_back (i);

    if (indices.size() != selected.size() || indices.back() - indices.front() + 1 != indices.size())
        return false;

    for (std::size_t i = indices.front(); i <= indices.back(); ++i)
        if (! selectedSet.contains (boxes[i]->deviceInfo().id)
            || (boxes[i]->deviceInfo().isInstrument && i != 0))
            return false;

    for (const auto& box : boxes)
        if (box->groupId() > 0 && selectedSet.contains (box->deviceInfo().id))
            for (const auto& member : boxes)
                if (member->groupId() == box->groupId()
                    && ! selectedSet.contains (member->deviceInfo().id))
                    return false;

    return true;
}

bool DeviceView::canUngroupSelection() const
{
    return std::any_of (boxes.begin(), boxes.end(), [this] (const auto& box)
    {
        return box->groupId() > 0 && selectedDeviceIds.contains (box->deviceInfo().id);
    });
}

void DeviceView::showDeviceContextMenu (int deviceId, juce::Point<int> screenPosition)
{
    int clickedGroupId = 0;
    const Box* clickedBox = nullptr;
    for (const auto& box : boxes)
        if (box->deviceInfo().id == deviceId)
        {
            clickedBox = box.get();
            clickedGroupId = box->groupId();
            break;
        }

    juce::PopupMenu menu;
    if (clickedBox != nullptr)
    {
        const auto info = clickedBox->deviceInfo();
        menu.addItem (10, "Open Plugin Interface", static_cast<bool> (onOpen));
        menu.addItem (11, info.isBypassed ? "Enable Plugin" : "Disable Plugin", static_cast<bool> (onBypass));
        menu.addItem (12, "Move Plugin Earlier", clickedBox->canMoveLeft() && static_cast<bool> (onMove));
        menu.addItem (13, "Move Plugin Later", clickedBox->canMoveRight() && static_cast<bool> (onMove));
        menu.addItem (14, "Remove Plugin", static_cast<bool> (onRemove));
        menu.addItem (15, "Copy configured plugin(s) (Ctrl+C)",
                      ! selectedDevicesInOrder().empty() && static_cast<bool> (onCopyDevices));
        menu.addSeparator();
    }
    menu.addItem (16, "Paste configured plugin(s) (Ctrl+V)",
                  canPasteDevices && canPasteDevices() && static_cast<bool> (onPasteDevices));
    menu.addItem (1, "Group Selected in Rack (Ctrl+G)", canGroupSelection() && static_cast<bool> (onGroupRequested));
    menu.addItem (2, "Ungroup Rack (Ctrl+Shift+G)", canUngroupSelection() && static_cast<bool> (onUngroupRequested));
    if (clickedGroupId > 0)
    {
        menu.addSeparator();
        menu.addItem (3, collapsedGroupIds.contains (clickedGroupId) ? "Expand Rack" : "Collapse Rack");
    }

    juce::Component::SafePointer<DeviceView> safeThis (this);
    const auto selected = selectedDevicesInOrder();
    const int targetTrackId = trackId;
    const bool wasBypassed = clickedBox != nullptr && clickedBox->deviceInfo().isBypassed;
    const juce::PopupMenu::Options options;
    menu.showMenuAsync (options.withTargetScreenArea ({ screenPosition.x, screenPosition.y, 1, 1 }),
        [safeThis, selected, clickedGroupId, deviceId, targetTrackId, wasBypassed] (int result)
        {
            if (safeThis == nullptr)
                return;
            if (result == 10 && safeThis->onOpen)
                safeThis->onOpen (targetTrackId, deviceId);
            else if (result == 11)
            {
                for (auto& box : safeThis->boxes)
                    if (box->deviceInfo().id == deviceId)
                        box->setBypassed (! wasBypassed);
                if (safeThis->onBypass)
                    safeThis->onBypass (targetTrackId, deviceId, ! wasBypassed);
            }
            else if (result == 12 && safeThis->onMove)
                safeThis->onMove (targetTrackId, deviceId, -1);
            else if (result == 13 && safeThis->onMove)
                safeThis->onMove (targetTrackId, deviceId, 1);
            else if (result == 14 && safeThis->onRemove)
                safeThis->onRemove (targetTrackId, deviceId);
            else if (result == 15 && safeThis->onCopyDevices)
                safeThis->onCopyDevices (targetTrackId, selected);
            else if (result == 16 && safeThis->onPasteDevices)
                safeThis->onPasteDevices (targetTrackId);
            else if (result == 1 && safeThis->onGroupRequested)
                safeThis->onGroupRequested (safeThis->trackId, selected);
            else if (result == 2 && safeThis->onUngroupRequested)
                safeThis->onUngroupRequested (safeThis->trackId, selected);
            else if (result == 3)
                safeThis->toggleGroupCollapse (clickedGroupId);
        });
}

void DeviceView::toggleGroupCollapse (int groupId)
{
    if (groupId <= 0)
        return;
    if (! collapsedGroupIds.erase (groupId))
        collapsedGroupIds.insert (groupId);
    grabKeyboardFocus();
    resized();
    repaint();
}

int DeviceView::sampleMasterDeviceAtScreenPosition (juce::Point<int> screenPosition) const
{
    if (! isShowing() || trackId <= 0)
        return -1;
    for (const auto& box : boxes)
    {
        if (box == nullptr
            || box->deviceInfo().pluginIdentifier != AudioEngine::sampleMasterPluginIdentifier)
            continue;
        if (box->getScreenBounds().contains (screenPosition))
            return box->deviceInfo().id;
    }
    return -1;
}
