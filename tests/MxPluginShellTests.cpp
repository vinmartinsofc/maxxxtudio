#include "MxLayoutTokens.h"
#include "MxKnobRow.h"
#include "MxLavaKnobControl.h"
#include "MxMeterBar.h"
#include "MxPluginShell.h"
#include "MxTabBar.h"
#include "MxToggle.h"
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>

TEST_CASE ("MxPluginShell provides the three standard size classes", "[mx-plugin-shell]")
{
    CHECK (mx::MxPluginShell::sizeForClass (mx::MxSizeClass::S) == juce::Point<int> (520, 300));
    CHECK (mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M) == juce::Point<int> (640, 360));
    CHECK (mx::MxPluginShell::sizeForClass (mx::MxSizeClass::L) == juce::Point<int> (760, 440));
    mx::MxPluginShell shell ("DEMO", "Standard editor");
    CHECK (shell.arePresetControlsVisible());
    shell.setPresetControlsVisible (false);
    CHECK_FALSE (shell.arePresetControlsVisible());
    shell.setPresetControlsVisible (true);
    CHECK (shell.arePresetControlsVisible());
    CHECK_FALSE (shell.isResetControlVisible());
    shell.setResetControlVisible (true);
    CHECK (shell.isResetControlVisible());
    shell.setResetControlVisible (false);
    CHECK_FALSE (shell.isResetControlVisible());
    CHECK_FALSE (shell.isABControlVisible());
    shell.setABControlVisible (true);
    CHECK (shell.isABControlVisible());
    CHECK (mx::MxLayoutTokens::mainKnob == 48);
    CHECK (mx::MxLayoutTokens::secondaryKnob == 36);
    CHECK (mx::MxLayoutTokens::tabButtonHeight >= 24);
    CHECK (mx::MxLayoutTokens::tabButtonHeight <= 26);
    CHECK (mx::MxLayoutTokens::meterWidth >= 8);
    CHECK (mx::MxLayoutTokens::meterWidth <= 10);
}

TEST_CASE ("MxPluginShell can inset the header identity", "[mx-plugin-shell]")
{
    mx::MxPluginShell shell ("Drum Master", "drag or load a sample");
    shell.setSize (640, 360);
    shell.resized();

    const auto findLabel = [&shell] (const juce::String& text)
        -> const juce::Label*
    {
        juce::Label* result = nullptr;
        std::function<void (juce::Component&)> visit = [&] (juce::Component& component)
        {
            if (auto* label = dynamic_cast<juce::Label*> (&component);
                label != nullptr && label->getText() == text)
                result = label;
            for (int index = 0; index < component.getNumChildComponents(); ++index)
                visit (*component.getChildComponent (index));
        };
        visit (shell);
        return result;
    };

    const auto* title = findLabel ("Drum Master");
    const auto* subtitle = findLabel ("drag or load a sample");
    REQUIRE (title != nullptr);
    REQUIRE (subtitle != nullptr);
    const auto titleX = shell.getLocalArea (
        title, title->getLocalBounds()).getX();
    const auto subtitleX = shell.getLocalArea (
        subtitle, subtitle->getLocalBounds()).getX();

    shell.setHeaderIdentityLeftInset (14);
    shell.resized();

    CHECK (shell.getLocalArea (title, title->getLocalBounds()).getX()
           == titleX + 14);
    CHECK (shell.getLocalArea (subtitle, subtitle->getLocalBounds()).getX()
           == subtitleX + 14);
}

TEST_CASE ("MxUi supports manually controlled lava knobs and toggles", "[mx-plugin-shell]")
{
    mx::MxLavaKnobControl gain ("manual_gain", "GAIN", mx::MxPluginKnobSize::Main,
                                mx::MxValuePill::Unit::decibels, 0.0, 4.0);
    gain.getSlider().setRange (0.0, 4.0, 0.01);
    gain.setValueTextOverride ([] (double value)
    {
        return value <= 0.0 ? juce::String ("-inf dB")
                            : juce::String (value, 1) + " dB";
    });
    gain.getSlider().setValue (1.0, juce::dontSendNotification);
    gain.refreshValue();
    CHECK (gain.getSlider().getValue() == 1.0);

    mx::MxToggle loop ("Loop");
    loop.setToggleState (true, juce::dontSendNotification);
    CHECK (loop.getToggleState());
    loop.setToggleEnabled (false);
    CHECK_FALSE (loop.isEnabled());
}

