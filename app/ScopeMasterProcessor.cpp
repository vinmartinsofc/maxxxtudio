#include "ScopeMasterProcessor.h"

#include "MxButton.h"
#include "MxGlassDisplay.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxTabBar.h"
#include "NativePluginUi.h"
#include "PeakReadoutPill.h"
#include "ScopeWaveformPainter.h"
#include "StereoLevelMeter.h"
#include "Theme.h"
#include "Fonts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace
{
class ScopeWaveformDisplay final : public juce::Component
{
public:
    ScopeWaveformDisplay()
    {
        setInterceptsMouseClicks (true, false);

        const std::array<std::pair<juce::TextButton*, scopePlot::ChannelView>, 4> buttons {{
            { &leftButton,  scopePlot::ChannelView::Left },
            { &bothButton,  scopePlot::ChannelView::Both },
            { &splitButton, scopePlot::ChannelView::Split },
            { &rightButton, scopePlot::ChannelView::Right }
        }};
        for (const auto& [btn, mode] : buttons)
        {
            btn->setClickingTogglesState (true);
            btn->setRadioGroupId (7321);
            btn->setComponentID ("inspector-toggle");
            btn->setMouseClickGrabsKeyboardFocus (false);
            btn->onClick = [this, mode]
            {
                viewMode = mode;
                repaint();
            };
            addAndMakeVisible (*btn);
        }
        bothButton.setToggleState (true, juce::dontSendNotification);
    }

    void resized() override
    {
        auto footer = getLocalBounds().reduced (10, 4).removeFromBottom (20);
        constexpr int buttonWidth = 46;
        constexpr int gap = 4;
        rightButton.setBounds (footer.removeFromRight (buttonWidth));
        footer.removeFromRight (gap);
        splitButton.setBounds (footer.removeFromRight (buttonWidth));
        footer.removeFromRight (gap);
        bothButton.setBounds (footer.removeFromRight (buttonWidth));
        footer.removeFromRight (gap);
        leftButton.setBounds (footer.removeFromRight (buttonWidth));
    }

    void setSnapshot (const ScopeMasterProcessor::ScopeColumn* columns, int count)
    {
        if (columns == nullptr || count <= 0)
            return;

        snapshotCount = std::min (count, static_cast<int> (snapshot.size()));
        std::copy_n (columns, snapshotCount, snapshot.begin());
        repaint();
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (! getPlotBounds().contains (event.position))
            return;

        if (event.mods.isRightButtonDown())
            changeZoom (1.0 / 1.5, event.position.x);
        else if (event.mods.isLeftButtonDown())
            changeZoom (1.5, event.position.x);
    }

    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override
    {
        if (! getPlotBounds().contains (event.position) || wheel.deltaY == 0.0f)
            return;

        changeZoom (std::pow (1.25, static_cast<double> (wheel.deltaY)), event.position.x);
    }

    void paint (juce::Graphics& graphics) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (bounds.isEmpty())
            return;

        graphics.setColour (theme::panel());
        graphics.fillRoundedRectangle (bounds, 7.0f);
        graphics.setColour (theme::border());
        graphics.drawRoundedRectangle (bounds.reduced (0.5f), 7.0f, 1.0f);

        const auto plot = getPlotBounds();
        if (plot.isEmpty())
            return;

        const auto leftAxis = juce::Rectangle<int> (
            2, juce::roundToInt (plot.getY()) - 6,
            juce::roundToInt (plot.getX()) - 4,
            juce::roundToInt (plot.getHeight()) + 12);
        const auto topAxis = juce::Rectangle<int> (
            juce::roundToInt (plot.getX()), 3,
            juce::roundToInt (plot.getWidth()), 14);
        scopePlot::drawPlotGrid (graphics, plot, &leftAxis, &topAxis, viewMode, true);

        const auto footerLeft = juce::Rectangle<int> (
            juce::roundToInt (plot.getX()),
            getHeight() - 24,
            std::max (40, leftButton.getX() - juce::roundToInt (plot.getX()) - 8),
            20);
        graphics.setColour (theme::textDim());
        graphics.setFont (Fonts::mono (9.0f));
        graphics.drawText ("ZOOM " + juce::String (zoomFactor, 1) + "x   |   WHEEL / CLICK",
                           footerLeft, juce::Justification::centredLeft, true);

        if (snapshotCount == 0)
        {
            graphics.setColour (theme::textDim());
            graphics.setFont (Fonts::label (11.5f));
            graphics.drawText ("Waiting for audio", plot.toNearestInt(),
                               juce::Justification::centred, false);
            scopePlot::drawChannelLegend (graphics, plot, viewMode, true);
            return;
        }

        const auto visibleColumns = getVisibleColumnCount();
        const auto visibleEnd = snapshotCount - 1 - juce::jlimit (0, snapshotCount - visibleColumns,
            juce::roundToInt (viewEndOffset));
        const auto visibleStart = visibleEnd - visibleColumns + 1;
        const auto displayColumns = std::clamp (juce::roundToInt (plot.getWidth()), 8, 512);
        const bool symmetricEnvelope = visibleColumns > displayColumns / 2;

        const auto sampleChannel = [&] (int pixel, std::size_t channel) -> scopePlot::EnvelopeSample
        {
            const auto firstColumn = pixel * visibleColumns / displayColumns;
            const auto endColumn = std::max (firstColumn + 1,
                (pixel + 1) * visibleColumns / displayColumns);
            float minimum = 1.0f;
            float maximum = -1.0f;
            float envPeak = 0.0f;
            for (int index = firstColumn; index < std::min (endColumn, visibleColumns); ++index)
            {
                const auto& column = snapshot[static_cast<std::size_t> (visibleStart + index)];
                const float lo = column.minimum[channel];
                const float hi = column.maximum[channel];
                minimum = std::min (minimum, lo);
                maximum = std::max (maximum, hi);
                envPeak = std::max (envPeak, std::max (std::abs (lo), std::abs (hi)));
            }
            if (symmetricEnvelope)
                return { envPeak, -envPeak };
            return { maximum, minimum };
        };

        graphics.saveState();
        graphics.reduceClipRegion (plot.reduced (1.0f).toNearestInt());

        const auto leftFill = juce::Colour (0xff38bdf8).withAlpha (0.28f);
        const auto leftStroke = juce::Colour (0xff7dd3fc).withAlpha (0.90f);
        const auto rightFill = juce::Colour (0xffa8b2c1).withAlpha (0.34f);
        const auto rightStroke = juce::Colour (0xffe2e8f0).withAlpha (0.82f);

        if (viewMode == scopePlot::ChannelView::Split)
        {
            constexpr float laneGap = 6.0f;
            const float laneH = std::max (8.0f, (plot.getHeight() - laneGap) * 0.5f);
            const auto leftLane = plot.withHeight (laneH);
            const auto rightLane = plot.withY (plot.getY() + laneH + laneGap).withHeight (laneH);
            scopePlot::drawEnvelopeCurve (
                graphics, leftLane, displayColumns,
                [&] (int i) { return sampleChannel (i, 0); }, leftFill, leftStroke, 1.15f);
            scopePlot::drawEnvelopeCurve (
                graphics, rightLane, displayColumns,
                [&] (int i) { return sampleChannel (i, 1); }, rightFill, rightStroke, 1.15f);
        }
        else
        {
            if (viewMode == scopePlot::ChannelView::Both || viewMode == scopePlot::ChannelView::Right)
            {
                scopePlot::drawEnvelopeCurve (
                    graphics, plot, displayColumns,
                    [&] (int i) { return sampleChannel (i, 1); }, rightFill, rightStroke, 1.1f);
            }
            if (viewMode == scopePlot::ChannelView::Both || viewMode == scopePlot::ChannelView::Left)
            {
                scopePlot::drawEnvelopeCurve (
                    graphics, plot, displayColumns,
                    [&] (int i) { return sampleChannel (i, 0); }, leftFill, leftStroke, 1.15f);
            }
        }
        graphics.restoreState();

        scopePlot::drawChannelLegend (graphics, plot, viewMode, true);
    }

private:
    juce::Rectangle<float> getPlotBounds() const
    {
        return getLocalBounds().toFloat().withTrimmedLeft (34.0f)
                                         .withTrimmedRight (10.0f)
                                         .withTrimmedTop (18.0f)
                                         .withTrimmedBottom (28.0f);
    }

    static float yForAmplitude (float value, juce::Rectangle<float> plot)
    {
        return plot.getY() + (1.0f - juce::jlimit (-1.0f, 1.0f, value)) * 0.5f
                            * plot.getHeight();
    }

    int getVisibleColumnCount() const
    {
        if (snapshotCount <= 0)
            return 0;
        return std::clamp (juce::roundToInt (static_cast<float> (snapshotCount) / zoomFactor),
                           1, snapshotCount);
    }

    void changeZoom (double factor, float cursorX)
    {
        if (snapshotCount <= 1)
            return;

        const auto plot = getPlotBounds();
        const auto cursorPosition = juce::jlimit (0.0, 1.0,
            static_cast<double> ((cursorX - plot.getX()) / plot.getWidth()));
        const auto oldVisibleColumns = getVisibleColumnCount();
        const auto cursorAge = viewEndOffset
            + static_cast<double> (oldVisibleColumns - 1) * (1.0 - cursorPosition);

        zoomFactor = juce::jlimit (1.0, 64.0, zoomFactor * factor);
        const auto newVisibleColumns = getVisibleColumnCount();
        viewEndOffset = cursorAge
            - static_cast<double> (newVisibleColumns - 1) * (1.0 - cursorPosition);
        viewEndOffset = juce::jlimit (0.0,
            static_cast<double> (snapshotCount - newVisibleColumns), viewEndOffset);
        repaint();
    }

    std::array<ScopeMasterProcessor::ScopeColumn, ScopeMasterProcessor::scopeBufferSize> snapshot {};
    std::array<float, ScopeMasterProcessor::spectrumBinCount> spectrumSnapshot {};
    int snapshotCount = 0;
    double zoomFactor = 1.0;
    double viewEndOffset = 0.0;
    scopePlot::ChannelView viewMode = scopePlot::ChannelView::Both;
    juce::TextButton leftButton { "Left" }, bothButton { "Both" },
                     splitButton { "Split" }, rightButton { "Right" };
};

