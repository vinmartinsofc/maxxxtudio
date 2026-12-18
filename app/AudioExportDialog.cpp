#include "AudioExportDialog.h"
#include "Fonts.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>

namespace
{
juce::String formatDurationSummary (double seconds)
{
    const double clamped = std::max (0.0, std::isfinite (seconds) ? seconds : 0.0);
    const auto totalCentiseconds = static_cast<juce::int64> (std::floor (clamped * 100.0 + 1.0e-6));
    const auto totalSeconds = totalCentiseconds / 100;
    const auto centiseconds = totalCentiseconds % 100;
    const auto minutes = totalSeconds / 60;
    const auto secs = totalSeconds % 60;
    return juce::String (minutes).paddedLeft ('0', 2) + ":"
         + juce::String (secs).paddedLeft ('0', 2) + "."
         + juce::String (centiseconds).paddedLeft ('0', 2);
}

void styleComboBox (juce::ComboBox& box)
{
    box.setColour (juce::ComboBox::backgroundColourId, theme::control());
    box.setColour (juce::ComboBox::textColourId, theme::text());
    box.setColour (juce::ComboBox::outlineColourId, theme::controlBorder());
    box.setColour (juce::ComboBox::arrowColourId, theme::textDim());
}
} // namespace

class AudioExportDialog::FormatTabButton final : public juce::TextButton
{
public:
    FormatTabButton (juce::String label, AudioExportFormat fmt, std::function<void()> callback)
        : juce::TextButton (std::move (label)), format (fmt)
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (true);
        onClick = std::move (callback);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
        {
            triggerClick();
            return true;
        }
        return false;
    }

    void setSelected (bool isSelected)
    {
        selected = isSelected;
        repaint();
    }

    AudioExportFormat formatType() const noexcept { return format; }

    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        const bool focused = hasKeyboardFocus (true);
        const auto fill = selected
            ? theme::accent()
            : (isButtonDown ? theme::pressed() : (isMouseOver ? theme::hover() : theme::control()));
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 5.0f);

        g.setColour (focused ? theme::accent().brighter (0.25f)
                             : (selected ? theme::accent() : theme::controlBorder()));
        g.drawRoundedRectangle (bounds, 5.0f, focused ? 1.5f : 1.0f);

        g.setColour (selected ? theme::panel() : theme::text());
        g.setFont (theme::fontOptions (12.5f, selected ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText (getButtonText(), getLocalBounds().reduced (6, 0),
                          juce::Justification::centred, 1);
    }

private:
    AudioExportFormat format;
    bool selected = false;
};

class AudioExportDialog::DialogActionButton final : public juce::TextButton
{
public:
    DialogActionButton (juce::String label, bool isPrimary, std::function<void()> callback)
        : juce::TextButton (std::move (label)), primary (isPrimary)
    {
        setMouseClickGrabsKeyboardFocus (false);
        setWantsKeyboardFocus (true);
        onClick = std::move (callback);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
        {
            triggerClick();
            return true;
        }
        return false;
    }

    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        const bool focused = hasKeyboardFocus (true);
        const auto fill = isButtonDown ? theme::pressed()
            : isMouseOver ? theme::accent()
            : (primary || focused) ? theme::control() : theme::ThemeColors::transparent;
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 6.0f);

        if ((focused || primary) && ! isMouseOver && ! isButtonDown)
        {
            g.setColour (focused ? theme::accent() : theme::accent().withAlpha (0.6f));
            g.drawRoundedRectangle (bounds, 6.0f, focused ? 1.5f : 1.0f);
        }

        const auto textColour = isMouseOver && ! isButtonDown ? theme::panel()
            : primary ? theme::text()
            : theme::textDim();
        g.setColour (textColour);
        g.setFont (theme::fontOptions (13.5f, primary ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText (getButtonText(), getLocalBounds().reduced (8, 0),
                          juce::Justification::centred, 1);
    }

private:
    bool primary = false;
};

