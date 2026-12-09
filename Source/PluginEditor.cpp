#include "PluginEditor.h"

#include <algorithm>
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
constexpr int stepGridX = 390;
constexpr int stepButtonGap = 4;
constexpr int stepGridWidth = 500;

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
    if (static_cast<bool>(
            button.getProperties().getWithDefault("polybeatNoBackground", false)))
        return;

    const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
    const bool active = button.getToggleState() || isDown;
    const bool isPlayhead = static_cast<bool>(
        button.getProperties().getWithDefault("polybeatPlayhead", false));
    auto fill = active ? accent : (isPlayhead ? juce::Colour(0xff303846) : raisedPanel);
    if (isHighlighted && !active)
        fill = fill.brighter(0.1f);

    graphics.setColour(fill);
    graphics.fillRoundedRectangle(bounds, 9.0f);
    graphics.setColour(isPlayhead ? textPrimary : (active ? accent : outline));
    graphics.drawRoundedRectangle(bounds, 9.0f, isPlayhead ? 2.0f : 1.0f);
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
    setResizable(true, true);
    setResizeLimits(PolybeatAudioProcessor::minEditorWidth,
                    PolybeatAudioProcessor::minEditorHeight,
                    PolybeatAudioProcessor::maxEditorWidth,
                    PolybeatAudioProcessor::maxEditorHeight);
    getConstrainer()->setFixedAspectRatio(
        static_cast<double>(PolybeatAudioProcessor::defaultEditorWidth)
        / PolybeatAudioProcessor::defaultEditorHeight);
    addAndMakeVisible(scaledContent);
    scaledContent.setInterceptsMouseClicks(false, true);
    scaledContent.toBack();

    const auto preferredSize = audioProcessor.getEditorSize();
    setSize(preferredSize.x, preferredSize.y);

    titleLabel.setText("POLYBEAT", juce::dontSendNotification);
    titleLabel.setFont(font(29.0f, true));
    titleLabel.setColour(juce::Label::textColourId, textPrimary);
    scaledContent.addAndMakeVisible(titleLabel);

    subtitleLabel.setText("POLYRHYTHM DRUM SEQUENCER", juce::dontSendNotification);
    subtitleLabel.setFont(font(10.0f, true));
    subtitleLabel.setColour(juce::Label::textColourId, textMuted);
    scaledContent.addAndMakeVisible(subtitleLabel);

    manufacturerLabel.setText("Dexter U.S.", juce::dontSendNotification);
    manufacturerLabel.setFont(font(12.0f, true));
    manufacturerLabel.setColour(juce::Label::textColourId, accent);
    scaledContent.addAndMakeVisible(manufacturerLabel);

    aboutButton.onClick = [this]
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::NoIcon,
            "About Polybeat",
            "Polybeat was originally created by Pablo Gaeta as a browser-based "
            "polyrhythm sequencer with a graphical interface.\n\n"
            "Original source: https://github.com/pablofgaeta/Polybeat\n"
            "VST3 source: https://github.com/Dexter-us/polybeat-vst3\n"
            "VST3 port by Dexter U.S. · GPL-3.0",
            "Close", this);
    };
    scaledContent.addAndMakeVisible(aboutButton);

    originalProjectLink.setFont(font(10.0f, true), false,
                                juce::Justification::centredLeft);
    originalProjectLink.setColour(juce::HyperlinkButton::textColourId, accent);
    originalProjectLink.getProperties().set("polybeatNoBackground", true);
    scaledContent.addAndMakeVisible(originalProjectLink);

    vst3SourceLink.setFont(font(10.0f, true), false,
                           juce::Justification::centredRight);
    vst3SourceLink.setColour(juce::HyperlinkButton::textColourId, accent);
    vst3SourceLink.getProperties().set("polybeatNoBackground", true);
    scaledContent.addAndMakeVisible(vst3SourceLink);

    tempoLabel.setText("TEMPO SOURCE", juce::dontSendNotification);
    tempoLabel.setFont(font(10.0f, true));
    tempoLabel.setColour(juce::Label::textColourId, textMuted);
    scaledContent.addAndMakeVisible(tempoLabel);

    tempoSourceBox.addItem("Internal", 1);
    tempoSourceBox.addItem("Follow DAW", 2);
    scaledContent.addAndMakeVisible(tempoSourceBox);
    tempoSourceAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            audioProcessor.state, "tempoSource", tempoSourceBox);

    bpmSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    bpmSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 28);
    bpmSlider.setNumDecimalPlacesToDisplay(1);
    scaledContent.addAndMakeVisible(bpmSlider);
    bpmAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.state, "internalBpm", bpmSlider);

    playButton.setClickingTogglesState(true);
    playButton.onClick = [this]
    {
        audioProcessor.setInternalPlaying(playButton.getToggleState());
    };
    scaledContent.addAndMakeVisible(playButton);

    statusLabel.setFont(font(10.0f, true));
    statusLabel.setColour(juce::Label::textColourId, accent);
    statusLabel.setJustificationType(juce::Justification::centredRight);
    scaledContent.addAndMakeVisible(statusLabel);

    customHintLabel.setText("Click numbered steps to toggle each lane's hits",
                            juce::dontSendNotification);
    customHintLabel.setFont(font(10.0f));
    customHintLabel.setColour(juce::Label::textColourId, textMuted);
    scaledContent.addAndMakeVisible(customHintLabel);

    const std::array<juce::String, PolybeatAudioProcessor::laneCount> labels {
        "KICK", "SNARE", "HI-HAT", "CONGA", "COWBELL"
    };

    for (int lane = 0; lane < PolybeatAudioProcessor::laneCount; ++lane)
    {
        auto& laneLabel = laneNameLabels[static_cast<size_t>(lane)];
        laneLabel.setText(labels[static_cast<size_t>(lane)], juce::dontSendNotification);
        laneLabel.setFont(font(12.0f, true));
        laneLabel.setColour(juce::Label::textColourId, textPrimary);
        scaledContent.addAndMakeVisible(laneLabel);

        auto& soundBox = soundBoxes[static_cast<size_t>(lane)];
        soundBox.addItem("Kick", 1);
        soundBox.addItem("Snare", 2);
        soundBox.addItem("Hi-hat", 3);
        soundBox.addItem("Conga", 4);
        soundBox.addItem("Cowbell", 5);
        soundBox.addItem("Custom", 6);
        scaledContent.addAndMakeVisible(soundBox);
        soundAttachments[static_cast<size_t>(lane)] =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                audioProcessor.state, PolybeatAudioProcessor::soundParameterId(lane), soundBox);

        auto& divisionSlider = divisionSliders[static_cast<size_t>(lane)];
        divisionSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        divisionSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        divisionSlider.setRange(1.0, 16.0, 1.0);
        scaledContent.addAndMakeVisible(divisionSlider);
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
            const int divisionCount = static_cast<int>(std::lround(
                divisionSliders[static_cast<size_t>(lane)].getValue()));
            divisionLabels[static_cast<size_t>(lane)].setText(
                juce::String(divisionCount) + " DIV",
                juce::dontSendNotification);
            resized();
            refreshStepLane(lane);
        };
        scaledContent.addAndMakeVisible(divisionLabel);
        divisionLabel.setText(
            juce::String(static_cast<int>(std::lround(divisionSlider.getValue()))) + " DIV",
            juce::dontSendNotification);

        auto& activeStepLabel = activeStepLabels[static_cast<size_t>(lane)];
        activeStepLabel.setFont(font(9.0f, true));
        activeStepLabel.setColour(juce::Label::textColourId, textMuted);
        activeStepLabel.setJustificationType(juce::Justification::centred);
        scaledContent.addAndMakeVisible(activeStepLabel);

        for (int step = 0; step < PolybeatAudioProcessor::maxDivisionCount; ++step)
        {
            auto& stepButton = stepButtons[static_cast<size_t>(lane)][static_cast<size_t>(step)];
            stepButton.setButtonText(juce::String(step + 1));
            stepButton.setClickingTogglesState(true);
            stepButton.onClick = [this, lane, step]
            {
                auto& button =
                    stepButtons[static_cast<size_t>(lane)][static_cast<size_t>(step)];
                audioProcessor.setStepEnabled(lane, step, button.getToggleState());
                refreshStepLane(lane);
            };
            scaledContent.addAndMakeVisible(stepButton);
        }

        auto& gainSlider = gainSliders[static_cast<size_t>(lane)];
        gainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        gainSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        gainSlider.setRange(0.0, 1.0, 0.001);
        scaledContent.addAndMakeVisible(gainSlider);
        gainAttachments[static_cast<size_t>(lane)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.state, PolybeatAudioProcessor::gainParameterId(lane), gainSlider);

        auto& browseButton = browseButtons[static_cast<size_t>(lane)];
        browseButton.setButtonText("LOAD");
        browseButton.onClick = [this, lane] { chooseCustomSample(lane); };
        scaledContent.addAndMakeVisible(browseButton);

        auto& sampleLabel = sampleLabels[static_cast<size_t>(lane)];
        sampleLabel.setFont(font(9.0f));
        sampleLabel.setColour(juce::Label::textColourId, textMuted);
        sampleLabel.setText("Built-in sample", juce::dontSendNotification);
        scaledContent.addAndMakeVisible(sampleLabel);
    }

    for (int lane = 0; lane < PolybeatAudioProcessor::laneCount; ++lane)
    {
        displayedPlayheadSteps[static_cast<size_t>(lane)] =
            audioProcessor.getCurrentStep(lane);
        refreshStepLane(lane);
    }
    setTempoModeUi(audioProcessor.isFollowingDaw());
    startTimerHz(30);
}

