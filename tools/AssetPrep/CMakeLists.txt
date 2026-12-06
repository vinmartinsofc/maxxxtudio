add_executable(MxUiAssetPrep Main.cpp)
target_link_libraries(MxUiAssetPrep
    PRIVATE
        juce::juce_graphics
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