class ScopeMainPanel final : public juce::Component
{
public:
    ScopeMainPanel (ScopeWaveformDisplay& waveformDisplay,
                    StereoLevelMeter& levelMeter)
        : waveform (waveformDisplay), meter (levelMeter)
    {
        addAndMakeVisible (waveform);
        addAndMakeVisible (meter);
        peakReadout.setTooltip (theme::ui ("Peak level; click to reset."));
        peakReadout.onReset = [this] { clearPeakHold(); };
        meter.onReset = [this] { clearPeakHold(); };
        addAndMakeVisible (peakReadout);
        tabs.setName ("scope_view_tabs");
        tabs.setTabs ({ "SCOPE", "SPECTRUM", "STEREO IMAGER" });
        tabs.onTabChanged = [this] (int index) { setView (index); };
        addAndMakeVisible (tabs);

        spectrumDisplay.setName ("scope_spectrum_display");
        spectrumDisplay.setSkin (mx::MxSkin::current());
        spectrumDisplay.setContentPainter (
            [this] (juce::Graphics& graphics, juce::Rectangle<float> bounds)
            {
                drawSpectrum (graphics, bounds);
            });
        stereoDisplay.setName ("scope_stereo_display");
        stereoDisplay.setSkin (mx::MxSkin::current());
        stereoDisplay.setContentPainter (
            [this] (juce::Graphics& graphics, juce::Rectangle<float> bounds)
            {
                drawStereoImage (graphics, bounds);
            });
        addAndMakeVisible (spectrumDisplay);
        addAndMakeVisible (stereoDisplay);
        setView (0);
    }

