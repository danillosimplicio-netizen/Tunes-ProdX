#include "PluginProcessor.h"

namespace
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;
}

juce::AudioProcessorValueTreeState::ParameterLayout TunesProdXAutoTuneAudioProcessor::createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using APC = juce::AudioParameterChoice;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<APC>("root", "Key", juce::StringArray{
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0));
    layout.add(std::make_unique<APC>("scale", "Scale", juce::StringArray{
        "Chromatic", "Major", "Minor"}, 2));
    layout.add(std::make_unique<APF>("retune", "Retune Speed", juce::NormalisableRange<float>(1.0f, 100.0f, 0.1f), 8.0f, " ms"));
    layout.add(std::make_unique<APF>("humanize", "Humanize", 0.0f, 100.0f, 8.0f));
    layout.add(std::make_unique<APF>("mix", "Mix", 0.0f, 1.0f, 1.0f));
    return layout;
}

TunesProdXAutoTuneAudioProcessor::TunesProdXAutoTuneAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

bool TunesProdXAutoTuneAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void TunesProdXAutoTuneAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    const int channels = juce::jmax(1, getTotalNumOutputChannels());
    const int delaySize = juce::jmax(4096, (int) (sampleRate * 0.15));
    delayBuffers.assign((size_t) channels, std::vector<float>((size_t) delaySize, 0.0f));
    delayWrite.assign((size_t) channels, 0);
    phase.assign((size_t) channels, 0.0f);
    analysisBuffer.fill(0.0f);
    analysisWrite = analysisSamples = samplesSinceAnalysis = 0;
    analysisInterval = 256;
    smoothedRatio = 1.0f;
    detectedFrequency = 0.0f;
    juce::ignoreUnused(samplesPerBlock);
}

void TunesProdXAutoTuneAudioProcessor::updatePitchDetector(const juce::AudioBuffer<float>& buffer, int numSamples)
{
    const int channels = buffer.getNumChannels();
    for (int i = 0; i < numSamples; ++i)
    {
        float mono = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            mono += buffer.getReadPointer(ch)[i];
        mono /= (float) juce::jmax(1, channels);
        analysisBuffer[(size_t) analysisWrite] = mono;
        analysisWrite = (analysisWrite + 1) % analysisSize;
        analysisSamples = juce::jmin(analysisSize, analysisSamples + 1);
        if (++samplesSinceAnalysis >= analysisInterval && analysisSamples == analysisSize)
        {
            samplesSinceAnalysis = 0;
            detectedFrequency = detectPitchHz();
        }
    }
}

float TunesProdXAutoTuneAudioProcessor::detectPitchHz()
{
    // Normalized autocorrelation: suitable for monophonic lead vocals.
    double energy = 0.0;
    for (float x : analysisBuffer) energy += (double) x * x;
    if (energy < 1.0e-5) return 0.0f;

    const int minLag = juce::jmax(2, (int) (currentSampleRate / 1000.0));
    const int maxLag = juce::jmin(analysisSize / 2, (int) (currentSampleRate / 75.0));
    float best = 0.0f;
    int bestLag = 0;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double cross = 0.0, e1 = 0.0, e2 = 0.0;
        for (int i = 0; i < analysisSize - lag; i += 2)
        {
            const float a = analysisBuffer[(size_t) i];
            const float b = analysisBuffer[(size_t) (i + lag)];
            cross += (double) a * b;
            e1 += (double) a * a;
            e2 += (double) b * b;
        }
        const float score = (float) (cross / std::sqrt(e1 * e2 + 1.0e-12));
        if (score > best) { best = score; bestLag = lag; }
    }
    if (best < 0.55f || bestLag == 0) return 0.0f;
    return (float) currentSampleRate / (float) bestLag;
}

