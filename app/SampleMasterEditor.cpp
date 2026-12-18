#include "SampleMasterEditor.h"
#include "Fonts.h"
#include "Theme.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr std::array<const char*, 12> pitchClassNames {{
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
}};

juce::File audioFileFromDrag (const juce::var& description)
{
    const auto text = description.toString();
    return text.startsWith ("audio:") ? juce::File (text.substring (6)) : juce::File();
}

juce::String scaleDisplayName (roll::Scale scale)
{
    const int root = ((scale.root() % 12) + 12) % 12;
    const auto modeName = roll::Scale::nameOf (scale.mode());
    return juce::String (pitchClassNames[static_cast<std::size_t> (root)])
         + " " + juce::String (modeName.data(), modeName.size());
}
} // namespace

class SampleMasterEditor::AuditionButton final : public juce::TextButton
{
public:
    explicit AuditionButton (SampleMasterProcessor& p)
        : juce::TextButton ("Audition"), processor (p)
    {
        setTooltip ("Hold to preview the sample at the project tonic / C3");
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        juce::TextButton::mouseDown (e);
        if (e.mods.isLeftButtonDown() && ! held)
        {
            held = true;
            const int base = 60 + processor.projectScale().root();
            heldNote = base <= 72 ? base : base - 12;
            processor.triggerAudition (heldNote, true, 0.9f);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        juce::TextButton::mouseUp (e);
        releaseHeld();
    }

    void mouseExit (const juce::MouseEvent& e) override
    {
        juce::TextButton::mouseExit (e);
        if (! isMouseButtonDown())
            releaseHeld();
    }

private:
    void releaseHeld()
    {
        if (held)
        {
            processor.triggerAudition (heldNote, false, 0.0f);
            held = false;
        }
    }

    SampleMasterProcessor& processor;
    bool held = false;
    int heldNote = 60;
};

class SampleMasterEditor::WaveformView final : public juce::Component,
                                             public juce::SettableTooltipClient
{
public:
    explicit WaveformView (SampleMasterProcessor& p) : processor (p)
    {
        setTooltip ("Drag S/E handles to trim Start/End; drag LS/LE handles when Loop is active");
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (theme::background().darker (0.28f));
        g.fillRoundedRectangle (bounds, 6.0f);
        g.setColour (theme::border());
        g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

        const auto area = bounds.reduced (8.0f, 10.0f);
        const auto asset = processor.currentSample();
        if (asset == nullptr || asset->waveformPeaks.empty())
        {
            g.setColour (theme::textDim());
            g.setFont (theme::fontOptions (12.5f));
            g.drawText ("Drop a WAV / FLAC / AIFF / OGG sample here or click Load...",
                        area.toNearestInt(), juce::Justification::centred, true);
            return;
        }

        const float startNorm = processor.getParameters().getRawParameterValue ("start_norm")->load();
        const float endNorm = processor.getParameters().getRawParameterValue ("end_norm")->load();
        const float loopStartNorm = processor.getParameters().getRawParameterValue ("loop_start_norm")->load();
        const float loopEndNorm = processor.getParameters().getRawParameterValue ("loop_end_norm")->load();
        const bool loopOn = processor.getParameters().getRawParameterValue ("loop_enabled")->load() >= 0.5f;
        const bool reversed = processor.getParameters().getRawParameterValue ("reverse")->load() >= 0.5f;

        const float startX = xForNorm (startNorm, area);
        const float endX = xForNorm (endNorm, area);

        // Dim trimmed regions outside [start, end].
        g.setColour (theme::ThemeColors::bg_canvas.withAlpha (0.58f));
        if (startX > area.getX())
            g.fillRect (area.getX(), area.getY(), startX - area.getX(), area.getHeight());
        if (endX < area.getRight())
            g.fillRect (endX, area.getY(), area.getRight() - endX, area.getHeight());

        if (loopOn)
        {
            const float lsX = xForNorm (std::clamp (loopStartNorm, startNorm, endNorm), area);
            const float leX = xForNorm (std::clamp (loopEndNorm, startNorm, endNorm), area);
            g.setColour (theme::accent().withAlpha (0.14f));
            g.fillRect (lsX, area.getY(), std::max (1.0f, leX - lsX), area.getHeight());
        }

        // Draw waveform peaks.
        const auto& peaks = asset->waveformPeaks;
        const int count = static_cast<int> (peaks.size());
        const float midY = area.getCentreY();
        const float halfH = area.getHeight() * 0.44f;
        g.setColour (theme::accent().brighter (0.28f).withAlpha (0.90f));
        for (int i = 0; i < count; ++i)
        {
            const int srcIdx = reversed ? (count - 1 - i) : i;
            const auto& [minV, maxV] = peaks[static_cast<std::size_t> (srcIdx)];
            const float x = area.getX() + (static_cast<float> (i) + 0.5f) / static_cast<float> (count) * area.getWidth();
            const float yTop = midY - maxV * halfH;
            const float yBot = midY - minV * halfH;
            g.drawVerticalLine (juce::roundToInt (x), std::min (yTop, midY - 0.5f),
                                std::max (yBot, midY + 0.5f));
        }

        // Live playhead.
        const float ph = processor.currentNormalizedPlayhead();
        if (ph >= 0.0f && ph <= 1.0f)
        {
            const float px = xForNorm (ph, area);
            g.setColour (theme::playhead());
            g.drawVerticalLine (juce::roundToInt (px), area.getY(), area.getBottom());
        }

        // Draw Start / End markers.
        drawMarker (g, startX, area, theme::accent(), "S", true);
        drawMarker (g, endX, area, theme::accent(), "E", false);

        if (loopOn)
        {
            const float lsX = xForNorm (std::clamp (loopStartNorm, startNorm, endNorm), area);
            const float leX = xForNorm (std::clamp (loopEndNorm, startNorm, endNorm), area);
            drawMarker (g, lsX, area, theme::ThemeColors::solo, "LS", true, true);
            drawMarker (g, leX, area, theme::ThemeColors::solo, "LE", false, true);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragHandle = Handle::None;
        const auto area = getLocalBounds().toFloat().reduced (8.0f, 10.0f);
        if (processor.currentSample() == nullptr)
            return;

        const float startX = xForNorm (processor.getParameters().getRawParameterValue ("start_norm")->load(), area);
        const float endX = xForNorm (processor.getParameters().getRawParameterValue ("end_norm")->load(), area);
        const bool loopOn = processor.getParameters().getRawParameterValue ("loop_enabled")->load() >= 0.5f;
        const float lsX = xForNorm (processor.getParameters().getRawParameterValue ("loop_start_norm")->load(), area);
        const float leX = xForNorm (processor.getParameters().getRawParameterValue ("loop_end_norm")->load(), area);

        float bestDist = 10.0f;
        const auto consider = [&] (Handle h, float hx)
        {
            const float d = std::abs (e.position.x - hx);
            if (d <= bestDist)
            {
                bestDist = d;
                dragHandle = h;
            }
        };
        if (loopOn && e.position.y >= area.getCentreY())
        {
            consider (Handle::LoopStart, lsX);
            consider (Handle::LoopEnd, leX);
        }
        consider (Handle::Start, startX);
        consider (Handle::End, endX);
        if (loopOn && dragHandle == Handle::None)
        {
            consider (Handle::LoopStart, lsX);
            consider (Handle::LoopEnd, leX);
        }

        if (auto* param = parameterForHandle (dragHandle))
            param->beginChangeGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragHandle == Handle::None)
            return;
        const auto area = getLocalBounds().toFloat().reduced (8.0f, 10.0f);
        const float norm = std::clamp ((e.position.x - area.getX()) / std::max (1.0f, area.getWidth()),
                                       0.0f, 1.0f);
        auto& params = processor.getParameters();
        const float start = params.getRawParameterValue ("start_norm")->load();
        const float end = params.getRawParameterValue ("end_norm")->load();
        const float ls = params.getRawParameterValue ("loop_start_norm")->load();
        const float le = params.getRawParameterValue ("loop_end_norm")->load();

        float target = norm;
        if (dragHandle == Handle::Start)
            target = std::clamp (norm, 0.0f, end - 0.005f);
        else if (dragHandle == Handle::End)
            target = std::clamp (norm, start + 0.005f, 1.0f);
        else if (dragHandle == Handle::LoopStart)
            target = std::clamp (norm, start, std::min (end, le - 0.005f));
        else if (dragHandle == Handle::LoopEnd)
            target = std::clamp (norm, std::max (start, ls + 0.005f), end);

        if (auto* param = parameterForHandle (dragHandle))
            param->setValueNotifyingHost (param->convertTo0to1 (target));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (auto* param = parameterForHandle (dragHandle))
            param->endChangeGesture();
        dragHandle = Handle::None;
    }

private:
    enum class Handle { None, Start, End, LoopStart, LoopEnd };

    static float xForNorm (float norm, juce::Rectangle<float> area) noexcept
    {
        return area.getX() + std::clamp (norm, 0.0f, 1.0f) * area.getWidth();
    }

    static void drawMarker (juce::Graphics& g, float x, juce::Rectangle<float> area,
                            juce::Colour colour, const juce::String& tag,
                            bool tagRight, bool bottom = false)
    {
        g.setColour (colour);
        g.drawVerticalLine (juce::roundToInt (x), area.getY(), area.getBottom());
        const float pillW = tag.length() > 1 ? 20.0f : 14.0f;
        const float pillX = tagRight ? x : (x - pillW);
        const float pillY = bottom ? (area.getBottom() - 15.0f) : area.getY();
        const juce::Rectangle<float> flag (pillX, pillY, pillW, 14.0f);
        g.fillRoundedRectangle (flag, 3.0f);
        g.setColour (theme::ThemeColors::bg_canvas);
        g.setFont (Fonts::mono (9.0f));
        g.drawText (tag, flag.toNearestInt(), juce::Justification::centred, false);
    }

    juce::RangedAudioParameter* parameterForHandle (Handle h) const
    {
        auto& p = processor.getParameters();
        switch (h)
        {
            case Handle::Start:     return p.getParameter ("start_norm");
            case Handle::End:       return p.getParameter ("end_norm");
            case Handle::LoopStart: return p.getParameter ("loop_start_norm");
            case Handle::LoopEnd:   return p.getParameter ("loop_end_norm");
            case Handle::None:      return nullptr;
        }
        return nullptr;
    }

    SampleMasterProcessor& processor;
    Handle dragHandle = Handle::None;
};

class SampleMasterEditor::AdsrView final : public juce::Component
{
public:
    explicit AdsrView (SampleMasterProcessor& p) : processor (p) {}

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (theme::background().darker (0.28f));
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (theme::border());
        g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);