    void setSnapshot (const ScopeMasterProcessor::ScopeColumn* columns, int count)
    {
        if (columns == nullptr || count <= 0)
            return;

        snapshotCount = std::min (count, static_cast<int> (scopeSnapshot.size()));
        std::copy_n (columns, snapshotCount, scopeSnapshot.begin());
        waveform.setSnapshot (columns, count);
        stereoDisplay.repaint();
    }

    void setSpectrumSnapshot (const float* magnitudes, int count, double sampleRate)
    {
        if (magnitudes != nullptr && count > 0)
        {
            spectrumCount = std::min (count, static_cast<int> (spectrumSnapshot.size()));
            std::copy_n (magnitudes, spectrumCount, spectrumSnapshot.begin());
        }
        spectrumSampleRate = std::max (sampleRate, 1.0);
        spectrumDisplay.repaint();
    }

    void setFrozen (bool shouldFreeze)
    {
        if (frozen == shouldFreeze)
            return;

        frozen = shouldFreeze;
        if (frozen)
        {
            frozenMeter = meter.createComponentSnapshot (meter.getLocalBounds());
            meter.setVisible (false);
        }
        else
        {
            frozenMeter = juce::Image();
            meter.setVisible (true);
        }
        repaint();
    }

    void updatePeakReadout (float linearPeak)
    {
        peakReadout.updatePeakLevel (linearPeak);
    }