TEST_CASE ("MxPluginShell keeps body and optional footer within its layout", "[mx-plugin-shell]")
{
    mx::MxPluginShell shell ("DEMO", "Standard editor");
    juce::Component body;
    juce::Component display;
    juce::Component footer;
    shell.setDisplay (&display);
    shell.setBody (body);
    shell.setFooter (&footer);

    for (const auto sizeClass : { mx::MxSizeClass::S, mx::MxSizeClass::M, mx::MxSizeClass::L })
    {
        const auto dimensions = mx::MxPluginShell::sizeForClass (sizeClass);
        shell.setSizeClass (sizeClass);
        shell.resized();

        CHECK (shell.getWidth() == dimensions.x);
        CHECK (shell.getHeight() == dimensions.y);
        CHECK (shell.getLocalBounds().contains (shell.getBodyBounds()));
        CHECK (shell.getDisplayBounds().getHeight()
               == mx::MxLayoutTokens::displayHeight (sizeClass));
        CHECK (display.isVisible() == (sizeClass != mx::MxSizeClass::S));
        if (display.isVisible())
            CHECK (display.getBottom() <= shell.getBodyBounds().getY()
                                            - mx::MxLayoutTokens::gap);
        CHECK (shell.getBodyBounds().getY() >= mx::MxLayoutTokens::outerMargin
                                                   + mx::MxLayoutTokens::headerHeight
                                                   + mx::MxLayoutTokens::gap
                                                   + mx::MxLayoutTokens::displayHeight (sizeClass)
                                                   + (display.isVisible()
                                                        ? mx::MxLayoutTokens::gap : 0));
        CHECK (body.getBottom() <= footer.getY() - mx::MxLayoutTokens::gap);
        CHECK (footer.getHeight() == mx::MxLayoutTokens::footerHeight);
    }

    shell.setFooterVisible (false);
    CHECK_FALSE (shell.isFooterVisible());
    CHECK_FALSE (footer.isVisible());
    CHECK (body.getBottom() == shell.getHeight() - mx::MxLayoutTokens::outerMargin);
    shell.setFooterVisible (true);
    CHECK (shell.isFooterVisible());
    CHECK (footer.isVisible());

    shell.setSizeClass (mx::MxSizeClass::L);
    shell.setSize (900, 560);
    shell.resized();
    CHECK (shell.getLocalBounds().contains (shell.getBodyBounds()));
    CHECK (shell.getDisplayBounds().getHeight()
           == mx::MxLayoutTokens::displayHeight (mx::MxSizeClass::L));
    CHECK (shell.getDisplayBounds().getBottom()
           <= shell.getBodyBounds().getY() - mx::MxLayoutTokens::gap);
    CHECK (body.getBottom() <= footer.getY() - mx::MxLayoutTokens::gap);
    CHECK (footer.getBottom() <= shell.getHeight() - mx::MxLayoutTokens::outerMargin);

    shell.setSizeClass (mx::MxSizeClass::M);
    shell.setDisplayHeightOverride (160);
    CHECK (shell.getDisplayBounds().getHeight() == 160);
    CHECK (shell.getDisplayBounds().getBottom()
           <= shell.getBodyBounds().getY() - mx::MxLayoutTokens::gap);
    shell.clearDisplayHeightOverride();
    CHECK (shell.getDisplayBounds().getHeight()
           == mx::MxLayoutTokens::displayHeight (mx::MxSizeClass::M));

    shell.setPresetNames ({ "Init", "Wide", "Soft" });
    CHECK (shell.getSelectedPresetId() == 1);
}

TEST_CASE ("MxPluginShell preset list refresh does not trigger another preset load",
           "[mx-plugin-shell]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    mx::MxPluginShell shell ("DEMO");
    shell.setPresetNames ({ "Init", "Bright" });

    int presetLoads = 0;
    shell.onPresetChanged = [&] (int)
    {
        ++presetLoads;
        if (presetLoads < 4)
            shell.setPresetNames ({ "Init", "Bright" });
    };
    shell.setPresetNames ({ "Init", "Bright" });

    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    CHECK (presetLoads == 0);
}

TEST_CASE ("Preset selector expands for long names and preserves the full-name tooltip",
           "[mx-plugin-shell]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    mx::MxPresetBar bar;
    const juce::StringArray names { "Init", "Four-Band Starting Point" };
    bar.setPresetNames (names);

    CHECK (mx::MxPresetBar::selectorWidthForNames (names)
           > mx::MxLayoutTokens::presetSelectorWidth);
    CHECK (mx::MxPresetBar::selectorWidthForNames (names)
           <= mx::MxLayoutTokens::presetSelectorMaxWidth);
    CHECK (bar.getPreferredWidth()
           > mx::MxLayoutTokens::controlHeight * 2
                 + mx::MxLayoutTokens::presetSelectorWidth
                 + mx::MxLayoutTokens::gap * 2);

    bar.setSelectedPresetId (2, juce::dontSendNotification);
    auto* selector = dynamic_cast<mx::MxComboBox*> (bar.getChildComponent (1));
    REQUIRE (selector != nullptr);
    CHECK (selector->getComboBox().getTooltip() == names[1]);
}

