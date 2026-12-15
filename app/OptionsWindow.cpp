#include "OptionsWindow.h"
#include "StereoLevelMeter.h"
#include "Theme.h"
#include <algorithm>
#include <array>
#include <utility>

namespace
{
void removeGroupOutlines (juce::Component& component)
{
    if (auto* group = dynamic_cast<juce::GroupComponent*> (&component))
        group->setColour (juce::GroupComponent::outlineColourId,
                          theme::ThemeColors::transparent);

    for (int index = 0; index < component.getNumChildComponents(); ++index)
        removeGroupOutlines (*component.getChildComponent (index));
}

class AudioInputMonitor final : public juce::Component, private juce::Timer
{
public:
    AudioInputMonitor (juce::AudioDeviceManager& manager,
                       std::function<std::pair<float, float>()> provider)
        : deviceManager (manager), levelProvider (std::move (provider))
    {
        addAndMakeVisible (meter);
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (theme::control());
        g.fillRoundedRectangle (bounds, 5.0f);

        const auto* device = deviceManager.getCurrentAudioDevice();
        const bool hasInput = device != nullptr
            && device->getActiveInputChannels().countNumberOfSetBits() > 0;
        const auto peak = std::max (leftPeak, rightPeak);
        const auto status = device == nullptr ? "No audio device selected."
            : ! hasInput ? "Enable an input channel above."
            : peak < 0.001f ? "No signal: check the selected input and Windows microphone access."
            : "Input signal detected.";

        g.setColour (theme::text());
        g.setFont (theme::fontOptions (11.0f, juce::Font::bold));
        g.drawText ("INPUT TEST", 10, 5, 85, 16, juce::Justification::centredLeft);
        g.setColour (theme::textDim());
        g.setFont (theme::fontOptions (10.0f));
        g.drawText (status, 10, 22, std::max (0, getWidth() - 230), 16,
                    juce::Justification::centredLeft, true);

    }

    void resized() override
    {
        meter.setBounds (getWidth() - 50, 0, 48, getHeight());
    }

private:
    void timerCallback() override
    {
        const auto levels = levelProvider ? levelProvider() : std::pair<float, float> {};
        leftPeak = levels.first;
        rightPeak = levels.second;
        meter.setLevels (leftPeak, rightPeak);
        repaint();
    }

