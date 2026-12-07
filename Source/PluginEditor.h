#pragma once
#include "PluginProcessor.h"

class VozLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VozLookAndFeel();
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider& slider) override;
};

class VozEditor : public juce::AudioProcessorEditor
{
public:
    explicit VozEditor (VozProcessor&);
    ~VozEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using Attach = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<Attach> attach;
    };

    struct Panel
    {
        juce::String title;
        std::vector<int> knobIndices;
        juce::Rectangle<int> bounds;
    };

    VozProcessor& proc;
    VozLookAndFeel laf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Panel> panels;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VozEditor)
};