    void clearPeakHold()
    {
        peakReadout.reset();
        meter.clearClipIndicators();
    }

    int getView() const noexcept { return selectedView; }

    void setView (int index)
    {
        selectedView = juce::jlimit (0, 2, index);
        tabs.setSelectedIndex (selectedView, juce::dontSendNotification);
        waveform.setVisible (selectedView == 0);
        spectrumDisplay.setVisible (selectedView == 1);
        stereoDisplay.setVisible (selectedView == 2);
        resized();
    }

    void paint (juce::Graphics& graphics) override
    {
        const auto panel = getMeterPanelBounds();
        nativePluginUi::drawWell (graphics, panel);
        nativePluginUi::drawHeader (graphics, panel.reduced (8, 7).withHeight (32),
                                    "LEVEL", "PEAK / HOLD");
    }

    void paintOverChildren (juce::Graphics& graphics) override
    {
        if (frozen && frozenMeter.isValid())
            graphics.drawImageWithin (frozenMeter, meter.getX(), meter.getY(),
                                      meter.getWidth(), meter.getHeight(),
                                      juce::RectanglePlacement::stretchToFit);
    }

    void resized() override
    {
        auto content = getLocalBounds();
        tabs.setBounds (content.removeFromTop (28).reduced (0, 2));
        content.removeFromTop (4);
        auto meterPanel = content.removeFromRight (116);
        content.removeFromRight (mx::MxLayoutTokens::gap);
        waveform.setBounds (content);
        spectrumDisplay.setBounds (content);
        stereoDisplay.setBounds (content);
        auto meterInner = meterPanel.reduced (8, 0);
        peakReadout.setBounds (meterInner.withY (meterPanel.getY() + 38).withHeight (18));
        meter.setBounds (meterInner.withTop (meterPanel.getY() + 62)
                                   .withBottom (meterPanel.getBottom() - 8));
    }

private:
    void drawSpectrum (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        const auto& skin = spectrumDisplay.getSkin();
        auto plot = bounds.reduced (42.0f, 20.0f);
        if (plot.isEmpty())
            return;

        graphics.setColour (skin.textSecondary);
        graphics.setFont (Fonts::mono (10.0f));
        constexpr std::array<double, 8> frequencies {
            50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0
        };
        const auto maxFrequency = std::min (20000.0, spectrumSampleRate * 0.5);
        const double minLog = std::log10 (20.0);
        const double maxLog = std::log10 (std::max (21.0, maxFrequency));
        for (const auto frequency : frequencies)
        {
            if (frequency >= maxFrequency)
                continue;
            const auto x = plot.getX() + static_cast<float> (
                (std::log10 (frequency) - minLog) / (maxLog - minLog))
                * plot.getWidth();
            graphics.setColour (skin.meterScale.withAlpha (0.25f));
            graphics.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
            graphics.setColour (skin.textSecondary);
            const juce::String label = frequency >= 1000.0
                ? juce::String (frequency / 1000.0, frequency >= 10000.0 ? 0 : 1) + "k"
                : juce::String (static_cast<int> (frequency));
            graphics.drawText (label,
                juce::Rectangle<int> (juce::roundToInt (x - 19.0f),
                                      juce::roundToInt (plot.getBottom() + 3.0f),
                                      38, 13),
                juce::Justification::centred, false);
        }

        constexpr std::array<float, 4> dbMarks { 0.0f, -24.0f, -48.0f, -72.0f };
        for (const auto db : dbMarks)
        {
            const auto y = plot.getBottom() - (db + 90.0f) / 90.0f * plot.getHeight();
            graphics.setColour (skin.meterScale.withAlpha (0.22f));
            graphics.drawLine (plot.getX(), y, plot.getRight(), y, 1.0f);
            graphics.setColour (skin.textSecondary);
            graphics.drawText (juce::String (static_cast<int> (db)) + " dB",
                juce::Rectangle<int> (2, juce::roundToInt (y - 7.0f), 38, 14),
                juce::Justification::centredRight, false);
        }

        if (spectrumCount < 2)
        {
            graphics.setColour (skin.textSecondary);
            graphics.drawText ("Waiting for spectrum data", plot.toNearestInt(),
                               juce::Justification::centred, false);
            return;
        }

        juce::Point<float> previous;
        bool havePrevious = false;
        const int displayColumns = juce::jmax (2, juce::roundToInt (plot.getWidth()));
        for (int column = 0; column < displayColumns; ++column)
        {
            const auto proportion = static_cast<double> (column)
                                  / static_cast<double> (displayColumns - 1);
            const auto frequency = std::pow (10.0, minLog + proportion * (maxLog - minLog));
            const auto bin = juce::jlimit (1, spectrumCount - 1,
                juce::roundToInt (frequency * ScopeMasterProcessor::spectrumFftSize
                                  / spectrumSampleRate));
            const auto magnitude = std::max (
                spectrumSnapshot[static_cast<std::size_t> (bin)], 1.0e-5f);
            const auto db = juce::jlimit (-90.0f, 0.0f, 20.0f * std::log10 (magnitude));
            const auto point = juce::Point<float> (
                plot.getX() + static_cast<float> (proportion) * plot.getWidth(),
                plot.getBottom() - (db + 90.0f) / 90.0f * plot.getHeight());
            if (havePrevious)
            {
                graphics.setColour (skin.lavaGlowToken.withAlpha (0.32f));
                graphics.drawLine (previous.x, previous.y, point.x, point.y, 3.2f);
                graphics.setColour (skin.accentStart);
                graphics.drawLine (previous.x, previous.y, point.x, point.y, 1.6f);
            }
            previous = point;
            havePrevious = true;
        }
    }

