#include "PluginProcessor.h"

#include "PluginEditor.h"

#include <BinaryData.h>

#include <cmath>

namespace
{
constexpr double beatsPerBar = 4.0;
constexpr double gridTolerance = 1.0e-9;
constexpr std::array<const char*, PolybeatAudioProcessor::laneCount> laneNames {
    "Kick", "Snare", "Hi-hat", "Conga", "Cowbell"
};

juce::String pathPropertyForLane(int lane)
{
    return "customSamplePath" + juce::String(lane);
}

juce::String stepPatternPropertyForLane(int lane)
{
    return "stepPattern" + juce::String(lane);
}

std::uint16_t activeDivisionMask(int divisionCount)
{
    const int divisions = juce::jlimit(1, PolybeatAudioProcessor::maxDivisionCount,
                                       divisionCount);
    if (divisions == PolybeatAudioProcessor::maxDivisionCount)
        return 0xffff;
    return static_cast<std::uint16_t>((1u << divisions) - 1u);
}

std::uint16_t migrateLegacyPatternToDivisions(std::uint16_t oldPattern, int divisionCount)
{
    const int divisions = juce::jlimit(1, PolybeatAudioProcessor::maxDivisionCount,
                                       divisionCount);
    std::uint16_t pattern = 0;
    for (int division = 0; division < divisions; ++division)
    {
        const int oldStep = static_cast<int>(std::lround(
            static_cast<double>(division * PolybeatAudioProcessor::maxDivisionCount)
            / divisions)) % PolybeatAudioProcessor::maxDivisionCount;
        if ((oldPattern & static_cast<std::uint16_t>(1u << oldStep)) != 0)
            pattern |= static_cast<std::uint16_t>(1u << division);
    }

    return pattern;
}

int countEnabledSteps(std::uint16_t pattern)
{
    int count = 0;
    while (pattern != 0)
    {
        count += static_cast<int>(pattern & 1u);
        pattern = static_cast<std::uint16_t>(pattern >> 1);
    }
    return count;
}
}

PolybeatAudioProcessor::PolybeatAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "PolybeatState", createParameterLayout())
{
    formatManager.registerBasicFormats();

    builtInSamples[0] = readBuiltInSample(BinaryData::kick_wav, BinaryData::kick_wavSize);
    builtInSamples[1] = readBuiltInSample(BinaryData::snare_wav, BinaryData::snare_wavSize);
    builtInSamples[2] = readBuiltInSample(BinaryData::hihat_wav, BinaryData::hihat_wavSize);
    builtInSamples[3] = readBuiltInSample(BinaryData::conga_wav, BinaryData::conga_wavSize);
    builtInSamples[4] = readBuiltInSample(BinaryData::cowbell_wav, BinaryData::cowbell_wavSize);

    for (int lane = 0; lane < laneCount; ++lane)
    {
        state.state.setProperty(pathPropertyForLane(lane), juce::String(), nullptr);
        const int divisionCount = static_cast<int>(std::lround(
            state.getRawParameterValue(divisionParameterId(lane))->load()));
        stepPatterns[static_cast<size_t>(lane)].store(0xffff, std::memory_order_relaxed);
        lastStepPatternParameterValues[static_cast<size_t>(lane)].store(
            0xffff, std::memory_order_relaxed);
        lastDivisionCounts[static_cast<size_t>(lane)].store(
            divisionCount, std::memory_order_relaxed);
        state.state.setProperty(stepPatternPropertyForLane(lane),
                                0xffff, nullptr);
    }
    state.state.setProperty("stepGridVersion", 2, nullptr);

    resetGridPositions();
}

void PolybeatAudioProcessor::prepareToPlay(double newSampleRate, int)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    internalPpqPosition = 0.0;
    resetGridPositions();
}

void PolybeatAudioProcessor::releaseResources()
{
    for (auto& voice : voices)
        voice.playing = false;
}

