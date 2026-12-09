#pragma once

#include "PluginProcessor.h"

#include <array>
#include <memory>

class PolybeatAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit PolybeatAudioProcessorEditor(PolybeatAudioProcessor& processor);
    ~PolybeatAudioProcessorEditor() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    class LookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawButtonBackground(juce::Graphics& graphics, juce::Button& button,
                                  const juce::Colour& backgroundColour, bool isHighlighted,
                                  bool isDown) override;
        void drawComboBox(juce::Graphics& graphics, int width, int height, bool isButtonDown,
                          int buttonX, int buttonY, int buttonWidth, int buttonHeight,
                          juce::ComboBox& comboBox) override;
        void drawLinearSlider(juce::Graphics& graphics, int x, int y, int width, int height,
                              float sliderPos, float minSliderPos, float maxSliderPos,
                              juce::Slider::SliderStyle style, juce::Slider& slider) override;
    };

    void timerCallback() override;
    void chooseCustomSample(int lane);
    void setTempoModeUi(bool followsDaw);
    void refreshStepLane(int lane);

    PolybeatAudioProcessor& audioProcessor;
    LookAndFeel lookAndFeel;
    juce::Component scaledContent;
    juce::Label titleLabel;
    juce::Label subtitleLabel;
    juce::Label manufacturerLabel;
    juce::TextButton aboutButton { "ABOUT" };
    juce::HyperlinkButton originalProjectLink {
        "Original Polybeat by Pablo Gaeta",
        juce::URL("https://github.com/pablofgaeta/Polybeat")
    };
    juce::HyperlinkButton vst3SourceLink {
        "Dexter U.S. VST3 source",
        juce::URL("https://github.com/Dexter-us/polybeat-vst3")
    };
    juce::Label tempoLabel;
    juce::Label statusLabel;
    juce::ComboBox tempoSourceBox;
    juce::Slider bpmSlider;
    juce::TextButton playButton { "Start" };
    juce::Label customHintLabel;

    std::array<juce::Label, PolybeatAudioProcessor::laneCount> laneNameLabels;
    std::array<juce::ComboBox, PolybeatAudioProcessor::laneCount> soundBoxes;
    std::array<juce::Slider, PolybeatAudioProcessor::laneCount> divisionSliders;
    std::array<juce::Label, PolybeatAudioProcessor::laneCount> divisionLabels;
    std::array<juce::Label, PolybeatAudioProcessor::laneCount> activeStepLabels;
    std::array<std::array<juce::TextButton, PolybeatAudioProcessor::maxDivisionCount>,
               PolybeatAudioProcessor::laneCount> stepButtons;
    std::array<juce::Slider, PolybeatAudioProcessor::laneCount> gainSliders;
    std::array<juce::TextButton, PolybeatAudioProcessor::laneCount> browseButtons;
    std::array<juce::Label, PolybeatAudioProcessor::laneCount> sampleLabels;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tempoSourceAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bpmAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>,
               PolybeatAudioProcessor::laneCount> soundAttachments;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               PolybeatAudioProcessor::laneCount> divisionAttachments;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               PolybeatAudioProcessor::laneCount> gainAttachments;
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::array<std::uint16_t, PolybeatAudioProcessor::laneCount> displayedStepPatterns {};
    std::array<int, PolybeatAudioProcessor::laneCount> displayedPlayheadSteps {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PolybeatAudioProcessorEditor)
};
