
#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class PJESUniversalPluginAudioProcessorEditor
    : public juce::AudioProcessorEditor
{
public:
    explicit PJESUniversalPluginAudioProcessorEditor(
        PJESUniversalPluginAudioProcessor&);

    ~PJESUniversalPluginAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;

    void resized() override;

private:juce::Image brandLogo;
    PJESUniversalPluginAudioProcessor& audioProcessor;

    juce::Slider inputGainSlider;
    juce::Slider outputGainSlider;

    juce::Label inputGainLabel;
    juce::Label outputGainLabel;

    juce::ToggleButton bypassButton;

    using SliderAttachment =
        juce::AudioProcessorValueTreeState::SliderAttachment;

    using ButtonAttachment =
        juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> inputGainAttachment;
    std::unique_ptr<SliderAttachment> outputGainAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        PJESUniversalPluginAudioProcessorEditor)
};