bool PolybeatAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void PolybeatAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    midiMessages.clear();
    buffer.clear();

    const bool followsDaw = state.getRawParameterValue("tempoSource")->load() >= 0.5f;
    const bool changedTempoSource = followsDaw != wasFollowingDaw;
    if (changedTempoSource)
    {
        wasFollowingDaw = followsDaw;
        resetGridPositions();
    }

    bool transportRunning = false;
    double bpm = state.getRawParameterValue("internalBpm")->load();
    double hostPpq = 0.0;

    if (followsDaw)
    {
        internalPlaying.store(false, std::memory_order_relaxed);
        bool receivedHostTiming = false;
        if (auto* hostPlayHead = getPlayHead())
        {
            if (const auto position = hostPlayHead->getPosition())
            {
                const auto hostTempo = position->getBpm();
                const auto hostPosition = position->getPpqPosition();
                if (hostTempo && hostPosition && *hostTempo > 0.0)
                {
                    bpm = *hostTempo;
                    hostPpq = *hostPosition;
                    transportRunning = position->getIsPlaying();
                    dawTempo.store(bpm, std::memory_order_relaxed);
                    dawPlaying.store(transportRunning, std::memory_order_relaxed);
                    receivedHostTiming = true;
                }
            }
        }

        if (!receivedHostTiming)
            dawTempo.store(0.0, std::memory_order_relaxed);

        if (!transportRunning)
        {
            dawPlaying.store(false, std::memory_order_relaxed);
            resetGridPositions();
        }
    }
    else
    {
        dawPlaying.store(false, std::memory_order_relaxed);
        const bool shouldPlay = internalPlaying.load(std::memory_order_relaxed);
        if (shouldPlay != wasInternalPlaying)
        {
            wasInternalPlaying = shouldPlay;
            if (shouldPlay)
                internalPpqPosition = 0.0;
            resetGridPositions();
        }
        transportRunning = shouldPlay;
    }

    if (bpm <= 0.0)
        bpm = 120.0;

    const double beatsPerSample = bpm / (60.0 * sampleRate);
    std::array<int, laneCount> divisions {};
    std::array<float, laneCount> gains {};
    for (int lane = 0; lane < laneCount; ++lane)
    {
        const auto index = static_cast<size_t>(lane);
        divisions[index] =
            juce::jlimit(1, maxDivisionCount, static_cast<int>(std::lround(
                state.getRawParameterValue(divisionParameterId(lane))->load())));
        const int previousDivision = lastDivisionCounts[index].exchange(
            divisions[index], std::memory_order_relaxed);
        if (previousDivision != divisions[index])
            lastGridPositions[index] = -1;

        const int patternValue = juce::jlimit(0, 65535, static_cast<int>(std::lround(
            state.getRawParameterValue(stepPatternParameterId(lane))->load())));
        const int previousPatternValue = lastStepPatternParameterValues[index].exchange(
            patternValue, std::memory_order_relaxed);
        if (previousPatternValue != patternValue)
            stepPatterns[index].store(static_cast<std::uint16_t>(patternValue),
                                      std::memory_order_release);
        gains[static_cast<size_t>(lane)] =
            juce::jlimit(0.0f, 1.0f, state.getRawParameterValue(gainParameterId(lane))->load());
    }

    const int outputChannels = buffer.getNumChannels();
    const int sampleCount = buffer.getNumSamples();

    for (int sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        const double ppqPosition = followsDaw
            ? hostPpq + static_cast<double>(sampleIndex) * beatsPerSample
            : internalPpqPosition;

        if (transportRunning)
        {
            for (int lane = 0; lane < laneCount; ++lane)
            {
                const auto index = static_cast<size_t>(lane);
                const int divisionCount = divisions[index];
                const double beatsPerDivision = beatsPerBar / divisionCount;
                const auto gridPosition = static_cast<long long>(
                    std::floor(ppqPosition / beatsPerDivision + gridTolerance));
                const int stepIndex = static_cast<int>(
                    ((gridPosition % divisionCount) + divisionCount) % divisionCount);

                if (gridPosition != lastGridPositions[index])
                {
                    lastGridPositions[index] = gridPosition;
                    currentSteps[index].store(stepIndex, std::memory_order_relaxed);
                    const auto mask = stepPatterns[index].load(std::memory_order_acquire);
                    if ((mask & static_cast<std::uint16_t>(1u << stepIndex)) != 0)
                        triggerLane(lane);
                }
            }
        }

        for (int lane = 0; lane < laneCount; ++lane)
        {
            auto& voice = voices[static_cast<size_t>(lane)];
            if (!voice.playing || !voice.sample)
                continue;

            const auto& audio = voice.sample->audio;
            const int frame = static_cast<int>(voice.position);
            if (frame >= audio.getNumSamples())
            {
                voice.playing = false;
                continue;
            }

            const int nextFrame = juce::jmin(frame + 1, audio.getNumSamples() - 1);
            const float fraction = static_cast<float>(voice.position - frame);
            const float left = audio.getSample(0, frame)
                + (audio.getSample(0, nextFrame) - audio.getSample(0, frame)) * fraction;
            const float right = audio.getNumChannels() > 1
                ? audio.getSample(1, frame)
                    + (audio.getSample(1, nextFrame) - audio.getSample(1, frame)) * fraction
                : left;
            const float gain = gains[static_cast<size_t>(lane)];

            if (outputChannels > 0)
                buffer.addSample(0, sampleIndex, left * gain);
            if (outputChannels > 1)
                buffer.addSample(1, sampleIndex, right * gain);

            voice.position += voice.sample->sourceSampleRate / sampleRate;
        }

        if (!followsDaw && transportRunning)
            internalPpqPosition += beatsPerSample;
    }
}

