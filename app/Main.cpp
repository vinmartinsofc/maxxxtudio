#ifndef NOMINMAX
 #define NOMINMAX
#endif

#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Fonts.h"
#include "Icons.h"
#include "MainComponent.h"
#include "PluginInterfaceThemeSettings.h"
#include "Theme.h"
#include "ThemeKnobSlider.h"
#include "WindowPlacement.h"
#if defined(MAXXXTUDIO_ICON_PREVIEW)
 #include "IconsPreview.h"
#endif
#include <limits>

#if defined(_WIN32)
 #include <windows.h>
 #include <shlobj_core.h>
#endif

namespace
{
roll::Rect toRollRect (juce::Rectangle<int> bounds)
{
    return { bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight() };
}

juce::Rectangle<int> toJuceRect (const roll::Rect& bounds)
{
    return { bounds.x, bounds.y, bounds.width, bounds.height };
}

std::vector<roll::Rect> getDisplayUserAreas()
{
    std::vector<roll::Rect> areas;
    const auto& displays = juce::Desktop::getInstance().getDisplays().displays;
    areas.reserve (static_cast<std::size_t> (displays.size()));

    for (const auto& display : displays)
        areas.push_back (toRollRect (display.userBounds.toNearestInt()));

    return areas;
}

#if defined(_WIN32)
bool registerProjectFileAssociation (const juce::String& extension,
                                     const juce::String& programId,
                                     const juce::String& description,
                                     const juce::File& executable)
{
    const bool registered = juce::WindowsRegistry::registerFileAssociation (
        extension, programId, description, executable, 0, true);
    if (! registered)
        return false;

    const auto command = "\"" + executable.getFullPathName() + "\" \"%1\"";
    return juce::WindowsRegistry::setValue (
        "HKEY_CURRENT_USER\\Software\\Classes\\" + programId + "\\shell\\open\\command",
        command);
}
#endif
}

class MaXXXtudioApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise (const juce::String& commandLine) override
    {
        Fonts::initialise();
        static MaxxLookAndFeel maxxLookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&maxxLookAndFeel);
#if defined(_WIN32)
        const auto executable = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        const bool stdRegistered = registerProjectFileAssociation (
            ".std", "MaXXXtudioProject", "MaXXXtudio Session", executable);
        if (! stdRegistered)
            juce::Logger::writeToLog ("MaXXXtudio: Could not register project file associations.");
        else
            SHChangeNotify (SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
#endif

        window = std::make_unique<MainWindow> (getApplicationName());
        window->offerRecoveryBeforeOpening ([this, commandLine]
        {
            openProjectArgument (commandLine);
        });
#if defined(MAXXXTUDIO_ICON_PREVIEW)
        if (commandLine.contains ("--icon-preview"))
        {
            iconPreviewWindow = std::make_unique<IconPreviewWindow>();
            iconPreviewWindow->setVisible (true);
            iconPreviewWindow->toFront (true);
        }
#endif
    }
    void shutdown() override
    {
#if defined(MAXXXTUDIO_ICON_PREVIEW)
        iconPreviewWindow.reset();
#endif
        window.reset();
    }
    void systemRequestedQuit() override
    {
        if (window != nullptr)
            window->requestClose();
        else
            quit();
    }
    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        openProjectArgument (commandLine);
        if (window != nullptr)
        {
            window->setMinimised (false);
            window->toFront (true);
        }
    }

private:
#if defined(MAXXXTUDIO_ICON_PREVIEW)
    std::unique_ptr<IconPreviewWindow> iconPreviewWindow;
