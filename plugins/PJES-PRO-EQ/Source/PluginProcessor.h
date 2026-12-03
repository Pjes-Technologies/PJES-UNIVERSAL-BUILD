#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>

class PJESUniversalPluginAudioProcessor
    : public juce::AudioProcessor
{
public:
    PJESUniversalPluginAudioProcessor();
    ~PJESUniversalPluginAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    void processBlock(juce::AudioBuffer<float>&,
                      juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index,
                           const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destinationData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameters()
    {
        return parameters;
    }

    static constexpr int maximumBands = 8;

private:
    struct BiquadCoefficients
    {
        float b0 = 1.0f;
        float b1 = 0.0f;
        float b2 = 0.0f;
        float a1 = 0.0f;
        float a2 = 0.0f;
    };

    struct BiquadState
    {
        float z1 = 0.0f;
        float z2 = 0.0f;

        float process(float input, const BiquadCoefficients& c) noexcept
        {
            const float output = c.b0 * input + z1;
            z1 = c.b1 * input - c.a1 * output + z2;
            z2 = c.b2 * input - c.a2 * output;
            return output;
        }

        void reset() noexcept
        {
            z1 = 0.0f;
            z2 = 0.0f;
        }
    };

    struct BandParameterPointers
    {
        std::atomic<float>* frequency = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* q = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* solo = nullptr;
    };

    struct BandRuntime
    {
        BiquadCoefficients coefficients;
        std::array<BiquadState, 2> channelStates;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> frequencySmoother;
        juce::SmoothedValue<float> gainSmoother;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> qSmoother;
        int previousType = -1;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout
        createParameterLayout();

    static BiquadCoefficients calculateCoefficients(
        int type,
        float frequency,
        float gainDb,
        float q,
        double sampleRate) noexcept;

    void cacheParameterPointers();

    juce::AudioProcessorValueTreeState parameters;

    std::atomic<float>* inputGainParameter = nullptr;
    std::atomic<float>* outputGainParameter = nullptr;
    std::atomic<float>* bypassParameter = nullptr;

    std::array<BandParameterPointers, maximumBands> bandParameters;
    std::array<BandRuntime, maximumBands> bandRuntime;

    juce::SmoothedValue<float> inputGainSmoother;
    juce::SmoothedValue<float> outputGainSmoother;

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        PJESUniversalPluginAudioProcessor)
};