    void drawStereoImage (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        const auto& skin = stereoDisplay.getSkin();
        const auto plot = bounds.reduced (12.0f, 8.0f);
        const auto radius = juce::jmax (1.0f,
            juce::jmin (plot.getWidth() * 0.42f, plot.getHeight() * 0.42f));
        const juce::Point<float> centre (plot.getCentreX(), plot.getCentreY());
        graphics.setColour (skin.meterScale.withAlpha (0.24f));
        graphics.drawEllipse (centre.x - radius, centre.y - radius,
                              radius * 2.0f, radius * 2.0f, 1.0f);
        graphics.drawEllipse (centre.x - radius * 0.5f, centre.y - radius * 0.5f,
                              radius, radius, 1.0f);
        graphics.drawLine (centre.x - radius, centre.y, centre.x + radius, centre.y, 1.0f);
        graphics.drawLine (centre.x, centre.y - radius, centre.x, centre.y + radius, 1.0f);
        graphics.drawLine (centre.x - radius * 0.707f, centre.y - radius * 0.707f,
                           centre.x + radius * 0.707f, centre.y + radius * 0.707f, 0.8f);
        graphics.drawLine (centre.x - radius * 0.707f, centre.y + radius * 0.707f,
                           centre.x + radius * 0.707f, centre.y - radius * 0.707f, 0.8f);

        graphics.setFont (Fonts::label (10.0f));
        graphics.setColour (skin.textSecondary);
        graphics.drawText ("SIDE", plot.withY (plot.getBottom() - 13.0f)
                                     .withHeight (13.0f).toNearestInt(),
                           juce::Justification::centred, false);
        graphics.drawText ("MID", juce::Rectangle<int> (
            juce::roundToInt (plot.getX()), juce::roundToInt (plot.getY()),
            32, 14), juce::Justification::centredLeft, false);

        if (snapshotCount < 2)
            return;

        const int visible = std::min (snapshotCount, 512);
        juce::Point<float> previous;
        bool havePrevious = false;
        for (int index = snapshotCount - visible; index < snapshotCount; ++index)
        {
            const auto& column = scopeSnapshot[static_cast<std::size_t> (index)];
            const float left = (column.minimum[0] + column.maximum[0]) * 0.5f;
            const float right = (column.minimum[1] + column.maximum[1]) * 0.5f;
            const float mid = (left + right) * 0.5f;
            const float side = (left - right) * 0.5f;
            const juce::Point<float> point (
                centre.x + side * radius * 1.8f,
                centre.y - mid * radius * 1.8f);
            if (havePrevious)
            {
                graphics.setColour (skin.lavaGlowToken.withAlpha (0.28f));
                graphics.drawLine (previous.x, previous.y, point.x, point.y, 3.0f);
                graphics.setColour (skin.accentStart.withAlpha (0.9f));
                graphics.drawLine (previous.x, previous.y, point.x, point.y, 1.5f);
            }
            previous = point;
            havePrevious = true;
        }
    }

