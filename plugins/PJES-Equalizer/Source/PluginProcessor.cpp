#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout
PJESEqualizerAudioProcessor::createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<AudioParameterFloat>(
        "inputGain", "Input Gain",
        NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

    layout.add(std::make_unique<AudioParameterFloat>(
        "outputGain", "Output Gain",
        NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

    layout.add(std::make_unique<AudioParameterBool>(
        "bypass", "Global Bypass", false));

    const StringArray names {
        "High Pass", "Low Shelf", "Low Mid",
        "Mid", "High Mid", "Presence",
        "High Shelf", "Low Pass"
    };

    for (int i = 0; i < 8; ++i)
    {
        const auto prefix = "band" + String(i + 1);

        layout.add(std::make_unique<AudioParameterFloat>(
            prefix + "Freq", names[i] + " Frequency",
            NormalisableRange<float>(
                20.0f, 20000.0f, 1.0f, 0.25f),
            std::array<float, 8>{30.0f, 120.0f, 250.0f, 800.0f, 2500.0f, 6000.0f, 10000.0f, 18000.0f}[static_cast<size_t>(i)]));

        layout.add(std::make_unique<AudioParameterFloat>(
            prefix + "Gain", names[i] + " Gain",
            NormalisableRange<float>(-18.0f, 18.0f, 0.1f),
            0.0f));

        layout.add(std::make_unique<AudioParameterFloat>(
            prefix + "Q", names[i] + " Q",
            NormalisableRange<float>(0.1f, 10.0f, 0.01f),
            0.707f));

        layout.add(std::make_unique<AudioParameterBool>(
            prefix + "Enabled", names[i] + " Enabled", true));
    }

    return layout;
}

PJESEqualizerAudioProcessor::PJESEqualizerAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", AudioChannelSet::stereo(), true)
        .withOutput("Output", AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr,
                 "PJES_EQUALIZER_PARAMETERS",
                 createParameterLayout())
{
}

PJESEqualizerAudioProcessor::~PJESEqualizerAudioProcessor() = default;

void PJESEqualizerAudioProcessor::prepareToPlay(
    double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec spec {
        sampleRate,
        static_cast<juce::uint32>(samplesPerBlock),
        static_cast<juce::uint32>(getTotalNumOutputChannels())
    };

    for (auto& filter : filters)
    {
        filter.prepare(spec);
        filter.reset();
    }

    filterSettingsInitialised = false;
}

void PJESEqualizerAudioProcessor::releaseResources()
{
    for (auto& filter : filters)
        filter.reset();
}

void PJESEqualizerAudioProcessor::updateFilterCoefficients()
{
    const double safeRate = juce::jmax(1000.0, currentSampleRate);

    for (int i = 0; i < 8; ++i)
    {
        const auto prefix = "band" + juce::String(i + 1);

        const float frequency =
            parameters.getRawParameterValue(prefix + "Freq")->load();

        const float gain =
            parameters.getRawParameterValue(prefix + "Gain")->load();

        const float q =
            parameters.getRawParameterValue(prefix + "Q")->load();

        if (filterSettingsInitialised
            && lastBandSettings[i][0] == frequency
            && lastBandSettings[i][1] == gain
            && lastBandSettings[i][2] == q)
            continue;

        const double freq = juce::jlimit(
            20.0, safeRate * 0.45, static_cast<double>(frequency));

        const double safeQ = juce::jlimit(
            0.1, 10.0, static_cast<double>(q));

        const double gainFactor =
            juce::Decibels::decibelsToGain(static_cast<double>(gain));

        juce::dsp::IIR::Coefficients<float>::Ptr coefficients;

        switch (i)
        {
            case 0:
                coefficients =
                    juce::dsp::IIR::Coefficients<float>::makeHighPass(
                        safeRate, freq, safeQ);
                break;

            case 1:
                coefficients =
                    juce::dsp::IIR::Coefficients<float>::makeLowShelf(
                        safeRate, freq, safeQ, gainFactor);
                break;

            case 6:
                coefficients =
                    juce::dsp::IIR::Coefficients<float>::makeHighShelf(
                        safeRate, freq, safeQ, gainFactor);
                break;

            case 7:
                coefficients =
                    juce::dsp::IIR::Coefficients<float>::makeLowPass(
                        safeRate, freq, safeQ);
                break;

            default:
                coefficients =
                    juce::dsp::IIR::Coefficients<float>::makePeakFilter(
                        safeRate, freq, safeQ, gainFactor);
                break;
        }

        *filters[static_cast<size_t>(i)].state = *coefficients;

        lastBandSettings[i] = { frequency, gain, q };
    }

    filterSettingsInitialised = true;
}

void PJESEqualizerAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    for (int channel = getTotalNumInputChannels();
         channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());

    if (parameters.getRawParameterValue("bypass")->load() > 0.5f)
        return;

    const float inputGain = juce::Decibels::decibelsToGain(
        parameters.getRawParameterValue("inputGain")->load());

    const float outputGain = juce::Decibels::decibelsToGain(
        parameters.getRawParameterValue("outputGain")->load());

    buffer.applyGain(inputGain);

    updateFilterCoefficients();

    juce::dsp::AudioBlock<float> block(buffer);

    for (int i = 0; i < 8; ++i)
    {
        const auto enabled = parameters.getRawParameterValue(
            "band" + juce::String(i + 1) + "Enabled")->load();

        if (enabled > 0.5f)
        {
            juce::dsp::ProcessContextReplacing<float> context(block);
            filters[static_cast<size_t>(i)].process(context);
        }
    }

    buffer.applyGain(outputGain);
}

juce::AudioProcessorEditor*
PJESEqualizerAudioProcessor::createEditor()
{
    return new PJESEqualizerAudioProcessorEditor(*this);
}

bool PJESEqualizerAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String PJESEqualizerAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PJESEqualizerAudioProcessor::acceptsMidi() const
{
    return false;
}

bool PJESEqualizerAudioProcessor::producesMidi() const
{
    return false;
}

bool PJESEqualizerAudioProcessor::isMidiEffect() const
{
    return false;
}

double PJESEqualizerAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int PJESEqualizerAudioProcessor::getNumPrograms()
{
    return 1;
}

int PJESEqualizerAudioProcessor::getCurrentProgram()
{
    return 0;
}

void PJESEqualizerAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String
PJESEqualizerAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void PJESEqualizerAudioProcessor::changeProgramName(
    int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void PJESEqualizerAudioProcessor::getStateInformation(
    juce::MemoryBlock& destinationData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destinationData);
}

void PJESEqualizerAudioProcessor::setStateInformation(
    const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(
        getXmlFromBinary(data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PJESEqualizerAudioProcessor();
}