AudioExportDialog::AudioExportDialog (juce::Component& owner,
                                      const Context& ctx,
                                      std::function<void (Result)> confirmCallback,
                                      std::function<void()> cancelCallback)
    : parent (&owner),
      context (ctx),
      onConfirm (std::move (confirmCallback)),
      onCancel (std::move (cancelCallback))
{
    setWantsKeyboardFocus (true);
    setFocusContainerType (FocusContainerType::focusContainer);
    setInterceptsMouseClicks (true, true);
    owner.addComponentListener (this);

    lastMp3RateId = (std::abs (context.projectSampleRate - 48000.0) < 1.0) ? 2 : 1;

    for (const auto& [label, fmt] : std::initializer_list<std::pair<const char*, AudioExportFormat>> {
             { "WAV", AudioExportFormat::Wav },
             { "FLAC", AudioExportFormat::Flac },
             { "MP3", AudioExportFormat::Mp3 } })
    {
        auto button = std::make_unique<FormatTabButton> (
            label, fmt, [this, fmt] { selectFormat (fmt); });
        addAndMakeVisible (*button);
        formatButtons.push_back (std::move (button));
    }

    styleComboBox (qualityBox);
    qualityBox.onChange = [this]
    {
        const int id = qualityBox.getSelectedId();
        if (selectedFormat == AudioExportFormat::Wav && id > 0)
            lastWavBitDepthId = id;
        else if (selectedFormat == AudioExportFormat::Flac && id > 0)
            lastFlacBitDepthId = id;
        else if (selectedFormat == AudioExportFormat::Mp3 && id > 0)
            lastMp3BitrateId = id;
        updateSummary();
    };
    addAndMakeVisible (qualityBox);

    styleComboBox (sampleRateBox);
    sampleRateBox.onChange = [this]
    {
        const int id = sampleRateBox.getSelectedId();
        if (id > 0)
        {
            if (selectedFormat == AudioExportFormat::Mp3)
                lastMp3RateId = id;
            else
                lastLosslessRateId = id;
        }
        updateSummary();
    };
    addAndMakeVisible (sampleRateBox);

    styleComboBox (rangeBox);
    const bool hasArrangement = context.arrangementEndBeat > 0.0;
    const bool hasLoop = context.loopEndBeat > context.loopStartBeat;
    const bool hasSelection = context.selectionEndBeat > context.selectionStartBeat + 1.0e-9;
    if (hasArrangement)
        rangeBox.addItem ("Entire Arrangement", 1);
    if (hasLoop)
    {
        const int startBar = std::max (1, static_cast<int> (std::floor (context.loopStartBeat / 4.0)) + 1);
        const int endBar = std::max (startBar, static_cast<int> (std::ceil (context.loopEndBeat / 4.0)) + 1);
        rangeBox.addItem ("Loop Region (Bars " + juce::String (startBar) + "-" + juce::String (endBar) + ")", 2);
    }
    if (hasSelection)
    {
        const int startBar = std::max (1, static_cast<int> (std::floor (context.selectionStartBeat / 4.0)) + 1);
        const int endBar = std::max (startBar, static_cast<int> (std::ceil (context.selectionEndBeat / 4.0)) + 1);
        rangeBox.addItem ("Selected Time Range (Bars " + juce::String (startBar) + "-" + juce::String (endBar) + ")", 3);
    }
    rangeBox.setSelectedId (hasSelection ? 3 : (hasArrangement ? 1 : 2), juce::dontSendNotification);
    rangeBox.onChange = [this] { updateSummary(); };
    addAndMakeVisible (rangeBox);

    tailEditor.setText ("2.0", juce::dontSendNotification);
    tailEditor.setTextToShowWhenEmpty ("0.0 - 60.0", theme::textDim());
    tailEditor.setColour (juce::TextEditor::backgroundColourId, theme::control());
    tailEditor.setColour (juce::TextEditor::textColourId, theme::text());
    tailEditor.setColour (juce::TextEditor::outlineColourId, theme::controlBorder());
    tailEditor.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent());
    tailEditor.setColour (juce::TextEditor::highlightColourId, theme::accent().withAlpha (0.35f));
    tailEditor.onTextChange = [this] { updateSummary(); };
    tailEditor.onReturnKey = [this] { confirmExport(); };
    addAndMakeVisible (tailEditor);

    normalizeToggle.setButtonText ("Normalize peaks to -0.1 dBFS");
    normalizeToggle.setColour (juce::ToggleButton::textColourId, theme::text());
    normalizeToggle.setColour (juce::ToggleButton::tickColourId, theme::accent());
    normalizeToggle.setColour (juce::ToggleButton::tickDisabledColourId, theme::textDim());
    normalizeToggle.setMouseClickGrabsKeyboardFocus (false);
    normalizeToggle.onClick = [this] { updateSummary(); };
    addAndMakeVisible (normalizeToggle);

    summaryLabel.setFont (Fonts::mono (11.5f));
    summaryLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (summaryLabel);

    exportButton = std::make_unique<DialogActionButton> (
        "Export...", true, [this] { confirmExport(); });
    cancelButton = std::make_unique<DialogActionButton> (
        "Cancel", false, [this] { dismiss (false); });
    addAndMakeVisible (*exportButton);
    addAndMakeVisible (*cancelButton);

    selectFormat (AudioExportFormat::Wav);
}

