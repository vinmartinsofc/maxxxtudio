#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxKnobRow.h"
#include "MxLayoutTokens.h"
#include "MxPluginShell.h"
#include "MxSkinManager.h"
#include "MxTabBar.h"
#include "MxValueField.h"
#include "StereoLevelMeter.h"
#include "Theme.h"
#include "ChainMasterEditor.h"
#include "ChorusMasterEditor.h"
#include "ChorusMasterProcessor.h"
#include "FilterMasterEditor.h"
#include "FilterMasterProcessor.h"
#include "NativeEffectProcessors.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace
{
class MxPluginDemoProcessor final : public juce::AudioProcessor
{
public:
    MxPluginDemoProcessor()
        : juce::AudioProcessor (BusesProperties().withInput (
              "Input", juce::AudioChannelSet::stereo(), true).withOutput (
              "Output", juce::AudioChannelSet::stereo(), true)),
          parameters (*this, nullptr, "MxPluginDemo", createParameterLayout())
    {
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        const auto add = [&layout] (const juce::String& id, float initial)
        {
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID (id, 1), id,
                juce::NormalisableRange<float> (0.0f, 1.0f), initial));
        };
        for (const auto& parameter : std::array<std::pair<const char*, float>, 10> {{
                 { "drive", 0.36f }, { "tone", 0.58f }, { "width", 0.74f },
                 { "mix", 0.83f }, { "rate", 0.42f }, { "depth", 0.65f },
                 { "feedback", 0.51f }, { "spread", 0.68f },
                 { "cutoff", 0.59f }, { "resonance", 0.31f }
             }})
            add (parameter.first, parameter.second);
        return layout;
    }

    const juce::String getName() const override { return "Mx Plugin Shell Demo"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        buffer.clear();
    }
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState parameters;
};

class DemoControls final : public juce::Component
{
public:
    explicit DemoControls (juce::AudioProcessorValueTreeState& parameters)
        : mainKnobs {
            mx::MxKnob (parameters, "drive", "DRIVE", mx::MxPluginKnobSize::Main),
            mx::MxKnob (parameters, "tone", "TONE", mx::MxPluginKnobSize::Main),
            mx::MxKnob (parameters, "width", "WIDTH", mx::MxPluginKnobSize::Main),
            mx::MxKnob (parameters, "mix", "MIX", mx::MxPluginKnobSize::Main)
        },
          secondaryKnobs {
            mx::MxKnob (parameters, "rate", "RATE", mx::MxPluginKnobSize::Secondary),
            mx::MxKnob (parameters, "depth", "DEPTH", mx::MxPluginKnobSize::Secondary),
            mx::MxKnob (parameters, "feedback", "FEEDBACK", mx::MxPluginKnobSize::Secondary),
            mx::MxKnob (parameters, "spread", "SPREAD", mx::MxPluginKnobSize::Secondary),
            mx::MxKnob (parameters, "cutoff", "CUTOFF", mx::MxPluginKnobSize::Secondary),
            mx::MxKnob (parameters, "resonance", "RESONANCE",
                        mx::MxPluginKnobSize::Secondary)
        }
    {
        for (int column = 0; column < static_cast<int> (mainKnobs.size()); ++column)
            mainRow.setKnob (column, &mainKnobs[static_cast<std::size_t> (column)]);
        secondaryRows[0].setKnob (0, &secondaryKnobs[0]);
        secondaryRows[0].setKnob (2, &secondaryKnobs[1]);
        secondaryRows[1].setKnob (0, &secondaryKnobs[2]);
        secondaryRows[1].setKnob (2, &secondaryKnobs[3]);
        secondaryRows[2].setKnob (0, &secondaryKnobs[4]);
        secondaryRows[2].setKnob (2, &secondaryKnobs[5]);

        addChildComponent (mainRow);
        for (auto& secondaryRow : secondaryRows)
            addChildComponent (secondaryRow);
        meter.setChannelCount (1);
        meter.setChannelLabel (0, {});
        meter.setLevels (0.17f, 0.0f);
        addAndMakeVisible (meter);
        selectTab (0);
        setSizeClass (mx::MxSizeClass::M);
    }

    void selectTab (int page)
    {
        selectedTab = juce::jlimit (0, 3, page);
        updateVisibleRows();
    }

    void setSizeClass (mx::MxSizeClass newSizeClass)
    {
        sizeClass = newSizeClass;
        updateVisibleRows();
    }

