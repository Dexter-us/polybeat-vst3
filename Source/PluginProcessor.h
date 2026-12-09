#pragma once

#include <JuceHeader.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

class PolybeatAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int laneCount = 5;
    static constexpr int maxDivisionCount = 16;
    static constexpr int defaultEditorWidth = 1260;
    static constexpr int defaultEditorHeight = 610;
    static constexpr int minEditorWidth = 800;
    static constexpr int minEditorHeight = 387;
    static constexpr int maxEditorWidth = 2000;
    static constexpr int maxEditorHeight = 968;

    PolybeatAudioProcessor();
    ~PolybeatAudioProcessor() override = default;

    void prepareToPlay(double newSampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 60.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destinationData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState state;

    static juce::String soundParameterId(int lane);
    static juce::String divisionParameterId(int lane);
    static juce::String gainParameterId(int lane);
    static juce::String stepPatternParameterId(int lane);

    void setInternalPlaying(bool shouldPlay);
    bool isInternalPlaying() const;
    bool isFollowingDaw() const;
    double getDisplayedTempo() const;
    bool isDawPlaying() const;
    juce::Point<int> getEditorSize() const;
    void setEditorSize(int width, int height, bool notifyHost = true);
    void setStepEnabled(int lane, int step, bool enabled);
    std::uint16_t getStepPattern(int lane) const;
    int getDivisionCount(int lane) const;
    int getActiveStepCount(int lane) const;
    int getCurrentStep(int lane) const;
    bool loadCustomSample(int lane, const juce::File& file);
    juce::String getCustomSamplePath(int lane) const;
    bool hasCustomSample(int lane) const;

private:
    struct SampleData
    {
        juce::AudioBuffer<float> audio;
        double sourceSampleRate = 44100.0;
    };

    struct Voice
    {
        std::shared_ptr<const SampleData> sample;
        double position = 0.0;
        bool playing = false;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    std::shared_ptr<const SampleData> readSample(juce::AudioFormatReader& reader) const;
    std::shared_ptr<const SampleData> readBuiltInSample(const void* data, int size);
    void triggerLane(int lane);
    void resetGridPositions();

    juce::AudioFormatManager formatManager;
    std::array<std::shared_ptr<const SampleData>, laneCount> builtInSamples;
    std::array<std::shared_ptr<const SampleData>, laneCount> customSamples;
    std::array<Voice, laneCount> voices;
    std::array<long long, laneCount> lastGridPositions{};
    std::array<std::atomic<std::uint16_t>, laneCount> stepPatterns {};
    std::array<std::atomic<int>, laneCount> lastDivisionCounts {};
    std::array<std::atomic<int>, laneCount> lastStepPatternParameterValues {};
    double sampleRate = 44100.0;
    double internalPpqPosition = 0.0;
    bool wasInternalPlaying = false;
    bool wasFollowingDaw = false;

    std::atomic<bool> internalPlaying { false };
    std::atomic<bool> dawPlaying { false };
    std::atomic<double> dawTempo { 0.0 };
    std::array<std::atomic<int>, laneCount> currentSteps {};
    std::atomic<int> editorWidth { defaultEditorWidth };
    std::atomic<int> editorHeight { defaultEditorHeight };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PolybeatAudioProcessor)
};
