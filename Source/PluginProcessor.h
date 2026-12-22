#pragma once
#include <JuceHeader.h>

class TunesProdXAutoTuneAudioProcessor final : public juce::AudioProcessor
{
public:
    TunesProdXAutoTuneAudioProcessor();
    ~TunesProdXAutoTuneAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Tunes-ProdX AutoTune"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    float detectPitchHz();
    float getTargetRatio(float detectedHz) const;
    void updatePitchDetector(const juce::AudioBuffer<float>& buffer, int numSamples);
    float readPitchShifter(int channel, float ratio);

    double currentSampleRate = 44100.0;
    int analysisWrite = 0;
    int analysisSamples = 0;
    static constexpr int analysisSize = 2048;
    std::array<float, analysisSize> analysisBuffer {};
    std::vector<std::vector<float>> delayBuffers;
    std::vector<int> delayWrite;
    std::vector<float> phase;
    float smoothedRatio = 1.0f;
    float detectedFrequency = 0.0f;
    int samplesSinceAnalysis = 0;
    int analysisInterval = 256;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TunesProdXAutoTuneAudioProcessor)
};