    void updateVisibleRows()
    {
        const auto showMain = sizeClass == mx::MxSizeClass::S || selectedTab == 0;
        const auto secondaryPage = selectedTab == 0 ? -1 : selectedTab - 1;
        mainRow.setVisible (showMain);
        for (int page = 0; page < static_cast<int> (secondaryRows.size()); ++page)
            secondaryRows[static_cast<std::size_t> (page)].setVisible (
                page == secondaryPage && (sizeClass == mx::MxSizeClass::S || ! showMain));
        meter.setVisible (sizeClass == mx::MxSizeClass::S);
        resized();
    }

    void resized() override
    {
        juce::Grid grid;
        if (sizeClass == mx::MxSizeClass::S)
        {
            grid.templateColumns = {
                juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::meterWidth)),
                juce::Grid::TrackInfo (juce::Grid::Fr (1)),
                juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::meterWidth))
            };
            grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        }
        else
        {
            grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        }
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::groupGap);

        int row = 1;
        if (mainRow.isVisible())
        {
            grid.templateRows.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
            grid.items.add (juce::GridItem (mainRow).withArea (
                row++, sizeClass == mx::MxSizeClass::S ? 2 : 1));
        }
        for (auto& secondaryRow : secondaryRows)
        {
            if (! secondaryRow.isVisible())
                continue;

            grid.templateRows.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
            grid.items.add (juce::GridItem (secondaryRow).withArea (
                row++, sizeClass == mx::MxSizeClass::S ? 2 : 1));
        }
        if (sizeClass == mx::MxSizeClass::S)
            grid.items.add (juce::GridItem (meter).withArea (1, 3));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxKnobRow mainRow { 4 };
    std::array<mx::MxKnobRow, 3> secondaryRows {
        mx::MxKnobRow (4), mx::MxKnobRow (4), mx::MxKnobRow (4)
    };
    std::array<mx::MxKnob, 4> mainKnobs;
    std::array<mx::MxKnob, 6> secondaryKnobs;
    StereoLevelMeter meter { StereoLevelMeter::Density::Compact };
    mx::MxSizeClass sizeClass = mx::MxSizeClass::M;
    int selectedTab = 0;
};

class DemoDisplay final : public juce::Component
{
public:
    DemoDisplay()
        : waveformSamples (makeWaveformSamples())
    {
        display.setName ("placeholder_graph");
        display.setSkin (mx::MxSkin::current());
        display.setContentPainter ([this] (juce::Graphics& graphics,
                                           juce::Rectangle<float> bounds)
        {
            mx::drawLavaSpectrum (
                graphics, bounds, waveformSamples, display.getSkin());
        });
        addAndMakeVisible (display);
        meter.setChannelCount (1);
        meter.setChannelLabel (0, {});
        meter.setLevels (0.17f, 0.0f);
        addAndMakeVisible (meter);
    }

    void setSizeClass (mx::MxSizeClass sizeClass)
    {
        meter.setVisible (sizeClass != mx::MxSizeClass::S);
    }

    void resized() override
    {
        auto displayBounds = getLocalBounds();
        auto meterBounds = displayBounds.removeFromRight (
            mx::MxLayoutTokens::meterWidth);
        displayBounds.removeFromRight (mx::MxLayoutTokens::gap);
        meterBounds = meterBounds.withY (mx::MxLayoutTokens::displayInset)
            .withHeight (juce::jmax (
                0, getHeight() - 2 * mx::MxLayoutTokens::displayInset));
        display.setBounds (displayBounds);
        meter.setBounds (meterBounds);
    }

private:
    static std::vector<float> makeWaveformSamples()
    {
        std::vector<float> samples;
        samples.reserve (101);
        for (int index = 0; index <= 100; ++index)
        {
            const auto proportion = static_cast<float> (index) / 100.0f;
            samples.push_back (
                0.5f + 0.32f * std::sin (
                    proportion * juce::MathConstants<float>::twoPi));
        }
        return samples;
    }

    std::vector<float> waveformSamples;
    mx::MxGlassDisplay display;
    StereoLevelMeter meter { StereoLevelMeter::Density::Compact };
};