        const auto area = bounds.reduced (8.0f, 8.0f);
        const float aMs = processor.getParameters().getRawParameterValue ("attack_ms")->load();
        const float dMs = processor.getParameters().getRawParameterValue ("decay_ms")->load();
        const float sus = processor.getParameters().getRawParameterValue ("sustain")->load();
        const float rMs = processor.getParameters().getRawParameterValue ("release_ms")->load();

        const float aProp = std::clamp (std::sqrt (aMs / 5000.0f), 0.02f, 0.30f);
        const float dProp = std::clamp (std::sqrt (dMs / 5000.0f), 0.04f, 0.32f);
        const float rProp = std::clamp (std::sqrt (rMs / 5000.0f), 0.04f, 0.32f);
        const float sProp = std::max (0.06f, 1.0f - aProp - dProp - rProp);
        const float total = aProp + dProp + sProp + rProp;

        const float x0 = area.getX();
        const float x1 = x0 + (aProp / total) * area.getWidth();
        const float x2 = x1 + (dProp / total) * area.getWidth();
        const float x3 = x2 + (sProp / total) * area.getWidth();
        const float x4 = area.getRight();

        const float yBot = area.getBottom();
        const float yTop = area.getY();
        const float ySus = yBot - sus * area.getHeight();

        juce::Path env;
        env.startNewSubPath (x0, yBot);
        env.lineTo (x1, yTop);
        env.lineTo (x2, ySus);
        env.lineTo (x3, ySus);
        env.lineTo (x4, yBot);

