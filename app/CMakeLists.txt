set(MAXXXTUDIO_APP_ICON_ARGS)
if(NOT WIN32)
    list(APPEND MAXXXTUDIO_APP_ICON_ARGS
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/maxxx-tudio.png"
        ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/maxxx-tudio.png")
endif()

juce_add_gui_app(MaXXXtudio
    PRODUCT_NAME "MaXXXtudio"
    COMPANY_NAME "rjc"
    ${MAXXXTUDIO_APP_ICON_ARGS}
    VERSION ${PROJECT_VERSION})

option(MAXXXTUDIO_ICON_PREVIEW "Build the toolbar icon preview window" OFF)
option(MAXXXTUDIO_COMP_STAGE2A_UI "Enable the Comp Master Stage 2a display" ON)
option(MAXXXTUDIO_COMP_STAGE2B_CURVE_UI "Enable the Comp Master transfer curve" ON)
option(MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI "Enable the Comp Master GR history" ON)
option(MAXXXTUDIO_REVERB_STAGE3_UI "Enable the Reverb Master Stage 3 display" ON)
option(MAXXXTUDIO_EQ_STAGE4_UI "Enable the EQ Master Stage 4 analyzer display" ON)
if(MAXXXTUDIO_COMP_STAGE2A_UI)
    set(MAXXXTUDIO_COMP_STAGE2A_UI_VALUE 1)
else()
    set(MAXXXTUDIO_COMP_STAGE2A_UI_VALUE 0)
endif()
if(MAXXXTUDIO_COMP_STAGE2B_CURVE_UI)
    set(MAXXXTUDIO_COMP_STAGE2B_CURVE_UI_VALUE 1)
else()
    set(MAXXXTUDIO_COMP_STAGE2B_CURVE_UI_VALUE 0)
endif()
if(MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI)
    set(MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI_VALUE 1)
else()
    set(MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI_VALUE 0)
endif()
if(MAXXXTUDIO_REVERB_STAGE3_UI)
    set(MAXXXTUDIO_REVERB_STAGE3_UI_VALUE 1)
else()
    set(MAXXXTUDIO_REVERB_STAGE3_UI_VALUE 0)
endif()
if(MAXXXTUDIO_EQ_STAGE4_UI)
    set(MAXXXTUDIO_EQ_STAGE4_UI_VALUE 1)
else()
    set(MAXXXTUDIO_EQ_STAGE4_UI_VALUE 0)
endif()

if(WIN32)
    configure_file (MaXXXtudioIcon.rc.in
                    "${CMAKE_CURRENT_BINARY_DIR}/MaXXXtudioIcon.rc" @ONLY)
    target_sources (MaXXXtudio PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/MaXXXtudioIcon.rc")
endif()

file(GLOB_RECURSE MAXXXTUDIO_ICON_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/*.svg")
list(APPEND MAXXXTUDIO_ICON_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/maxxx-tudio.png")
juce_add_binary_data(MaXXXtudioIcons SOURCES ${MAXXXTUDIO_ICON_FILES})

set(MAXXXTUDIO_FONT_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-Regular.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-Medium.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-SemiBold.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-Bold.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/JetBrainsMono-Medium.ttf")

set(MAXXXTUDIO_FONT_FILES_AVAILABLE TRUE)
foreach(font_file IN LISTS MAXXXTUDIO_FONT_FILES)
    if(NOT EXISTS "${font_file}")
        set(MAXXXTUDIO_FONT_FILES_AVAILABLE FALSE)
        break()
    endif()
endforeach()

add_library(MaXXXtudioTypography STATIC Fonts.cpp)
target_include_directories(MaXXXtudioTypography PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(MaXXXtudioTypography PUBLIC juce::juce_graphics)

if(MAXXXTUDIO_FONT_FILES_AVAILABLE)
    juce_add_binary_data(MaXXXtudioFonts SOURCES ${MAXXXTUDIO_FONT_FILES})
    target_link_libraries(MaXXXtudioTypography PRIVATE MaXXXtudioFonts)
    target_compile_definitions(MaXXXtudioTypography PRIVATE MAXXXTUDIO_EMBEDDED_FONTS=1)
else()
    target_compile_definitions(MaXXXtudioTypography PRIVATE MAXXXTUDIO_EMBEDDED_FONTS=0)
    message(STATUS
        "Embedded font files are missing; MaXXXtudio will use JUCE defaults until they are added.")
endif()

set(MAXXXTUDIO_UI_ASSET_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/presets/eq_master_presets.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/button_face.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/knob_cap_dark.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/knob_face_bright.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/led_off_dark.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/led_on_dark.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/panel_dark_2.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/section_graphite.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/panel_dark_seamless.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/section_graphite_seamless.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_backplate_36.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_backplate_36_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_backplate_48.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_backplate_48_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_backplate_72.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_backplate_72_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_cap_nopointer_36.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_cap_nopointer_36_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_cap_nopointer_48.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_cap_nopointer_48_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_cap_nopointer_72.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/knobs/knob_cap_nopointer_72_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/surfaces/carbon_weave_512.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/surfaces/panel_card_9slice.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/surfaces/panel_card_9slice_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/meters/meter_fill_lava_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/meters/meter_well_bg_2x.png")
list(APPEND MAXXXTUDIO_UI_ASSET_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_empty.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_empty_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_loaded.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_loaded_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_hover.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_hover_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_selected.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_selected_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_pressed.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_pressed_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_selected_rim_mask.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_selected_rim_mask_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_led_mask.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/pads/pad_led_mask_2x.png")
list(APPEND MAXXXTUDIO_UI_ASSET_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/dropdowns/dropdown_bg_normal.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/dropdowns/dropdown_bg_normal_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/dropdowns/dropdown_bg_hover.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/dropdowns/dropdown_bg_hover_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/buttons/push_btn_small_normal.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/buttons/push_btn_small_normal_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/buttons/push_btn_small_hover.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/buttons/push_btn_small_hover_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/buttons/push_btn_small_active.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/buttons/push_btn_small_active_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/buttons/push_btn_small_disabled.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/buttons/push_btn_small_disabled_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/toggles/pill_toggle_off.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/toggles/pill_toggle_off_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/toggles/pill_toggle_on.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/toggles/pill_toggle_on_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/toggles/mode_pill_inactive.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/toggles/mode_pill_inactive_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/toggles/mode_pill_active.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/toggles/mode_pill_active_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_bar_bg.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_bar_bg_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_item_inactive.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_item_inactive_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_item_hover.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_item_hover_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_item_active.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_item_active_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_item_disabled.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/tabs/tab_item_disabled_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/meters_displays/meter_scale_db.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/meters_displays/meter_scale_db_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/meters_displays/display_screen_frame.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/meters_displays/display_screen_frame_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/surfaces/header_bar_bg.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/surfaces/header_bar_bg_2x.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/meters_displays/meter_well_bg.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/meters_displays/meter_fill_lava.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_prev_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_prev_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_next_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_next_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_link_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_link_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_settings_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_settings_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_select_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_select_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_magnet_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_magnet_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_point_to_point_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_point_to_point_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_curve_linear_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_curve_linear_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_curve_smooth_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_curve_smooth_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_curve_scurve_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_curve_scurve_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_grid_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_grid_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_undo_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_undo_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_redo_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_redo_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_trash_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_trash_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_power_20.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_power_24.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_eq_bell.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_eq_highshelf.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_eq_lowshelf.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_lfo_saw.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_lfo_sine.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_lfo_square.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_lfo_triangle.svg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/lava/icons/icon_stereo_width.svg")
juce_add_binary_data(MxUiAssets
    NAMESPACE MxUiBinaryData
    HEADER_NAME MxUiBinaryData.h
    SOURCES ${MAXXXTUDIO_UI_ASSET_FILES})

add_library(MxUi STATIC
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxAssets.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxEqBandButtonAccent.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxEqSpectrum.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxButton.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxBipolarMeter.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxDynamicRangeMeter.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxCheckBox.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxCard.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxCompCurve.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxComboBox.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxGlassDisplay.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxGrMeter.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxGrHistory.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxGrRing.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxKnob.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxLavaKnobControl.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxKnobRow.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxLookAndFeel.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxMeterBar.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxMetalPlate.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxMeter.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxPanel.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxPluginShell.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxPresetBar.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxPresetController.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxPresetManager.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxReverbDecay.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxLevelMeters.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxSkin.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxSkinManager.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxTabBar.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxToggle.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxValuePill.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxVuMeter.cpp"
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi/MxValueField.cpp")
target_include_directories(MxUi
    PUBLIC
        "${PROJECT_SOURCE_DIR}/src/ui/MxUi"
        "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(MxUi
    PUBLIC
        juce::juce_audio_processors
        juce::juce_gui_basics
        MaXXXtudioTypography
    PRIVATE
        MxUiAssets
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

target_sources(MaXXXtudio PRIVATE
    Main.cpp
    Icons.cpp
    IconActionButton.cpp
    AppModalDialog.cpp
    AudioExportDialog.cpp
    ProjectModel.cpp
    ArrangementView.cpp
    DeviceView.cpp
    AudioEngine.cpp
    RemotePluginProcessor.cpp
    DrumRackProcessor.cpp
    DrumRackEditor.cpp
    NativeEffectProcessors.cpp
    CompStage2aDisplay.cpp
    ChainMasterProcessor.cpp
    ChainMasterEditor.cpp
    ChorusMasterProcessor.cpp
    ChorusMasterEditor.cpp
    DelayMasterEditor.cpp
    DelayMasterProcessor.cpp
    HarmonicMasterEditor.cpp
    HarmonicMasterProcessor.cpp
    EchoMasterEditor.cpp
    EchoMasterProcessor.cpp
    ReverbMasterEditor.cpp
    ReverbMasterProcessor.cpp
    FilterMasterEditor.cpp
    FilterMasterProcessor.cpp
    MeterMasterEditor.cpp
    MeterMasterProcessor.cpp
    ScopeMasterProcessor.cpp
    OptionsWindow.cpp
    AudioClipEditor.cpp
    ReferenceMasterWindow.cpp
    ThemeKnobSlider.cpp
    StereoLevelMeter.cpp
    AudioFileBrowser.cpp
    PluginScanner.cpp
    BrowserPanel.cpp
    TransportBar.cpp
    ToolbarIconButton.cpp
    Theme.cpp
    ThemeBackground.cpp
    TaskRegistry.cpp
    ActivityIndicator.cpp
    TaskStatusBar.cpp
    RollModel.cpp
    PianoRollEditor.cpp
    MainComponent.cpp
    ProjectFile.cpp
    MidiClipExporter.cpp
    GrooveLibrary.cpp
    GrooveBrowser.cpp)

if(MAXXXTUDIO_ICON_PREVIEW)
    target_sources(MaXXXtudio PRIVATE IconsPreview.cpp)
    target_compile_definitions(MaXXXtudio PRIVATE MAXXXTUDIO_ICON_PREVIEW=1)
endif()

target_compile_definitions(MaXXXtudio PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_WIN_PER_MONITOR_DPI_AWARE=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MaXXXtudio,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MaXXXtudio,JUCE_VERSION>")

target_link_libraries(MaXXXtudio
    PRIVATE
        roll_core
        shine
        MaXXXtudioIcons
        MaXXXtudioTypography
        MxUi
        juce::juce_data_structures
        juce::juce_audio_utils
        juce::juce_audio_devices
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_basics
    PRIVATE
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_link_options(MaXXXtudio PRIVATE
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/MaXXXtudio.manifest")
endif()

juce_add_gui_app(MaXXXtudioPluginWorker
    PRODUCT_NAME "MaXXXtudio Plugin Worker"
    COMPANY_NAME "rjc"
    VERSION ${PROJECT_VERSION})

target_sources(MaXXXtudioPluginWorker PRIVATE
    PluginWorkerMain.cpp
    PluginWorkerRuntime.cpp
    PluginScanRuntime.cpp)
target_include_directories(MaXXXtudioPluginWorker PRIVATE
    "${PROJECT_SOURCE_DIR}/src/ui/MxUi")

if(WIN32)
    target_sources(MaXXXtudioPluginWorker PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/MaXXXtudioIcon.rc")
endif()

target_compile_definitions(MaXXXtudioPluginWorker PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_WIN_PER_MONITOR_DPI_AWARE=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MaXXXtudioPluginWorker,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MaXXXtudioPluginWorker,JUCE_VERSION>")

target_link_libraries(MaXXXtudioPluginWorker
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_devices
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_link_options(MaXXXtudioPluginWorker PRIVATE
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/MaXXXtudio.manifest")
endif()

set_target_properties(MaXXXtudioPluginWorker PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app/MaXXXtudio_artefacts/$<CONFIG>")

if(UNIX AND NOT APPLE)
    configure_file(MaXXXtudio.desktop.in
                   "${CMAKE_CURRENT_BINARY_DIR}/MaXXXtudio.desktop" @ONLY)
    install(TARGETS MaXXXtudio MaXXXtudioPluginWorker
            RUNTIME DESTINATION bin COMPONENT Runtime)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/MaXXXtudio.desktop"
            DESTINATION share/applications COMPONENT Runtime)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/maxxx-tudio.png"
            DESTINATION share/icons/hicolor/256x256/apps COMPONENT Runtime)
endif()

target_compile_definitions(MaXXXtudio PRIVATE
    MAXXXTUDIO_COMP_STAGE2A_UI=${MAXXXTUDIO_COMP_STAGE2A_UI_VALUE}
    MAXXXTUDIO_COMP_STAGE2B_CURVE_UI=${MAXXXTUDIO_COMP_STAGE2B_CURVE_UI_VALUE}
    MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI=${MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI_VALUE}
    MAXXXTUDIO_REVERB_STAGE3_UI=${MAXXXTUDIO_REVERB_STAGE3_UI_VALUE}
    MAXXXTUDIO_EQ_STAGE4_UI=${MAXXXTUDIO_EQ_STAGE4_UI_VALUE}
    MAXXXTUDIO_PLUGIN_WORKER_PATH="$<TARGET_FILE:MaXXXtudioPluginWorker>")

if(WIN32)
    target_link_libraries(MaXXXtudio PRIVATE shell32)
endif()

if(ROLL_BUILD_TESTS)
    add_executable(piano_roll_tests
        ../tests/PianoRollTests.cpp
        Icons.cpp
        PianoRollEditor.cpp
        RollModel.cpp)
    target_include_directories(piano_roll_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        "${PROJECT_SOURCE_DIR}/src/ui/MxUi")
    target_compile_definitions(piano_roll_tests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(piano_roll_tests
        PRIVATE
            roll_core
            Catch2::Catch2WithMain
            MaXXXtudioIcons
            MaXXXtudioTypography
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME PianoRollTests COMMAND piano_roll_tests)

    add_executable(project_model_tests
        ../tests/ProjectModelTests.cpp
        ProjectModel.cpp)
    target_include_directories(project_model_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(project_model_tests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(project_model_tests
        PRIVATE
            roll_core
            Catch2::Catch2WithMain
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME ProjectModelTests COMMAND project_model_tests)

    add_executable(task_registry_tests
        ../tests/TaskRegistryTests.cpp
        ActivityIndicator.cpp
        DeviceView.cpp
        IconActionButton.cpp
        Icons.cpp
        TaskRegistry.cpp)
    target_include_directories(task_registry_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        "${PROJECT_SOURCE_DIR}/src/ui/MxUi")
    target_compile_definitions(task_registry_tests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(task_registry_tests
        PRIVATE
            roll_core
            MaXXXtudioIcons
            MaXXXtudioTypography
            Catch2::Catch2WithMain
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME TaskRegistryTests COMMAND task_registry_tests)

    add_executable(plugin_preview_renderer EXCLUDE_FROM_ALL
        ../tests/PluginPreviewRenderer.cpp
        NativeEffectProcessors.cpp
        CompStage2aDisplay.cpp
        ChainMasterProcessor.cpp
        ChainMasterEditor.cpp
        ChorusMasterProcessor.cpp
        ChorusMasterEditor.cpp
        DelayMasterEditor.cpp
        DelayMasterProcessor.cpp
        HarmonicMasterEditor.cpp
        HarmonicMasterProcessor.cpp
        EchoMasterEditor.cpp
        EchoMasterProcessor.cpp
        ReverbMasterEditor.cpp
        ReverbMasterProcessor.cpp
        FilterMasterEditor.cpp
        FilterMasterProcessor.cpp
        MeterMasterEditor.cpp
        MeterMasterProcessor.cpp
        ScopeMasterProcessor.cpp
        Theme.cpp
        ThemeKnobSlider.cpp
        StereoLevelMeter.cpp
        Icons.cpp)
    target_include_directories(plugin_preview_renderer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(plugin_preview_renderer PRIVATE
        MAXXXTUDIO_COMP_STAGE2A_UI=${MAXXXTUDIO_COMP_STAGE2A_UI_VALUE}
        MAXXXTUDIO_COMP_STAGE2B_CURVE_UI=${MAXXXTUDIO_COMP_STAGE2B_CURVE_UI_VALUE}
        MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI=${MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI_VALUE}
        MAXXXTUDIO_REVERB_STAGE3_UI=${MAXXXTUDIO_REVERB_STAGE3_UI_VALUE}
        MAXXXTUDIO_EQ_STAGE4_UI=${MAXXXTUDIO_EQ_STAGE4_UI_VALUE}
        MAXXXTUDIO_PREVIEW_RENDERER=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(plugin_preview_renderer
        PRIVATE
            roll_core
            MaXXXtudioIcons
            MaXXXtudioTypography
            MxUi
            juce::juce_audio_utils
            juce::juce_audio_devices
            juce::juce_audio_processors
            juce::juce_dsp
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_custom_target(generate_plugin_previews
        COMMAND $<TARGET_FILE:plugin_preview_renderer>
                "${PROJECT_SOURCE_DIR}/docs/previews"
        DEPENDS plugin_preview_renderer
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)
    add_custom_target(generate_comp_stage2a_preview
        COMMAND $<TARGET_FILE:plugin_preview_renderer>
                "${PROJECT_SOURCE_DIR}/docs/previews" "--comp-stage2a"
        DEPENDS plugin_preview_renderer
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)
    add_custom_target(generate_comp_stage2b_preview
        COMMAND $<TARGET_FILE:plugin_preview_renderer>
                "${PROJECT_SOURCE_DIR}/docs/previews" "--comp-stage2b"
        DEPENDS plugin_preview_renderer
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)
    add_custom_target(generate_comp_stage2c_preview
        COMMAND $<TARGET_FILE:plugin_preview_renderer>
                "${PROJECT_SOURCE_DIR}/docs/previews" "--comp-stage2c"
        DEPENDS plugin_preview_renderer
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)
    add_custom_target(generate_reverb_stage3_preview
        COMMAND $<TARGET_FILE:plugin_preview_renderer>
                "${PROJECT_SOURCE_DIR}/docs/previews" "--reverb-stage3"
        DEPENDS plugin_preview_renderer
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)
    add_custom_target(generate_meter_master_previews
        COMMAND $<TARGET_FILE:plugin_preview_renderer>
                "${CMAKE_BINARY_DIR}/screenshots" "--meter-master-previews"
        DEPENDS plugin_preview_renderer
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)
    add_custom_target(generate_waveform_before_previews
        COMMAND $<TARGET_FILE:plugin_preview_renderer>
                "${PROJECT_SOURCE_DIR}/docs/previews" "--waveform-before"
        DEPENDS plugin_preview_renderer
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)
    add_custom_target(generate_waveform_after_previews
        COMMAND $<TARGET_FILE:plugin_preview_renderer>
                "${PROJECT_SOURCE_DIR}/docs/previews" "--waveform-after"
        DEPENDS plugin_preview_renderer
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        VERBATIM)

    add_executable(audio_engine_tests
        ../tests/AudioEngineTests.cpp
        ../tests/HarmonicMasterTests.cpp
        ../tests/DelayMasterTests.cpp
        ../tests/EchoMasterTests.cpp
        ../tests/ReverbMasterTests.cpp
        ../tests/ScopeMasterTests.cpp
        ../tests/FilterMasterTests.cpp
        ../tests/MeterMasterTests.cpp
        ../tests/ChainMasterTests.cpp
        ../tests/ChorusMasterTests.cpp
        AudioEngine.cpp
        ReferenceMasterWindow.cpp
        RemotePluginProcessor.cpp
        DrumRackProcessor.cpp
        DrumRackEditor.cpp
        Theme.cpp
        ThemeKnobSlider.cpp
        AppModalDialog.cpp
        NativeEffectProcessors.cpp
        CompStage2aDisplay.cpp
        ChainMasterProcessor.cpp
        ChainMasterEditor.cpp
        ChorusMasterProcessor.cpp
        ChorusMasterEditor.cpp
        DelayMasterEditor.cpp
        DelayMasterProcessor.cpp
        HarmonicMasterEditor.cpp
        HarmonicMasterProcessor.cpp
        EchoMasterEditor.cpp
        EchoMasterProcessor.cpp
        ReverbMasterEditor.cpp
        ReverbMasterProcessor.cpp
        FilterMasterEditor.cpp
        FilterMasterProcessor.cpp
        MeterMasterEditor.cpp
        MeterMasterProcessor.cpp
        ScopeMasterProcessor.cpp
        StereoLevelMeter.cpp
        Icons.cpp)
    target_include_directories(audio_engine_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(audio_engine_tests PRIVATE
        MAXXXTUDIO_COMP_STAGE2A_UI=${MAXXXTUDIO_COMP_STAGE2A_UI_VALUE}
        MAXXXTUDIO_COMP_STAGE2B_CURVE_UI=${MAXXXTUDIO_COMP_STAGE2B_CURVE_UI_VALUE}
        MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI=${MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI_VALUE}
        MAXXXTUDIO_REVERB_STAGE3_UI=${MAXXXTUDIO_REVERB_STAGE3_UI_VALUE}
        MAXXXTUDIO_EQ_STAGE4_UI=${MAXXXTUDIO_EQ_STAGE4_UI_VALUE}
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST=0
        JUCE_PLUGINHOST_VST3=1
        MAXXXTUDIO_PLUGIN_WORKER_PATH="$<TARGET_FILE:MaXXXtudioPluginWorker>")
    target_link_libraries(audio_engine_tests
        PRIVATE
            roll_core
            shine
            Catch2::Catch2WithMain
            MaXXXtudioIcons
            MaXXXtudioTypography
            MxUi
            juce::juce_audio_utils
            juce::juce_audio_devices
            juce::juce_audio_processors
            juce::juce_dsp
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME AudioEngineTests COMMAND audio_engine_tests)

    add_executable(mx_ui_tests
        ../tests/MxUiTests.cpp
        ../tests/MxPluginShellTests.cpp)
    target_compile_definitions(mx_ui_tests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(mx_ui_tests
        PRIVATE
            MxUi
            Catch2::Catch2WithMain
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME MxUiTests COMMAND mx_ui_tests)

    juce_add_gui_app(MxUiKnobTestWindow
        PRODUCT_NAME "MxUi Dark Showcase"
        COMPANY_NAME "rjc"
        VERSION ${PROJECT_VERSION})
    target_sources(MxUiKnobTestWindow PRIVATE
        ../tests/MxUiKnobTestWindow.cpp
        StereoLevelMeter.cpp)
    target_compile_definitions(MxUiKnobTestWindow PRIVATE
        MX_DEV_TOOLS=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(MxUiKnobTestWindow
        PRIVATE
            MxUi
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    set_target_properties(MxUiKnobTestWindow PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app/MxUiKnobTestWindow_artefacts/$<CONFIG>")

    juce_add_gui_app(MxPluginDemoWindow
        PRODUCT_NAME "Mx Plugin Shell Demo"
        COMPANY_NAME "rjc"
        VERSION ${PROJECT_VERSION})
    target_sources(MxPluginDemoWindow PRIVATE
        ../tests/MxPluginDemoWindow.cpp
        ChainMasterProcessor.cpp
        ChainMasterEditor.cpp
        StereoLevelMeter.cpp
        ChorusMasterProcessor.cpp
        ChorusMasterEditor.cpp
        FilterMasterProcessor.cpp
        FilterMasterEditor.cpp
        MeterMasterProcessor.cpp
        MeterMasterEditor.cpp)
    target_include_directories(MxPluginDemoWindow PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(MxPluginDemoWindow PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(MxPluginDemoWindow
        PRIVATE
            MxUi
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_dsp
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    set_target_properties(MxPluginDemoWindow PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app/MxPluginDemoWindow_artefacts/$<CONFIG>")

    juce_add_gui_app(MxTactilePrototype
        PRODUCT_NAME "MaXXXtudio Tactile Prototype"
        COMPANY_NAME "rjc"
        VERSION ${PROJECT_VERSION})
    target_sources(MxTactilePrototype PRIVATE
        ../tests/MxTactileConceptPrototype.cpp
        Icons.cpp)
    target_include_directories(MxTactilePrototype PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(MxTactilePrototype PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(MxTactilePrototype
        PRIVATE
            MaXXXtudioIcons
            MaXXXtudioTypography
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    set_target_properties(MxTactilePrototype PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app/MxTactilePrototype_artefacts/$<CONFIG>")

    add_executable(project_file_tests
        ../tests/ProjectFileTests.cpp
        ProjectFile.cpp)
    target_include_directories(project_file_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(project_file_tests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(project_file_tests
        PRIVATE
            roll_core
            Catch2::Catch2WithMain
            juce::juce_audio_utils
            juce::juce_audio_devices
            juce::juce_audio_processors
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME ProjectFileTests COMMAND project_file_tests)

    add_executable(midi_clip_export_tests
        ../tests/MidiClipExporterTests.cpp
        MidiClipExporter.cpp)
    target_include_directories(midi_clip_export_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(midi_clip_export_tests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(midi_clip_export_tests
        PRIVATE
            roll_core
            Catch2::Catch2WithMain
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME MidiClipExporterTests COMMAND midi_clip_export_tests)

    add_executable(groove_library_tests
        ../tests/GrooveLibraryTests.cpp
        GrooveLibrary.cpp)
    target_include_directories(groove_library_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(groove_library_tests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(groove_library_tests
        PRIVATE
            roll_core
            Catch2::Catch2WithMain
            juce::juce_gui_basics
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME GrooveLibraryTests COMMAND groove_library_tests)
endif()
