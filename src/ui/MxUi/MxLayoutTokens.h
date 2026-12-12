#pragma once

#include "Fonts.h"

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
    Hero,
    Main,
    Secondary
};

struct MxLayoutTokens final
{
    static constexpr int mainKnob = 48;
    static constexpr int heroKnob = 72;
    static constexpr int secondaryKnob = 36;
    static constexpr int chainSizeSWidth = 560;
    static constexpr int chainSizeSHeight = 380;
    static constexpr int chainSizeMWidth = 600;
    static constexpr int chainSizeMHeight = 400;
    static constexpr int chainSizeLWidth = 640;
    static constexpr int chainSizeLHeight = 420;
    static constexpr int chainWindowMinWidth = chainSizeSWidth;
    static constexpr int chainWindowMinHeight = chainSizeSHeight;
    static constexpr int chainWindowMaxWidth = chainSizeLWidth;
    static constexpr int chainWindowMaxHeight = chainSizeLHeight;
    static constexpr int chainDisplayHeightS = 112;
    static constexpr int chainDisplayHeightM = 128;
    static constexpr int chainDisplayHeightL = 144;
    static constexpr int chainBypassToggleWidth = 96;
    static constexpr int chainSnapToggleWidth = 80;
    static constexpr int chainMeterColumns = 3;
    static constexpr int chainMeterColumnGap = 8;
    static constexpr int chainActionButtonMinimumWidth = 56;
    static constexpr int chainCurveSampleCount = 256;
    static constexpr int curvePlotInsetX = 6;
    static constexpr int curvePlotInsetY = 5;
    static constexpr int chorusSizeSWidth = 420;
    static constexpr int chorusSizeSHeight = 280;
    static constexpr int chorusSizeMWidth = 460;
    static constexpr int chorusSizeMHeight = 300;
    static constexpr int chorusSizeLWidth = 520;
    static constexpr int chorusSizeLHeight = 320;
    static constexpr int chorusCompactDisplayHeight = 40;
    static constexpr int chorusMediumDisplayHeight = 48;
    static constexpr int chorusLargeDisplayHeight = 64;
    static constexpr int chorusControlInsetX = 4;
    static constexpr int chorusBypassToggleWidth = 96;
    static constexpr int chorusWaveSampleCount = 128;
    static constexpr float chorusPrimaryWaveAmplitude = 0.34f;
    static constexpr float chorusSecondaryWaveAmplitude = 0.22f;
    static constexpr float chorusSecondaryWavePhase = 0.25f;
    static constexpr float chorusSecondaryWaveOpacity = 0.38f;
    static constexpr int filterSizeSWidth = 800;
    static constexpr int filterSizeSHeight = 520;
    static constexpr int filterSizeMWidth = 880;
    static constexpr int filterSizeMHeight = 560;
    static constexpr int filterSizeLWidth = 960;
    static constexpr int filterSizeLHeight = 600;
    static constexpr int filterDisplayHeightS = 112;
    static constexpr int filterDisplayHeightM = 136;
    static constexpr int filterDisplayHeightL = 160;
    static constexpr int filterMinimumDisplayHeight = 96;
    static constexpr int filterMinimumModulationContentHeight = 290;
    static constexpr int filterPanelContentVerticalInsets = 48;
    static constexpr int filterMinimumBodyHeight =
        filterMinimumModulationContentHeight + filterPanelContentVerticalInsets;
    static constexpr float filterBandPanelWidthRatio = 0.21f;
    static constexpr float filterMainPanelWidthRatio = 0.34f;
    static constexpr int filterPanelGap = 8;
    static constexpr int filterBandTabWidth = 28;
    static constexpr int filterBandTabHeight = 28;
    static constexpr int filterBandTabGap = 4;
    static constexpr int filterHeroKnobVisualWidth = 79;
    static constexpr int filterEnableToggleWidth = 76;
    static constexpr int filterRoutingControlWidth = 96;
    static constexpr int filterRoutingControlHeight = 32;
    static constexpr int filterRoutingDisplayGap = 4;
    static constexpr int filterRoutingInsetX = 8;
    static constexpr int filterRoutingInsetY = 4;
    static constexpr int filterRoutingTerminalInset = 4;
    static constexpr int filterRoutingTerminalLength = 4;
    static constexpr int filterRoutingBranchInset = 4;
    static constexpr int filterRoutingBranchCount = 4;
    static constexpr float filterRoutingNodeRadius = 4.0f;
    static constexpr float filterRoutingStroke = 1.2f;
    static constexpr float filterRoutingLineOpacity = 0.7f;
    static constexpr float filterGraphLeftInset = 12.0f;
    static constexpr float filterGraphRightInset = 18.0f;
    static constexpr int filterGraphTopInset = 8;
    static constexpr int filterGraphBottomLabelInset = 16;
    static constexpr int filterGraphLabelGap = 2;
    static constexpr int filterGraphLabelHeight = 14;
    static constexpr int filterGraphFrequencyLabelWidth = 36;
    static constexpr int filterGraphFrequencyLabelOffset = 18;
    static constexpr int filterGraphSampleCount = 512;
    static constexpr int filterGraphFrequencyMarkCount = 10;
    static constexpr int filterGraphDbMarkCount = 5;
    static constexpr float filterGraphMajorGridOpacity = 0.34f;
    static constexpr float filterGraphMinorGridOpacity = 0.20f;
    static constexpr float filterGraphSpectrumOpacity = 0.34f;
    static constexpr float filterGraphInactiveBandOpacity = 0.30f;
    static constexpr float filterGraphCombinedCurveOpacity = 0.65f;
    static constexpr float filterGraphSelectedGlowOpacity = 0.24f;
    static constexpr float filterGraphModulationFillOpacity = 0.12f;
    static constexpr float filterGraphModulationOutlineOpacity = 0.60f;
    static constexpr float filterGraphMaxModulationOctaves = 8.0f;
    static constexpr float filterGraphModulationWidthPerOctave = 0.035f;
    static constexpr float filterGraphMaxModulationWidth = 0.16f;
    static constexpr float filterGraphNodeRadius = 4.5f;
    static constexpr float filterGraphSelectedNodeRadius = 6.0f;
    static constexpr float filterGraphNodeGlowRadius = 10.0f;
    static constexpr float filterGraphNodeGlowOpacity = 0.30f;
    static constexpr float filterGraphNodeStroke = 1.0f;
    static constexpr float filterGraphCurveStroke = 1.8f;
    static constexpr float filterGraphHitRadius = 18.0f;
    static constexpr float filterGraphMinWidth = 30.0f;
    static constexpr float filterGraphMinHeight = 25.0f;
    static constexpr int filterBandSectionLabelHeight = 14;
    static constexpr int filterControlRowGap = 8;
    static constexpr int filterModulationLabelHeight = 14;
    static constexpr int filterModulationSectionGap = 4;
    static constexpr int filterEnvelopeKnobGap = 6;
    static constexpr int filterDivisionLabelHeight = 14;
    static constexpr int filterModulationControlGap = 4;
    static constexpr int filterModulationSyncWidth = 88;
    static constexpr int filterModulationDivisionWidth = 112;
    static constexpr float filterGraphLabelFontSize = Fonts::TextTokens::minimumText;
    static constexpr int demoViewLabelWidth = 44;
    static constexpr int demoViewSelectorWidth = 150;
    static constexpr int demoSizeButtonWidth = 30;
    static constexpr int demoThemeDarkButtonWidth = 54;
    static constexpr int demoThemeSilverButtonWidth = 64;
    static constexpr int outerMargin = 12;
    static constexpr int gap = 8;
    static constexpr int groupGap = 12;
    static constexpr int controlHeight = 24;
    static constexpr int groupLabelHeight = 12;
    static constexpr int controlLabelHeight = 14;
    static constexpr int headerHeight = 28;
    static constexpr int filterShellVerticalChrome =
        outerMargin * 2 + headerHeight + gap * 2;
    static constexpr int footerHeight = 32;
    static constexpr int tabButtonHeight = 24;
    static constexpr int pluginMainAreaHeight = 190;
    static constexpr int pluginSecondaryAreaHeight = 170;
    static constexpr int compactKnobCellWidth = 56;
    static constexpr int compactControlCellWidth = 60;
    static constexpr int secondaryChoiceCellWidth = 120;
    static constexpr int savedPatternSelectorWidth = 166;
    static constexpr int primeToggleWidth = 80;
    static constexpr int mainKnobCellWidth = 58;
    static constexpr int mainRightInputOutputCellWidth = 60;
    static constexpr int mainRightSaturationCellWidth = 68;
    static constexpr int mainCenterSelectorLabelWidth = 76;
    static constexpr int mainCenterComboWidth = 132;
    static constexpr int mainBpmLabelWidth = 32;
    static constexpr int mainCenterGroupGap = gap;
    static constexpr int mainKnobColumnGap = gap / 4;
    static constexpr int compactMeterColumnGap = gap / 4;
    static constexpr int wideToggleWidth = 144;
    static constexpr int meterWidth = 9;
    static constexpr int knobCellWidth = 72;
    static constexpr int maxKnobGap = 100;
    static constexpr int maximumMainKnobs = 6;
    static constexpr int inputMeterStripWidth = 48;
    static constexpr int outputMeterStripWidth = 72;
    static constexpr int stereoMeterGap = 8;
    static constexpr int meterCaptionWidth = 16;
    static constexpr int valuePillTextPadding = 6;
    static constexpr int compactStereoMeterWidth = meterWidth * 2 + compactMeterColumnGap;
    static constexpr int mainKnobGroupWidth =
        mainKnobCellWidth * 3 + primeToggleWidth + mainKnobColumnGap * 3;
    static constexpr int mainCenterGroupWidth =
        mainCenterSelectorLabelWidth + gap + mainCenterComboWidth;
    static constexpr int mainRightGroupWidth =
        mainRightInputOutputCellWidth * 2 + mainRightSaturationCellWidth
        + compactStereoMeterWidth * 2 + gap / 2 * 4;
    static constexpr int meterCaptionHeight = 12;
    static constexpr int meterStatusHeight = 12;
    static constexpr int stereoMeterStripWidth =
        meterCaptionWidth * 2 + stereoMeterGap;
    static constexpr int displayInset = 12;
    static constexpr int displayTapLaneGap = 8;
    static constexpr int displayTapMaxRepeats = 8;
    static constexpr int displayTapHitRadius = 15;
    static constexpr double displayTapMinTimelineMilliseconds = 1000.0;
    static constexpr float displayTapDotRadius = 3.0f;
    static constexpr float displayCornerRadius = 7.0f;
    static constexpr float displayBorderStroke = 1.0f;
    static constexpr float displayTapHeightFraction = 0.72f;
    static constexpr float displayTapBaselineWidth = 1.0f;
    static constexpr float displayTapLineWidth = 1.5f;
    static constexpr float curveNodeRadius = 4.0f;
    static constexpr float curveNodeGlowRadius = 8.0f;
    static constexpr float curveNodeBorderWidth = 1.0f;
    static constexpr float curvePlayheadGlowWidth = 4.0f;
    static constexpr float curvePlayheadStroke = 1.5f;
    static constexpr float knobOriginMarkerRadius = 2.0f;
    static constexpr float knobOriginMarkerGlowRadius = 4.0f;
    static constexpr float displayTapLabelFontSize = Fonts::TextTokens::secondaryText;
    static constexpr int transferCurveInsetX = 18;
    static constexpr int transferCurveInsetY = 14;
    static constexpr int transferCurveLabelHeight = 13;
    static constexpr int transferCurveOutputLabelWidth = 55;
    static constexpr int presetSelectorWidth = 108;
    static constexpr int presetSelectorMaxWidth = 240;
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
    static constexpr float labelFontSize = Fonts::TextTokens::controlLabel;
    static constexpr float valueFontSize = 12.0f;
    static constexpr float headerTitleFontSize = 14.0f;
    static constexpr float headerSubtitleFontSize = Fonts::TextTokens::secondaryText;
    static constexpr float transferCurveLabelFontSize = Fonts::TextTokens::minimumText;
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
        switch (size)
        {
            case MxPluginKnobSize::Hero: return heroKnob;
            case MxPluginKnobSize::Main: return mainKnob;
            case MxPluginKnobSize::Secondary: return secondaryKnob;
        }

        return mainKnob;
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

    static constexpr int filterWidth (MxSizeClass size) noexcept
    {
        switch (size)
        {
            case MxSizeClass::S: return filterSizeSWidth;
            case MxSizeClass::M: return filterSizeMWidth;
            case MxSizeClass::L: return filterSizeLWidth;
        }

        return filterSizeMWidth;
    }

    static constexpr int filterHeight (MxSizeClass size) noexcept
    {
        switch (size)
        {
            case MxSizeClass::S: return filterSizeSHeight;
            case MxSizeClass::M: return filterSizeMHeight;
            case MxSizeClass::L: return filterSizeLHeight;
        }

        return filterSizeMHeight;
    }

    static constexpr int filterDisplayHeight (MxSizeClass size) noexcept
    {
        switch (size)
        {
            case MxSizeClass::S: return filterDisplayHeightS;
            case MxSizeClass::M: return filterDisplayHeightM;
            case MxSizeClass::L: return filterDisplayHeightL;
        }

        return filterDisplayHeightM;
    }
};
}