    juce::Rectangle<int> getMeterPanelBounds() const
    {
        return getLocalBounds().withTrimmedTop (32).removeFromRight (116);
    }

    ScopeWaveformDisplay& waveform;
    StereoLevelMeter& meter;
    PeakReadoutPill peakReadout;
    mx::MxTabBar tabs;
    mx::MxGlassDisplay spectrumDisplay, stereoDisplay;
    std::array<ScopeMasterProcessor::ScopeColumn, ScopeMasterProcessor::scopeBufferSize>
        scopeSnapshot {};
    std::array<float, ScopeMasterProcessor::spectrumBinCount> spectrumSnapshot {};
    int snapshotCount = 0;
    int spectrumCount = 0;
    double spectrumSampleRate = 44100.0;
    juce::Image frozenMeter;
    int selectedView = 0;
    bool frozen = false;
};

class ScopeMasterEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ScopeMasterEditor (ScopeMasterProcessor& scope)
        : juce::AudioProcessorEditor (scope), processor (scope),
          mainPanel (waveform, meter)
    {
        waveform.setName ("scope_waveform");
        meter.setName ("scope_meter");
        shell.setName ("scope_shell");
        freezeButton.setName ("scope_freeze_button");
        shell.setPresetControlsVisible (false);
        shell.setResetControlVisible (false);
        shell.setBody (mainPanel);
        shell.addExtraAction (freezeButton, 144);
        shell.setSkin (mx::MxSkin::current());
        addAndMakeVisible (shell);

        freezeButton.setClickingTogglesState (true);
        freezeButton.setButtonText ("FREEZE DISPLAY");
        freezeButton.setActionStyle (true);
        freezeButton.setPluginStandardStyle (true);
        freezeButton.setIndicatorVisible (true);
        freezeButton.setIndicatorTone (mx::MxButton::IndicatorTone::active);
        freezeButton.setTooltip ("Freeze the waveform, spectrum, stereo image and level meter.");
        freezeButton.onClick = [this]
        {
            frozen = freezeButton.getToggleState();
            freezeButton.setButtonText (frozen ? "RESUME DISPLAY" : "FREEZE DISPLAY");
            mainPanel.setFrozen (frozen);
        };

        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setResizable (false, false);
        setSize (size.x, size.y);
        resized();
        startTimerHz (30);
    }

    ~ScopeMasterEditor() override
    {
        stopTimer();
    }

    void resized() override
    {
        const auto sizeClass = getWidth() < 580 ? mx::MxSizeClass::S
                                                 : mx::MxSizeClass::M;
        shell.setSizeClass (sizeClass);
        shell.setBounds (getLocalBounds());
    }

private:
    void timerCallback() override
    {
        const auto leftPeak = processor.consumePeak (0);
        const auto rightPeak = processor.consumePeak (1);
        if (! frozen)
        {
            meter.setLevels (leftPeak, rightPeak);
            mainPanel.updatePeakReadout (std::max (leftPeak, rightPeak));
        }

        if (frozen)
            return;

        const auto count = processor.copyScopeSnapshot (snapshot.data(),
                                                         static_cast<int> (snapshot.size()));
        if (count > 0)
            mainPanel.setSnapshot (snapshot.data(), count);
        const auto spectrumCount = processor.copySpectrumSnapshot (
            spectrumSnapshot.data(), static_cast<int> (spectrumSnapshot.size()));
        mainPanel.setSpectrumSnapshot (spectrumSnapshot.data(), spectrumCount,
                                       processor.getAnalysisSampleRate());
    }

    ScopeMasterProcessor& processor;
    ScopeWaveformDisplay waveform;
    StereoLevelMeter meter { StereoLevelMeter::Density::Scope, true };
    ScopeMainPanel mainPanel;
    mx::MxButton freezeButton { "FREEZE DISPLAY" };
    mx::MxPluginShell shell { "Scope Master", "OSCILLOSCOPE / ANALYZER",
                              mx::MxSizeClass::M };
    std::array<ScopeMasterProcessor::ScopeColumn, ScopeMasterProcessor::scopeBufferSize> snapshot {};
    std::array<float, ScopeMasterProcessor::spectrumBinCount> spectrumSnapshot {};
    bool frozen = false;
};
}