juce::AudioProcessorEditor* PolybeatAudioProcessor::createEditor()
{
    return new PolybeatAudioProcessorEditor(*this);
}

void PolybeatAudioProcessor::getStateInformation(juce::MemoryBlock& destinationData)
{
    auto stateCopy = state.copyState();
    for (int lane = 0; lane < laneCount; ++lane)
    {
        const auto pattern = stepPatterns[static_cast<size_t>(lane)].load(
            std::memory_order_acquire);
        stateCopy.setProperty(stepPatternPropertyForLane(lane),
                              static_cast<int>(pattern), nullptr);
    }
    stateCopy.setProperty("stepGridVersion", 2, nullptr);
    stateCopy.setProperty("editorWidth", editorWidth.load(std::memory_order_relaxed), nullptr);
    stateCopy.setProperty("editorHeight", editorHeight.load(std::memory_order_relaxed), nullptr);

    if (const auto xml = stateCopy.createXml())
        copyXmlToBinary(*xml, destinationData);
}

void PolybeatAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(state.state.getType()))
        {
            state.replaceState(juce::ValueTree::fromXml(*xml));
            setEditorSize(
                static_cast<int>(state.state.getProperty("editorWidth", defaultEditorWidth)),
                static_cast<int>(state.state.getProperty("editorHeight", defaultEditorHeight)),
                false);
            const int savedGridVersion =
                static_cast<int>(state.state.getProperty("stepGridVersion", 0));
            for (int lane = 0; lane < laneCount; ++lane)
            {
                const auto index = static_cast<size_t>(lane);
                const int divisionCount = juce::jlimit(1, maxDivisionCount,
                    static_cast<int>(std::lround(
                        state.getRawParameterValue(divisionParameterId(lane))->load())));
                lastDivisionCounts[index].store(divisionCount, std::memory_order_relaxed);

                const auto property = stepPatternPropertyForLane(lane);
                auto pattern = state.state.hasProperty(property)
                    ? static_cast<std::uint16_t>(
                        static_cast<int>(state.state.getProperty(property)) & 0xffff)
                    : static_cast<std::uint16_t>(0xffff);
                if (savedGridVersion < 2 && state.state.hasProperty(property))
                    pattern = migrateLegacyPatternToDivisions(pattern, divisionCount);

                stepPatterns[index].store(pattern, std::memory_order_release);
                lastStepPatternParameterValues[index].store(
                    static_cast<int>(pattern), std::memory_order_relaxed);
                if (auto* parameter = state.getParameter(stepPatternParameterId(lane)))
                    parameter->setValue(parameter->convertTo0to1(static_cast<float>(pattern)));
                state.state.setProperty(property, static_cast<int>(pattern), nullptr);

                const auto path = getCustomSamplePath(lane);
                if (path.isNotEmpty())
                    loadCustomSample(lane, juce::File(path));
            }
            state.state.setProperty("stepGridVersion", 2, nullptr);
            resetGridPositions();
        }
    }
}

juce::String PolybeatAudioProcessor::soundParameterId(int lane)
{
    return "sound" + juce::String(lane);
}

juce::String PolybeatAudioProcessor::divisionParameterId(int lane)
{
    return "division" + juce::String(lane);
}

juce::String PolybeatAudioProcessor::gainParameterId(int lane)
{
    return "gain" + juce::String(lane);
}

juce::String PolybeatAudioProcessor::stepPatternParameterId(int lane)
{
    return "stepPatternMask" + juce::String(lane);
}

void PolybeatAudioProcessor::setInternalPlaying(bool shouldPlay)
{
    if (!isFollowingDaw())
        internalPlaying.store(shouldPlay, std::memory_order_relaxed);
}

bool PolybeatAudioProcessor::isInternalPlaying() const
{
    return internalPlaying.load(std::memory_order_relaxed);
}

bool PolybeatAudioProcessor::isFollowingDaw() const
{
    return state.getRawParameterValue("tempoSource")->load() >= 0.5f;
}