float TunesProdXAutoTuneAudioProcessor::getTargetRatio(float hz) const
{
    if (hz < 70.0f || hz > 1100.0f) return 1.0f;
    const int root = (int) parameters.getRawParameterValue("root")->load();
    const int scale = (int) parameters.getRawParameterValue("scale")->load();
    const float midi = 69.0f + 12.0f * std::log2(hz / 440.0f);
    const int nearest = (int) std::round(midi);
    const int major[] = {0, 2, 4, 5, 7, 9, 11};
    const int minor[] = {0, 2, 3, 5, 7, 8, 10};
    int bestNote = nearest;
    float bestDistance = 1000.0f;
    for (int note = nearest - 6; note <= nearest + 6; ++note)
    {
        int relative = (note - root) % 12;
        if (relative < 0) relative += 12;
        bool allowed = scale == 0;
        if (scale == 1) allowed = std::find(std::begin(major), std::end(major), relative) != std::end(major);
        if (scale == 2) allowed = std::find(std::begin(minor), std::end(minor), relative) != std::end(minor);
        const float distance = std::abs(midi - (float) note);
        if (allowed && distance < bestDistance) { bestDistance = distance; bestNote = note; }
    }
    const float targetHz = 440.0f * std::pow(2.0f, ((float) bestNote - 69.0f) / 12.0f);
    return targetHz / hz;
}

float TunesProdXAutoTuneAudioProcessor::readPitchShifter(int channel, float ratio)
{
    auto& data = delayBuffers[(size_t) channel];
    const int size = (int) data.size();
    int& write = delayWrite[(size_t) channel];
    float& p = phase[(size_t) channel];
    const float depth = (float) currentSampleRate * 0.045f;
    const float baseDelay = depth + 4.0f;
    const float increment = juce::jlimit(-0.025f, 0.025f, 1.0f - ratio);
    p += std::abs(increment) / depth;
    if (p >= 1.0f) p -= 1.0f;
    const float offsetA = p * depth;
    float offsetB = offsetA + depth * 0.5f;
    if (offsetB >= depth) offsetB -= depth;
    const float delayA = baseDelay + offsetA;
    const float delayB = baseDelay + offsetB;
    auto readAt = [&](float delay)
    {
        float pos = (float) write - delay;
        while (pos < 0.0f) pos += (float) size;
        const int i0 = (int) pos % size;
        const int i1 = (i0 + 1) % size;
        const float frac = pos - std::floor(pos);
        return data[(size_t) i0] + frac * (data[(size_t) i1] - data[(size_t) i0]);
    };
    const float a = readAt(delayA);
    const float b = readAt(delayB);
    const float blend = 0.5f - 0.5f * std::cos(twoPi * p);
    const float out = a * (1.0f - blend) + b * blend;
    write = (write + 1) % size;
    return out;
}

void TunesProdXAutoTuneAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused(midi);
    const int numSamples = buffer.getNumSamples();
    updatePitchDetector(buffer, numSamples);

    const float retuneMs = parameters.getRawParameterValue("retune")->load();
    const float humanize = parameters.getRawParameterValue("humanize")->load() / 100.0f;
    const float mix = parameters.getRawParameterValue("mix")->load();
    const float smoothing = 1.0f - std::exp(-1.0f / (float) (currentSampleRate * (retuneMs * 0.001f + humanize * 0.08f)));
    const float target = detectedFrequency > 0.0f ? getTargetRatio(detectedFrequency) : 1.0f;
    const int channels = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i)
    {
        smoothedRatio += (target - smoothedRatio) * smoothing;
        for (int ch = 0; ch < channels; ++ch)
        {
            const float dry = buffer.getSample(ch, i);
            auto& data = delayBuffers[(size_t) ch];
            data[(size_t) delayWrite[(size_t) ch]] = dry;
            const float wet = readPitchShifter(ch, smoothedRatio);
            buffer.setSample(ch, i, dry * (1.0f - mix) + wet * mix);
        }
    }
}

juce::AudioProcessorEditor* TunesProdXAutoTuneAudioProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor(*this);
}

void TunesProdXAutoTuneAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}

void TunesProdXAutoTuneAudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TunesProdXAutoTuneAudioProcessor();
}
