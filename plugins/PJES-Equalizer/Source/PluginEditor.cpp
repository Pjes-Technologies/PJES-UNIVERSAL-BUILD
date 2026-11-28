#include "PluginEditor.h"
#include <BinaryData.h>

PJESEqualizerAudioProcessorEditor::
PJESEqualizerAudioProcessorEditor(
    PJESEqualizerAudioProcessor& processor)
    : AudioProcessorEditor(&processor),
      audioProcessor(processor)
{
    brandLogo = juce::ImageFileFormat::loadFrom(
        BinaryData::pjestechnologieslogo_png,
        BinaryData::pjestechnologieslogo_pngSize);

    auto setupSlider = [](juce::Slider& slider)
    {
        slider.setSliderStyle(
            juce::Slider::RotaryHorizontalVerticalDrag);

        slider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 65, 20);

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
    };

    const juce::StringArray names {
        "HP", "LOW", "LM", "MID",
        "HM", "PRES", "HIGH", "LP"
    };

    for (int i = 0; i < 8; ++i)
    {
        setupSlider(frequencySliders[i]);
        setupSlider(gainSliders[i]);
        setupSlider(qSliders[i]);

        bandButtons[i].setButtonText(names[i]);
        addAndMakeVisible(frequencySliders[i]);
        addAndMakeVisible(gainSliders[i]);
        addAndMakeVisible(qSliders[i]);
        addAndMakeVisible(bandButtons[i]);

        frequencySliders[i].setRange(20.0, 20000.0, 1.0);
        frequencySliders[i].setSkewFactor(0.25);
        frequencySliders[i].setTextValueSuffix(" Hz");

        gainSliders[i].setRange(-18.0, 18.0, 0.1);
        gainSliders[i].setTextValueSuffix(" dB");

        qSliders[i].setRange(0.1, 10.0, 0.01);
        qSliders[i].setTextValueSuffix(" Q");

        auto prefix = "band" + juce::String(i + 1);

        frequencyAttachments[i] =
            std::make_unique<SliderAttachment>(
                audioProcessor.getParameters(),
                prefix + "Freq", frequencySliders[i]);

        gainAttachments[i] =
            std::make_unique<SliderAttachment>(
                audioProcessor.getParameters(),
                prefix + "Gain", gainSliders[i]);

        qAttachments[i] =
            std::make_unique<SliderAttachment>(
                audioProcessor.getParameters(),
                prefix + "Q", qSliders[i]);

        bandAttachments[i] =
            std::make_unique<ButtonAttachment>(
                audioProcessor.getParameters(),
                prefix + "Enabled", bandButtons[i]);
    }

    auto& params = audioProcessor.getParameters();

    setupSlider(inputGainSlider);
    setupSlider(outputGainSlider);

    inputGainSlider.setRange(-24.0, 24.0, 0.1);
    inputGainSlider.setTextValueSuffix(" dB");
    outputGainSlider.setRange(-24.0, 24.0, 0.1);
    outputGainSlider.setTextValueSuffix(" dB");

    bypassButton.setButtonText("MASTER BYPASS");

    addAndMakeVisible(inputGainSlider);
    addAndMakeVisible(outputGainSlider);
    addAndMakeVisible(bypassButton);

    inputGainAttachment =
        std::make_unique<SliderAttachment>(
            params, "inputGain", inputGainSlider);

    outputGainAttachment =
        std::make_unique<SliderAttachment>(
            params, "outputGain", outputGainSlider);

    bypassAttachment =
        std::make_unique<ButtonAttachment>(
            params, "bypass", bypassButton);

    setSize(1180, 820);
    setResizable(true, true);
    setResizeLimits(900, 650, 1600, 1100);
}

void PJESEqualizerAudioProcessorEditor::paint(
    juce::Graphics& g)
{
    const auto background = juce::Colour(0xff071426);
    const auto panel = juce::Colour(0xff10243e);
    const auto blue = juce::Colour(0xff168cff);
    const auto cyan = juce::Colour(0xff42d9ff);

    g.fillAll(background);

    g.setColour(panel);
    g.fillRoundedRectangle(
        getLocalBounds().toFloat().reduced(12.0f),
        16.0f);

    if (brandLogo.isValid())
    {
        g.drawImageWithin(
            brandLogo, 28, 20, 150, 65,
            juce::RectanglePlacement::centred);
    }

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(28.0f, juce::Font::bold));
    g.drawText(
        "PJES EQUALIZER",
        190, 20, 500, 38,
        juce::Justification::centredLeft);

    g.setColour(cyan);
    g.setFont(juce::Font(13.0f));
    g.drawText(
        "8-BAND PARAMETRIC EQUALIZER",
        192, 58, 450, 22,
        juce::Justification::centredLeft);

    g.setColour(blue);
    g.fillRoundedRectangle(
        25.0f, 105.0f,
        getWidth() - 50.0f, 225.0f,
        12.0f);

    g.setColour(juce::Colour(0xff091a2e));
    g.fillRoundedRectangle(
        30.0f, 110.0f,
        getWidth() - 60.0f, 215.0f,
        10.0f);

    auto graph = juce::Rectangle<float>(
        45.0f, 125.0f,
        static_cast<float>(getWidth() - 90), 180.0f);

    g.setColour(juce::Colour(0xff203b59));

    for (int i = 0; i <= 10; ++i)
    {
        float x = graph.getX()
            + graph.getWidth() * i / 10.0f;

        g.drawVerticalLine(
            static_cast<int>(x),
            graph.getY(),
            graph.getBottom());
    }

    for (int i = 0; i <= 6; ++i)
    {
        float y = graph.getY()
            + graph.getHeight() * i / 6.0f;

        g.drawHorizontalLine(
            static_cast<int>(y),
            graph.getX(),
            graph.getRight());
    }

    g.setColour(cyan);
    g.drawHorizontalLine(
        static_cast<int>(graph.getCentreY()),
        graph.getX(),
        graph.getRight());

    g.setColour(juce::Colours::white);
    g.setFont(11.0f);
    g.drawText(
        "FREQUENCY RESPONSE",
        48, 112, 200, 18,
        juce::Justification::centredLeft);

    g.drawText(
        "DESIGNED AND DEVELOPED IN SIERRA LEONE",
        0, getHeight() - 24,
        getWidth() - 20, 18,
        juce::Justification::centredRight);
}

void PJESEqualizerAudioProcessorEditor::resized()
{
    const int width = getWidth();
    const int cardWidth = (width - 70) / 4;
    const int cardHeight = 205;

    inputGainSlider.setBounds(35, 340, 110, 95);
    outputGainSlider.setBounds(165, 340, 110, 95);
    bypassButton.setBounds(310, 365, 170, 35);

    for (int i = 0; i < 8; ++i)
    {
        const int row = i / 4;
        const int column = i % 4;

        const int x = 25 + column * (cardWidth + 5);
        const int y = 445 + row * cardHeight;

        bandButtons[i].setBounds(x + 10, y, cardWidth - 20, 25);

        const int knobWidth = (cardWidth - 30) / 3;

        frequencySliders[i].setBounds(
            x + 5, y + 32, knobWidth, 145);

        gainSliders[i].setBounds(
            x + 10 + knobWidth, y + 32, knobWidth, 145);

        qSliders[i].setBounds(
            x + 15 + knobWidth * 2, y + 32, knobWidth, 145);
    }
}

PJESEqualizerAudioProcessorEditor::~PJESEqualizerAudioProcessorEditor() = default;