PolybeatAudioProcessorEditor::~PolybeatAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void PolybeatAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(background);
    const float scale = std::min(
        static_cast<float>(getWidth()) / PolybeatAudioProcessor::defaultEditorWidth,
        static_cast<float>(getHeight()) / PolybeatAudioProcessor::defaultEditorHeight);
    const juce::Graphics::ScopedSaveState savedState(graphics);
    graphics.addTransform(juce::AffineTransform::scale(scale));

    graphics.setColour(panel);
    graphics.fillRoundedRectangle(22.0f, 20.0f, 1216.0f, 94.0f, 16.0f);
    graphics.setColour(outline);
    graphics.drawRoundedRectangle(22.0f, 20.0f, 1216.0f, 94.0f, 16.0f, 1.0f);

    graphics.setColour(accent);
    graphics.fillRoundedRectangle(39.0f, 39.0f, 4.0f, 42.0f, 2.0f);

    graphics.setColour(panel);
    graphics.fillRoundedRectangle(22.0f, 130.0f, 1216.0f, 444.0f, 16.0f);
    graphics.setColour(outline);
    graphics.drawRoundedRectangle(22.0f, 130.0f, 1216.0f, 444.0f, 16.0f, 1.0f);

    graphics.setColour(textMuted);
    graphics.setFont(font(9.0f, true));
    graphics.drawText("LANE / SOUND", 48, 148, 174, 18, juce::Justification::centredLeft);
    graphics.drawText("DIVISIONS", 234, 148, 142, 18, juce::Justification::centredLeft);
    graphics.drawText("DIVISION GRID · 4/4", stepGridX, 148, stepGridWidth, 18,
                      juce::Justification::centredLeft);
    graphics.drawText("ON", 900, 148, 54, 18, juce::Justification::centred);
    graphics.drawText("LEVEL", 965, 148, 120, 18, juce::Justification::centredLeft);
    graphics.drawText("SAMPLE", 1095, 148, 125, 18, juce::Justification::centredLeft);

    for (int lane = 0; lane < PolybeatAudioProcessor::laneCount; ++lane)
    {
        const float rowY = 176.0f + static_cast<float>(lane) * 73.0f;
        graphics.setColour(raisedPanel);
        graphics.fillRoundedRectangle(38.0f, rowY, 1184.0f, 62.0f, 11.0f);
        if (lane == 0)
        {
            graphics.setColour(accentDark);
            graphics.fillRoundedRectangle(38.0f, rowY, 4.0f, 62.0f, 2.0f);
        }
    }
}