    juce::AudioDeviceManager& deviceManager;
    std::function<std::pair<float, float>()> levelProvider;
    StereoLevelMeter meter { StereoLevelMeter::Density::Detailed };
    float leftPeak = 0.0f, rightPeak = 0.0f;
};

class AudioPreferencesPage final : public juce::Component
{
public:
    AudioPreferencesPage (juce::AudioDeviceManager& manager,
                          std::function<std::pair<float, float>()> inputLevelProvider)
        : selector (manager, 0, 2, 1, 2, true, false, false, false),
          inputMonitor (manager, std::move (inputLevelProvider))
    {
        removeGroupOutlines (selector);
        description.setColour (juce::Label::textColourId, theme::textDim());
        description.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (description);
        selector.setItemHeight (26);
        addAndMakeVisible (selector);
        addAndMakeVisible (inputMonitor);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (14);
        description.setBounds (area.removeFromTop (34));
        inputMonitor.setBounds (area.removeFromBottom (58));
        selector.setBounds (area);
    }

private:
    juce::Label description { {}, "Choose the audio device and enable its input channels. The input test below should respond to your microphone." };
    juce::AudioDeviceSelectorComponent selector;
    AudioInputMonitor inputMonitor;
};

class PluginPreferencesPage final : public juce::Component, private juce::Timer
{
public:
    explicit PluginPreferencesPage (PluginScanner& pluginScanner) : scanner (pluginScanner)
    {
        title.setFont (theme::fontOptions (15.0f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, theme::text());
        addAndMakeVisible (title);

        description.setColour (juce::Label::textColourId, theme::textDim());
        addAndMakeVisible (description);

        paths.setTextWhenNothingSelected ("No custom folders");
        addAndMakeVisible (paths);
        addAndMakeVisible (addButton);
        addAndMakeVisible (removeButton);
        addAndMakeVisible (scanButton);

        status.setColour (juce::Label::textColourId, theme::textDim());
        addAndMakeVisible (status);

        addButton.onClick = [this] { chooseSearchPath(); };
        removeButton.onClick = [this] { removeSelectedPath(); };
        scanButton.onClick = [this]
        {
            scanner.startScan();
            status.setText ("Scan started...", juce::dontSendNotification);
        };
        paths.onChange = [this] { removeButton.setEnabled (paths.getSelectedId() > 0); };
        refreshSearchPaths();
        startTimerHz (3);
    }

    ~PluginPreferencesPage() override { stopTimer(); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (18);
        title.setBounds (area.removeFromTop (26));
        description.setBounds (area.removeFromTop (42));
        area.removeFromTop (8);
        paths.setBounds (area.removeFromTop (30));
        area.removeFromTop (12);
        auto buttons = area.removeFromTop (30);
        addButton.setBounds (buttons.removeFromLeft (150));
        buttons.removeFromLeft (8);
        removeButton.setBounds (buttons.removeFromLeft (150));
        buttons.removeFromLeft (8);
        scanButton.setBounds (buttons.removeFromLeft (150));
        status.setBounds (area.removeFromTop (32));
    }

private:
    void timerCallback() override
    {
        const bool scanning = scanner.isScanning();
        if (scanning)
        {
            scanWasActive = true;
            status.setText ("Plugin scan in progress...", juce::dontSendNotification);
        }
        else if (scanWasActive)
        {
            scanWasActive = false;
            status.setText ("Scan complete. Check the browser for plugins.",
                            juce::dontSendNotification);
        }
    }

    void refreshSearchPaths()
    {
        customPaths = scanner.customSearchPaths ("VST3");
        paths.clear (juce::dontSendNotification);
        for (std::size_t i = 0; i < customPaths.size(); ++i)
            paths.addItem (customPaths[i].getFullPathName(), static_cast<int> (i) + 1);
        paths.setSelectedId (customPaths.empty() ? 0 : 1, juce::dontSendNotification);
        removeButton.setEnabled (! customPaths.empty());
    }

    void chooseSearchPath()
    {
        if (fileChooser != nullptr)
            return;

        fileChooser = std::make_unique<juce::FileChooser> (
            "Add VST3 Plugin Folder",
            juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory));
        const juce::Component::SafePointer<PluginPreferencesPage> safeThis (this);
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                      | juce::FileBrowserComponent::canSelectDirectories,
            [safeThis] (const juce::FileChooser& chooser)
            {
                if (safeThis == nullptr)
                    return;

                const auto directory = chooser.getResult();
                safeThis->fileChooser.reset();
                if (directory == juce::File())
                    return;

                const auto result = safeThis->scanner.addCustomSearchPath ("VST3", directory);
                if (result.failed())
                {
                    safeThis->status.setText (result.getErrorMessage(), juce::dontSendNotification);
                    return;
                }

                safeThis->refreshSearchPaths();
                safeThis->status.setText ("Folder added; starting a new scan...",
                                          juce::dontSendNotification);
                safeThis->scanner.startScan();
            });
    }

    void removeSelectedPath()
    {
        const int selected = paths.getSelectedId() - 1;
        if (selected < 0 || selected >= static_cast<int> (customPaths.size()))
            return;

        const auto result = scanner.removeCustomSearchPath (
            "VST3", customPaths[static_cast<std::size_t> (selected)]);
        if (result.failed())
        {
            status.setText (result.getErrorMessage(), juce::dontSendNotification);
            return;
        }

        refreshSearchPaths();
        status.setText ("Folder removed; starting a new scan...", juce::dontSendNotification);
        scanner.startScan();
    }

    PluginScanner& scanner;
    juce::Label title { {}, "VST3 Plugins" };
    juce::Label description { {}, "Add custom folders or run the plugin scan again." };
    juce::ComboBox paths;
    juce::TextButton addButton { "Add Folder..." }, removeButton { "Remove Folder" },
                     scanButton { "Scan Plugins" };
    juce::Label status;
    std::vector<juce::File> customPaths;
    std::unique_ptr<juce::FileChooser> fileChooser;
    bool scanWasActive = false;
};

