#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

class DistanceAudioProcessor : public juce::AudioProcessor
{
public:
    DistanceAudioProcessor();
    ~DistanceAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // Factory presets
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Peak levels for the meters (editor reads and resets them)
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f };

private:
    using Filter = juce::dsp::StateVariableTPTFilter<float>;
    using Delay  = juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>;

    std::atomic<int> currentPreset { 0 };

    std::atomic<float> *pDistance = nullptr, *pPreDelay = nullptr, *pWidth = nullptr, *pLevel = nullptr,
                       *pDucking = nullptr, *pRoomType = nullptr, *pFilter = nullptr, *pMode = nullptr,
                       *pAzimuth = nullptr, *pElevation = nullptr, *pLevelDrop = nullptr, *pAir = nullptr,
                       *pRoom = nullptr, *pMix = nullptr;

    juce::SmoothedValue<float> distSm, preSm, widthSm, levelSm, duckSm, filtSm,
                               azSm, elSm, dropSm, airSm, roomSm, mixSm;

    Filter airLP, elevHP, shadowL, shadowR, outHP, outLP;
    Delay  itdL, itdR, preDelay;
    juce::Reverb reverb;

    float duckEnv = 0.0f;
    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DistanceAudioProcessor)
};