ScopeMasterProcessor::ScopeMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (auto& magnitude : spectrumMagnitudes)
        magnitude.store (0.0f, std::memory_order_relaxed);

    for (int index = 0; index < scopeBufferSize; ++index)
    {
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            minimums[static_cast<std::size_t> (index)][channel]
                .store (0.0f, std::memory_order_relaxed);
            maximums[static_cast<std::size_t> (index)][channel]
                .store (0.0f, std::memory_order_relaxed);
        }
        columnVersions[static_cast<std::size_t> (index)].store (0, std::memory_order_relaxed);
    }
}

void ScopeMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    analysisSampleRate.store (sampleRate, std::memory_order_relaxed);
    samplesPerColumn = std::max (1, static_cast<int> (std::round (
        sampleRate / static_cast<double> (scopeColumnsPerSecond))));
    samplesInColumn = 0;
    totalColumnsWritten = 0;
    columnMinimum.fill (0.0f);
    columnMaximum.fill (0.0f);
    publishedColumnsWritten.store (0, std::memory_order_release);
    spectrumInputPosition = 0;
    spectrumInput.fill (0.0f);
    spectrumFftData.fill (0.0f);
    for (auto& magnitude : spectrumMagnitudes)
        magnitude.store (0.0f, std::memory_order_relaxed);
    for (auto& level : peakLevels)
        level.store (0.0f, std::memory_order_relaxed);
    for (auto& level : displayPeakLevels)
        level.store (0.0f, std::memory_order_relaxed);
}

void ScopeMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto channels = std::min (buffer.getNumChannels(), getTotalNumInputChannels());
    if (channels <= 0)
        return;

    std::array<float, 2> blockPeaks {};
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        if (samplesInColumn == 0)
        {
            for (std::size_t channel = 0; channel < 2; ++channel)
            {
                const auto sourceChannel = std::min (static_cast<int> (channel), channels - 1);
                columnMinimum[channel] = buffer.getSample (sourceChannel, sample);
                columnMaximum[channel] = columnMinimum[channel];
                blockPeaks[channel] = std::max (blockPeaks[channel],
                                                  std::abs (columnMinimum[channel]));
            }
        }
        else
        {
            for (std::size_t channel = 0; channel < 2; ++channel)
            {
                const auto sourceChannel = std::min (static_cast<int> (channel), channels - 1);
                const auto value = buffer.getSample (sourceChannel, sample);
                columnMinimum[channel] = std::min (columnMinimum[channel], value);
                columnMaximum[channel] = std::max (columnMaximum[channel], value);
                blockPeaks[channel] = std::max (blockPeaks[channel], std::abs (value));
            }
        }

        if (++samplesInColumn >= samplesPerColumn)
        {
            publishScopeColumn();
            samplesInColumn = 0;
        }

        const auto left = buffer.getSample (0, sample);
        const auto right = channels > 1 ? buffer.getSample (1, sample) : left;
        spectrumInput[static_cast<std::size_t> (spectrumInputPosition++)]
            = (left + right) * 0.5f;
        if (spectrumInputPosition == spectrumFftSize)
        {
            publishSpectrumFrame();
            spectrumInputPosition = 0;
        }
    }

    for (std::size_t channel = 0; channel < blockPeaks.size(); ++channel)
    {
        const auto previousPeak = peakLevels[channel].load (std::memory_order_relaxed);
        if (blockPeaks[channel] > previousPeak)
            peakLevels[channel].store (blockPeaks[channel], std::memory_order_relaxed);
        displayPeakLevels[channel].store (
            std::max (blockPeaks[channel],
                      displayPeakLevels[channel].load (std::memory_order_relaxed) * 0.88f),
            std::memory_order_relaxed);
    }
}