        juce::Path fill (env);
        fill.closeSubPath();
        g.setColour (theme::accent().withAlpha (0.18f));
        g.fillPath (fill);

        g.setColour (theme::accent());
        g.strokePath (env, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        for (const auto& pt : std::array<juce::Point<float>, 4> {{
                 { x1, yTop }, { x2, ySus }, { x3, ySus }, { x4, yBot } }})
        {
            g.fillEllipse (pt.x - 2.5f, pt.y - 2.5f, 5.0f, 5.0f);
        }
    }

private:
    SampleMasterProcessor& processor;
};

SampleMasterEditor::SampleMasterEditor (SampleMasterProcessor& p)
    : juce::AudioProcessorEditor (&p), sampleProcessor (p)
{
    titleLabel.setText ("SAMPLE MASTER", juce::dontSendNotification);
    titleLabel.setFont (theme::fontOptions (14.5f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, theme::text());
    addAndMakeVisible (titleLabel);

    sampleInfoLabel.setFont (Fonts::mono (11.5f));
    sampleInfoLabel.setColour (juce::Label::textColourId, theme::textDim());
    addAndMakeVisible (sampleInfoLabel);

    scaleStatusLabel.setFont (theme::fontOptions (12.0f, juce::Font::bold));
    scaleStatusLabel.setColour (juce::Label::textColourId, theme::text());
    addAndMakeVisible (scaleStatusLabel);

    pitchBadgeLabel.setFont (Fonts::mono (11.5f));
    pitchBadgeLabel.setColour (juce::Label::textColourId, theme::textDim());
    addAndMakeVisible (pitchBadgeLabel);

    loadButton.setTooltip ("Load an audio sample (WAV, FLAC, AIFF, OGG)");
    loadButton.onClick = [this] { openSampleChooser(); };
    addAndMakeVisible (loadButton);

    clearButton.setTooltip ("Unload the current sample");
    clearButton.onClick = [this]
    {
        sampleProcessor.clearSample();
        statusMessage = "Sample cleared.";
        refreshSampleUi();
    };
    addAndMakeVisible (clearButton);

    auditionButton = std::make_unique<AuditionButton> (sampleProcessor);
    addAndMakeVisible (*auditionButton);

    autoTuneButton.setTooltip ("Set Root Note and Fine Tune from the sample's detected pitch");
    autoTuneButton.onClick = [this]
    {
        if (sampleProcessor.autoTuneRootToDetectedPitch())
        {
            statusMessage = "Root tuned to detected sample pitch.";
            refreshSampleUi();
        }
    };
    addAndMakeVisible (autoTuneButton);

    fitScaleButton.setTooltip ("Shift Transpose & Fine Tune so the sample fits the project scale");
    fitScaleButton.onClick = [this]
    {
        if (sampleProcessor.fitToProjectScale (false))
        {
            statusMessage = "Sample aligned to project scale.";
            refreshSampleUi();
        }
    };
    addAndMakeVisible (fitScaleButton);

    scaleLockButton.setClickingTogglesState (true);
    scaleLockButton.setColour (juce::TextButton::buttonOnColourId, theme::accent());
    scaleLockButton.setTooltip ("Scale Lock: snap incoming MIDI notes into the active project scale");
    addAndMakeVisible (scaleLockButton);
    scaleLockAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        sampleProcessor.getParameters(), "scale_lock", scaleLockButton);

    modeBox.addItemList ({ "Classic", "One-Shot", "Mono Glide" }, 1);
    addAndMakeVisible (modeBox);
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        sampleProcessor.getParameters(), "playback_mode", modeBox);

    for (auto* btn : { &loopButton, &reverseButton, &filterButton })
    {
        btn->setClickingTogglesState (true);
        btn->setColour (juce::TextButton::buttonOnColourId, theme::accent());
        addAndMakeVisible (btn);
    }
    loopAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        sampleProcessor.getParameters(), "loop_enabled", loopButton);
    reverseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        sampleProcessor.getParameters(), "reverse", reverseButton);
    filterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        sampleProcessor.getParameters(), "filter_enabled", filterButton);

    waveformView = std::make_unique<WaveformView> (sampleProcessor);
    addAndMakeVisible (*waveformView);

    adsrView = std::make_unique<AdsrView> (sampleProcessor);
    addAndMakeVisible (*adsrView);

    for (auto* lbl : { &pitchSectionLabel, &ampSectionLabel, &filterSectionLabel })
    {
        lbl->setFont (Fonts::label (10.5f));
        lbl->setColour (juce::Label::textColourId, theme::textDim());
        addAndMakeVisible (lbl);
    }
    pitchSectionLabel.setText ("PITCH & PLAYBACK", juce::dontSendNotification);
    ampSectionLabel.setText ("AMP & ENVELOPE", juce::dontSendNotification);
    filterSectionLabel.setText ("FILTER", juce::dontSendNotification);

    addKnob (pitchKnobs, "root_note", "Root");
    addKnob (pitchKnobs, "transpose", "Transp", true);
    addKnob (pitchKnobs, "fine_cents", "Fine", true);
    addKnob (pitchKnobs, "glide_ms", "Glide");

    addKnob (ampKnobs, "gain_db", "Gain", true);
    addKnob (ampKnobs, "pan", "Pan", true);
    addKnob (ampKnobs, "vel_sens", "Vel");
    addKnob (ampKnobs, "attack_ms", "Attack");
    addKnob (ampKnobs, "decay_ms", "Decay");
    addKnob (ampKnobs, "sustain", "Sustain");
    addKnob (ampKnobs, "release_ms", "Release");

    addKnob (filterKnobs, "filter_cutoff", "Cutoff");
    addKnob (filterKnobs, "filter_res", "Res");

    setSize (760, 470);
    refreshSampleUi();
    startTimerHz (30);
}

