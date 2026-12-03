#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr float minimumFrequency = 20.0f;
    constexpr float maximumFrequency = 20000.0f;
    constexpr float minimumGain = -12.0f;
    constexpr float maximumGain = 9.0f;
    constexpr float minimumQ = 0.1f;
    constexpr float maximumQ = 10.0f;

    const std::array<float, 5> defaultFrequencies
    {
        65.0f, 250.0f, 1000.0f, 4200.0f, 11000.0f
    };

    const std::array<float, 5> defaultGains
    {
        2.5f, -2.0f, 1.5f, 3.0f, -1.5f
    };

    const std::array<float, 5> defaultQs
    {
        0.9f, 1.2f, 1.0f, 1.1f, 0.8f
    };

    juce::String bandID(int band, const juce::String& suffix)
    {
        return "band" + juce::String(band + 1) + suffix;
    }

    float loadParameter(const std::atomic<float>* parameter,
                        float fallback = 0.0f) noexcept
    {
        return parameter != nullptr
            ? parameter->load(std::memory_order_relaxed)
            : fallback;
    }
}

PJESUniversalPluginAudioProcessor::
PJESUniversalPluginAudioProcessor()
    : AudioProcessor(
        BusesProperties()
            .withInput("Input", juce::AudioChannelSet::stereo(), true)
            .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(
          *this,
          nullptr,
          "PJES_PARAMETERS",
          createParameterLayout())
{
    cacheParameterPointers();
}

PJESUniversalPluginAudioProcessor::
~PJESUniversalPluginAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout
PJESUniversalPluginAudioProcessor::createParameterLayout()
{
    using FloatParameter = juce::AudioParameterFloat;
    using BoolParameter = juce::AudioParameterBool;
    using ChoiceParameter = juce::AudioParameterChoice;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<FloatParameter>(
        juce::ParameterID{"inputGain", 1},
        "Input Gain",
        juce::NormalisableRange<float>{-24.0f, 24.0f, 0.01f},
        0.0f));

    layout.add(std::make_unique<FloatParameter>(
        juce::ParameterID{"outputGain", 1},
        "Output Gain",
        juce::NormalisableRange<float>{-24.0f, 24.0f, 0.01f},
        0.0f));

    layout.add(std::make_unique<BoolParameter>(
        juce::ParameterID{"bypass", 1},
        "Bypass",
        false));

    const juce::StringArray filterTypes
    {
        "Bell",
        "Low Cut",
        "High Cut",
        "Low Shelf",
        "High Shelf",
        "Notch",
        "Band Pass"
    };

    for (int i = 0; i < maximumBands; ++i)
    {
        const bool isDefaultBand = i < 5;

        const float frequency = isDefaultBand
            ? defaultFrequencies[static_cast<size_t>(i)]
            : 1000.0f;

        const float gain = isDefaultBand
            ? defaultGains[static_cast<size_t>(i)]
            : 0.0f;

        const float q = isDefaultBand
            ? defaultQs[static_cast<size_t>(i)]
            : 1.0f;

        const juce::String number = juce::String(i + 1);

        layout.add(std::make_unique<FloatParameter>(
            juce::ParameterID{bandID(i, "Frequency"), 1},
            "Band " + number + " Frequency",
            juce::NormalisableRange<float>
                {minimumFrequency, maximumFrequency, 0.01f, 0.25f},
            frequency));

        layout.add(std::make_unique<FloatParameter>(
            juce::ParameterID{bandID(i, "Gain"), 1},
            "Band " + number + " Gain",
            juce::NormalisableRange<float>
                {minimumGain, maximumGain, 0.01f},
            gain));

        layout.add(std::make_unique<FloatParameter>(
            juce::ParameterID{bandID(i, "Q"), 1},
            "Band " + number + " Q",
            juce::NormalisableRange<float>
                {minimumQ, maximumQ, 0.001f, 0.5f},
            q));

        layout.add(std::make_unique<ChoiceParameter>(
            juce::ParameterID{bandID(i, "Type"), 1},
            "Band " + number + " Filter Type",
            filterTypes,
            0));

        layout.add(std::make_unique<BoolParameter>(
            juce::ParameterID{bandID(i, "Bypass"), 1},
            "Band " + number + " Bypass",
            !isDefaultBand));

        layout.add(std::make_unique<BoolParameter>(
            juce::ParameterID{bandID(i, "Solo"), 1},
            "Band " + number + " Solo",
            false));
    }

    return layout;
}

void PJESUniversalPluginAudioProcessor::cacheParameterPointers()
{
    inputGainParameter = parameters.getRawParameterValue("inputGain");
    outputGainParameter = parameters.getRawParameterValue("outputGain");
    bypassParameter = parameters.getRawParameterValue("bypass");

    for (int i = 0; i < maximumBands; ++i)
    {
        auto& pointers = bandParameters[static_cast<size_t>(i)];

        pointers.frequency =
            parameters.getRawParameterValue(bandID(i, "Frequency"));

        pointers.gain =
            parameters.getRawParameterValue(bandID(i, "Gain"));

        pointers.q =
            parameters.getRawParameterValue(bandID(i, "Q"));

        pointers.type =
            parameters.getRawParameterValue(bandID(i, "Type"));

        pointers.bypass =
            parameters.getRawParameterValue(bandID(i, "Bypass"));

        pointers.solo =
            parameters.getRawParameterValue(bandID(i, "Solo"));
    }
}