#endif
    void openProjectArgument (const juce::String& commandLine)
    {
        juce::StringArray arguments;
        arguments.addTokens (commandLine, " \t", "\"");
        for (const auto& argument : arguments)
        {
            const juce::File file (argument.unquoted());
            const auto extension = file.getFileExtension();
            if (extension.equalsIgnoreCase (".std"))
            {
                if (window != nullptr)
                    window->openProject (file);
                return;
            }
        }
    }

    class MainWindow : public juce::DocumentWindow, private juce::Timer
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, theme::background(), DocumentWindow::allButtons)
        {
            juce::PropertiesFile::Options options;
            options.applicationName = name;
            options.filenameSuffix = ".settings";
            options.folderName = "MaXXXtudio";
            options.osxLibrarySubFolder = "Application Support";
            appProperties.setStorageParameters (options);
            userSettings = appProperties.getUserSettings();
            const int themeIndex = userSettings != nullptr
                ? userSettings->getIntValue ("themeVariant", 0) : 0;
            theme::ThemeColors::setVariant (
                theme::ThemeColors::variantFromIndex (themeIndex));
            mx::MxTheme::setPluginVariant (
                pluginInterfaceThemeSettings::load (
                    userSettings, theme::ThemeColors::activeVariant));
            auto& defaultLookAndFeel = static_cast<MaxxLookAndFeel&> (
                juce::LookAndFeel::getDefaultLookAndFeel());
            defaultLookAndFeel.refreshThemeColors();
            setColour (juce::DocumentWindow::backgroundColourId,
                       theme::ThemeColors::bg_canvas);

            setUsingNativeTitleBar (false);
            setResizable (true, true);
            setIcon (icons::appIcon());
            setColour (juce::DocumentWindow::textColourId,
                       theme::ThemeColors::text_primary);
            mainComponent = new MainComponent (
                [this] (theme::ThemeColors::Variant variant)
                {
                    if (userSettings != nullptr)
                    {
                        userSettings->setValue ("themeVariant",
                            theme::ThemeColors::variantIndex (variant));
                        appProperties.saveIfNeeded();
                    }

                    setColour (juce::DocumentWindow::backgroundColourId,
                               theme::ThemeColors::bg_canvas);
                    setColour (juce::DocumentWindow::textColourId,
                               theme::ThemeColors::text_primary);
                    repaint();
                },
                [this] (mx::MxTheme::PluginVariant variant)
                {
                    if (! pluginInterfaceThemeSettings::save (userSettings, variant))
                        juce::Logger::writeToLog (
                            "Failed to save the plugin interface theme preference.");
                });
            setContentOwned (mainComponent, true);
            mainComponent->setMainWindow (this);
            restoreSavedBounds();
            setVisible (true);
            if (maximizeWhenShown)
                maximizeAtStartup();
            if (const auto* display = displayForWindow())
                lastKnownUserArea = display->userBounds.toNearestInt();
            startTimerHz (2);
        }

        ~MainWindow() override
        {
            saveWindowState();
            appProperties.saveIfNeeded();
        }

        void openProject (const juce::File& file)
        {
            if (mainComponent != nullptr)
                mainComponent->openProjectFromFile (file);
        }

        void offerRecoveryBeforeOpening (std::function<void()> continueStartup)
        {
            if (mainComponent != nullptr)
                mainComponent->offerRecoveryBeforeOpening (std::move (continueStartup));
            else if (continueStartup)
                continueStartup();
        }

        void closeButtonPressed() override
        {
            saveWindowState();
            requestClose();
        }

        void requestClose()
        {
            juce::Component::SafePointer<MainWindow> safeThis (this);
            if (mainComponent == nullptr)
            {
                juce::JUCEApplication::getInstance()->quit();
                return;
            }

            mainComponent->requestClose ([safeThis]
            {
                if (safeThis != nullptr)
                    juce::JUCEApplication::getInstance()->quit();
            });
        }

        void activeWindowStatusChanged() override
        {
            juce::DocumentWindow::activeWindowStatusChanged();
            if (mainComponent != nullptr)
                mainComponent->updatePluginWindowZOrder();
        }

        bool keyPressed (const juce::KeyPress& key) override
        {
            if (key.isKeyCode (juce::KeyPress::F11Key)
                && ! key.getModifiers().isAnyModifierKeyDown())
            {
                setFullScreen (! isFullScreen());
                return true;
            }

            return juce::DocumentWindow::keyPressed (key);
        }

        void moved() override
        {
            juce::DocumentWindow::moved();
            updateWindowState();
        }

        void resized() override
        {
            juce::DocumentWindow::resized();
            updateWindowState();
        }

    private:
        juce::ApplicationProperties appProperties;
        juce::PropertiesFile* userSettings = nullptr;
        MainComponent* mainComponent = nullptr;
        roll::Rect normalBounds;
        juce::Rectangle<int> lastKnownUserArea;
        bool maximizeWhenShown = false;
        bool updatingResizeLimits = false;

        void timerCallback() override
        {
            const auto* display = displayForWindow();
            if (display == nullptr)
                return;

            const auto userArea = display->userBounds.toNearestInt();
            if (userArea == lastKnownUserArea)
                return;

            const auto previousArea = toRollRect (lastKnownUserArea);
            lastKnownUserArea = userArea;
            normalBounds = roll::WindowPlacement::adaptBoundsToUserArea (
                normalBounds, previousArea, toRollRect (userArea));
            if (isNativeMaximized() || isFullScreen())
                return;

            const auto current = toRollRect (getBounds());
            const auto adapted = roll::WindowPlacement::adaptBoundsToUserArea (
                current, previousArea, toRollRect (userArea));
            if (adapted != current)
            {
                normalBounds = adapted;
                setBounds (toJuceRect (adapted));
            }
            updateResizeLimits();
        }

        juce::Rectangle<int> primaryUserArea() const
        {
            if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                return display->userBounds.toNearestInt();

            return { 0, 0, 1280, 760 };
        }

        const juce::Displays::Display* displayForWindow() const
        {
            const auto& displays = juce::Desktop::getInstance().getDisplays();
            if (const auto* display = displays.getDisplayForRect (getBounds()))
                return display;

            return displays.getPrimaryDisplay();
        }

        bool isNativeMaximized() const
        {
           #if defined(_WIN32)
            if (auto* peer = getPeer())
                return IsZoomed (static_cast<HWND> (peer->getNativeHandle())) != FALSE;
           #endif
            return false;
        }

        void maximizeAtStartup()
        {
           #if defined(_WIN32)
            if (auto* peer = getPeer())
                ShowWindow (static_cast<HWND> (peer->getNativeHandle()), SW_MAXIMIZE);
           #else
            if (const auto* display = displayForWindow())
                setBounds (display->userBounds.toNearestInt());
           #endif
        }

        void updateResizeLimits()
        {
            // Reapplying constraints while maximized can overwrite the native restore bounds.
            if (updatingResizeLimits || isFullScreen())
                return;

            const auto* display = displayForWindow();
            if (display == nullptr)
                return;

            const auto area = display->userBounds.toNearestInt();
            updatingResizeLimits = true;
            setResizeLimits (std::min (1000, area.getWidth()),
                             std::min (620, area.getHeight()),
                             std::numeric_limits<int>::max(),
                             std::numeric_limits<int>::max());
            updatingResizeLimits = false;
        }

        void updateWindowState()
        {
            updateResizeLimits();
            if (! isNativeMaximized() && ! isFullScreen() && ! getBounds().isEmpty())
                normalBounds = toRollRect (getBounds());
        }

        void restoreSavedBounds()
        {
            const auto primary = toRollRect (primaryUserArea());
            normalBounds = roll::WindowPlacement::defaultMainWindowBounds (primary);
            roll::Rect savedUserArea;

            if (userSettings != nullptr)
            {
                juce::StringArray values;
                values.addTokens (userSettings->getValue ("windowBounds"), " ,;", "");
                values.trim();
                values.removeEmptyStrings();

                if (values.size() == 4)
                {
                    const roll::Rect saved { values[0].getIntValue(), values[1].getIntValue(),
                                             values[2].getIntValue(), values[3].getIntValue() };
                    if (saved.width > 0 && saved.height > 0)
                    {
                        normalBounds = roll::WindowPlacement::clampToActiveDisplays (
                            saved, getDisplayUserAreas(), primary);
                        maximizeWhenShown = userSettings->getBoolValue ("windowMaximized", false);
                    }
                }

                juce::StringArray areaValues;
                areaValues.addTokens (userSettings->getValue ("windowUserArea"), " ,;", "");
                areaValues.trim();
                areaValues.removeEmptyStrings();
                if (areaValues.size() == 4)
                    savedUserArea = { areaValues[0].getIntValue(), areaValues[1].getIntValue(),
                                      areaValues[2].getIntValue(), areaValues[3].getIntValue() };
            }

            setBounds (toJuceRect (normalBounds));
            if (! maximizeWhenShown && savedUserArea.width > 0 && savedUserArea.height > 0)
            {
                if (const auto* display = displayForWindow())
                {
                    normalBounds = roll::WindowPlacement::adaptBoundsToUserArea (
                        normalBounds, savedUserArea,
                        toRollRect (display->userBounds.toNearestInt()));
                    setBounds (toJuceRect (normalBounds));
                }
            }
            updateResizeLimits();
        }

        void saveWindowState()
        {
            if (userSettings == nullptr)
                return;

            if (! isNativeMaximized() && ! isFullScreen() && ! getBounds().isEmpty())
                normalBounds = toRollRect (getBounds());

            userSettings->setValue ("windowBounds",
                                    juce::String (normalBounds.x) + " "
                                    + juce::String (normalBounds.y) + " "
                                    + juce::String (normalBounds.width) + " "
                                    + juce::String (normalBounds.height));
            const auto* display = displayForWindow();
            const auto userArea = display != nullptr
                ? toRollRect (display->userBounds.toNearestInt())
                : toRollRect (primaryUserArea());
            userSettings->setValue ("windowUserArea",
                                    juce::String (userArea.x) + " "
                                    + juce::String (userArea.y) + " "
                                    + juce::String (userArea.width) + " "
                                    + juce::String (userArea.height));
            userSettings->setValue ("windowMaximized", isNativeMaximized());
        }
    };

    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (MaXXXtudioApplication)