double PolybeatAudioProcessor::getDisplayedTempo() const
{
    if (isFollowingDaw())
    {
        const double currentDawTempo = dawTempo.load(std::memory_order_relaxed);
        return currentDawTempo > 0.0 ? currentDawTempo : 0.0;
    }

    return state.getRawParameterValue("internalBpm")->load();
}

bool PolybeatAudioProcessor::isDawPlaying() const
{
    return dawPlaying.load(std::memory_order_relaxed);
}

juce::Point<int> PolybeatAudioProcessor::getEditorSize() const
{
    return {
        editorWidth.load(std::memory_order_relaxed),
        editorHeight.load(std::memory_order_relaxed)
    };
}

void PolybeatAudioProcessor::setEditorSize(int width, int height, bool notifyHost)
{
    const double minScale = juce::jmax(
        static_cast<double>(minEditorWidth) / defaultEditorWidth,
        static_cast<double>(minEditorHeight) / defaultEditorHeight);
    const double maxScale = juce::jmin(
        static_cast<double>(maxEditorWidth) / defaultEditorWidth,
        static_cast<double>(maxEditorHeight) / defaultEditorHeight);
    const double requestedScale = 0.5 * (
        static_cast<double>(width) / defaultEditorWidth
        + static_cast<double>(height) / defaultEditorHeight);
    const double scale = juce::jlimit(minScale, maxScale, requestedScale);

    const int updatedWidth = static_cast<int>(std::lround(defaultEditorWidth * scale));
    const int updatedHeight = static_cast<int>(std::lround(defaultEditorHeight * scale));
    const int previousWidth = editorWidth.exchange(updatedWidth, std::memory_order_relaxed);
    const int previousHeight = editorHeight.exchange(updatedHeight, std::memory_order_relaxed);

    if (notifyHost && (previousWidth != updatedWidth || previousHeight != updatedHeight))
        updateHostDisplay(juce::AudioProcessorListener::ChangeDetails{}
                              .withNonParameterStateChanged(true));
}

void PolybeatAudioProcessor::setStepEnabled(int lane, int step, bool enabled)
{
    if (lane < 0 || lane >= laneCount || step < 0 || step >= getDivisionCount(lane))
        return;

    const auto index = static_cast<size_t>(lane);
    const auto stepBit = static_cast<std::uint16_t>(1u << step);
    auto pattern = stepPatterns[index].load(std::memory_order_acquire);
    std::uint16_t updated = pattern;

    do
    {
        updated = enabled ? static_cast<std::uint16_t>(pattern | stepBit)
                          : static_cast<std::uint16_t>(pattern & ~stepBit);
    }
    while (!stepPatterns[index].compare_exchange_weak(
        pattern, updated, std::memory_order_acq_rel, std::memory_order_acquire));

    lastStepPatternParameterValues[index].store(
        static_cast<int>(updated), std::memory_order_relaxed);
    if (auto* parameter = state.getParameter(stepPatternParameterId(lane)))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(
            parameter->convertTo0to1(static_cast<float>(updated)));
        parameter->endChangeGesture();
    }
    state.state.setProperty(stepPatternPropertyForLane(lane),
                            static_cast<int>(updated), nullptr);
}

std::uint16_t PolybeatAudioProcessor::getStepPattern(int lane) const
{
    if (lane < 0 || lane >= laneCount)
        return 0;
    return stepPatterns[static_cast<size_t>(lane)].load(std::memory_order_acquire);
}

int PolybeatAudioProcessor::getActiveStepCount(int lane) const
{
    return countEnabledSteps(static_cast<std::uint16_t>(
        getStepPattern(lane) & activeDivisionMask(getDivisionCount(lane))));
}

int PolybeatAudioProcessor::getDivisionCount(int lane) const
{
    if (lane < 0 || lane >= laneCount)
        return 1;
    return juce::jlimit(1, maxDivisionCount, static_cast<int>(std::lround(
        state.getRawParameterValue(divisionParameterId(lane))->load())));
}

int PolybeatAudioProcessor::getCurrentStep(int lane) const
{
    if (lane < 0 || lane >= laneCount)
        return -1;
    return currentSteps[static_cast<size_t>(lane)].load(std::memory_order_relaxed);
}

