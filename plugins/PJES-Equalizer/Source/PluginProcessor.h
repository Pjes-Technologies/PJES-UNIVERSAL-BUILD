#pragma once

#include <JuceHeader.h>
#include <array>

class PJESEqualizerAudioProcessor : public juce::AudioProcessor
{
public:
    PJESEqualizerAudioProcessor();
    ~PJESEqualizerAudioProcessor() override;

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
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destinationData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameters()
    {
        return parameters;
    }

private:
    using Filter = juce::dsp::ProcessorDuplicator<
        juce::dsp::IIR::Filter<float>,
        juce::dsp::IIR::Coefficients<float>>;

    static juce::AudioProcessorValueTreeState::ParameterLayout
        createParameterLayout();

    void updateFilterCoefficients();

    juce::AudioProcessorValueTreeState parameters;

    std::array<Filter, 8> filters;
    double currentSampleRate = 44100.0;
    std::array<std::array<float, 3>, 8> lastBandSettings{};
    bool filterSettingsInitialised = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        PJESEqualizerAudioProcessor)
};