AudioExportDialog::~AudioExportDialog()
{
    if (auto* owner = parent.getComponent())
        owner->removeComponentListener (this);
}

void AudioExportDialog::show (juce::Component& parent,
                              const Context& context,
                              std::function<void (Result)> onConfirm,
                              std::function<void()> onCancel)
{
    auto& owner = parent.getTopLevelComponent() != nullptr
        ? *parent.getTopLevelComponent() : parent;
    auto* dialog = new AudioExportDialog (
        owner, context, std::move (onConfirm), std::move (onCancel));
    owner.addAndMakeVisible (dialog);
    dialog->setBounds (owner.getLocalBounds());
    dialog->toFront (true);
    dialog->enterModalState (true);
    if (dialog->exportButton != nullptr)
        dialog->exportButton->grabKeyboardFocus();
    else
        dialog->grabKeyboardFocus();
}

void AudioExportDialog::selectFormat (AudioExportFormat format)
{
    selectedFormat = format;
    for (auto& btn : formatButtons)
        btn->setSelected (btn->formatType() == selectedFormat);
    populateQualityOptions();
    populateSampleRateOptions();
    updateSummary();
}

void AudioExportDialog::populateQualityOptions()
{
    qualityBox.clear (juce::dontSendNotification);
    if (selectedFormat == AudioExportFormat::Wav)
    {
        qualityBox.addItem ("16-bit PCM", 1);
        qualityBox.addItem ("24-bit PCM (Recommended)", 2);
        qualityBox.addItem ("32-bit Float", 3);
        qualityBox.setSelectedId (lastWavBitDepthId, juce::dontSendNotification);
    }
    else if (selectedFormat == AudioExportFormat::Flac)
    {
        qualityBox.addItem ("16-bit Lossless", 1);
        qualityBox.addItem ("24-bit Lossless (Recommended)", 2);
        qualityBox.setSelectedId (lastFlacBitDepthId, juce::dontSendNotification);
    }
    else
    {
        qualityBox.addItem ("128 kbps CBR", 1);
        qualityBox.addItem ("192 kbps CBR", 2);
        qualityBox.addItem ("256 kbps CBR", 3);
        qualityBox.addItem ("320 kbps CBR (Highest)", 4);
        qualityBox.setSelectedId (lastMp3BitrateId, juce::dontSendNotification);
    }
}

void AudioExportDialog::populateSampleRateOptions()
{
    sampleRateBox.clear (juce::dontSendNotification);
    if (selectedFormat == AudioExportFormat::Mp3)
    {
        sampleRateBox.addItem ("44100 Hz", 1);
        sampleRateBox.addItem ("48000 Hz", 2);
        sampleRateBox.setSelectedId (lastMp3RateId, juce::dontSendNotification);
    }
    else
    {
        const int roundedProjectRate = std::max (8000, static_cast<int> (std::lround (context.projectSampleRate)));
        sampleRateBox.addItem ("Project (" + juce::String (roundedProjectRate) + " Hz)", 1);
        sampleRateBox.addItem ("44100 Hz", 2);
        sampleRateBox.addItem ("48000 Hz", 3);
        sampleRateBox.addItem ("88200 Hz", 4);
        sampleRateBox.addItem ("96000 Hz", 5);
        sampleRateBox.setSelectedId (lastLosslessRateId, juce::dontSendNotification);
    }
}