SampleMasterEditor::~SampleMasterEditor()
{
    stopTimer();
}

void SampleMasterEditor::addKnob (std::vector<KnobUnit>& target,
                                  const juce::String& paramId,
                                  const juce::String& title,
                                  bool bipolar)
{
    KnobUnit unit;
    unit.slider = std::make_unique<ThemeKnobSlider>();
    unit.slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    unit.slider->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    unit.slider->bipolar = bipolar;
    unit.slider->setTooltip (title + " (Shift-drag for fine adjustment)");
    addAndMakeVisible (*unit.slider);

    unit.titleLabel = std::make_unique<juce::Label> (juce::String(), title);
    unit.titleLabel->setFont (Fonts::label (10.0f));
    unit.titleLabel->setColour (juce::Label::textColourId, theme::textDim());
    unit.titleLabel->setJustificationType (juce::Justification::centred);
    addAndMakeVisible (*unit.titleLabel);

    unit.valueLabel = std::make_unique<juce::Label>();
    unit.valueLabel->setFont (Fonts::mono (10.0f));
    unit.valueLabel->setColour (juce::Label::textColourId, theme::text());
    unit.valueLabel->setJustificationType (juce::Justification::centred);
    addAndMakeVisible (*unit.valueLabel);

    unit.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        sampleProcessor.getParameters(), paramId, *unit.slider);
    target.push_back (std::move (unit));
}

void SampleMasterEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel());

    for (const auto& card : { scaleBarBounds, pitchCardBounds, ampCardBounds, filterCardBounds })
    {
        if (card.isEmpty())
            continue;
        g.setColour (theme::background().withAlpha (0.35f));
        g.fillRoundedRectangle (card.toFloat(), 6.0f);
        g.setColour (theme::ThemeColors::border_subtle);
        g.drawRoundedRectangle (card.toFloat().reduced (0.5f), 6.0f, 1.0f);
    }

    if (dragHovering)
    {
        g.setColour (theme::accent().withAlpha (0.14f));
        g.fillRect (getLocalBounds());
        g.setColour (theme::accent());
        g.drawRect (getLocalBounds().reduced (2), 2);
    }
}

void SampleMasterEditor::layoutKnobRow (std::vector<KnobUnit>& row, juce::Rectangle<int> area)
{
    if (row.empty() || area.isEmpty())
        return;

    const int count = static_cast<int> (row.size());
    const int slotW = std::max (40, area.getWidth() / count);
    for (int i = 0; i < count; ++i)
    {
        auto cell = area.removeFromLeft (slotW).reduced (2, 0);
        row[static_cast<std::size_t> (i)].bounds = cell;
        row[static_cast<std::size_t> (i)].titleLabel->setBounds (cell.removeFromTop (14));
        row[static_cast<std::size_t> (i)].valueLabel->setBounds (cell.removeFromBottom (14));
        row[static_cast<std::size_t> (i)].slider->setBounds (cell.reduced (2, 0));
    }
}

