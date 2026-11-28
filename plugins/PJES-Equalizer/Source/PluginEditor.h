#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <array>

class PJESEqualizerAudioProcessorEditor
    : public juce::AudioProcessorEditor
{
public:
    explicit PJESEqualizerAudioProcessorEditor(
        PJESEqualizerAudioProcessor& processor);

    ~PJESEqualizerAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment =
        juce::AudioProcessorValueTreeState::SliderAttachment;

    using ButtonAttachment =
        juce::AudioProcessorValueTreeState::ButtonAttachment;

    juce::Image brandLogo;
    PJESEqualizerAudioProcessor& audioProcessor;

    std::array<juce::Slider, 8> frequencySliders;
    std::array<juce::Slider, 8> gainSliders;
    std::array<juce::Slider, 8> qSliders;
    std::array<juce::ToggleButton, 8> bandButtons;

    std::array<std::unique_ptr<SliderAttachment>, 8> frequencyAttachments;
    std::array<std::unique_ptr<SliderAttachment>, 8> gainAttachments;
    std::array<std::unique_ptr<SliderAttachment>, 8> qAttachments;
    std::array<std::unique_ptr<ButtonAttachment>, 8> bandAttachments;

    juce::Slider inputGainSlider;
    juce::Slider outputGainSlider;
    juce::ToggleButton bypassButton;

    std::unique_ptr<SliderAttachment> inputGainAttachment;
    std::unique_ptr<SliderAttachment> outputGainAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        PJESEqualizerAudioProcessorEditor)
};