juce::Point<int> previewSizeForClass (int viewId, mx::MxSizeClass sizeClass)
{
    if (viewId == 2)
    {
        switch (sizeClass)
        {
            case mx::MxSizeClass::S:
                return { mx::MxLayoutTokens::chainSizeSWidth,
                         mx::MxLayoutTokens::chainSizeSHeight };
            case mx::MxSizeClass::M:
                return { mx::MxLayoutTokens::chainSizeMWidth,
                         mx::MxLayoutTokens::chainSizeMHeight };
            case mx::MxSizeClass::L:
                return { mx::MxLayoutTokens::chainSizeLWidth,
                         mx::MxLayoutTokens::chainSizeLHeight };
        }
    }

    if (viewId == 3)
    {
        switch (sizeClass)
        {
            case mx::MxSizeClass::S:
                return { mx::MxLayoutTokens::chorusSizeSWidth,
                         mx::MxLayoutTokens::chorusSizeSHeight };
            case mx::MxSizeClass::M:
                return { mx::MxLayoutTokens::chorusSizeMWidth,
                         mx::MxLayoutTokens::chorusSizeMHeight };
            case mx::MxSizeClass::L:
                return { mx::MxLayoutTokens::chorusSizeLWidth,
                         mx::MxLayoutTokens::chorusSizeLHeight };
        }
    }

    if (viewId == 4)
    {
        switch (sizeClass)
        {
            case mx::MxSizeClass::S:
                return { mx::MxLayoutTokens::filterSizeSWidth,
                         mx::MxLayoutTokens::filterSizeSHeight };
            case mx::MxSizeClass::M:
                return { mx::MxLayoutTokens::filterSizeMWidth,
                         mx::MxLayoutTokens::filterSizeMHeight };
            case mx::MxSizeClass::L:
                return { mx::MxLayoutTokens::filterSizeLWidth,
                         mx::MxLayoutTokens::filterSizeLHeight };
        }
    }

    return mx::MxPluginShell::sizeForClass (sizeClass);
}

class MxPluginDemoEditor final : public juce::AudioProcessorEditor
{
public:
    MxPluginDemoEditor (MxPluginDemoProcessor& processor,
                       std::function<void (juce::Point<int>)> onSizeChanged,
                       std::function<void (juce::Colour)> onThemeChanged,
                       int initialView, mx::MxSizeClass initialSizeClass)
        : juce::AudioProcessorEditor (processor),
          shell ("MX PLUGIN SHELL", "Standard controls / three size classes"),
          controls (processor.parameters),
          onSizeChangedCallback (std::move (onSizeChanged)),
          onThemeChangedCallback (std::move (onThemeChanged))
    {
        viewLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        viewLabel.setFont (juce::Font (
            juce::FontOptions (mx::MxLayoutTokens::labelFontSize)));
        viewLabel.setJustificationType (juce::Justification::centredLeft);
        viewSelector.addItemList ({ "SHELL", "CHAIN", "CHORUS", "FILTER" }, 1);
        viewSelector.setSkin (mx::MxSkin::currentAppTheme());
        viewSelector.getComboBox().onChange = [this]
        {
            selectView (viewSelector.getSelectedId());
        };
        addAndMakeVisible (viewLabel);
        addAndMakeVisible (viewSelector);

        display.setSizeClass (mx::MxSizeClass::M);
        shell.setDisplay (&display);
        shell.setBody (controls);
        tabs.setTabs ({ "MAIN", "MOTION", "STEREO", "FILTER" });
        tabs.onTabChanged = [this] (int index) { controls.selectTab (index); };
        shell.setFooter (&tabs);
        shell.setPresetNames ({ "Init", "Wide", "Soft" });
        shell.onPresetChanged = [] (int) {};
        shell.onResetRequested = [] {};

        sizeS.onClick = [this] { chooseSizeClass (mx::MxSizeClass::S); };
        sizeM.onClick = [this] { chooseSizeClass (mx::MxSizeClass::M); };
        sizeL.onClick = [this] { chooseSizeClass (mx::MxSizeClass::L); };
        for (auto* button : { &sizeS, &sizeM, &sizeL })
        {
            button->setClickingTogglesState (true);
            button->setActionStyle (true);
            button->setPluginStandardStyle (true);
            addAndMakeVisible (*button);
        }
        for (auto* button : { &darkTheme, &silverTheme })
        {
            button->setClickingTogglesState (true);
            button->setActionStyle (true);
            button->setPluginStandardStyle (true);
            addAndMakeVisible (*button);
        }
        darkTheme.onClick = [this]
        {
            setThemeVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
        };
        silverTheme.onClick = [this]
        {
            setThemeVariant (theme::ThemeColors::Variant::silver);
        };
        setThemeVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
        viewLabel.setSkin (mx::MxSkin::currentAppTheme());

        chainEditor.reset (chainProcessor.createEditor());
        chorusEditor.reset (chorusProcessor.createEditor());
        filterEditor.reset (filterProcessor.createEditor());
        if (chainEditor != nullptr)
        {
            chainEditor->setResizable (false, false);
            addChildComponent (*chainEditor);
        }
        if (chorusEditor != nullptr)
        {
            chorusEditor->setResizable (false, false);
            addChildComponent (*chorusEditor);
        }
        if (filterEditor != nullptr)
        {
            filterEditor->setResizable (false, false);
            addChildComponent (*filterEditor);
        }
        addAndMakeVisible (shell);
        sizeClass = initialSizeClass;
        setSizeClassButtons (initialSizeClass);
        viewSelector.setSelectedId (initialView, juce::dontSendNotification);
        selectView (initialView, false);
        updateContentSize (false);
    }

