#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>

class PJESUniversalPluginAudioProcessor : public juce::AudioProcessor
{
public:
    PJESUniversalPluginAudioProcessor();
    ~PJESUniversalPluginAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override;

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::AudioProcessorValueTreeState& getParameters() { return parameters; }

    static constexpr int maximumBands = 8;
    static constexpr int spectrumBins = 512;

    float getInputPeakL() const noexcept { return inputPeakL.load(); }
    float getInputPeakR() const noexcept { return inputPeakR.load(); }
    float getOutputPeakL() const noexcept { return outputPeakL.load(); }
    float getOutputPeakR() const noexcept { return outputPeakR.load(); }
    float getSpectrumPre(int bin) const noexcept { return spectrumPre[juce::jlimit(0, spectrumBins - 1, bin)].load(); }
    float getSpectrumPost(int bin) const noexcept { return spectrumPost[juce::jlimit(0, spectrumBins - 1, bin)].load(); }

private:
    struct BiquadCoefficients { float b0=1,b1=0,b2=0,a1=0,a2=0; };
    struct BiquadState
    {
        float z1=0,z2=0;
        float process(float input, const BiquadCoefficients& c) noexcept
        {
            float output = c.b0*input + z1;
            z1 = c.b1*input - c.a1*output + z2;
            z2 = c.b2*input - c.a2*output;
            return output;
        }
        void reset() noexcept { z1=z2=0; }
    };

    struct BandParameterPointers
    {
        std::atomic<float>* frequency=nullptr,*gain=nullptr,*q=nullptr,*type=nullptr,*bypass=nullptr,*solo=nullptr;
    };

    struct BandRuntime
    {
        BiquadCoefficients coefficients;
        std::array<BiquadState,2> channelStates;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> frequencySmoother;
        juce::SmoothedValue<float> gainSmoother;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> qSmoother;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static BiquadCoefficients calculateCoefficients(int type,float frequency,float gainDb,float q,double sampleRate) noexcept;
    void cacheParameterPointers();

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* inputGainParameter=nullptr,*outputGainParameter=nullptr,*bypassParameter=nullptr;
    std::atomic<float>* resonanceParameter=nullptr,*resonanceAmountParameter=nullptr;
    std::atomic<float>* deesserParameter=nullptr,*deesserThresholdParameter=nullptr,*deesserAmountParameter=nullptr,*deesserFrequencyParameter=nullptr;
    std::atomic<float>* autoGainParameter=nullptr,*stereoParameter=nullptr,*oledParameter=nullptr,*analyserModeParameter=nullptr;

    std::array<BandParameterPointers,maximumBands> bandParameters;
    std::array<BandRuntime,maximumBands> bandRuntime;

    juce::SmoothedValue<float> inputGainSmoother, outputGainSmoother, autoGainSmoother;
    double currentSampleRate=44100.0;

    // Conservatively controlled resonance notches
    std::array<BiquadState,3> resonanceStatesL, resonanceStatesR;
    std::array<BiquadCoefficients,3> resonanceCoefficients;

    // De-esser state: high-frequency emphasis is approximated by a one-pole detector high-pass
    float deesserDetectorStateL=0.0f,deesserDetectorStateR=0.0f;
    float deesserEnvelopeL=0.0f,deesserEnvelopeR=0.0f;

    // 5 ms stereo-linked lookahead limiter
    juce::AudioBuffer<float> limiterDelay;
    int limiterDelayIndex=0, limiterLookaheadSamples=240;
    float limiterGain=1.0f;

    std::array<std::atomic<float>,spectrumBins> spectrumPre, spectrumPost;
    std::atomic<float> inputPeakL{-100.0f},inputPeakR{-100.0f},outputPeakL{-100.0f},outputPeakR{-100.0f};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PJESUniversalPluginAudioProcessor)
};
