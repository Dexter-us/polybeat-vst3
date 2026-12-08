#include "PluginEditor.h"

#include <cmath>

namespace
{
const juce::Colour background { 0xff101217 };
const juce::Colour panel { 0xff191c24 };
const juce::Colour raisedPanel { 0xff222631 };
const juce::Colour outline { 0xff343a47 };
const juce::Colour textPrimary { 0xfff2f3f6 };
const juce::Colour textMuted { 0xff8f97a6 };
const juce::Colour accent { 0xffb6f36b };
const juce::Colour accentDark { 0xff25351a };

juce::Font font(float height, bool bold = false)
{
    return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
}
}

PolybeatAudioProcessorEditor::LookAndFeel::LookAndFeel()
{
    setColour(juce::ComboBox::backgroundColourId, raisedPanel);
    setColour(juce::ComboBox::textColourId, textPrimary);
    setColour(juce::ComboBox::outlineColourId, outline);
    setColour(juce::ComboBox::arrowColourId, accent);
    setColour(juce::Slider::thumbColourId, accent);
    setColour(juce::Slider::trackColourId, accent);
    setColour(juce::Slider::backgroundColourId, outline);
    setColour(juce::TextButton::textColourOffId, textPrimary);
    setColour(juce::TextButton::textColourOnId, background);
    setColour(juce::Label::textColourId, textPrimary);
}

void PolybeatAudioProcessorEditor::LookAndFeel::drawButtonBackground(
    juce::Graphics& graphics, juce::Button& button, const juce::Colour&,
    bool isHighlighted, bool isDown)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
    const bool active = button.getToggleState() || isDown;
    auto fill = active ? accent : raisedPanel;
    if (isHighlighted && !active)
        fill = fill.brighter(0.1f);

    graphics.setColour(fill);
    graphics.fillRoundedRectangle(bounds, 9.0f);
    graphics.setColour(active ? accent : outline);
    graphics.drawRoundedRectangle(bounds, 9.0f, 1.0f);
}

void PolybeatAudioProcessorEditor::LookAndFeel::drawComboBox(
    juce::Graphics& graphics, int width, int height, bool, int, int, int, int,
    juce::ComboBox& comboBox)
{
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width),
                                               static_cast<float>(height)).reduced(1.0f);
    graphics.setColour(raisedPanel);
    graphics.fillRoundedRectangle(bounds, 8.0f);
    graphics.setColour(outline);
    graphics.drawRoundedRectangle(bounds, 8.0f, 1.0f);
    graphics.setColour(accent);
    const float centerX = static_cast<float>(width) - 18.0f;
    const float centerY = static_cast<float>(height) * 0.5f;
    juce::Path arrow;
    arrow.addTriangle(centerX - 4.0f, centerY - 2.0f, centerX + 4.0f, centerY - 2.0f,
                      centerX, centerY + 3.0f);
    graphics.fillPath(arrow);
    juce::ignoreUnused(comboBox);
}

void PolybeatAudioProcessorEditor::LookAndFeel::drawLinearSlider(
    juce::Graphics& graphics, int x, int y, int width, int height, float sliderPos,
    float, float, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style == juce::Slider::LinearHorizontal)
    {
        const float centerY = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float left = static_cast<float>(x) + 2.0f;
        const float right = static_cast<float>(x + width) - 2.0f;
        graphics.setColour(outline);
        graphics.fillRoundedRectangle(left, centerY - 2.0f, right - left, 4.0f, 2.0f);
        graphics.setColour(accent);
        graphics.fillRoundedRectangle(left, centerY - 2.0f,
                                      juce::jmax(0.0f, sliderPos - left), 4.0f, 2.0f);
        graphics.fillEllipse(sliderPos - 6.0f, centerY - 6.0f, 12.0f, 12.0f);
    }
    else
    {
        LookAndFeel_V4::drawLinearSlider(graphics, x, y, width, height, sliderPos,
                                          0.0f, 0.0f, style, slider);
    }
}