TEST_CASE ("MxPluginShell supports an optional secondary panel", "[mx-plugin-shell]")
{
    mx::MxPluginShell shell ("DEMO", "Standard editor", mx::MxSizeClass::L);
    juce::Component body;
    juce::Component panel;
    shell.setBody (body);
    shell.setSecondaryPanel (&panel);

    CHECK (shell.isSecondaryPanelVisible());
    CHECK (body.getHeight() == mx::MxLayoutTokens::pluginMainAreaHeight);
    CHECK (panel.getHeight() == mx::MxLayoutTokens::pluginSecondaryAreaHeight);
    CHECK (body.getBottom() + mx::MxLayoutTokens::gap <= panel.getY());
    CHECK (panel.getBottom() <= shell.getHeight() - mx::MxLayoutTokens::outerMargin);

    shell.setSecondaryPanelVisible (false);
    CHECK_FALSE (shell.isSecondaryPanelVisible());
    CHECK_FALSE (panel.isVisible());
    CHECK (body.getBottom() == shell.getHeight() - mx::MxLayoutTokens::outerMargin);
    shell.setSecondaryPanelVisible (true);
    CHECK (shell.isSecondaryPanelVisible());
    CHECK (panel.isVisible());
}

TEST_CASE ("MxKnobRow centers fixed-width cells with bounded gaps", "[mx-plugin-shell]")
{
    mx::MxKnobRow row (4);
    row.setSize (640, 100);
    row.resized();

    CHECK (row.getColumnCount() == 4);
    CHECK (row.getColumnGap() == mx::MxLayoutTokens::maxKnobGap);
    CHECK (mx::MxLayoutTokens::maxKnobGap >= 100);
    CHECK (mx::MxLayoutTokens::maxKnobGap <= 110);
    CHECK (row.getColumnBounds (0).getX()
           == (row.getWidth() - (4 * mx::MxLayoutTokens::knobCellWidth
                                 + 3 * row.getColumnGap())) / 2);
    CHECK (std::abs (row.getColumnBounds (0).getX()
                     - (row.getWidth() - row.getColumnBounds (3).getRight())) <= 1);
}

TEST_CASE ("MxMeterBar uses the narrow shared meter width", "[mx-plugin-shell]")
{
    mx::MxMeterBar meter;
    CHECK (meter.getWidth() == mx::MxLayoutTokens::meterWidth);
    meter.setValue (1.5f);
    CHECK (meter.getValue() == 1.0f);
    meter.setValue (-0.5f);
    CHECK (meter.getValue() == 0.0f);
}

TEST_CASE ("MxTabBar selects only valid secondary parameter tabs", "[mx-plugin-shell]")
{
    mx::MxTabBar tabs;
    tabs.setTabs ({ "MOTION", "STEREO", "FILTER" });
    CHECK (tabs.getSelectedIndex() == 0);

    int changedTo = -1;
    tabs.onTabChanged = [&] (int index) { changedTo = index; };
    tabs.setSelectedIndex (2);
    CHECK (tabs.getSelectedIndex() == 2);
    CHECK (changedTo == 2);

    tabs.setSelectedIndex (20, juce::dontSendNotification);
    CHECK (tabs.getSelectedIndex() == 2);
}

TEST_CASE ("MxPluginShell supports header left toggle, A/B comparator, and right meter rail",
           "[mx-plugin-shell]")
{
    mx::MxPluginShell shell ("Harmonic Master", "CURVE / BAND SPLIT", mx::MxSizeClass::M);
    mx::MxToggle bypass ("");
    juce::Component display;
    juce::Component body;
    juce::Component sideRail;

    shell.setHeaderLeftControl (&bypass, 34);
    shell.setABControlVisible (true);
    shell.setDisplay (&display);
    shell.setBody (body);
    shell.setRightSidebar (&sideRail, 88);
    shell.resized();

    CHECK (bypass.isVisible());
    CHECK (bypass.getWidth() == 34);
    CHECK (shell.isRightSidebarVisible());
    CHECK (shell.getRightSidebarBounds().getWidth() == 88);
    CHECK (shell.getDisplayBounds().getHeight() == mx::MxLayoutTokens::displayHeight (mx::MxSizeClass::M));
    CHECK (shell.getDisplayBounds().getRight() + mx::MxLayoutTokens::gap
           == shell.getRightSidebarBounds().getX());
    CHECK (shell.getBodyBounds().getRight() + mx::MxLayoutTokens::gap
           == shell.getRightSidebarBounds().getX());
    CHECK (shell.getRightSidebarBounds().getY() == shell.getDisplayBounds().getY());
    CHECK (shell.getRightSidebarBounds().getBottom() == shell.getBodyBounds().getBottom());

    bool abState = false;
    shell.onABToggled = [&] (bool isB) { abState = isB; };
    shell.setABState (true);
    CHECK (shell.isABStateB());
    CHECK (abState);
}