class FadePreferencesPage final : public juce::Component
{
public:
    FadePreferencesPage (bool enabled, std::function<void (bool)> onChanged)
        : changed (std::move (onChanged))
    {
        title.setFont (theme::fontOptions (15.0f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, theme::text());
        title.setText ("Record / Warp / Launch", juce::dontSendNotification);
        addAndMakeVisible (title);

        edgeFades.setButtonText ("Create short fades at the edges of imported audio (4 ms)");
        edgeFades.setToggleState (enabled, juce::dontSendNotification);
        edgeFades.onClick = [this]
        {
            if (changed)
                changed (edgeFades.getToggleState());
        };
        addAndMakeVisible (edgeFades);

        description.setText (
            "When enabled, new audio clips get short fade-ins and fade-outs to reduce clicks. "
            "Fades can be adjusted in the Arrangement; existing clips are not changed.",
            juce::dontSendNotification);
        description.setColour (juce::Label::textColourId, theme::textDim());
        description.setJustificationType (juce::Justification::topLeft);
        description.setMinimumHorizontalScale (0.8f);
        addAndMakeVisible (description);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (18);
        title.setBounds (area.removeFromTop (28));
        area.removeFromTop (16);
        edgeFades.setBounds (area.removeFromTop (30));
        area.removeFromTop (8);
        description.setBounds (area.removeFromTop (64));
    }

private:
    std::function<void (bool)> changed;
    juce::Label title, description;
    juce::ToggleButton edgeFades;
};

class AppearancePreferencesPage final : public juce::Component
{
public:
    explicit AppearancePreferencesPage (
        bool boostWaveforms,
        std::function<void (bool)> onBoostWaveformsChanged,
        std::function<void (theme::ThemeColors::Variant)> onThemeChanged,
        std::function<void (mx::MxTheme::PluginVariant)> onPluginThemeChanged)
        : boostWaveformsChanged (std::move (onBoostWaveformsChanged)),
          themeChanged (std::move (onThemeChanged)),
          pluginThemeChanged (std::move (onPluginThemeChanged))
    {
        title.setFont (theme::fontOptions (15.0f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, theme::text());
        title.setText ("Appearance", juce::dontSendNotification);
        addAndMakeVisible (title);

        description.setText ("Choose the application colors and the separate plugin interface style.",
                             juce::dontSendNotification);
        description.setColour (juce::Label::textColourId, theme::textDim());
        addAndMakeVisible (description);

        for (int index = 0; index < static_cast<int> (theme::ThemeColors::palettes.size()); ++index)
        {
            const auto variant = theme::ThemeColors::variantFromIndex (index);
            appThemeVariants.addItem (
                theme::ui (theme::ThemeColors::variantName (variant)), index + 1);
        }
        appThemeVariants.setSelectedId (theme::ThemeColors::variantIndex (
            theme::ThemeColors::activeVariant) + 1, juce::dontSendNotification);
        appThemeVariants.onChange = [this]
        {
            const int selectedId = appThemeVariants.getSelectedId();
            if (selectedId <= 0 || ! themeChanged)
                return;

            const auto variant = theme::ThemeColors::variantFromIndex (selectedId - 1);
            if (variant == theme::ThemeColors::activeVariant)
                return;

            const auto previous = theme::ThemeColors::activePalette();
            themeChanged (variant);
            if (auto* tabs = findParentComponentOfClass<juce::TabbedComponent>())
                for (int index = 0; index < tabs->getNumTabs(); ++index)
                    tabs->setTabBackgroundColour (index, theme::ThemeColors::bg_panel);
            if (auto* topLevel = getTopLevelComponent())
                theme::refreshComponentColors (*topLevel, previous,
                                               theme::ThemeColors::activePalette());
        };
        addAndMakeVisible (appThemeVariants);

        colorThemeLabel.setText ("Color theme", juce::dontSendNotification);
        colorThemeLabel.setColour (juce::Label::textColourId, theme::textDim());
        addAndMakeVisible (colorThemeLabel);

        constexpr std::array<mx::MxTheme::PluginVariant, 2> pluginOptions {
            mx::MxTheme::PluginVariant::dark,
            mx::MxTheme::PluginVariant::silver
        };
        for (std::size_t index = 0; index < pluginOptions.size(); ++index)
        {
            pluginThemeVariants.addItem (
                theme::ui (mx::MxTheme::pluginVariantName (pluginOptions[index])),
                static_cast<int> (index + 1));
        }
        const auto activeOption = std::find (
            pluginOptions.begin(), pluginOptions.end(), mx::MxTheme::activePluginVariant);
        pluginThemeVariants.setSelectedId (
            activeOption == pluginOptions.end()
                ? 1 : static_cast<int> (std::distance (pluginOptions.begin(), activeOption)) + 1,
            juce::dontSendNotification);
        pluginThemeVariants.onChange = [this, pluginOptions]
        {
            const int selectedId = pluginThemeVariants.getSelectedId();
            if (selectedId <= 0
                || selectedId > static_cast<int> (pluginOptions.size())
                || ! pluginThemeChanged)
                return;

            const auto variant = pluginOptions[static_cast<std::size_t> (selectedId - 1)];
            if (variant != mx::MxTheme::activePluginVariant)
                pluginThemeChanged (variant);
        };
        addAndMakeVisible (pluginThemeVariants);

        pluginThemeLabel.setText ("Plugin interface", juce::dontSendNotification);
        pluginThemeLabel.setColour (juce::Label::textColourId, theme::textDim());
        addAndMakeVisible (pluginThemeLabel);

        boostWaveformsToggle.setButtonText ("Boost quiet waveforms");
        boostWaveformsToggle.setTooltip (
            "Apply a gentle display curve to make quiet audio clips easier to see.");
        boostWaveformsToggle.setToggleState (boostWaveforms, juce::dontSendNotification);
        boostWaveformsToggle.onClick = [this]
        {
            if (boostWaveformsChanged)
                boostWaveformsChanged (boostWaveformsToggle.getToggleState());
        };
        addAndMakeVisible (boostWaveformsToggle);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (18);
        title.setBounds (area.removeFromTop (28));
        description.setBounds (area.removeFromTop (32));
        area.removeFromTop (10);
        colorThemeLabel.setBounds (area.removeFromTop (18));
        appThemeVariants.setBounds (area.removeFromTop (30).removeFromLeft (300));
        area.removeFromTop (12);
        pluginThemeLabel.setBounds (area.removeFromTop (18));
        pluginThemeVariants.setBounds (area.removeFromTop (30).removeFromLeft (300));
        area.removeFromTop (16);
        boostWaveformsToggle.setBounds (area.removeFromTop (30));
    }

private:
    std::function<void (bool)> boostWaveformsChanged;
    std::function<void (theme::ThemeColors::Variant)> themeChanged;
    std::function<void (mx::MxTheme::PluginVariant)> pluginThemeChanged;
    juce::Label title, description, colorThemeLabel, pluginThemeLabel;
    juce::ComboBox appThemeVariants, pluginThemeVariants;
    juce::ToggleButton boostWaveformsToggle;
};

class ShortcutsPreferencesPage final : public juce::Component
{
public:
    ShortcutsPreferencesPage()
    {
        title.setText ("Essential Shortcuts", juce::dontSendNotification);
        title.setFont (theme::fontOptions (15.0f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, theme::text());
        title.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (title);

        description.setText (
            "Press F1 at any time to open this page.",
            juce::dontSendNotification);
        description.setColour (juce::Label::textColourId, theme::textDim());
        description.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (description);

        content.setText (
            "NAVIGATION\n"
            "Tab                     Toggle the focused browser\n"
            "Ctrl+B                  Browser mode alias\n"
            "F6                      Cycle through browser, arrangement, and piano roll\n"
            "Shift+Tab / F12         Toggle Clip and Devices\n"
            "\n"
            "TRANSPORT\n"
            "Space                   Play/Pause\n"
            "Shift+Space             Resume from the paused position\n"
            "Home                    Return to the beginning\n"
            "Ctrl+L                  Toggle selection loop\n"
            "Ctrl+Shift+F            Toggle Arrangement Follow\n"
            "\n"
            "ARRANGEMENT\n"
            "Ctrl+A                  Select all\n"
            "Ctrl+C / Ctrl+X         Copy / Cut\n"
            "Ctrl+V                  Paste\n"
            "Ctrl+D                  Duplicate selection\n"
            "Delete / Backspace      Delete selection\n"
            "Ctrl+Z / Ctrl+Y         Undo / Redo\n"
            "\n"
            "PIANO ROLL\n"
            "Ctrl+' or Ctrl+`        Show or hide the panel\n"
            "B                       Enable draw mode\n"
            "K                       Highlight scale notes\n"
            "0                       Toggle selected notes\n"
            "Arrow keys              Move or transpose selected notes\n",
            juce::dontSendNotification);
        content.setFont (theme::fontOptions (12.0f));
        content.setColour (juce::Label::textColourId, theme::text());
        content.setJustificationType (juce::Justification::topLeft);
        content.setMinimumHorizontalScale (1.0f);
        content.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (content);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (18);
        title.setBounds (area.removeFromTop (28));
        description.setBounds (area.removeFromTop (32));
        content.setBounds (area);
    }

private:
    juce::Label title;
    juce::Label description;
    juce::Label content;
};

class OptionsTabs final : public juce::TabbedComponent
{
public:
    OptionsTabs() : juce::TabbedComponent (juce::TabbedButtonBar::TabsAtTop)
    {
        getTabbedButtonBar().setMinimumTabScaleFactor (1.0);
    }
};
}

OptionsWindow::OptionsWindow (juce::AudioDeviceManager& audioDeviceManager,
                              PluginScanner& scanner,
                              bool createEdgeFades,
                              bool boostWaveforms,
                              std::function<void (bool)> onCreateEdgeFadesChanged,
                              std::function<void (bool)> onBoostWaveformsChanged,
                              std::function<std::pair<float, float>()> audioInputLevelProvider,
                              std::function<void (theme::ThemeColors::Variant)> onThemeVariantChanged,
                              std::function<void (mx::MxTheme::PluginVariant)> onPluginThemeChanged,
                              bool showShortcuts)
    : juce::DocumentWindow (theme::ui ("Preferences"), theme::panel(),
                            juce::DocumentWindow::closeButton)
{
    auto optionsTabs = std::make_unique<OptionsTabs>();
    optionsTabs->addTab (theme::ui ("Audio"), theme::panel(),
                  new AudioPreferencesPage (audioDeviceManager, std::move (audioInputLevelProvider)), true);
    optionsTabs->addTab (theme::ui ("Plugins"), theme::panel(), new PluginPreferencesPage (scanner), true);
    optionsTabs->addTab (theme::ui ("Record/Warp/Launch"), theme::panel(),
                  new FadePreferencesPage (createEdgeFades, std::move (onCreateEdgeFadesChanged)), true);
    optionsTabs->addTab (theme::ui ("Appearance"), theme::panel(),
                  new AppearancePreferencesPage (boostWaveforms,
                                                 std::move (onBoostWaveformsChanged),
                                                 std::move (onThemeVariantChanged),
                                                 std::move (onPluginThemeChanged)), true);
    optionsTabs->addTab ("Shortcuts", theme::panel(),
                  new ShortcutsPreferencesPage(), true);
    optionsTabs->setColour (juce::TabbedComponent::outlineColourId,
                     theme::ThemeColors::transparent);
    if (showShortcuts)
        optionsTabs->setCurrentTabIndex (4);

    setUsingNativeTitleBar (false);
    setResizable (false, false);
    this->tabs = optionsTabs.get();
    setContentOwned (optionsTabs.release(), true);
    setColour (juce::DocumentWindow::backgroundColourId, theme::panel());
    setColour (juce::DocumentWindow::textColourId, theme::text());
    centreWithSize (760, 600);
    setVisible (true);
}

void OptionsWindow::showShortcutsPage()
{
    if (tabs != nullptr)
        tabs->setCurrentTabIndex (4);
    toFront (true);
    setVisible (true);
}

void OptionsWindow::closeButtonPressed()
{
    setVisible (false);
}