PolybeatAudioProcessorEditor::PolybeatAudioProcessorEditor(PolybeatAudioProcessor& processorToEdit)
    : AudioProcessorEditor(&processorToEdit), audioProcessor(processorToEdit)
{
    setLookAndFeel(&lookAndFeel);
    setSize(940, 610);

    titleLabel.setText("POLYBEAT", juce::dontSendNotification);
    titleLabel.setFont(font(29.0f, true));
    titleLabel.setColour(juce::Label::textColourId, textPrimary);
    addAndMakeVisible(titleLabel);

    subtitleLabel.setText("POLYRHYTHM DRUM SEQUENCER", juce::dontSendNotification);
    subtitleLabel.setFont(font(10.0f, true));
    subtitleLabel.setColour(juce::Label::textColourId, textMuted);
    addAndMakeVisible(subtitleLabel);

    manufacturerLabel.setText("Dexter U.S.", juce::dontSendNotification);
    manufacturerLabel.setFont(font(12.0f, true));
    manufacturerLabel.setColour(juce::Label::textColourId, accent);
    addAndMakeVisible(manufacturerLabel);

    tempoLabel.setText("TEMPO SOURCE", juce::dontSendNotification);
    tempoLabel.setFont(font(10.0f, true));
    tempoLabel.setColour(juce::Label::textColourId, textMuted);
    addAndMakeVisible(tempoLabel);

    tempoSourceBox.addItem("Internal", 1);
    tempoSourceBox.addItem("Follow DAW", 2);
    addAndMakeVisible(tempoSourceBox);
    tempoSourceAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            audioProcessor.state, "tempoSource", tempoSourceBox);

    bpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    bpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 28);
    bpmSlider.setNumDecimalPlacesToDisplay(1);
    addAndMakeVisible(bpmSlider);
    bpmAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.state, "internalBpm", bpmSlider);

    playButton.setClickingTogglesState(true);
    playButton.onClick = [this]
    {
        audioProcessor.setInternalPlaying(playButton.getToggleState());
    };
    addAndMakeVisible(playButton);

    statusLabel.setFont(font(10.0f, true));
    statusLabel.setColour(juce::Label::textColourId, accent);
    statusLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(statusLabel);

    customHintLabel.setText("Custom files: WAV or AIFF, up to 60 seconds", juce::dontSendNotification);
    customHintLabel.setFont(font(10.0f));
    customHintLabel.setColour(juce::Label::textColourId, textMuted);
    addAndMakeVisible(customHintLabel);

    const std::array<juce::String, PolybeatAudioProcessor::laneCount> labels {
        "KICK", "SNARE", "HI-HAT", "CONGA", "COWBELL"
    };

    for (int lane = 0; lane < PolybeatAudioProcessor::laneCount; ++lane)
    {
        auto& laneLabel = laneNameLabels[static_cast<size_t>(lane)];
        laneLabel.setText(labels[static_cast<size_t>(lane)], juce::dontSendNotification);
        laneLabel.setFont(font(12.0f, true));
        laneLabel.setColour(juce::Label::textColourId, textPrimary);
        addAndMakeVisible(laneLabel);

        auto& soundBox = soundBoxes[static_cast<size_t>(lane)];
        soundBox.addItem("Kick", 1);
        soundBox.addItem("Snare", 2);
        soundBox.addItem("Hi-hat", 3);
        soundBox.addItem("Conga", 4);
        soundBox.addItem("Cowbell", 5);
        soundBox.addItem("Custom", 6);
        addAndMakeVisible(soundBox);
        soundAttachments[static_cast<size_t>(lane)] =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                audioProcessor.state, PolybeatAudioProcessor::soundParameterId(lane), soundBox);

        auto& divisionSlider = divisionSliders[static_cast<size_t>(lane)];
        divisionSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        divisionSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        divisionSlider.setRange(1.0, 16.0, 1.0);
        addAndMakeVisible(divisionSlider);
        divisionAttachments[static_cast<size_t>(lane)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.state, PolybeatAudioProcessor::divisionParameterId(lane),
                divisionSlider);

        auto& divisionLabel = divisionLabels[static_cast<size_t>(lane)];
        divisionLabel.setFont(font(11.0f, true));
        divisionLabel.setColour(juce::Label::textColourId, accent);
        divisionLabel.setJustificationType(juce::Justification::centredRight);
        divisionSlider.onValueChange = [this, lane]
        {
            divisionLabels[static_cast<size_t>(lane)].setText(
                juce::String(static_cast<int>(std::lround(
                    divisionSliders[static_cast<size_t>(lane)].getValue()))) + " / BAR",
                juce::dontSendNotification);
        };
        addAndMakeVisible(divisionLabel);
        divisionSlider.onValueChange();

        auto& gainSlider = gainSliders[static_cast<size_t>(lane)];
        gainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        gainSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        gainSlider.setRange(0.0, 1.0, 0.001);
        addAndMakeVisible(gainSlider);
        gainAttachments[static_cast<size_t>(lane)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.state, PolybeatAudioProcessor::gainParameterId(lane), gainSlider);

        auto& browseButton = browseButtons[static_cast<size_t>(lane)];
        browseButton.setButtonText("LOAD");
        browseButton.onClick = [this, lane] { chooseCustomSample(lane); };
        addAndMakeVisible(browseButton);

        auto& sampleLabel = sampleLabels[static_cast<size_t>(lane)];
        sampleLabel.setFont(font(9.0f));
        sampleLabel.setColour(juce::Label::textColourId, textMuted);
        sampleLabel.setText("Built-in sample", juce::dontSendNotification);
        addAndMakeVisible(sampleLabel);
    }

    setTempoModeUi(audioProcessor.isFollowingDaw());
    startTimerHz(10);
}

