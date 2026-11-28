
#include "PluginEditor.h"
#include <BinaryData.h>

PJESUniversalPluginAudioProcessorEditor::
PJESUniversalPluginAudioProcessorEditor(
    PJESUniversalPluginAudioProcessor& processor)
    : AudioProcessorEditor(&processor),
      audioProcessor(processor)
{
    // Load official PJES Technologies logo
    brandLogo = juce::ImageFileFormat::loadFrom(
        BinaryData::pjestechnologieslogo_png,
        BinaryData::pjestechnologieslogo_pngSize);

    // Slider styling
    auto setupSlider = [](juce::Slider& slider)
    {
        slider.setSliderStyle(
            juce::Slider::RotaryHorizontalVerticalDrag);

        slider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 80, 25);

        slider.setColour(
            juce::Slider::rotarySliderFillColourId,
            juce::Colour(0xff168cff));

        slider.setColour(
            juce::Slider::rotarySliderOutlineColourId,
            juce::Colour(0xff263b59));

        slider.setColour(
            juce::Slider::thumbColourId,
            juce::Colour(0xff42b5ff));

        slider.setColour(
            juce::Slider::textBoxTextColourId,
            juce::Colours::white);

        slider.setColour(
            juce::Slider::textBoxBackgroundColourId,
            juce::Colour(0xff10243e));

        slider.setColour(
            juce::Slider::textBoxOutlineColourId,
            juce::Colours::transparentBlack);
    };

    setupSlider(inputGainSlider);
    setupSlider(outputGainSlider);

    // Input and output labels
    inputGainLabel.setText(
        "INPUT GAIN", juce::dontSendNotification);

    outputGainLabel.setText(
        "OUTPUT GAIN", juce::dontSendNotification);

    for (auto* label : { &inputGainLabel, &outputGainLabel })
    {
        label->setJustificationType(
            juce::Justification::centred);

        label->setColour(
            juce::Label::textColourId,
            juce::Colour(0xffb8d9f5));

        addAndMakeVisible(*label);
    }

    // Bypass button
    bypassButton.setButtonText("BYPASS");

    bypassButton.setColour(
        juce::ToggleButton::textColourId,
        juce::Colours::white);

    addAndMakeVisible(inputGainSlider);
    addAndMakeVisible(outputGainSlider);
    addAndMakeVisible(bypassButton);

    // Parameter attachments
    inputGainAttachment =
        std::make_unique<SliderAttachment>(
            audioProcessor.getParameters(),
            "inputGain",
            inputGainSlider);

    outputGainAttachment =
        std::make_unique<SliderAttachment>(
            audioProcessor.getParameters(),
            "outputGain",
            outputGainSlider);

    bypassAttachment =
        std::make_unique<ButtonAttachment>(
            audioProcessor.getParameters(),
            "bypass",
            bypassButton);

    setSize(600, 360);
    setResizable(true, true);
    setResizeLimits(480, 300, 1000, 700);
}

// Destructor
PJESUniversalPluginAudioProcessorEditor::
~PJESUniversalPluginAudioProcessorEditor() = default;

// Main interface painting
void PJESUniversalPluginAudioProcessorEditor::paint(
    juce::Graphics& g)
{
    const auto background = juce::Colour(0xff08182b);
    const auto panel = juce::Colour(0xff102844);
    const auto blue = juce::Colour(0xff168cff);

    g.fillAll(background);

    g.setColour(panel);
    g.fillRoundedRectangle(
        getLocalBounds().toFloat().reduced(12),
        14.0f);

    // Official PJES company logo
    if (brandLogo.isValid())
    {
        g.drawImageWithin(
            brandLogo,
            getWidth() / 2 - 45,
            30,
            90,
            65,
            juce::RectanglePlacement::centred |
            juce::RectanglePlacement::onlyReduceInSize);
    }

    // Company name
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(22.0f, juce::Font::bold));

    g.drawText(
        "PJES TECHNOLOGIES",
        30, 98, getWidth() - 60, 30,
        juce::Justification::centred);

    // Product title
    g.setColour(juce::Colour(0xff81bff5));
    g.setFont(juce::Font(11.0f));

    g.drawText(
        "UNIVERSAL AUDIO PLUGIN",
        30, 128, getWidth() - 60, 20,
        juce::Justification::centred);

    // Country branding
    g.setColour(juce::Colour(0xff42b5ff));
    g.setFont(juce::Font(10.0f, juce::Font::bold));

    g.drawText(
        "DESIGNED AND DEVELOPED IN SIERRA LEONE",
        20, 150, getWidth() - 40, 20,
        juce::Justification::centred);

    // Blue accent
    g.setColour(blue);

    g.fillRoundedRectangle(
        juce::Rectangle<float>(
            28.0f, 24.0f,
            getWidth() - 56.0f, 4.0f),
        2.0f);

    g.drawRoundedRectangle(
        getLocalBounds().toFloat().reduced(12),
        14.0f, 1.5f);
}

// Component positioning
void PJESUniversalPluginAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(30);

    area.removeFromTop(165);

    auto controls = area.removeFromTop(190);

    const int controlWidth = controls.getWidth() / 2;

    auto inputArea = controls.removeFromLeft(controlWidth);
    auto outputArea = controls;

    inputGainLabel.setBounds(
        inputArea.removeFromTop(25));

    inputGainSlider.setBounds(
        inputArea.reduced(15, 0));

    outputGainLabel.setBounds(
        outputArea.removeFromTop(25));

    outputGainSlider.setBounds(
        outputArea.reduced(15, 0));

    bypassButton.setBounds(
        getWidth() / 2 - 65,
        getHeight() - 48,
        130, 28);
}
