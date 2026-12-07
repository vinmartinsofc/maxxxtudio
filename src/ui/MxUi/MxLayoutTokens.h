#pragma once

namespace mx
{
enum class MxSizeClass
{
    S,
    M,
    L
};

enum class MxPluginKnobSize
{
    Main,
    Secondary
};

struct MxLayoutTokens final
{
    static constexpr int mainKnob = 48;
    static constexpr int secondaryKnob = 36;
    static constexpr int outerMargin = 12;
    static constexpr int gap = 8;
    static constexpr int groupGap = 12;
    static constexpr int controlHeight = 24;
    static constexpr int groupLabelHeight = 12;
    static constexpr int headerHeight = 28;
    static constexpr int footerHeight = 32;
    static constexpr int tabButtonHeight = 24;
    static constexpr int meterWidth = 9;
    static constexpr int knobCellWidth = 72;
    static constexpr int maxKnobGap = 100;
    static constexpr int maximumMainKnobs = 6;
    static constexpr int inputMeterStripWidth = 48;
    static constexpr int outputMeterStripWidth = 72;
    static constexpr int stereoMeterGap = 8;
    static constexpr int meterCaptionWidth = 16;
    static constexpr int meterCaptionHeight = 12;
    static constexpr int meterStatusHeight = 12;
    static constexpr int stereoMeterStripWidth =
        meterCaptionWidth * 2 + stereoMeterGap;
    static constexpr int displayInset = 12;
    static constexpr int displayTapLaneGap = 8;
    static constexpr int displayTapMaxRepeats = 8;
    static constexpr double displayTapMinTimelineMilliseconds = 1000.0;
    static constexpr float displayTapDotRadius = 3.0f;
    static constexpr float displayTapHeightFraction = 0.72f;
    static constexpr float displayTapBaselineWidth = 1.0f;
    static constexpr float displayTapLineWidth = 1.5f;
    static constexpr float displayTapLabelFontSize = 10.0f;
    static constexpr int transferCurveInsetX = 18;
    static constexpr int transferCurveInsetY = 14;
    static constexpr int transferCurveLabelHeight = 13;
    static constexpr int transferCurveOutputLabelWidth = 55;
    static constexpr int presetSelectorWidth = 108;
    static constexpr int resetButtonWidth = 44;
    static constexpr int headerWideActionWidth = 64;
    static constexpr int choiceLabelWidth = 88;
    static constexpr int compactChoiceWidth = 72;
    static constexpr int displayControlColumnWidth = 240;
    static constexpr int bpmValueFieldWidth = 56;
    static constexpr int filterToggleWidth = 108;
    static constexpr int bottomColorControlWidth = 196;
    static constexpr int bottomToggleWidth = 108;
    static constexpr int headerTitleHeight = 16;
    static constexpr int headerSubtitleHeight = 12;
    static constexpr float labelFontSize = 11.0f;
    static constexpr float valueFontSize = 10.0f;
    static constexpr float headerTitleFontSize = 14.0f;
    static constexpr float headerSubtitleFontSize = 9.0f;
    static constexpr float transferCurveLabelFontSize = 8.5f;
    static constexpr float transferCurveReferenceStroke = 1.0f;
    static constexpr float transferCurveGlowStroke = 4.0f;
    static constexpr float transferCurveStroke = 1.8f;
    static constexpr float pluginKnobVisualScale = 1.10f;
    static constexpr int pluginKnobLabelHeight = 14;
    static constexpr int pluginKnobValueHeight = 14;
    static constexpr const char* labelFontFamily = "Inter";
    static constexpr const char* valueFontFamily = "JetBrains Mono";

    static constexpr int knobDiameter (MxPluginKnobSize size) noexcept
    {
        return size == MxPluginKnobSize::Main ? mainKnob : secondaryKnob;
    }

    static constexpr int sizeClassWidth (MxSizeClass size) noexcept
    {
        switch (size)
        {
            case MxSizeClass::S: return 520;
            case MxSizeClass::M: return 640;
            case MxSizeClass::L: return 760;
        }

        return 640;
    }

    static constexpr int sizeClassHeight (MxSizeClass size) noexcept
    {
        switch (size)
        {
            case MxSizeClass::S: return 300;
            case MxSizeClass::M: return 360;
            case MxSizeClass::L: return 440;
        }

        return 360;
    }

    static constexpr int displayHeight (MxSizeClass size) noexcept
    {
        switch (size)
        {
            case MxSizeClass::S: return 0;
            case MxSizeClass::M: return 120;
            case MxSizeClass::L: return 180;
        }

        return 0;
    }
};
}
