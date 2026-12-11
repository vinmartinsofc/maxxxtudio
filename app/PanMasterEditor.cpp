#include "PanMasterEditor.h"

#include "Fonts.h"
#include "MxAssets.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxTabBar.h"
#include "MxValueField.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace
{
constexpr int closedEditorHeight = 260;
constexpr int tweakDrawerHeight = 178;
constexpr int openEditorHeight = 436;
constexpr int panTrailSegmentCount = 21;

int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}

struct PanMasterSkin
{
    static mx::MxSkin create()
    {
        auto skin = mx::MxSkin::current();
        skin.sectionTexture = mx::MxAssets::getOriginalImage (mx::Asset::sectionGraphite);
        skin.textureOpacity = 0.12f;
        return skin;
    }
};

juce::PropertiesFile& panMasterEditorPreferences()
{
    static juce::PropertiesFile preferences ([] {
        juce::PropertiesFile::Options options;
        options.applicationName = "MaXXXtudio";
        options.filenameSuffix = ".pan-master-ui";
        options.folderName = "MaXXXtudio";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }());
    return preferences;
}

struct ComboControl
{
    juce::String id;
    std::unique_ptr<mx::MxValueField> label;
    std::unique_ptr<mx::MxComboBox> combo;
};

class PanMasterEditor final : public juce::AudioProcessorEditor,
                              private juce::Timer
{
    class MainArea final : public juce::Component
    {
    public:
        explicit MainArea (PanMasterEditor& parent) : owner (parent) {}
        void resized() override { owner.layoutMainArea(); }

    private:
        PanMasterEditor& owner;
    };

    class TweakDrawer final : public juce::Component
    {
    public:
        TweakDrawer (PanMasterProcessor& effect,
                     juce::AudioProcessorValueTreeState& parameters)
            : processor (effect), state (parameters),
              pagePanel (juce::String(), juce::String()),
              tabs()
        {
            setName ("pan_master_tweak_drawer");
            addAndMakeVisible (pagePanel);
            addAndMakeVisible (tabs);
            tabs.setName ("pan_master_tweak_tabs");
            tabs.setTabs ({ "DYNAMICS", "PATTERN", "TRIGGER" });
            tabs.onTabChanged = [this] (int) { updatePageVisibility(); };

            addCombo ("dynamics_mode", "FOLLOW", { "OFF", "ENVELOPE", "GATE" });
            addKnob ("threshold_db", "THRESH", mx::ValueFormat::decibels);
            addKnob ("attack_ms", "ATTACK", mx::ValueFormat::milliseconds);
            addKnob ("release_ms", "RELEASE", mx::ValueFormat::milliseconds);
            addKnob ("rate_mod_octaves", "RATE MOD", mx::ValueFormat::number);
            addKnob ("width_mod_percent", "WIDTH MOD", mx::ValueFormat::percent);
            addKnob ("offset_mod_deg", "OFFSET MOD", mx::ValueFormat::number);

            for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
            {
                const auto id = "step_" + juce::String (step + 1);
                stepParameters[static_cast<std::size_t> (step)] =
                    state.getRawParameterValue (id);
                addKnob (id, juce::String (step + 1), mx::ValueFormat::normalizedPercent);
            }

            addCombo ("filter_type", "FILTER", { "OFF", "HIGH-PASS", "LOW-PASS" });
            addCombo ("trigger_divider", "TRIGGER", {
                "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"
            });
            addKnob ("filter_cutoff_hz", "CUTOFF", mx::ValueFormat::hertz);

            patternDisplay.setName ("pan_master_pattern_display");
            addAndMakeVisible (patternDisplay);
            patternDisplay.setContentPainter ([this] (
                juce::Graphics& graphics, juce::Rectangle<float> bounds)
            {
                drawPattern (graphics, bounds);
            });
            updatePageVisibility();
        }

        void setSkin (const mx::MxSkin& newSkin)
        {
            this->skin = newSkin;
            pagePanel.setSkin (newSkin);
            tabs.setSkin (newSkin);
            patternDisplay.setSkin (newSkin);
            for (auto& knob : knobs)
                knob->setSkin (newSkin);
            for (auto& control : combos)
            {
                control->label->setSkin (newSkin);
                control->combo->setSkin (newSkin);
            }
        }

        void repaintPattern() { patternDisplay.repaint(); }

        void updateMode (int mode, int dynamicsMode)
        {
            const auto patternMode = mode == 1 || mode == 2;
            const auto triggerMode = mode == 4 || mode == 5;

            for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
                if (auto* knob = knobFor ("step_" + juce::String (step + 1)))
                    knob->setEnabled (patternMode);

            if (auto* filter = comboFor ("filter_type"))
                filter->setEnabled (mode == 4);
            if (auto* divider = comboFor ("trigger_divider"))
                divider->setEnabled (triggerMode);
            if (auto* cutoff = knobFor ("filter_cutoff_hz"))
                cutoff->setEnabled (mode == 4);

            const auto envelopeEnabled = dynamicsMode != 0 || triggerMode;
            for (const auto* id : { "threshold_db", "attack_ms", "release_ms" })
                if (auto* knob = knobFor (id))
                    knob->setEnabled (envelopeEnabled);
            for (const auto* id : { "rate_mod_octaves", "width_mod_percent",
                                    "offset_mod_deg" })
                if (auto* knob = knobFor (id))
                    knob->setEnabled (dynamicsMode != 0);
        }

        void resized() override
        {
            auto bounds = getLocalBounds();
            tabs.setBounds (8, 8, bounds.getWidth() - 16, 24);
            pagePanel.setBounds (8, 38, bounds.getWidth() - 16,
                                 bounds.getHeight() - 46);

            const auto page = pagePanel.getBounds();
            const auto left = page.getX() + 8;
            const auto right = page.getRight() - 8;
            const auto rowY = page.getY() + 2;
            const auto knobHeight = 85;

            if (auto* follow = comboControlFor ("dynamics_mode"))
                setComboBounds (*follow, { left, page.getY() + 46, 88, 24 });

            const auto firstModKnobX = left + 96;
            const auto modKnobWidth = juce::jmax (
                40, (right - firstModKnobX) / 6);
            constexpr std::array<const char*, 6> dynamicsKnobIds {
                "threshold_db", "attack_ms", "release_ms",
                "rate_mod_octaves", "width_mod_percent", "offset_mod_deg"
            };
            for (std::size_t index = 0; index < dynamicsKnobIds.size(); ++index)
                if (auto* knob = knobFor (dynamicsKnobIds[index]))
                    knob->setBounds (firstModKnobX + static_cast<int> (index) * modKnobWidth,
                                     rowY, modKnobWidth, knobHeight);

            const auto stepCellWidth = (right - left) / PanMasterProcessor::patternStepCount;
            for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
                if (auto* knob = knobFor ("step_" + juce::String (step + 1)))
                    knob->setBounds (left + step * stepCellWidth, rowY,
                                     stepCellWidth, knobHeight);
            patternDisplay.setBounds (left, rowY + knobHeight + 2,
                                      right - left, 30);

            const auto comboWidth = juce::jmin (150, (right - left - 88) / 2);
            if (auto* filter = comboControlFor ("filter_type"))
                setComboBounds (*filter, { left, page.getY() + 46, comboWidth, 24 });
            if (auto* divider = comboControlFor ("trigger_divider"))
                setComboBounds (*divider, { right - comboWidth, page.getY() + 46,
                                            comboWidth, 24 });
            if (auto* cutoff = knobFor ("filter_cutoff_hz"))
                cutoff->setBounds (page.getCentreX() - 31, rowY, 62, knobHeight);
        }

    private:
        void addKnob (const juce::String& id, const juce::String& label,
                      mx::ValueFormat format)
        {
            auto knob = std::make_unique<mx::MxKnob> (
                state, id, label, mx::KnobSize::S, format);
            knob->setName (id);
            knob->setLabelBelowKnob (true);
            addAndMakeVisible (*knob);
            knobs.push_back (std::move (knob));
        }

        void addCombo (const juce::String& id, const juce::String& label,
                       const juce::StringArray& items)
        {
            auto control = std::make_unique<ComboControl>();
            control->id = id;
            control->label = std::make_unique<mx::MxValueField> (label);
            control->label->setName (id + "_label");
            control->label->setTransparentBackground (true);
            control->label->setTextRole (mx::MxValueField::TextRole::Secondary);
            control->label->setFont (Fonts::label (10.0f));
            control->combo = std::make_unique<mx::MxComboBox> (id);
            control->combo->setName (id);
            control->combo->addItemList (items, 1);
            control->combo->attachTo (state, id);
            control->label->setVisible (false);
            addAndMakeVisible (*control->label);
            addAndMakeVisible (*control->combo);
            combos.push_back (std::move (control));
        }

        void setComboBounds (ComboControl& control, juce::Rectangle<int> bounds)
        {
            control.label->setBounds (bounds.getX(), bounds.getY() - 14,
                                      bounds.getWidth(), 12);
            control.combo->setBounds (bounds);
        }

        mx::MxKnob* knobFor (const juce::String& id)
        {
            const auto found = std::find_if (knobs.begin(), knobs.end(),
                [&id] (const auto& item) { return item->getName() == id; });
            return found == knobs.end() ? nullptr : found->get();
        }

        mx::MxComboBox* comboFor (const juce::String& id)
        {
            const auto found = std::find_if (combos.begin(), combos.end(),
                [&id] (const auto& item) { return item->id == id; });
            return found == combos.end() ? nullptr : (*found)->combo.get();
        }

        ComboControl* comboControlFor (const juce::String& id)
        {
            const auto found = std::find_if (combos.begin(), combos.end(),
                [&id] (const auto& item) { return item->id == id; });
            return found == combos.end() ? nullptr : found->get();
        }

        void updatePageVisibility()
        {
            const auto page = tabs.getSelectedIndex();
            if (auto* control = comboControlFor ("dynamics_mode"))
            {
                control->label->setVisible (false);
                control->combo->setVisible (page == 0);
            }
            for (const auto* id : { "threshold_db", "attack_ms", "release_ms",
                                    "rate_mod_octaves", "width_mod_percent",
                                    "offset_mod_deg" })
                if (auto* knob = knobFor (id))
                    knob->setVisible (page == 0);

            for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
                if (auto* knob = knobFor ("step_" + juce::String (step + 1)))
                    knob->setVisible (page == 1);
            patternDisplay.setVisible (page == 1);

            for (const auto* id : { "filter_type", "trigger_divider" })
                if (auto* control = comboControlFor (id))
                {
                    control->label->setVisible (false);
                    control->combo->setVisible (page == 2);
                }
            if (auto* cutoff = knobFor ("filter_cutoff_hz"))
                cutoff->setVisible (page == 2);
        }

        void drawPattern (juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            bounds = bounds.reduced (4.0f, 4.0f);
            if (bounds.isEmpty())
                return;

            const auto centreY = bounds.getCentreY();
            graphics.setColour (skin.plateTopHighlight.withAlpha (0.32f));
            graphics.drawHorizontalLine (static_cast<int> (centreY),
                                         bounds.getX(), bounds.getRight());

            juce::Path pattern;
            for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
            {
                const auto* parameter = stepParameters[static_cast<std::size_t> (step)];
                const auto value = parameter != nullptr
                    ? parameter->load (std::memory_order_relaxed) : 0.0f;
                const auto x = bounds.getX() + bounds.getWidth()
                    * (static_cast<float> (step) + 0.5f)
                    / static_cast<float> (PanMasterProcessor::patternStepCount);
                const auto y = centreY - value * bounds.getHeight() * 0.38f;
                if (step == 0)
                    pattern.startNewSubPath (x, y);
                else
                    pattern.lineTo (x, y);
            }
            graphics.setColour (skin.accentEnd);
            graphics.strokePath (pattern, juce::PathStrokeType (1.4f));

            const auto activeStep = selectedIndex (
                processor.getCurrentPhase() * PanMasterProcessor::patternStepCount,
                PanMasterProcessor::patternStepCount);
            const auto activeX = bounds.getX() + bounds.getWidth()
                * (static_cast<float> (activeStep) + 0.5f)
                / static_cast<float> (PanMasterProcessor::patternStepCount);
            graphics.setColour (skin.indicatorColour.withAlpha (0.32f));
            graphics.fillRect (juce::Rectangle<float> (
                activeX - bounds.getWidth() / 16.0f, bounds.getY(),
                bounds.getWidth() / 8.0f, bounds.getHeight()));
        }

        PanMasterProcessor& processor;
        juce::AudioProcessorValueTreeState& state;
        mx::MxPanel pagePanel;
        mx::MxTabBar tabs;
        mx::MxGlassDisplay patternDisplay;
        std::vector<std::unique_ptr<mx::MxKnob>> knobs;
        std::vector<std::unique_ptr<ComboControl>> combos;
        std::array<std::atomic<float>*, PanMasterProcessor::patternStepCount>
            stepParameters {};
        mx::MxSkin skin;
    };

public:
    explicit PanMasterEditor (PanMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          state (effect.getParameters()),
          mainArea (*this),
          shell (juce::String(), juce::String(), mx::MxSizeClass::M),
          fieldPanel ("FIELD"),
          motionPanel ("MOTION"),
          toolsPanel ("TOOLS"),
          tweakDrawer (effect, state),
          manualTrigger ("MANUAL"),
          tweakButton ("TWEAK")
    {
        uiSkin = PanMasterSkin::create();
        mainArea.setName ("pan_master_main_area");
        shell.setName ("pan_master_shell");
        shell.setSkin (uiSkin);
        shell.setSideFrameTexture (
            mx::MxAssets::getOriginalImage (mx::Asset::panelDark), 14);
        shell.setPresetNames ({
            "INIT", "WIDE BOUNCE", "RHYTHM STEP", "SHAPED RHYTHM",
            "RANDOM DRIFT", "TRIGGERED"
        });
        shell.setSelectedPresetId (1, juce::dontSendNotification);
        shell.onPresetChanged = [this] (int index) { loadFactoryPreset (index); };
        shell.onResetRequested = [this] { loadFactoryPreset (0); };
        shell.setBody (mainArea);
        shell.setSecondaryPanel (&tweakDrawer);
        shell.setSecondaryPanelHeightOverride (tweakDrawerHeight);
        addAndMakeVisible (shell);

        for (auto* panel : { &backgroundPanel, &fieldPanel, &motionPanel, &toolsPanel })
        {
            panel->setSkin (uiSkin);
            mainArea.addAndMakeVisible (*panel);
        }
        tweakDrawer.setSkin (uiSkin);

        addMainKnob ("offset_deg", "OFFSET", mx::ValueFormat::number);
        addMainKnob ("width_deg", "WIDTH", mx::ValueFormat::number);
        addMainKnob ("smoothing_ms", "SMOOTH", mx::ValueFormat::milliseconds);
        addMainKnob ("rate_hz", "RATE", mx::ValueFormat::hertz);
        addMainKnob ("tempo_bpm", "HOST BPM", mx::ValueFormat::bpm);

        addMainCombo ("mode", "MOVEMENT", {
            "LFO", "RHYTHM STEP", "RHYTHM SHAPE", "RANDOM", "RANDOM STEP", "PING PONG"
        });
        addMainCombo ("shape", "SHAPE", {
            "SINE", "TRIANGLE", "SQUARE", "RAMP UP", "RAMP DOWN"
        });
        addMainCombo ("clock_mode", "CLOCK", { "FREE", "HOST" });
        addMainCombo ("division", "DIVISION", {
            "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
            "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16",
            "1/16 triplet", "1/32"
        });

        panDisplay.setName ("pan_master_position_display");
        panDisplay.setSkin (uiSkin);
        panDisplay.setContentPainter ([this] (
            juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            drawPanPosition (graphics, bounds);
        });
        mainArea.addAndMakeVisible (panDisplay);

        manualTrigger.setName ("manual_trigger");
        manualTrigger.setActionStyle (true);
        manualTrigger.setPluginStandardStyle (true);
        manualTrigger.setIndicatorVisible (true);
        manualTrigger.setSkin (uiSkin);
        manualTrigger.onClick = [this] { processor.triggerManual(); };
        mainArea.addAndMakeVisible (manualTrigger);

        tweakButton.setName ("pan_master_tweak_button");
        tweakButton.setActionStyle (true);
        tweakButton.setPluginStandardStyle (true);
        tweakButton.setIndicatorVisible (true);
        tweakButton.setSkin (uiSkin);
        tweakButton.onClick = [this] { toggleTweakDrawer(); };
        mainArea.addAndMakeVisible (tweakButton);

        refreshModeAndClock();
        panTrail.fill (0.0f);

        setResizable (false, false);
        const auto drawerOpen = panMasterEditorPreferences().getBoolValue (
            "pan_master.tweak_drawer_open", false);
        tweakDrawerOpen = drawerOpen;
        tweakButton.setToggleState (drawerOpen, juce::dontSendNotification);
        shell.setSecondaryPanelVisible (drawerOpen);
        setSize (640, drawerOpen ? openEditorHeight : closedEditorHeight);
        startTimerHz (30);
    }

    ~PanMasterEditor() override
    {
        stopTimer();
    }

    void resized() override
    {
        if (shell.getSizeClass() != mx::MxSizeClass::M)
            shell.setSizeClass (mx::MxSizeClass::M);
        shell.setBounds (getLocalBounds());
    }

private:
    void addMainKnob (const juce::String& id, const juce::String& label,
                      mx::ValueFormat format)
    {
        auto knob = std::make_unique<mx::MxKnob> (
            state, id, label, mx::KnobSize::S, format);
        knob->setName (id);
        knob->setLabelBelowKnob (true);
        knob->setSkin (uiSkin);

        if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (
                state.getParameter (id)))
        {
            const auto range = parameter->getNormalisableRange();
            if (range.start < 0.0f && range.end > 0.0f)
            {
                knob->setOriginMarkerVisible (true);
                knob->setBipolarValueArcVisible (true);
            }
        }
        mainArea.addAndMakeVisible (*knob);
        mainKnobs.push_back (std::move (knob));
    }

    void addMainCombo (const juce::String& id, const juce::String& label,
                       const juce::StringArray& items)
    {
        auto control = std::make_unique<ComboControl>();
        control->id = id;
        control->label = std::make_unique<mx::MxValueField> (label);
        control->label->setName (id + "_label");
        control->label->setTransparentBackground (true);
        control->label->setTextRole (mx::MxValueField::TextRole::Secondary);
        control->label->setFont (Fonts::label (10.0f));
        control->combo = std::make_unique<mx::MxComboBox> (id);
        control->combo->setName (id);
        control->combo->addItemList (items, 1);
        control->combo->attachTo (state, id);
        control->label->setSkin (uiSkin);
        control->combo->setSkin (uiSkin);
        mainArea.addAndMakeVisible (*control->label);
        mainArea.addAndMakeVisible (*control->combo);
        mainCombos.push_back (std::move (control));
    }

    mx::MxKnob* mainKnobFor (const juce::String& id)
    {
        const auto found = std::find_if (mainKnobs.begin(), mainKnobs.end(),
            [&id] (const auto& item) { return item->getName() == id; });
        return found == mainKnobs.end() ? nullptr : found->get();
    }

    ComboControl* mainComboFor (const juce::String& id)
    {
        const auto found = std::find_if (mainCombos.begin(), mainCombos.end(),
            [&id] (const auto& item) { return item->id == id; });
        return found == mainCombos.end() ? nullptr : found->get();
    }

    void setComboBounds (ComboControl& control, juce::Rectangle<int> bounds,
                         bool showLabel = true)
    {
        control.label->setVisible (showLabel);
        control.label->setBounds (bounds.getX(), bounds.getY() - 14,
                                  bounds.getWidth(), 12);
        control.combo->setBounds (bounds);
    }

    void layoutMainArea()
    {
        const auto bounds = mainArea.getLocalBounds();
        if (bounds.isEmpty())
            return;

        constexpr int edge = 4;
        constexpr int gap = 8;
        constexpr int toolsWidth = 76;
        const auto usableWidth = juce::jmax (0, bounds.getWidth() - edge * 2);
        const auto fieldWidth = std::clamp (
            juce::roundToInt (usableWidth * 0.36f), 170, 240);
        const auto motionWidth = juce::jmax (
            180, usableWidth - fieldWidth - toolsWidth - gap * 2);
        const auto panelHeight = juce::jmax (1, bounds.getHeight() - edge * 2);
        const auto panelY = edge;
        const auto fieldX = edge;
        const auto motionX = fieldX + fieldWidth + gap;
        const auto toolsX = bounds.getWidth() - edge - toolsWidth;

        backgroundPanel.setBounds (edge, edge, bounds.getWidth() - edge * 2,
                                   panelHeight);
        fieldPanel.setBounds (fieldX, panelY, fieldWidth, panelHeight);
        motionPanel.setBounds (motionX, panelY, motionWidth, panelHeight);
        toolsPanel.setBounds (toolsX, panelY, toolsWidth, panelHeight);

        const auto knobCellWidth = (fieldWidth - 20) / 3;
        constexpr std::array<const char*, 3> fieldKnobIds {
            "offset_deg", "width_deg", "smoothing_ms"
        };
        for (int index = 0; index < static_cast<int> (fieldKnobIds.size()); ++index)
            if (auto* knob = mainKnobFor (fieldKnobIds[static_cast<std::size_t> (index)]))
                knob->setBounds (fieldX + 8 + index * knobCellWidth, panelY + 28,
                                 knobCellWidth, knob->getPreferredHeight());
        panDisplay.setBounds (fieldX + 8, panelY + 120,
                              fieldWidth - 16, juce::jmax (36, panelHeight - 128));

        const auto knobX = motionX + 8;
        const auto comboX = motionX + 80;
        const auto comboWidth = juce::jmax (90, motionWidth - 88);
        const auto rateY = panelY + 30;
        if (auto* rate = mainKnobFor ("rate_hz"))
            rate->setBounds (knobX, rateY, 66, rate->getPreferredHeight());
        if (auto* tempo = mainKnobFor ("tempo_bpm"))
            tempo->setBounds (knobX, rateY, 66, tempo->getPreferredHeight());

        const auto mode = selectedIndex (state.getRawParameterValue ("mode")->load(), 6);
        const auto rowOffset = mode == 0 ? 0 : -14;
        const auto shapeY = panelY + 47;
        const auto clockY = panelY + 80 + rowOffset;
        const auto divisionY = panelY + 113 + rowOffset;
        if (auto* shape = mainComboFor ("shape"))
            setComboBounds (*shape, { comboX, shapeY, comboWidth, 22 });
        if (auto* clockMode = mainComboFor ("clock_mode"))
            setComboBounds (*clockMode, { comboX, clockY, comboWidth, 22 });
        if (auto* division = mainComboFor ("division"))
            setComboBounds (*division, { comboX, divisionY, comboWidth, 22 });
        if (auto* movement = mainComboFor ("mode"))
            setComboBounds (*movement,
                            { motionX + 8, panelY + panelHeight - 30,
                              motionWidth - 16, 22 });

        tweakButton.setBounds (toolsX + 8, panelY + 44, toolsWidth - 16, 26);
        manualTrigger.setBounds (toolsX + 8, panelY + 82, toolsWidth - 16, 26);
    }

    void refreshModeAndClock()
    {
        const auto mode = selectedIndex (state.getRawParameterValue ("mode")->load(), 6);
        const auto clock = selectedIndex (state.getRawParameterValue ("clock_mode")->load(), 2);
        const auto dynamics = selectedIndex (
            state.getRawParameterValue ("dynamics_mode")->load(), 3);
        const auto layoutChanged = mode != lastMode || clock != lastClock;
        lastMode = mode;
        lastClock = clock;

        if (auto* shape = mainComboFor ("shape"))
        {
            shape->label->setVisible (mode == 0);
            shape->combo->setVisible (mode == 0);
        }
        if (auto* division = mainComboFor ("division"))
        {
            division->label->setVisible (clock == 1);
            division->combo->setVisible (clock == 1);
        }
        if (auto* rate = mainKnobFor ("rate_hz"))
            rate->setVisible (clock == 0);
        if (auto* tempo = mainKnobFor ("tempo_bpm"))
            tempo->setVisible (clock == 1);
        manualTrigger.setVisible (mode == 4 || mode == 5);
        tweakDrawer.updateMode (mode, dynamics);
        if (layoutChanged)
            layoutMainArea();
    }

    void toggleTweakDrawer()
    {
        tweakDrawerOpen = ! tweakDrawerOpen;
        tweakButton.setToggleState (tweakDrawerOpen, juce::dontSendNotification);
        panMasterEditorPreferences().setValue (
            "pan_master.tweak_drawer_open", tweakDrawerOpen);
        if (! panMasterEditorPreferences().saveIfNeeded())
            juce::Logger::writeToLog (
                "Pan Master: could not save the Tweak drawer preference.");

        if (tweakDrawerOpen)
            shell.setSecondaryPanelVisible (true);
        drawerAnimating = true;
    }

    void timerCallback() override
    {
        refreshModeAndClock();

        const auto pan = juce::jlimit (-1.0f, 1.0f, processor.getCurrentPan());
        for (auto& segment : panTrail)
            segment *= 0.86f;
        const auto activeSegment = juce::jlimit (
            0, panTrailSegmentCount - 1,
            static_cast<int> (std::round (
                (pan + 1.0f) * 0.5f * (panTrailSegmentCount - 1))));
        panTrail[static_cast<std::size_t> (activeSegment)] = 1.0f;
        panDisplay.repaint();
        tweakDrawer.repaintPattern();

        if (! drawerAnimating)
            return;

        const auto targetHeight = tweakDrawerOpen ? openEditorHeight : closedEditorHeight;
        const auto currentHeight = getHeight();
        const auto distance = targetHeight - currentHeight;
        if (std::abs (distance) <= 18)
            setSize (getWidth(), targetHeight);
        else
            setSize (getWidth(), currentHeight + (distance > 0 ? 18 : -18));

        if (getHeight() == targetHeight)
        {
            drawerAnimating = false;
            if (! tweakDrawerOpen)
                shell.setSecondaryPanelVisible (false);
        }
    }

    void drawPanPosition (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        bounds = bounds.reduced (5.0f, 3.0f);
        if (bounds.isEmpty())
            return;

        graphics.setFont (Fonts::mono (10.0f));
        graphics.setColour (uiSkin.textSecondary);
        graphics.drawText ("L", bounds.removeFromLeft (16.0f).toNearestInt(),
                           juce::Justification::centredLeft);
        graphics.drawText ("R", bounds.removeFromRight (16.0f).toNearestInt(),
                           juce::Justification::centredRight);
        graphics.drawText ("C",
                           juce::Rectangle<int> (static_cast<int> (bounds.getCentreX() - 8.0f),
                                                 static_cast<int> (bounds.getY()), 16,
                                                 static_cast<int> (bounds.getHeight())),
                           juce::Justification::centred);

        auto bar = bounds.withY (bounds.getY() + 4.0f)
                         .withHeight (juce::jmax (12.0f, bounds.getHeight() - 8.0f));
        const auto segmentGap = 2.0f;
        const auto segmentWidth = (bar.getWidth()
            - segmentGap * static_cast<float> (panTrailSegmentCount - 1))
            / static_cast<float> (panTrailSegmentCount);
        for (int index = 0; index < panTrailSegmentCount; ++index)
        {
            const auto segmentBounds = juce::Rectangle<float> (
                bar.getX() + static_cast<float> (index) * (segmentWidth + segmentGap),
                bar.getY(), segmentWidth, bar.getHeight());
            const auto level = panTrail[static_cast<std::size_t> (index)];
            graphics.setColour (uiSkin.textSecondary.withAlpha (0.18f));
            graphics.fillRoundedRectangle (segmentBounds, 2.0f);
            if (level > 0.015f)
            {
                graphics.setColour (uiSkin.accentEnd.withAlpha (
                    0.16f + 0.84f * level));
                graphics.fillRoundedRectangle (segmentBounds, 2.0f);
            }
        }
    }

    void loadFactoryPreset (int index)
    {
        if (index < 0 || index >= 6)
            return;

        processor.resetParametersToDefaults();
        using Setting = std::pair<const char*, float>;
        const std::array<std::vector<Setting>, 6> settings {{
            { { "mode", 0.0f }, { "clock_mode", 0.0f }, { "rate_hz", 0.35f },
              { "shape", 0.0f }, { "offset_deg", 0.0f }, { "width_deg", 150.0f },
              { "smoothing_ms", 35.0f } },
            { { "mode", 0.0f }, { "shape", 1.0f }, { "rate_hz", 0.25f },
              { "offset_deg", 0.0f }, { "width_deg", 200.0f }, { "smoothing_ms", 110.0f } },
            { { "mode", 1.0f }, { "clock_mode", 1.0f }, { "division", 7.0f },
              { "width_deg", 190.0f }, { "smoothing_ms", 0.0f } },
            { { "mode", 2.0f }, { "clock_mode", 1.0f }, { "division", 6.0f },
              { "width_deg", 190.0f }, { "smoothing_ms", 28.0f } },
            { { "mode", 3.0f }, { "clock_mode", 1.0f }, { "division", 7.0f },
              { "width_deg", 200.0f }, { "smoothing_ms", 100.0f } },
            { { "mode", 4.0f }, { "clock_mode", 1.0f }, { "division", 7.0f },
              { "trigger_divider", 1.0f }, { "filter_type", 1.0f },
              { "filter_cutoff_hz", 160.0f }, { "threshold_db", -18.0f },
              { "width_deg", 200.0f }, { "smoothing_ms", 60.0f } }
        }};

        for (const auto& [id, value] : settings[static_cast<std::size_t> (index)])
            processor.setParameterValue (id, value);

        constexpr std::array<std::array<float, PanMasterProcessor::patternStepCount>, 6>
            patterns {{
                {{ -1.0f, -0.5f, 0.0f, 0.5f, 1.0f, 0.5f, 0.0f, -0.5f }},
                {{ -1.0f, -0.7f, -0.3f, 0.3f, 0.7f, 1.0f, 0.3f, -0.4f }},
                {{ -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f }},
                {{ -1.0f, -0.4f, 0.4f, 1.0f, 0.4f, -0.4f, -1.0f, -0.4f }},
                {{ -0.8f, 0.6f, -0.2f, 1.0f, -0.6f, 0.3f, -1.0f, 0.7f }},
                {{ -1.0f, 0.0f, 1.0f, 0.0f, -0.7f, 0.2f, 0.8f, -0.2f }}
            }};
        for (int step = 0; step < PanMasterProcessor::patternStepCount; ++step)
            processor.setParameterValue (
                "step_" + juce::String (step + 1),
                patterns[static_cast<std::size_t> (index)][static_cast<std::size_t> (step)]);

        shell.setSelectedPresetId (index + 1, juce::dontSendNotification);
        refreshModeAndClock();
    }

    PanMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxSkin uiSkin;
    MainArea mainArea;
    mx::MxPluginShell shell;
    mx::MxPanel backgroundPanel { {}, {} };
    mx::MxPanel fieldPanel;
    mx::MxPanel motionPanel;
    mx::MxPanel toolsPanel;
    TweakDrawer tweakDrawer;
    mx::MxGlassDisplay panDisplay;
    mx::MxButton manualTrigger;
    mx::MxButton tweakButton;
    std::vector<std::unique_ptr<mx::MxKnob>> mainKnobs;
    std::vector<std::unique_ptr<ComboControl>> mainCombos;
    std::array<float, panTrailSegmentCount> panTrail {};
    int lastMode = -1;
    int lastClock = -1;
    bool tweakDrawerOpen = false;
    bool drawerAnimating = false;
};
}

juce::AudioProcessorEditor* createPanMasterEditor (PanMasterProcessor& processor)
{
    return new PanMasterEditor (processor);
}
