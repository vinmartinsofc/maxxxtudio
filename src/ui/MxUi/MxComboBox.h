#pragma once

#include "MxLookAndFeel.h"
#include "MxSkin.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace mx
{
class MxComboBox final : public juce::Component,
                         private juce::ChangeListener
{
public:
    explicit MxComboBox (const juce::String& componentName = {});
    ~MxComboBox() override;

    void setSkin (MxSkin);
    void addItem (const juce::String&, int itemId);
    void addItemList (const juce::StringArray&, int firstItemId);
    void addSeparator();
    void clear();
    void setSelectedId (int itemId,
                        juce::NotificationType = juce::sendNotificationSync);
    int getSelectedId() const;
    juce::ComboBox& getComboBox() noexcept { return comboBox; }
    void attachTo (juce::AudioProcessorValueTreeState&, const juce::String& parameterId);
    void resized() override;
    std::function<void()> onDoubleClick;

private:
    class ComboBoxLookAndFeel final : public MxLookAndFeel
    {
    public:
        juce::Font getPopupMenuFont() override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                           int buttonX, int buttonY, int buttonWidth, int buttonHeight,
                           juce::ComboBox&) override;
        void setSkin (const MxSkin&);

    private:
        void skinChanged() override;
        MxSkin skin;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    MxSkin skin;
    ComboBoxLookAndFeel lookAndFeel;
    juce::ComboBox comboBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};
}