void SampleMasterEditor::resized()
{
    auto area = getLocalBounds().reduced (12);

    auto topBar = area.removeFromTop (28);
    titleLabel.setBounds (topBar.removeFromLeft (130));
    auditionButton->setBounds (topBar.removeFromRight (84));
    topBar.removeFromRight (6);
    clearButton.setBounds (topBar.removeFromRight (64));
    topBar.removeFromRight (6);
    loadButton.setBounds (topBar.removeFromRight (76));
    topBar.removeFromRight (8);
    sampleInfoLabel.setBounds (topBar);

    area.removeFromTop (8);
    scaleBarBounds = area.removeFromTop (38);
    auto scaleRow = scaleBarBounds.reduced (10, 6);
    scaleLockButton.setBounds (scaleRow.removeFromRight (106));
    scaleRow.removeFromRight (6);
    fitScaleButton.setBounds (scaleRow.removeFromRight (94));
    scaleRow.removeFromRight (6);
    autoTuneButton.setBounds (scaleRow.removeFromRight (114));
    scaleRow.removeFromRight (10);
    scaleStatusLabel.setBounds (scaleRow.removeFromLeft (140));
    pitchBadgeLabel.setBounds (scaleRow);

    area.removeFromTop (8);
    waveformView->setBounds (area.removeFromTop (138));

    area.removeFromTop (8);
    auto controlsArea = area;
    const int pitchW = juce::roundToInt (controlsArea.getWidth() * 0.36f);
    const int filterW = 148;
    const int ampW = std::max (200, controlsArea.getWidth() - pitchW - filterW - 16);

    pitchCardBounds = controlsArea.removeFromLeft (pitchW);
    controlsArea.removeFromLeft (8);
    ampCardBounds = controlsArea.removeFromLeft (ampW);
    controlsArea.removeFromLeft (8);
    filterCardBounds = controlsArea;

    // Pitch & Playback card.
    auto pArea = pitchCardBounds.reduced (10, 8);
    pitchSectionLabel.setBounds (pArea.removeFromTop (16));
    pArea.removeFromTop (4);
    auto pToggles = pArea.removeFromTop (24);
    modeBox.setBounds (pToggles.removeFromLeft (106));
    pToggles.removeFromLeft (6);
    loopButton.setBounds (pToggles.removeFromLeft (54));
    pToggles.removeFromLeft (4);
    reverseButton.setBounds (pToggles.removeFromLeft (66));
    pArea.removeFromTop (10);
    layoutKnobRow (pitchKnobs, pArea);

    // Amp & Envelope card.
    auto aArea = ampCardBounds.reduced (10, 8);
    ampSectionLabel.setBounds (aArea.removeFromTop (16));
    aArea.removeFromTop (4);
    adsrView->setBounds (aArea.removeFromTop (58));
    aArea.removeFromTop (6);
    layoutKnobRow (ampKnobs, aArea);

    // Filter card.
    auto fArea = filterCardBounds.reduced (10, 8);
    filterSectionLabel.setBounds (fArea.removeFromTop (16));
    fArea.removeFromTop (4);
    filterButton.setBounds (fArea.removeFromTop (24));
    fArea.removeFromTop (10);
    layoutKnobRow (filterKnobs, fArea);
}

