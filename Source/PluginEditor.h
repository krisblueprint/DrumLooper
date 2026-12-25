#pragma once
#include "PluginProcessor.h"
#include <array>
#include <memory>

//==============================================================================
// Het stappenraster: 10 rijen (kanalen) x 16 kolommen (stappen).
// Klik of sleep om stappen aan/uit te zetten.
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (DrumLooperProcessor& p) : proc (p) {}

    void setPlayhead (int step)
    {
        if (step != playhead)
        {
            playhead = step;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;

private:
    bool cellAt (juce::Point<int> pos, int& row, int& step) const;

    DrumLooperProcessor& proc;
    int playhead = -1;
    bool paintValue = true;
};

//==============================================================================
class DrumLooperEditor : public juce::AudioProcessorEditor,
                         public juce::FileDragAndDropTarget,
                         private juce::Timer
{
public:
    explicit DrumLooperEditor (DrumLooperProcessor&);
    ~DrumLooperEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void chooseFile (int channel);
    void showMenu (int channel);
    void refreshNames();

    DrumLooperProcessor& proc;
    StepGrid grid;

    juce::Label bpmLabel, masterLabel;
    juce::Slider bpmSlider, masterSlider;
    juce::TextButton playButton { "Afspelen" }, followButton { "Volg DAW" }, clearButton { "Wis patroon" };

    std::array<juce::TextButton, DrumLooperProcessor::numChannels> loadButtons, previewButtons, muteButtons, menuButtons;
    std::array<juce::Slider, DrumLooperProcessor::numChannels> volSliders, panSliders;

    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastDir { juce::File::getSpecialLocation (juce::File::userMusicDirectory) };

    juce::Rectangle<int> headerBounds;

    static constexpr int rowH = 38;
    static constexpr int headerH = 20;
    static constexpr int leftW = 432;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumLooperEditor)
};