bool AudioExportDialog::parseTailSeconds (double& outTail) const
{
    auto text = tailEditor.getText().trim().replaceCharacter (',', '.');
    bool hasDigit = false;
    for (int i = 0; i < text.length(); ++i)
    {
        if (juce::CharacterFunctions::isDigit (text[i]))
        {
            hasDigit = true;
            break;
        }
    }
    const double value = text.getDoubleValue();
    if (! hasDigit || ! std::isfinite (value) || value < 0.0 || value > 60.0)
        return false;
    outTail = value;
    return true;
}

double AudioExportDialog::selectedSampleRate() const
{
    const int id = sampleRateBox.getSelectedId();
    if (selectedFormat == AudioExportFormat::Mp3)
        return id == 2 ? 48000.0 : 44100.0;

    switch (id)
    {
        case 2:  return 44100.0;
        case 3:  return 48000.0;
        case 4:  return 88200.0;
        case 5:  return 96000.0;
        default: return 0.0; // Project/device sample rate
    }
}

std::pair<double, double> AudioExportDialog::activeBeatRange() const
{
    const int id = rangeBox.getSelectedId();
    if (id == 3)
        return { std::max (0.0, context.selectionStartBeat),
                 std::max (0.0, context.selectionEndBeat) };
    if (id == 2)
        return { std::max (0.0, context.loopStartBeat),
                 std::max (0.0, context.loopEndBeat) };
    return { 0.0, std::max (0.0, context.arrangementEndBeat) };
}

AudioExportOptions AudioExportDialog::buildExportOptions() const
{
    AudioExportOptions opts;
    opts.format = selectedFormat;
    opts.normalize = normalizeToggle.getToggleState();

    opts.startBeat = activeBeatRange().first;

    const int qId = qualityBox.getSelectedId();
    if (selectedFormat == AudioExportFormat::Wav)
        opts.bitsPerSample = qId == 1 ? 16 : (qId == 3 ? 32 : 24);
    else if (selectedFormat == AudioExportFormat::Flac)
        opts.bitsPerSample = qId == 1 ? 16 : 24;
    else
    {
        switch (qId)
        {
            case 1:  opts.mp3BitrateKbps = 128; break;
            case 2:  opts.mp3BitrateKbps = 192; break;
            case 3:  opts.mp3BitrateKbps = 256; break;
            default: opts.mp3BitrateKbps = 320; break;
        }
    }

    return opts;
}

void AudioExportDialog::updateSummary()
{
    double tailSeconds = 0.0;
    tailInvalid = ! parseTailSeconds (tailSeconds);
    if (tailInvalid)
    {
        summaryLabel.setColour (juce::Label::textColourId, theme::recording());
        summaryLabel.setText ("Tail must be between 0 and 60 seconds.", juce::dontSendNotification);
        return;
    }

    const auto [startBeat, endBeat] = activeBeatRange();
    const double safeBpm = std::isfinite (context.bpm) && context.bpm > 0.0 ? context.bpm : 120.0;
    const double durationSeconds = std::max (0.0, endBeat - startBeat) * 60.0 / safeBpm + tailSeconds;

    const double rate = selectedSampleRate() > 0.0 ? selectedSampleRate() : context.projectSampleRate;
    const juce::String rateText = juce::String (rate / 1000.0, 1) + " kHz";

    const auto opts = buildExportOptions();
    juce::String formatDetail;
    if (opts.format == AudioExportFormat::Wav)
        formatDetail = "WAV " + juce::String (opts.bitsPerSample) + (opts.bitsPerSample == 32 ? "-bit float" : "-bit");
    else if (opts.format == AudioExportFormat::Flac)
        formatDetail = "FLAC " + juce::String (opts.bitsPerSample) + "-bit";
    else
        formatDetail = "MP3 " + juce::String (opts.mp3BitrateKbps) + " kbps";

    summaryLabel.setColour (juce::Label::textColourId, theme::textDim());
    summaryLabel.setText (
        "Length: " + formatDurationSummary (durationSeconds)
        + "  |  " + rateText + "  |  " + formatDetail
        + (opts.normalize ? "  |  Norm -0.1 dB" : ""),
        juce::dontSendNotification);
}