void SampleMasterEditor::refreshSampleUi()
{
    const auto asset = sampleProcessor.currentSample();
    const auto scale = sampleProcessor.projectScale();
    const juce::String scaleName = scaleDisplayName (scale);
    scaleStatusLabel.setText ("Scale: " + scaleName, juce::dontSendNotification);
    scaleLockButton.setButtonText ("Lock: " + scaleName);

    if (asset == nullptr)
    {
        sampleInfoLabel.setText (
            statusMessage.isNotEmpty() ? statusMessage : "No sample loaded",
            juce::dontSendNotification);
        pitchBadgeLabel.setText ("Detected: —", juce::dontSendNotification);
        pitchBadgeLabel.setColour (juce::Label::textColourId, theme::textDim());
        autoTuneButton.setEnabled (false);
        fitScaleButton.setEnabled (false);
        clearButton.setEnabled (false);
    }
    else
    {
        const double seconds = asset->sampleRate > 0.0
            ? static_cast<double> (asset->buffer.getNumSamples()) / asset->sampleRate : 0.0;
        sampleInfoLabel.setText (
            asset->name + "  |  " + juce::String (seconds, 2) + " s  |  "
            + juce::String (asset->sampleRate / 1000.0, 1) + " kHz",
            juce::dontSendNotification);
        clearButton.setEnabled (true);

        if (asset->detectedPitch.valid)
        {
            const juce::String noteText = SampleMasterProcessor::midiNoteName (
                asset->detectedPitch.midiNote);
            const int centsInt = static_cast<int> (std::lround (asset->detectedPitch.cents));
            const juce::String centsText = (centsInt >= 0 ? "+" : "") + juce::String (centsInt) + " ct";
            const bool inScale = sampleProcessor.isDetectedPitchInProjectScale();
            pitchBadgeLabel.setText (
                "Detected: " + noteText + " (" + centsText + ")  •  "
                + (inScale ? "In " + scaleName : "Out of " + scaleName),
                juce::dontSendNotification);
            pitchBadgeLabel.setColour (juce::Label::textColourId,
                                       inScale ? theme::accent() : theme::ThemeColors::solo);
            autoTuneButton.setEnabled (true);
            fitScaleButton.setEnabled (true);
        }
        else
        {
            pitchBadgeLabel.setText ("Detected: Unpitched / Percussive", juce::dontSendNotification);
            pitchBadgeLabel.setColour (juce::Label::textColourId, theme::textDim());
            autoTuneButton.setEnabled (false);
            fitScaleButton.setEnabled (false);
        }
    }

    updateKnobReadouts();
    waveformView->repaint();
    adsrView->repaint();
}

void SampleMasterEditor::updateKnobReadouts()
{
    auto& params = sampleProcessor.getParameters();
    const auto setText = [&] (std::vector<KnobUnit>& list, std::size_t idx, const juce::String& text)
    {
        if (idx < list.size() && list[idx].valueLabel != nullptr)
            list[idx].valueLabel->setText (text, juce::dontSendNotification);
    };

    const int root = static_cast<int> (std::lround (params.getRawParameterValue ("root_note")->load()));
    const int transp = static_cast<int> (std::lround (params.getRawParameterValue ("transpose")->load()));
    const float fine = params.getRawParameterValue ("fine_cents")->load();
    const float glide = params.getRawParameterValue ("glide_ms")->load();
    setText (pitchKnobs, 0, SampleMasterProcessor::midiNoteName (root));
    setText (pitchKnobs, 1, (transp > 0 ? "+" : "") + juce::String (transp) + " st");
    setText (pitchKnobs, 2, (fine > 0.0f ? "+" : "") + juce::String (fine, 0) + " ct");
    setText (pitchKnobs, 3, juce::String (glide, 0) + " ms");

    const float gainDb = params.getRawParameterValue ("gain_db")->load();
    const float pan = params.getRawParameterValue ("pan")->load();
    const float vel = params.getRawParameterValue ("vel_sens")->load();
    const float atk = params.getRawParameterValue ("attack_ms")->load();
    const float dec = params.getRawParameterValue ("decay_ms")->load();
    const float sus = params.getRawParameterValue ("sustain")->load();
    const float rel = params.getRawParameterValue ("release_ms")->load();
    setText (ampKnobs, 0, (gainDb > 0.0f ? "+" : "") + juce::String (gainDb, 1) + " dB");
    setText (ampKnobs, 1, std::abs (pan) < 0.02f ? "C"
                                                 : (pan < 0.0f ? juce::String (-pan * 100.0f, 0) + "L"
                                                               : juce::String (pan * 100.0f, 0) + "R"));
    setText (ampKnobs, 2, juce::String (vel * 100.0f, 0) + "%");
    setText (ampKnobs, 3, atk >= 1000.0f ? juce::String (atk / 1000.0f, 2) + " s"
                                         : juce::String (atk, 0) + " ms");
    setText (ampKnobs, 4, dec >= 1000.0f ? juce::String (dec / 1000.0f, 2) + " s"
                                         : juce::String (dec, 0) + " ms");
    setText (ampKnobs, 5, juce::String (sus * 100.0f, 0) + "%");
    setText (ampKnobs, 6, rel >= 1000.0f ? juce::String (rel / 1000.0f, 2) + " s"
                                         : juce::String (rel, 0) + " ms");

    const float cutoff = params.getRawParameterValue ("filter_cutoff")->load();
    const float res = params.getRawParameterValue ("filter_res")->load();
    setText (filterKnobs, 0, cutoff >= 1000.0f ? juce::String (cutoff / 1000.0f, 2) + " kHz"
                                               : juce::String (cutoff, 0) + " Hz");
    setText (filterKnobs, 1, juce::String (res, 2));
}