void ScopeMasterProcessor::publishSpectrumFrame() noexcept
{
    for (int index = 0; index < spectrumFftSize; ++index)
    {
        const auto window = 0.5f - 0.5f * std::cos (
            juce::MathConstants<float>::twoPi * static_cast<float> (index)
            / static_cast<float> (spectrumFftSize - 1));
        spectrumFftData[static_cast<std::size_t> (index)]
            = spectrumInput[static_cast<std::size_t> (index)] * window;
    }
    std::fill (spectrumFftData.begin() + spectrumFftSize,
               spectrumFftData.end(), 0.0f);
    spectrumFft.performFrequencyOnlyForwardTransform (spectrumFftData.data());

    constexpr float scale = 2.0f / static_cast<float> (spectrumFftSize);
    for (int bin = 0; bin < spectrumBinCount; ++bin)
    {
        auto& published = spectrumMagnitudes[static_cast<std::size_t> (bin)];
        const float magnitude = spectrumFftData[static_cast<std::size_t> (bin)]
                              * (bin == 0 || bin == spectrumFftSize / 2
                                     ? scale * 0.5f : scale);
        const float previous = published.load (std::memory_order_relaxed);
        published.store (std::max (magnitude, previous * 0.82f),
                         std::memory_order_relaxed);
    }
}

void ScopeMasterProcessor::publishScopeColumn()
{
    const auto index = static_cast<std::size_t> (totalColumnsWritten % scopeBufferSize);
    auto& version = columnVersions[index];
    version.fetch_add (1, std::memory_order_acq_rel);
    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        minimums[index][channel].store (columnMinimum[channel], std::memory_order_relaxed);
        maximums[index][channel].store (columnMaximum[channel], std::memory_order_relaxed);
    }
    version.fetch_add (1, std::memory_order_release);

    ++totalColumnsWritten;
    publishedColumnsWritten.store (totalColumnsWritten, std::memory_order_release);
}

int ScopeMasterProcessor::copyScopeSnapshot (ScopeColumn* destination, int capacity) const
{
    if (destination == nullptr || capacity <= 0)
        return 0;

    const auto totalWritten = publishedColumnsWritten.load (std::memory_order_acquire);
    const auto count = std::min (capacity, static_cast<int> (
        std::min<std::uint64_t> (totalWritten, scopeBufferSize)));
    const auto position = static_cast<int> (totalWritten % scopeBufferSize);
    const auto start = (position - count + scopeBufferSize) % scopeBufferSize;

    for (int index = 0; index < count; ++index)
    {
        const auto ringIndex = static_cast<std::size_t> ((start + index) % scopeBufferSize);
        const auto& version = columnVersions[ringIndex];
        bool copied = false;
        for (int attempt = 0; attempt < 3 && ! copied; ++attempt)
        {
            const auto before = version.load (std::memory_order_acquire);
            if ((before & 1u) != 0u)
                continue;

            ScopeColumn column;
            for (std::size_t channel = 0; channel < 2; ++channel)
            {
                column.minimum[channel] = minimums[ringIndex][channel]
                    .load (std::memory_order_relaxed);
                column.maximum[channel] = maximums[ringIndex][channel]
                    .load (std::memory_order_relaxed);
            }
            const auto after = version.load (std::memory_order_acquire);
            if (before == after && (after & 1u) == 0u)
            {
                destination[index] = column;
                copied = true;
            }
        }

        if (! copied)
            return 0;
    }

    return count;
}

int ScopeMasterProcessor::copySpectrumSnapshot (float* destination, int capacity) const noexcept
{
    if (destination == nullptr || capacity <= 0)
        return 0;

    const int count = std::min (capacity, spectrumBinCount);
    for (int bin = 0; bin < count; ++bin)
        destination[static_cast<std::size_t> (bin)] =
            spectrumMagnitudes[static_cast<std::size_t> (bin)]
                .load (std::memory_order_relaxed);
    return count;
}

juce::AudioProcessorEditor* ScopeMasterProcessor::createEditor()
{
    return new ScopeMasterEditor (*this);
}
