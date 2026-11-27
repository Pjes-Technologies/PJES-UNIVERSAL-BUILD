
#include "PluginProcessor.h"
#include "PluginEditor.h"

PJESUniversalPluginAudioProcessor::
PJESUniversalPluginAudioProcessor()
    : AudioProcessor(
        BusesProperties()
            .withInput("Input", juce::AudioChannelSet::stereo(), true)
            .withOutput("Output", juce::AudioChannelSet::stereo(), true)
      ),
      parameters(
          *this,
          nullptr,
          "PJES_PARAMETERS",
          {
              std::make_unique<juce::AudioParameterFloat>(
                  "inputGain",
                  "Input Gain",
                  juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f),
                  1.0f),

              std::make_unique<juce::AudioParameterFloat>(
                  "outputGain",
                  "Output Gain",
                  juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f),
                  1.0f),

              std::make_unique<juce::AudioParameterBool>(
                  "bypass",
                  "Bypass",
                  false)
          })
{
}

PJESUniversalPluginAudioProcessor::
~PJESUniversalPluginAudioProcessor() = default;

void PJESUniversalPluginAudioProcessor::prepareToPlay(
    double sampleRate,
    int samplesPerBlock)
{
    juce::ignoreUnused(sampleRate, samplesPerBlock);
}

void PJESUniversalPluginAudioProcessor::releaseResources()
{
}

void PJESUniversalPluginAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);

    juce::ScopedNoDenormals noDenormals;

    const int totalInputChannels = getTotalNumInputChannels();
    const int totalOutputChannels = getTotalNumOutputChannels();

    for (int channel = totalInputChannels;
         channel < totalOutputChannels;
         ++channel)
    {
        buffer.clear(channel, 0, buffer.getNumSamples());
    }

    const bool bypassed = parameters.getRawParameterValue("bypass")->load();

    if (bypassed)
        return;

    const float inputGain =
        parameters.getRawParameterValue("inputGain")->load();

    const float outputGain =
        parameters.getRawParameterValue("outputGain")->load();

    buffer.applyGain(inputGain * outputGain);
}

juce::AudioProcessorEditor*
PJESUniversalPluginAudioProcessor::createEditor()
{
    return new PJESUniversalPluginAudioProcessorEditor(*this);
}

bool PJESUniversalPluginAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String
PJESUniversalPluginAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PJESUniversalPluginAudioProcessor::acceptsMidi() const
{
    return false;
}

bool PJESUniversalPluginAudioProcessor::producesMidi() const
{
    return false;
}

bool PJESUniversalPluginAudioProcessor::isMidiEffect() const
{
    return false;
}

double PJESUniversalPluginAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int PJESUniversalPluginAudioProcessor::getNumPrograms()
{
    return 1;
}

int PJESUniversalPluginAudioProcessor::getCurrentProgram()
{
    return 0;
}

void PJESUniversalPluginAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String
PJESUniversalPluginAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void PJESUniversalPluginAudioProcessor::changeProgramName(
    int index,
    const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void PJESUniversalPluginAudioProcessor::getStateInformation(
    juce::MemoryBlock& destinationData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());

    copyXmlToBinary(*xml, destinationData);
}

void PJESUniversalPluginAudioProcessor::setStateInformation(
    const void* data,
    int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(
        getXmlFromBinary(data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
    {
        parameters.replaceState(
            juce::ValueTree::fromXml(*xml));
    }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PJESUniversalPluginAudioProcessor();
}