void SampleMasterEditor::openSampleChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Load Audio Sample", juce::File(), "*.wav;*.wave;*.aif;*.aiff;*.flac;*.ogg");
    const juce::Component::SafePointer<SampleMasterEditor> safeThis (this);
    fileChooser->launchAsync (
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safeThis] (const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;
            const auto file = chooser.getResult();
            if (file.existsAsFile())
                safeThis->loadSampleFile (file);
        });
}

void SampleMasterEditor::loadSampleFile (const juce::File& file)
{
    juce::String error;
    if (sampleProcessor.loadSampleFromFile (file, error))
    {
        statusMessage = file.getFileName() + " loaded.";
        if (const auto asset = sampleProcessor.currentSample();
            asset != nullptr && asset->detectedPitch.valid)
        {
            sampleProcessor.autoTuneRootToDetectedPitch();
        }
    }
    else
    {
        statusMessage = error;
    }
    refreshSampleUi();
}

void SampleMasterEditor::timerCallback()
{
    refreshSampleUi();
}

bool SampleMasterEditor::isInterestedInDragSource (const SourceDetails& details)
{
    const auto file = audioFileFromDrag (details.description);
    return file.existsAsFile() && SampleMasterProcessor::sampleFileLoadError (file).isEmpty();
}

void SampleMasterEditor::itemDragEnter (const SourceDetails&)
{
    dragHovering = true;
    repaint();
}

void SampleMasterEditor::itemDragExit (const SourceDetails&)
{
    dragHovering = false;
    repaint();
}

void SampleMasterEditor::itemDropped (const SourceDetails& details)
{
    dragHovering = false;
    const auto file = audioFileFromDrag (details.description);
    if (file.existsAsFile())
        loadSampleFile (file);
    repaint();
}

bool SampleMasterEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1
        && SampleMasterProcessor::sampleFileLoadError (juce::File (files[0])).isEmpty();
}

void SampleMasterEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    dragHovering = true;
    repaint();
}

void SampleMasterEditor::fileDragExit (const juce::StringArray&)
{
    dragHovering = false;
    repaint();
}

void SampleMasterEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragHovering = false;
    if (files.size() == 1)
        loadSampleFile (juce::File (files[0]));
    repaint();
}

bool SampleMasterEditor::dropSampleAtScreenPosition (
    const juce::File& file, juce::Point<int> screenPosition)
{
    dragHovering = false;
    if (! isShowing() || SampleMasterProcessor::sampleFileLoadError (file).isNotEmpty())
    {
        repaint();
        return false;
    }
    const auto local = getLocalPoint (nullptr, screenPosition);
    if (! getLocalBounds().contains (local))
    {
        repaint();
        return false;
    }
    loadSampleFile (file);
    repaint();
    return true;
}

bool SampleMasterEditor::previewSampleDropAtScreenPosition (
    const juce::File& file, juce::Point<int> screenPosition)
{
    const bool hit = isShowing()
        && SampleMasterProcessor::sampleFileLoadError (file).isEmpty()
        && getLocalBounds().contains (getLocalPoint (nullptr, screenPosition));
    if (dragHovering != hit)
    {
        dragHovering = hit;
        repaint();
    }
    return hit;
}

void SampleMasterEditor::clearDropPreview()
{
    if (dragHovering)
    {
        dragHovering = false;
        repaint();
    }
}