PolybeatAudioProcessorEditor::~PolybeatAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void PolybeatAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(background);
    graphics.setColour(panel);
    graphics.fillRoundedRectangle(22.0f, 20.0f, 896.0f, 94.0f, 16.0f);
    graphics.setColour(outline);
    graphics.drawRoundedRectangle(22.0f, 20.0f, 896.0f, 94.0f, 16.0f, 1.0f);

    graphics.setColour(accent);
    graphics.fillRoundedRectangle(39.0f, 39.0f, 4.0f, 42.0f, 2.0f);

    graphics.setColour(panel);
    graphics.fillRoundedRectangle(22.0f, 130.0f, 896.0f, 444.0f, 16.0f);
    graphics.setColour(outline);
    graphics.drawRoundedRectangle(22.0f, 130.0f, 896.0f, 444.0f, 16.0f, 1.0f);

    graphics.setColour(textMuted);
    graphics.setFont(font(9.0f, true));
    graphics.drawText("SOUND", 48, 148, 122, 18, juce::Justification::centredLeft);
    graphics.drawText("DIVISIONS PER 4/4 BAR", 280, 148, 290, 18,
                      juce::Justification::centredLeft);
    graphics.drawText("LEVEL", 650, 148, 155, 18, juce::Justification::centredLeft);
    graphics.drawText("SAMPLE", 826, 148, 70, 18, juce::Justification::centredLeft);

    for (int lane = 0; lane < PolybeatAudioProcessor::laneCount; ++lane)
    {
        const float rowY = 176.0f + static_cast<float>(lane) * 73.0f;
        graphics.setColour(raisedPanel);
        graphics.fillRoundedRectangle(38.0f, rowY, 864.0f, 62.0f, 11.0f);
        if (lane == 0)
        {
            graphics.setColour(accentDark);
            graphics.fillRoundedRectangle(38.0f, rowY, 4.0f, 62.0f, 2.0f);
        }
    }
}