void AudioExportDialog::confirmExport()
{
    double tailSeconds = 0.0;
    if (! parseTailSeconds (tailSeconds))
    {
        updateSummary();
        tailEditor.grabKeyboardFocus();
        return;
    }

    dismiss (true);
}

void AudioExportDialog::dismiss (bool confirmed)
{
    Result result;
    if (confirmed)
    {
        double tailSeconds = 2.0;
        if (! parseTailSeconds (tailSeconds))
            return;
        const auto [startBeat, endBeat] = activeBeatRange();
        result.exportOptions = buildExportOptions();
        result.sampleRate = selectedSampleRate();
        result.tailSeconds = tailSeconds;
        result.useLoopRange = (rangeBox.getSelectedId() == 2);
        result.hasCustomRange = (rangeBox.getSelectedId() == 3);
        result.startBeat = startBeat;
        result.endBeat = endBeat;
    }

    auto confirmCb = std::move (onConfirm);
    auto cancelCb = std::move (onCancel);
    if (isCurrentlyModal())
        exitModalState (confirmed ? 1 : 0);
    if (auto* owner = parent.getComponent())
        owner->removeChildComponent (this);
    delete this;

    if (confirmed)
    {
        if (confirmCb)
            confirmCb (result);
    }
    else if (cancelCb)
    {
        cancelCb();
    }
}

void AudioExportDialog::paint (juce::Graphics& g)
{
    g.fillAll (theme::ThemeColors::bg_canvas.withAlpha (0.58f));

    juce::DropShadow shadow (theme::ThemeColors::bg_canvas.withAlpha (0.60f), 24, { 0, 10 });
    shadow.drawForRectangle (g, dialogBounds);

    const auto panel = dialogBounds.toFloat();
    g.setColour (theme::panel());
    g.fillRoundedRectangle (panel, 8.0f);
    g.setColour (theme::border().withAlpha (0.75f));
    g.drawRoundedRectangle (panel.reduced (0.5f), 8.0f, 1.0f);

    const int left = dialogBounds.getX() + 24;
    const int labelWidth = 124;
    const int headerWidth = dialogBounds.getWidth() - 48;

    g.setColour (theme::text());
    g.setFont (theme::fontOptions (15.0f, juce::Font::bold));
    g.drawFittedText ("Export Master Audio", left, dialogBounds.getY() + 20, headerWidth, 24,
                      juce::Justification::centredLeft, 1);

    g.setColour (theme::textDim());
    g.setFont (theme::fontOptions (12.5f));
    g.drawFittedText ("Choose format, quality, range, and tail before saving.",
                      left, dialogBounds.getY() + 44, headerWidth, 20,
                      juce::Justification::centredLeft, 1);

    g.setColour (theme::ThemeColors::border_subtle);
    g.drawHorizontalLine (dialogBounds.getY() + 72,
                          static_cast<float> (left),
                          static_cast<float> (dialogBounds.getRight() - 24));

    const auto drawRowLabel = [&] (const juce::String& text, int y)
    {
        g.setColour (theme::textDim());
        g.setFont (Fonts::label (12.0f));
        g.drawText (text, left, y, labelWidth, 28, juce::Justification::centredLeft, false);
    };

    int y = dialogBounds.getY() + 86;
    constexpr int rowStep = 38;
    drawRowLabel ("Format", y);        y += rowStep;
    drawRowLabel ("Quality", y);       y += rowStep;
    drawRowLabel ("Sample Rate", y);   y += rowStep;
    drawRowLabel ("Range", y);         y += rowStep;
    drawRowLabel ("Tail (sec)", y);    y += rowStep;
    drawRowLabel ("Loudness", y);
}

