#include "MxButton.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxKnobRow.h"
#include "MxLayoutTokens.h"
#include "MxMeterBar.h"
#include "MxPluginShell.h"
#include "MxSkinManager.h"
#include "MxTabBar.h"
#include "Theme.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>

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
        meter.setValue (0.68f);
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
    mx::MxMeterBar meter;
    mx::MxSizeClass sizeClass = mx::MxSizeClass::M;
    int selectedTab = 0;
};

class DemoDisplay final : public juce::Component
{
public:
    DemoDisplay()
    {
        display.setName ("placeholder_graph");
        display.setSkin (mx::MxSkin::current());
        display.setContentPainter ([] (juce::Graphics& graphics,
                                       juce::Rectangle<float> bounds)
        {
            bounds = bounds.reduced (
                static_cast<float> (mx::MxLayoutTokens::displayInset));
            const auto skin = mx::MxSkin::current();
            graphics.setColour (skin.textSecondary.withAlpha (0.25f));
            for (int line = 1; line < 4; ++line)
                graphics.drawHorizontalLine (
                    juce::roundToInt (bounds.getY() + bounds.getHeight() * line / 4.0f),
                    bounds.getX(), bounds.getRight());

            juce::Path graph;
            constexpr int samples = 100;
            for (int sample = 0; sample <= samples; ++sample)
            {
                const auto proportion = static_cast<float> (sample) / samples;
                const auto x = bounds.getX() + proportion * bounds.getWidth();
                const auto y = bounds.getCentreY()
                    - std::sin (proportion * juce::MathConstants<float>::twoPi)
                        * bounds.getHeight() * 0.32f;
                if (sample == 0)
                    graph.startNewSubPath (x, y);
                else
                    graph.lineTo (x, y);
            }
            const auto stroke = [&] (float width, float alpha)
            {
                graphics.setColour (skin.accentStart.withAlpha (alpha));
                graphics.strokePath (graph, juce::PathStrokeType (width));
            };
            stroke (6.0f, 0.12f);
            stroke (3.4f, 0.24f);
            stroke (2.0f, 0.95f);
        });
        addAndMakeVisible (display);
        meter.setValue (0.68f);
        addAndMakeVisible (meter);
    }

    void setSizeClass (mx::MxSizeClass sizeClass)
    {
        meter.setVisible (sizeClass != mx::MxSizeClass::S);
    }

    void resized() override
    {
        display.setBounds (getLocalBounds());
        meter.setBounds (getWidth() - mx::MxLayoutTokens::displayInset
                             - mx::MxLayoutTokens::meterWidth,
                         mx::MxLayoutTokens::displayInset,
                         mx::MxLayoutTokens::meterWidth,
                         juce::jmax (0, getHeight()
                             - 2 * mx::MxLayoutTokens::displayInset));
    }

private:
    mx::MxGlassDisplay display;
    mx::MxMeterBar meter;
};

class MxPluginDemoEditor final : public juce::AudioProcessorEditor
{
public:
    MxPluginDemoEditor (MxPluginDemoProcessor& processor,
                       std::function<void (juce::Point<int>)> onSizeChanged,
                       std::function<void (juce::Colour)> onThemeChanged)
        : juce::AudioProcessorEditor (processor),
          shell ("MX PLUGIN SHELL", "Standard controls / three size classes"),
          controls (processor.parameters),
          onSizeChangedCallback (std::move (onSizeChanged)),
          onThemeChangedCallback (std::move (onThemeChanged))
    {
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
            shell.addExtraAction (*button);
        }
        for (auto* button : { &darkTheme, &silverTheme })
        {
            button->setClickingTogglesState (true);
            button->setActionStyle (true);
            button->setPluginStandardStyle (true);
        }
        shell.addExtraAction (darkTheme, 54);
        shell.addExtraAction (silverTheme, 64);
        darkTheme.onClick = [this]
        {
            setThemeVariant (theme::ThemeColors::Variant::neutralStudioGraphite);
        };
        silverTheme.onClick = [this]
        {
            setThemeVariant (theme::ThemeColors::Variant::silver);
        };
        setThemeVariant (theme::ThemeColors::Variant::neutralStudioGraphite);

        addAndMakeVisible (shell);
        setSizeClassButtons (mx::MxSizeClass::M);
        setSize (shell.getWidth(), shell.getHeight());
    }

    void chooseSizeClass (mx::MxSizeClass sizeClass)
    {
        shell.setSizeClass (sizeClass);
        setSizeClassButtons (sizeClass);
        const auto dimensions = mx::MxPluginShell::sizeForClass (sizeClass);
        controls.setSizeClass (sizeClass);
        display.setSizeClass (sizeClass);
        setSize (dimensions.x, dimensions.y);
        if (onSizeChangedCallback)
            onSizeChangedCallback (dimensions);
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    void setThemeVariant (theme::ThemeColors::Variant variant)
    {
        theme::ThemeColors::setVariant (variant);
        mx::MxTheme::setPluginVariant (
            variant == theme::ThemeColors::Variant::silver
                ? mx::MxTheme::PluginVariant::silver
                : mx::MxTheme::PluginVariant::dark);
        mx::MxSkinManager::getInstance().notifyThemeChanged();
        darkTheme.setToggleState (
            variant == theme::ThemeColors::Variant::neutralStudioGraphite,
            juce::dontSendNotification);
        silverTheme.setToggleState (
            variant == theme::ThemeColors::Variant::silver,
            juce::dontSendNotification);
        if (onThemeChangedCallback)
            onThemeChangedCallback (theme::ThemeColors::background());
    }

    void setSizeClassButtons (mx::MxSizeClass sizeClass)
    {
        sizeS.setToggleState (sizeClass == mx::MxSizeClass::S, juce::dontSendNotification);
        sizeM.setToggleState (sizeClass == mx::MxSizeClass::M, juce::dontSendNotification);
        sizeL.setToggleState (sizeClass == mx::MxSizeClass::L, juce::dontSendNotification);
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
    std::function<void (juce::Point<int>)> onSizeChangedCallback;
    std::function<void (juce::Colour)> onThemeChangedCallback;
};

class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow()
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
        }), true);
        centreWithSize (mx::MxLayoutTokens::sizeClassWidth (mx::MxSizeClass::M),
                        mx::MxLayoutTokens::sizeClassHeight (mx::MxSizeClass::M));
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

    void initialise (const juce::String&) override
    {
        mainWindow = std::make_unique<MainWindow>();
    }

    void shutdown() override { mainWindow.reset(); }

private:
    std::unique_ptr<MainWindow> mainWindow;
};
}

START_JUCE_APPLICATION (MxPluginDemoApplication)
