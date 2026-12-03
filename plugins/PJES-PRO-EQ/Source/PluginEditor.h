#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class PJESUniversalPluginAudioProcessorEditor : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    explicit PJESUniversalPluginAudioProcessorEditor(PJESUniversalPluginAudioProcessor&);
    ~PJESUniversalPluginAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    class EQGraph;
    class FloatingEditor;
    PJESUniversalPluginAudioProcessor& processor;
    juce::Image logo;
    std::unique_ptr<EQGraph> graph;
    std::unique_ptr<FloatingEditor> floating;
    juce::Slider inputGain,outputGain;
    juce::Label inputLabel,outputLabel;
    juce::ToggleButton bypass,resonance,deesser,autoGain,oled;
    juce::TextButton abA,abB,undoButton,redoButton,settings,fullscreen,presetSave,presetLoad,presetDelete,presetImport,presetExport;
    juce::ComboBox filterType,presetSelector,analyserMode;
    juce::Slider bandFrequency,bandGain,bandQ,deesserThreshold,deesserAmount,deesserFrequency,resonanceAmount;
    juce::Label bandName,presetName;
    juce::TextButton bandSolo,bandBypass,bandFlat,bandReset,bandDelete,addBand,stereoMono,aiSpectral;

    using SA=juce::AudioProcessorValueTreeState::SliderAttachment; using BA=juce::AudioProcessorValueTreeState::ButtonAttachment; using CA=juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;

    int selectedBand=0;
    juce::ValueTree presetState;
    juce::ValueTree abAState,abBState;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PJESUniversalPluginAudioProcessorEditor)
};