    void chooseSizeClass (mx::MxSizeClass newSizeClass)
    {
        sizeClass = newSizeClass;
        shell.setSizeClass (newSizeClass);
        setSizeClassButtons (newSizeClass);
        const auto dimensions = previewSizeForClass (selectedView, newSizeClass);
        controls.setSizeClass (newSizeClass);
        display.setSizeClass (newSizeClass);
        if (selectedView == 2 && chainEditor != nullptr)
            chainEditor->setSize (dimensions.x, dimensions.y);
        if (selectedView == 3 && chorusEditor != nullptr)
            chorusEditor->setSize (dimensions.x, dimensions.y);
        if (selectedView == 4 && filterEditor != nullptr)
            filterEditor->setSize (dimensions.x, dimensions.y);
        updateContentSize();
    }

    void selectView (int viewId, bool notifyParent = true)
    {
        selectedView = juce::jlimit (1, 4, viewId);
        if (selectedView == 2)
        {
            shell.setSizeClass (sizeClass);
            controls.setSizeClass (sizeClass);
            display.setSizeClass (sizeClass);
            sizeS.setEnabled (true);
            sizeM.setEnabled (true);
            setSizeClassButtons (sizeClass);
            if (chainEditor != nullptr)
            {
                const auto dimensions = previewSizeForClass (selectedView, sizeClass);
                chainEditor->setSize (dimensions.x, dimensions.y);
            }
        }
        else
        {
            sizeS.setEnabled (true);
            sizeM.setEnabled (true);
            const auto dimensions = previewSizeForClass (selectedView, sizeClass);
            if (chorusEditor != nullptr)
                if (selectedView == 3)
                    chorusEditor->setSize (dimensions.x, dimensions.y);
            if (filterEditor != nullptr && selectedView == 4)
                filterEditor->setSize (dimensions.x, dimensions.y);
        }

        shell.setVisible (selectedView == 1);
        if (chainEditor != nullptr)
            chainEditor->setVisible (selectedView == 2);
        if (chorusEditor != nullptr)
            chorusEditor->setVisible (selectedView == 3);
        if (filterEditor != nullptr)
            filterEditor->setVisible (selectedView == 4);
        updateContentSize (notifyParent);
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        auto toolbar = bounds.removeFromTop (mx::MxLayoutTokens::headerHeight)
                            .reduced (mx::MxLayoutTokens::outerMargin, 0);
        viewLabel.setBounds (toolbar.removeFromLeft (
            mx::MxLayoutTokens::demoViewLabelWidth));
        toolbar.removeFromLeft (mx::MxLayoutTokens::gap);
        viewSelector.setBounds (toolbar.removeFromLeft (
            mx::MxLayoutTokens::demoViewSelectorWidth));
        toolbar.removeFromLeft (mx::MxLayoutTokens::gap);
        for (auto* button : { &sizeS, &sizeM, &sizeL })
        {
            button->setBounds (toolbar.removeFromLeft (
                mx::MxLayoutTokens::demoSizeButtonWidth).withSizeKeepingCentre (
                    mx::MxLayoutTokens::demoSizeButtonWidth,
                    mx::MxLayoutTokens::controlHeight));
            toolbar.removeFromLeft (mx::MxLayoutTokens::gap);
        }
        darkTheme.setBounds (toolbar.removeFromLeft (
            mx::MxLayoutTokens::demoThemeDarkButtonWidth).withSizeKeepingCentre (
                mx::MxLayoutTokens::demoThemeDarkButtonWidth,
                mx::MxLayoutTokens::controlHeight));
        toolbar.removeFromLeft (mx::MxLayoutTokens::gap);
        silverTheme.setBounds (toolbar.removeFromLeft (
            mx::MxLayoutTokens::demoThemeSilverButtonWidth).withSizeKeepingCentre (
                mx::MxLayoutTokens::demoThemeSilverButtonWidth,
                mx::MxLayoutTokens::controlHeight));

        shell.setBounds (bounds);
        if (chainEditor != nullptr)
            chainEditor->setBounds (bounds);
        if (chorusEditor != nullptr)
            chorusEditor->setBounds (bounds);
        if (filterEditor != nullptr)
            filterEditor->setBounds (bounds);
    }

private:
    void updateContentSize (bool notifyParent = true)
    {
        const auto dimensions = previewSizeForClass (selectedView, sizeClass);
        const auto windowSize = juce::Point<int> (
            dimensions.x, dimensions.y + mx::MxLayoutTokens::headerHeight);
        setSize (windowSize.x, windowSize.y);
        if (notifyParent && onSizeChangedCallback)
            onSizeChangedCallback (windowSize);
    }