bool PolybeatAudioProcessor::loadCustomSample(int lane, const juce::File& file)
{
    if (lane < 0 || lane >= laneCount || !file.existsAsFile())
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
        return false;

    constexpr double maxSeconds = 60.0;
    if (static_cast<double>(reader->lengthInSamples) > reader->sampleRate * maxSeconds)
        return false;

    auto sample = readSample(*reader);
    if (!sample || sample->audio.getNumSamples() == 0)
        return false;

    std::atomic_store_explicit(&customSamples[static_cast<size_t>(lane)],
                               std::move(sample),
                               std::memory_order_release);
    state.state.setProperty(pathPropertyForLane(lane), file.getFullPathName(), nullptr);

    if (auto* parameter = state.getParameter(soundParameterId(lane)))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->convertTo0to1(5.0f));
        parameter->endChangeGesture();
    }

    return true;
}

juce::String PolybeatAudioProcessor::getCustomSamplePath(int lane) const
{
    if (lane < 0 || lane >= laneCount)
        return {};

    return state.state.getProperty(pathPropertyForLane(lane)).toString();
}

bool PolybeatAudioProcessor::hasCustomSample(int lane) const
{
    if (lane < 0 || lane >= laneCount)
        return false;

    return static_cast<bool>(std::atomic_load_explicit(
        &customSamples[static_cast<size_t>(lane)], std::memory_order_acquire));
}

juce::AudioProcessorValueTreeState::ParameterLayout
PolybeatAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout parameters;
    const juce::StringArray soundChoices { "Kick", "Snare", "Hi-hat", "Conga", "Cowbell", "Custom" };

    parameters.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "tempoSource", 1 }, "Tempo source",
        juce::StringArray { "Internal", "Follow DAW" }, 0));
    parameters.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "internalBpm", 1 }, "Internal BPM",
        juce::NormalisableRange<float> { 30.0f, 300.0f, 0.1f }, 120.0f));

    for (int lane = 0; lane < laneCount; ++lane)
    {
        parameters.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { soundParameterId(lane), 1 },
            juce::String(laneNames[static_cast<size_t>(lane)]) + " sound",
            soundChoices, lane));
        parameters.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID { divisionParameterId(lane), 1 },
            juce::String(laneNames[static_cast<size_t>(lane)]) + " division",
            1, maxDivisionCount, 4));
        parameters.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID { stepPatternParameterId(lane), 1 },
            juce::String(laneNames[static_cast<size_t>(lane)]) + " step pattern",
            0, 65535, 0xffff));
        parameters.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { gainParameterId(lane), 1 },
            juce::String(laneNames[static_cast<size_t>(lane)]) + " level",
            juce::NormalisableRange<float> { 0.0f, 1.0f, 0.001f }, 0.8f));
    }

    return parameters;
}

std::shared_ptr<const PolybeatAudioProcessor::SampleData>
PolybeatAudioProcessor::readSample(juce::AudioFormatReader& reader) const
{
    if (reader.lengthInSamples <= 0 || reader.sampleRate <= 0.0)
        return {};

    const int frames = static_cast<int>(juce::jmin<int64>(
        reader.lengthInSamples, static_cast<int64>(reader.sampleRate * 60.0)));
    const int channels = juce::jlimit(1, 2, static_cast<int>(reader.numChannels));
    auto sample = std::make_shared<SampleData>();
    sample->audio.setSize(channels, frames);
    sample->sourceSampleRate = reader.sampleRate;

    if (!reader.read(&sample->audio, 0, frames, 0, true, true))
        return {};

    return sample;
}

std::shared_ptr<const PolybeatAudioProcessor::SampleData>
PolybeatAudioProcessor::readBuiltInSample(const void* data, int size)
{
    auto stream = std::make_unique<juce::MemoryInputStream>(data, static_cast<size_t>(size), false);
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(std::move(stream)));
    return reader ? readSample(*reader) : nullptr;
}

void PolybeatAudioProcessor::triggerLane(int lane)
{
    const int soundChoice = static_cast<int>(std::lround(
        state.getRawParameterValue(soundParameterId(lane))->load()));

    std::shared_ptr<const SampleData> selectedSample;
    if (soundChoice == 5)
        selectedSample = std::atomic_load_explicit(&customSamples[static_cast<size_t>(lane)],
                                                   std::memory_order_acquire);
    else if (soundChoice >= 0 && soundChoice < laneCount)
        selectedSample = builtInSamples[static_cast<size_t>(soundChoice)];

    auto& voice = voices[static_cast<size_t>(lane)];
    voice.sample = std::move(selectedSample);
    voice.position = 0.0;
    voice.playing = static_cast<bool>(voice.sample);
}

void PolybeatAudioProcessor::resetGridPositions()
{
    lastGridPositions.fill(-1);
    for (auto& currentStep : currentSteps)
        currentStep.store(-1, std::memory_order_relaxed);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PolybeatAudioProcessor();
}