void PolybeatAudioProcessorEditor::resized()
{
    titleLabel.setBounds(56, 34, 210, 36);
    subtitleLabel.setBounds(57, 72, 220, 18);
    manufacturerLabel.setBounds(57, 98, 180, 18);
    tempoLabel.setBounds(298, 34, 110, 16);
    tempoSourceBox.setBounds(298, 57, 142, 35);
    bpmSlider.setBounds(455, 56, 240, 35);
    playButton.setBounds(713, 55, 92, 36);
    statusLabel.setBounds(813, 58, 88, 30);
    customHintLabel.setBounds(46, 579, 400, 20);

    for (int lane = 0; lane < PolybeatAudioProcessor::laneCount; ++lane)
    {
        const int y = 184 + lane * 73;
        laneNameLabels[static_cast<size_t>(lane)].setBounds(50, y + 4, 102, 26);
        soundBoxes[static_cast<size_t>(lane)].setBounds(151, y + 7, 126, 34);
        divisionSliders[static_cast<size_t>(lane)].setBounds(297, y + 7, 265, 34);
        divisionLabels[static_cast<size_t>(lane)].setBounds(565, y + 7, 76, 34);
        gainSliders[static_cast<size_t>(lane)].setBounds(650, y + 7, 152, 34);
        browseButtons[static_cast<size_t>(lane)].setBounds(823, y + 6, 68, 28);
        sampleLabels[static_cast<size_t>(lane)].setBounds(810, y + 35, 98, 18);
    }
}

void PolybeatAudioProcessorEditor::timerCallback()
{
    const bool followsDaw = audioProcessor.isFollowingDaw();
    setTempoModeUi(followsDaw);

    if (followsDaw)
    {
        const double bpm = audioProcessor.getDisplayedTempo();
        statusLabel.setText(bpm > 0.0
            ? (audioProcessor.isDawPlaying() ? "DAW PLAYING" : "DAW READY")
            : "WAITING FOR DAW", juce::dontSendNotification);
        bpmSlider.setEnabled(false);
        playButton.setEnabled(false);
        playButton.setToggleState(false, juce::dontSendNotification);
        playButton.setButtonText("DAW SYNC");
    }
    else
    {
        statusLabel.setText(audioProcessor.isInternalPlaying() ? "RUNNING" : "STOPPED",
                            juce::dontSendNotification);
        bpmSlider.setEnabled(true);
        playButton.setEnabled(true);
        playButton.setToggleState(audioProcessor.isInternalPlaying(),
                                  juce::dontSendNotification);
        playButton.setButtonText(audioProcessor.isInternalPlaying() ? "Stop" : "Start");
    }

    for (int lane = 0; lane < PolybeatAudioProcessor::laneCount; ++lane)
    {
        const auto path = audioProcessor.getCustomSamplePath(lane);
        const auto soundChoice = soundBoxes[static_cast<size_t>(lane)].getSelectedId();
        const auto sampleStatus = path.isNotEmpty() && !audioProcessor.hasCustomSample(lane)
            ? juce::String("Missing sample")
            : (path.isNotEmpty()
                ? juce::File(path).getFileName()
                : (soundChoice == 6 ? juce::String("Load a custom sample")
                                    : juce::String("Built-in sample")));
        sampleLabels[static_cast<size_t>(lane)].setText(sampleStatus,
                                                        juce::dontSendNotification);
    }
}

void PolybeatAudioProcessorEditor::chooseCustomSample(int lane)
{
    fileChooser = std::make_unique<juce::FileChooser>(
        "Load a drum sample", juce::File::getSpecialLocation(juce::File::userHomeDirectory),
        "*.wav;*.aif;*.aiff");

    juce::Component::SafePointer<PolybeatAudioProcessorEditor> safeThis(this);
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode
                                 | juce::FileBrowserComponent::canSelectFiles,
                             [safeThis, lane](const juce::FileChooser& chooser)
                             {
                                 if (safeThis == nullptr)
                                     return;

                                 const auto file = chooser.getResult();
                                 if (!file.existsAsFile())
                                     return;

                                 if (safeThis->audioProcessor.loadCustomSample(lane, file))
                                 {
                                     safeThis->sampleLabels[static_cast<size_t>(lane)].setText(
                                         file.getFileName(), juce::dontSendNotification);
                                 }
                                 else
                                 {
                                     safeThis->sampleLabels[static_cast<size_t>(lane)].setText(
                                         "Could not load file", juce::dontSendNotification);
                                 }
                             });
}

void PolybeatAudioProcessorEditor::setTempoModeUi(bool followsDaw)
{
    const bool showInternalBpm = !followsDaw;
    bpmSlider.setVisible(true);
    bpmSlider.setEnabled(showInternalBpm);
    playButton.setEnabled(showInternalBpm);
}