    void setThemeVariant (theme::ThemeColors::Variant variant)
    {
        theme::ThemeColors::setVariant (variant);
        mx::MxTheme::setPluginVariant (
            variant == theme::ThemeColors::Variant::silver
                ? mx::MxTheme::PluginVariant::silver
                : mx::MxTheme::PluginVariant::dark);
        mx::MxSkinManager::getInstance().notifyThemeChanged();
        viewLabel.setSkin (mx::MxSkin::currentAppTheme());
        darkTheme.setToggleState (
            variant == theme::ThemeColors::Variant::neutralStudioGraphite,
            juce::dontSendNotification);
        silverTheme.setToggleState (
            variant == theme::ThemeColors::Variant::silver,
            juce::dontSendNotification);
        if (onThemeChangedCallback)
            onThemeChangedCallback (theme::ThemeColors::background());
    }

    void setSizeClassButtons (mx::MxSizeClass newSizeClass)
    {
        sizeS.setToggleState (newSizeClass == mx::MxSizeClass::S, juce::dontSendNotification);
        sizeM.setToggleState (newSizeClass == mx::MxSizeClass::M, juce::dontSendNotification);
        sizeL.setToggleState (newSizeClass == mx::MxSizeClass::L, juce::dontSendNotification);
    }

    mx::MxPluginShell shell;
    DemoControls controls;
    DemoDisplay display;
    mx::MxTabBar tabs;
    mx::MxButton darkTheme { "DARK" };
    mx::MxButton silverTheme { "SILVER" };
    mx::MxButton sizeS { "S" };
    mx::MxButton sizeM { "M" };
    mx::MxButton sizeL { "L" };
    mx::MxValueField viewLabel { "VIEW" };
    mx::MxComboBox viewSelector { "demo_view" };
    ChainMasterProcessor chainProcessor;
    ChorusMasterProcessor chorusProcessor;
    FilterMasterProcessor filterProcessor;
    std::unique_ptr<juce::AudioProcessorEditor> chainEditor;
    std::unique_ptr<juce::AudioProcessorEditor> chorusEditor;
    std::unique_ptr<juce::AudioProcessorEditor> filterEditor;
    mx::MxSizeClass sizeClass = mx::MxSizeClass::M;
    int selectedView = 1;
    std::function<void (juce::Point<int>)> onSizeChangedCallback;
    std::function<void (juce::Colour)> onThemeChangedCallback;
};

class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow (int initialView, mx::MxSizeClass initialSizeClass)
        : juce::DocumentWindow ("Mx Plugin Shell Demo", theme::ThemeColors::background(),
                                juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setResizable (false, false);
        setContentOwned (new MxPluginDemoEditor (processor, [this] (juce::Point<int> size)
        {
            setContentComponentSize (size.x, size.y);
        }, [this] (juce::Colour background)
        {
            setColour (juce::ResizableWindow::backgroundColourId, background);
            repaint();
        }, initialView, initialSizeClass), true);
        const auto initialSize = previewSizeForClass (initialView, initialSizeClass);
        centreWithSize (initialSize.x,
                        initialSize.y + mx::MxLayoutTokens::headerHeight);
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    MxPluginDemoProcessor processor;
};

class MxPluginDemoApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Mx Plugin Shell Demo"; }
    const juce::String getApplicationVersion() override { return "1.0"; }

    void initialise (const juce::String& commandLine) override
    {
        const auto arguments = commandLine.toUpperCase();
        const auto initialView = arguments.contains ("--VIEW=FILTER") ? 4
            : arguments.contains ("--VIEW=CHORUS") ? 3
            : arguments.contains ("--VIEW=CHAIN") ? 2 : 1;
        const auto initialSizeClass = arguments.contains ("--SIZE=S")
            ? mx::MxSizeClass::S
            : arguments.contains ("--SIZE=L") ? mx::MxSizeClass::L
                                               : mx::MxSizeClass::M;
        mainWindow = std::make_unique<MainWindow> (initialView, initialSizeClass);
    }

    void shutdown() override { mainWindow.reset(); }

private:
    std::unique_ptr<MainWindow> mainWindow;
};
}

START_JUCE_APPLICATION (MxPluginDemoApplication)