void PJESUniversalPluginAudioProcessor::prepareToPlay(
    double sampleRate,
    int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);

    currentSampleRate = sampleRate > 0.0
        ? sampleRate
        : 44100.0;

    inputGainSmoother.reset(currentSampleRate, 0.015);
    outputGainSmoother.reset(currentSampleRate, 0.015);
    inputGainSmoother.setCurrentAndTargetValue(
        juce::Decibels::decibelsToGain(loadParameter(inputGainParameter)));
    outputGainSmoother.setCurrentAndTargetValue(
        juce::Decibels::decibelsToGain(loadParameter(outputGainParameter)));

    for (size_t index = 0; index < bandRuntime.size(); ++index)
    {
        auto& band = bandRuntime[index];
        const auto& params = bandParameters[index];

        for (auto& state : band.channelStates)
            state.reset();

        band.frequencySmoother.reset(currentSampleRate, 0.015);
        band.gainSmoother.reset(currentSampleRate, 0.015);
        band.qSmoother.reset(currentSampleRate, 0.015);

        band.frequencySmoother.setCurrentAndTargetValue(
            juce::jmax(1.0f, loadParameter(params.frequency, 1000.0f)));
        band.gainSmoother.setCurrentAndTargetValue(loadParameter(params.gain));
        band.qSmoother.setCurrentAndTargetValue(
            juce::jmax(0.001f, loadParameter(params.q, 1.0f)));

        band.previousType = -1;
    }
}

void PJESUniversalPluginAudioProcessor::releaseResources()
{
    for (auto& band : bandRuntime)
    {
        for (auto& state : band.channelStates)
            state.reset();
    }
}

PJESUniversalPluginAudioProcessor::BiquadCoefficients
PJESUniversalPluginAudioProcessor::calculateCoefficients(
    int type,
    float frequency,
    float gainDb,
    float q,
    double sampleRate) noexcept
{
    BiquadCoefficients result;

    const double sr = juce::jmax(1.0, sampleRate);

    const double safeFrequency = juce::jlimit(
        1.0,
        sr * 0.499,
        static_cast<double>(frequency));

    const double safeQ = juce::jmax(
        0.001,
        static_cast<double>(q));

    const double w0 = juce::MathConstants<double>::twoPi
        * safeFrequency / sr;

    const double cosine = std::cos(w0);
    const double sine = std::sin(w0);

    const double A = std::pow(
        10.0,
        static_cast<double>(gainDb) / 40.0);

    const double alpha = sine / (2.0 * safeQ);

    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a0 = 1.0;
    double a1 = 0.0;
    double a2 = 0.0;

    switch (type)
    {
        case 0: // Bell
        {
            b0 = 1.0 + alpha * A;
            b1 = -2.0 * cosine;
            b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A;
            a1 = -2.0 * cosine;
            a2 = 1.0 - alpha / A;
            break;
        }

        case 1: // Low Cut / High Pass
        {
            b0 = (1.0 + cosine) / 2.0;
            b1 = -(1.0 + cosine);
            b2 = (1.0 + cosine) / 2.0;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cosine;
            a2 = 1.0 - alpha;
            break;
        }

        case 2: // High Cut / Low Pass
        {
            b0 = (1.0 - cosine) / 2.0;
            b1 = 1.0 - cosine;
            b2 = (1.0 - cosine) / 2.0;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cosine;
            a2 = 1.0 - alpha;
            break;
        }

        case 3: // Low Shelf, slope S = 1
        {
            const double sqrtA = std::sqrt(A);
            const double shelfAlpha =
                sine * 0.5 * std::sqrt(2.0);
            const double beta = 2.0 * sqrtA * shelfAlpha;

            b0 = A * ((A + 1.0) - (A - 1.0) * cosine + beta);
            b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosine);
            b2 = A * ((A + 1.0) - (A - 1.0) * cosine - beta);

            a0 = (A + 1.0) + (A - 1.0) * cosine + beta;
            a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosine);
            a2 = (A + 1.0) + (A - 1.0) * cosine - beta;
            break;
        }

        case 4: // High Shelf, slope S = 1
        {
            const double sqrtA = std::sqrt(A);
            const double shelfAlpha =
                sine * 0.5 * std::sqrt(2.0);
            const double beta = 2.0 * sqrtA * shelfAlpha;

            b0 = A * ((A + 1.0) + (A - 1.0) * cosine + beta);
            b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosine);
            b2 = A * ((A + 1.0) + (A - 1.0) * cosine - beta);

            a0 = (A + 1.0) - (A - 1.0) * cosine + beta;
            a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosine);
            a2 = (A + 1.0) - (A - 1.0) * cosine - beta;
            break;
        }

        case 5: // Notch
        {
            b0 = 1.0;
            b1 = -2.0 * cosine;
            b2 = 1.0;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cosine;
            a2 = 1.0 - alpha;
            break;
        }

        case 6: // Band Pass
        {
            b0 = alpha;
            b1 = 0.0;
            b2 = -alpha;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cosine;
            a2 = 1.0 - alpha;
            break;
        }

        default:
            break;
    }

    const double inverseA0 = 1.0 / a0;

    result.b0 = static_cast<float>(b0 * inverseA0);
    result.b1 = static_cast<float>(b1 * inverseA0);
    result.b2 = static_cast<float>(b2 * inverseA0);
    result.a1 = static_cast<float>(a1 * inverseA0);
    result.a2 = static_cast<float>(a2 * inverseA0);

    return result;
}

void PJESUniversalPluginAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);

    juce::ScopedNoDenormals noDenormals;

    const int inputChannels = getTotalNumInputChannels();
    const int outputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int channel = inputChannels;
         channel < outputChannels;
         ++channel)
    {
        buffer.clear(channel, 0, numSamples);
    }

    if (loadParameter(bypassParameter) >= 0.5f)
        return;

    const int channelsToProcess = juce::jmin(
        2,
        juce::jmin(inputChannels, outputChannels));

    if (channelsToProcess <= 0 || numSamples <= 0)
        return;

    inputGainSmoother.setTargetValue(
        juce::Decibels::decibelsToGain(loadParameter(inputGainParameter)));
    outputGainSmoother.setTargetValue(
        juce::Decibels::decibelsToGain(loadParameter(outputGainParameter)));

    const float inputGainStart = inputGainSmoother.getCurrentValue();
    inputGainSmoother.skip(numSamples);
    const float inputGainEnd = inputGainSmoother.getCurrentValue();

    const float outputGainStart = outputGainSmoother.getCurrentValue();
    outputGainSmoother.skip(numSamples);
    const float outputGainEnd = outputGainSmoother.getCurrentValue();

    for (int channel = 0; channel < channelsToProcess; ++channel)
        buffer.applyGainRamp(channel, 0, numSamples, inputGainStart, inputGainEnd);

    bool anySolo = false;

    for (const auto& band : bandParameters)
    {
        if (loadParameter(band.solo) >= 0.5f)
        {
            anySolo = true;
            break;
        }
    }

    for (int bandIndex = 0; bandIndex < maximumBands; ++bandIndex)
    {
        const auto& params =
            bandParameters[static_cast<size_t>(bandIndex)];

        auto& runtime =
            bandRuntime[static_cast<size_t>(bandIndex)];

        const bool bandBypassed =
            loadParameter(params.bypass) >= 0.5f;

        const bool bandSolo =
            loadParameter(params.solo) >= 0.5f;

        if (bandBypassed || (anySolo && !bandSolo))
            continue;

        runtime.frequencySmoother.setTargetValue(juce::jlimit(
            minimumFrequency,
            static_cast<float>(currentSampleRate * 0.499),
            loadParameter(params.frequency, 1000.0f)));
        runtime.gainSmoother.setTargetValue(juce::jlimit(
            minimumGain, maximumGain, loadParameter(params.gain)));
        runtime.qSmoother.setTargetValue(juce::jlimit(
            minimumQ, maximumQ, loadParameter(params.q, 1.0f)));

        const int type = juce::jlimit(
            0, 6, juce::roundToInt(loadParameter(params.type)));

        // Refresh coefficients in short chunks so parameter changes
        // follow automation more smoothly without recalculating per sample.
        constexpr int parameterUpdateBlockSize = 16;

        runtime.previousType = type;

        for (int blockStart = 0;
             blockStart < numSamples;
             blockStart += parameterUpdateBlockSize)
        {
            const int blockSamples = juce::jmin(
                parameterUpdateBlockSize,
                numSamples - blockStart);

            runtime.frequencySmoother.skip(blockSamples);
            runtime.gainSmoother.skip(blockSamples);
            runtime.qSmoother.skip(blockSamples);

            const float frequency =
                runtime.frequencySmoother.getCurrentValue();
            const float gain =
                runtime.gainSmoother.getCurrentValue();
            const float q =
                runtime.qSmoother.getCurrentValue();

            runtime.coefficients = calculateCoefficients(
                type, frequency, gain, q, currentSampleRate);

            for (int channel = 0; channel < channelsToProcess; ++channel)
            {
                float* samples = buffer.getWritePointer(channel);
                auto& state =
                    runtime.channelStates[static_cast<size_t>(channel)];

                const auto coefficients = runtime.coefficients;

                for (int sample = blockStart;
                     sample < blockStart + blockSamples;
                     ++sample)
                {
                    samples[sample] =
                        state.process(samples[sample], coefficients);
                }
            }
        }
    }

    for (int channel = 0; channel < channelsToProcess; ++channel)
        buffer.applyGainRamp(channel, 0, numSamples, outputGainStart, outputGainEnd);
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

    if (xml != nullptr)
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
