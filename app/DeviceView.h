#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "ActivityIndicator.h"
#include "AudioEngine.h"
#include "Theme.h"
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

// Device chain (plugins) for the selected track: instrument first, then effects.
class DeviceView : public juce::Component, public juce::DragAndDropTarget,
                   public juce::FileDragAndDropTarget,
                   public juce::KeyListener, private TaskRegistry::Listener,
                   private juce::ScrollBar::Listener, private juce::Timer
{
public:
    explicit DeviceView (TaskRegistry&);
    ~DeviceView() override;

    std::function<void (int trackId, int deviceId)> onOpen, onRemove;
    std::function<void (int trackId, int deviceId, bool bypassed)> onBypass;
    std::function<void (int trackId, int deviceId, int direction)> onMove;
    std::function<void (int trackId, int deviceId, int targetDeviceId, bool afterTarget)> onReorder;
    std::function<void (int trackId, const std::vector<int>& deviceIds)> onGroupRequested, onUngroupRequested;
    std::function<void (int trackId, const std::vector<int>& deviceIds)> onCopyDevices;
    std::function<void (int trackId)> onPasteDevices;
    std::function<bool()> canPasteDevices;
    std::function<bool (int sourceTrackId, int sourceDeviceId, int targetTrackId, bool copy)>
        canAcceptDeviceTransfer;
    std::function<void (int sourceTrackId, int sourceDeviceId, int targetTrackId,
                        int insertionIndex, bool copy)> onDeviceTransferRequested;
    std::function<bool (int trackId, const juce::String& pluginIdentifier)> canAcceptPluginDrop;
    std::function<void (int trackId, const juce::String& pluginIdentifier, int insertionIndex)> onPluginDropped;
    std::function<DeviceParameterBridge (int trackId, int deviceId)> parameterBridgeProvider;
    std::function<DeviceTelemetry (int trackId, int deviceId)> telemetryProvider;
    std::function<std::vector<std::pair<int, juce::String>> (int targetTrackId)> sidechainSourcesProvider;
    std::function<int (int targetTrackId, int deviceId)> chainSidechainProvider;
    std::function<void (int targetTrackId, int deviceId, int sourceTrackId)> onChainSidechainSelected;
    std::function<void (int trackId, int deviceId, int pad)> onTriggerDrumPad;
    std::function<bool (int trackId, int deviceId, int pad, const juce::File&)> onLoadDrumPadSample;
    std::function<bool (const juce::File&, juce::Point<int> screenPosition)> onAudioDropIntercept;
    std::function<bool (const juce::File&, juce::Point<int> screenPosition, bool active)> onAudioDropHover;

    void setDevices (int trackId, const juce::String& trackName, const std::vector<DeviceInfo>& devices);
    int currentTrackId() const noexcept { return trackId; }
    int sampleMasterDeviceAtScreenPosition (juce::Point<int> screenPosition) const;
    bool handleExternalParameterTouch (int trackId, int deviceId, const juce::String& parameterId);
    bool keyPressed (const juce::KeyPress&) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    class Box;
    int insertionIndexAt (int x) const;
    bool draggedDevice (const SourceDetails&, int& sourceTrackId, int& sourceDeviceId,
                        bool& copy) const;
    void updatePluginDrop (const SourceDetails&);
    void selectDevice (const DeviceInfo&, juce::ModifierKeys);
    std::vector<int> selectedDevicesInOrder() const;
    bool isDeviceSelected (int deviceId) const;
    bool canGroupSelection() const;
    bool canUngroupSelection() const;
    void showDeviceContextMenu (int deviceId, juce::Point<int> screenPosition);
    void toggleGroupCollapse (int groupId);
    void taskRegistryChanged() override;
    void refreshLoadingIndicators();
    void positionLoadingIndicators();
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void timerCallback() override;

    struct LoadingIndicator
    {
        int slot = 0;
        std::unique_ptr<ActivityIndicator> indicator;
    };

    TaskRegistry& registry;
    int trackId = -1;
    juce::String trackName;
    std::vector<std::unique_ptr<Box>> boxes;
    juce::ScrollBar horizontalScrollBar { false };
    int horizontalScrollOffset = 0;
    std::map<std::string, LoadingIndicator> loadingIndicators;
    std::set<int> selectedDeviceIds, collapsedGroupIds;
    struct DeviceBoxUiState
    {
        enum class VstTab { Pinned, Banks };
        VstTab vstTab = VstTab::Pinned;
        int bankIndex = 0;
        bool configuring = false;
        bool nativeExpanded = false;
        bool tabInitialized = false;
    };
    std::map<int, DeviceBoxUiState> deviceUiStates;
    int anchorDeviceId = -1;
    bool pluginDragOver = false, popupMenuRequested = false;
    int pluginDropIndex = -1;
};