void AudioExportDialog::resized()
{
    const int width = std::max (360, std::min (520, getWidth() - 32));
    const int height = std::max (360, std::min (418, getHeight() - 32));
    dialogBounds = juce::Rectangle<int> (width, height).withCentre (getLocalBounds().getCentre());

    const int left = dialogBounds.getX() + 24;
    const int labelWidth = 128;
    const int controlX = left + labelWidth;
    const int controlWidth = dialogBounds.getRight() - 24 - controlX;

    int y = dialogBounds.getY() + 86;
    constexpr int rowHeight = 28;
    constexpr int rowStep = 38;

    if (! formatButtons.empty())
    {
        constexpr int gap = 6;
        const int count = static_cast<int> (formatButtons.size());
        const int btnWidth = (controlWidth - gap * (count - 1)) / count;
        int x = controlX;
        for (int i = 0; i < count; ++i)
        {
            const int w = (i == count - 1) ? (controlX + controlWidth - x) : btnWidth;
            formatButtons[static_cast<std::size_t> (i)]->setBounds (x, y, w, rowHeight);
            x += w + gap;
        }
    }
    y += rowStep;

    qualityBox.setBounds (controlX, y, controlWidth, rowHeight);       y += rowStep;
    sampleRateBox.setBounds (controlX, y, controlWidth, rowHeight);    y += rowStep;
    rangeBox.setBounds (controlX, y, controlWidth, rowHeight);         y += rowStep;
    tailEditor.setBounds (controlX, y, 96, rowHeight);                 y += rowStep;
    normalizeToggle.setBounds (controlX, y, controlWidth, rowHeight);  y += rowStep;

    summaryLabel.setBounds (left, y + 2, dialogBounds.getWidth() - 48, 22);

    constexpr int buttonHeight = 38;
    constexpr int buttonWidth = 120;
    constexpr int buttonGap = 8;
    const int buttonY = dialogBounds.getBottom() - 20 - buttonHeight;
    exportButton->setBounds (dialogBounds.getRight() - 24 - buttonWidth, buttonY, buttonWidth, buttonHeight);
    cancelButton->setBounds (exportButton->getX() - buttonGap - buttonWidth, buttonY, buttonWidth, buttonHeight);
}

bool AudioExportDialog::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        dismiss (false);
        return true;
    }

    std::vector<juce::Component*> focusOrder;
    for (auto& btn : formatButtons)
        focusOrder.push_back (btn.get());
    focusOrder.push_back (&qualityBox);
    focusOrder.push_back (&sampleRateBox);
    focusOrder.push_back (&rangeBox);
    focusOrder.push_back (&tailEditor);
    focusOrder.push_back (&normalizeToggle);
    if (cancelButton != nullptr)
        focusOrder.push_back (cancelButton.get());
    if (exportButton != nullptr)
        focusOrder.push_back (exportButton.get());

    const bool insideText = tailEditor.hasKeyboardFocus (true);
    if ((key == juce::KeyPress::tabKey
         || (! insideText && (key == juce::KeyPress::downKey || key == juce::KeyPress::upKey)))
        && ! focusOrder.empty())
    {
        const bool reverse = (key == juce::KeyPress::tabKey && key.getModifiers().isShiftDown())
                          || key == juce::KeyPress::upKey;
        int current = -1;
        for (int i = 0; i < static_cast<int> (focusOrder.size()); ++i)
        {
            if (focusOrder[static_cast<std::size_t> (i)]->hasKeyboardFocus (true))
            {
                current = i;
                break;
            }
        }
        const int count = static_cast<int> (focusOrder.size());
        const int next = current < 0 ? 0 : (current + (reverse ? count - 1 : 1)) % count;
        focusOrder[static_cast<std::size_t> (next)]->grabKeyboardFocus();
        repaint();
        return true;
    }

    if (key == juce::KeyPress::returnKey)
    {
        if (cancelButton != nullptr && cancelButton->hasKeyboardFocus (true))
        {
            cancelButton->triggerClick();
            return true;
        }
        confirmExport();
        return true;
    }
    return false;
}

void AudioExportDialog::componentMovedOrResized (juce::Component& component, bool, bool wasResized)
{
    if (wasResized && parent != nullptr && &component == parent.getComponent())
        setBounds (component.getLocalBounds());
}