void PolybeatAudioProcessorEditor::resized()
{
    const float scale = std::min(
        static_cast<float>(getWidth()) / PolybeatAudioProcessor::defaultEditorWidth,
        static_cast<float>(getHeight()) / PolybeatAudioProcessor::defaultEditorHeight);
    scaledContent.setBounds(0, 0,
                            PolybeatAudioProcessor::defaultEditorWidth,
                            PolybeatAudioProcessor::defaultEditorHeight);
    scaledContent.setTransform(juce::AffineTransform::scale(scale));
    audioProcessor.setEditorSize(getWidth(), getHeight());

    titleLabel.setBounds(56, 34, 210, 36);
    subtitleLabel.setBounds(57, 72, 220, 18);
    manufacturerLabel.setBounds(57, 98, 180, 18);
    tempoLabel.setBounds(300, 34, 110, 16);
    tempoSourceBox.setBounds(300, 57, 142, 35);
    bpmSlider.setBounds(455, 56, 240, 35);
    playButton.setBounds(713, 55, 92, 36);
    statusLabel.setBounds(813, 58, 132, 30);
    aboutButton.setBounds(1124, 55, 88, 34);
    customHintLabel.setBounds(46, 579, 400, 20);
    originalProjectLink.setBounds(520, 579, 340, 20);
    vst3SourceLink.setBounds(875, 579, 335, 20);

    for (int lane = 0; lane < PolybeatAudioProcessor::laneCount; ++lane)
    {
        const int y = 184 + lane * 73;
        laneNameLabels[static_cast<size_t>(lane)].setBounds(48, y + 4, 58, 26);
        soundBoxes[static_cast<size_t>(lane)].setBounds(108, y + 7, 114, 34);
        divisionSliders[static_cast<size_t>(lane)].setBounds(234, y + 7, 94, 34);
        divisionLabels[static_cast<size_t>(lane)].setBounds(328, y + 7, 48, 34);
        activeStepLabels[static_cast<size_t>(lane)].setBounds(900, y + 8, 54, 30);
        gainSliders[static_cast<size_t>(lane)].setBounds(965, y + 7, 120, 34);
        browseButtons[static_cast<size_t>(lane)].setBounds(1098, y + 6, 78, 28);
        sampleLabels[static_cast<size_t>(lane)].setBounds(1085, y + 35, 135, 18);

        const int divisionCount = audioProcessor.getDivisionCount(lane);
        const float cellWidth = static_cast<float>(
            stepGridWidth - stepButtonGap * (divisionCount - 1)) / divisionCount;
        for (int step = 0; step < PolybeatAudioProcessor::maxDivisionCount; ++step)
        {
            auto& button = stepButtons[static_cast<size_t>(lane)][static_cast<size_t>(step)];
            const bool isVisible = step < divisionCount;
            button.setVisible(isVisible);
            if (isVisible)
            {
                const int buttonX = stepGridX + static_cast<int>(std::lround(
                    step * (cellWidth + stepButtonGap)));
                const int buttonWidth = static_cast<int>(std::lround(cellWidth));
                button.setBounds(buttonX, y + 14, buttonWidth, 32);
            }
        }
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
        if (audioProcessor.getStepPattern(lane)
            != displayedStepPatterns[static_cast<size_t>(lane)])
        {
            refreshStepLane(lane);
        }

        const auto index = static_cast<size_t>(lane);
        const int currentStep = audioProcessor.getCurrentStep(lane);
        if (currentStep != displayedPlayheadSteps[index])
        {
            displayedPlayheadSteps[index] = currentStep;
            for (int step = 0; step < PolybeatAudioProcessor::maxDivisionCount; ++step)
            {
                auto& button = stepButtons[index][static_cast<size_t>(step)];
                button.getProperties().set("polybeatPlayhead",
                                            step == currentStep && step
                                                < audioProcessor.getDivisionCount(lane));
                button.repaint();
            }
        }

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

void PolybeatAudioProcessorEditor::refreshStepLane(int lane)
{
    if (lane < 0 || lane >= PolybeatAudioProcessor::laneCount)
        return;

    const auto index = static_cast<size_t>(lane);
    const auto pattern = audioProcessor.getStepPattern(lane);
    const int divisionCount = audioProcessor.getDivisionCount(lane);
    displayedStepPatterns[index] = pattern;
    activeStepLabels[index].setText(
        juce::String(audioProcessor.getActiveStepCount(lane)) + " / "
            + juce::String(divisionCount),
        juce::dontSendNotification);

    for (int step = 0; step < PolybeatAudioProcessor::maxDivisionCount; ++step)
    {
        auto& button = stepButtons[index][static_cast<size_t>(step)];
        const bool isVisible = step < divisionCount;
        button.setVisible(isVisible);
        const bool isEnabled = isVisible
            && (pattern & static_cast<std::uint16_t>(1u << step)) != 0;
        button.setToggleState(isEnabled, juce::dontSendNotification);
        button.getProperties().set("polybeatPlayhead",
                                   step == displayedPlayheadSteps[index] && isVisible);
        button.repaint();
    }
}
