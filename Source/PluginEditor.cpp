#include "PluginEditor.h"
#include <cmath>

namespace Col
{
    const juce::Colour bg     (0xff0a1018);
    const juce::Colour panel  (0xff121c2b);
    const juce::Colour accent (0xff37e6d2);
    const juce::Colour accent2(0xffb86bff);
    const juce::Colour text   (0xffd8e6f0);
    const juce::Colour dim    (0xff6f8497);
    const juce::Colour track  (0xff243345);
}

//==============================================================================
VozLookAndFeel::VozLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, Col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

void VozLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                       float pos, float startA, float endA, juce::Slider&)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5.f);
    const auto d = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const auto r = d * 0.5f;
    const auto arcR = r - 4.f;
    const auto ang = startA + pos * (endA - startA);

    g.setColour (Col::panel.brighter (0.08f));
    g.fillEllipse (c.x - r, c.y - r, d, d);

    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.f, startA, endA, true);
    g.setColour (Col::track);
    g.strokePath (track, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, arcR, arcR, 0.f, startA, ang, true);
    g.setColour (Col::accent);
    g.strokePath (val, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto a = ang - juce::MathConstants<float>::halfPi;
    juce::Point<float> p1 (c.x + std::cos (a) * r * 0.25f, c.y + std::sin (a) * r * 0.25f);
    juce::Point<float> p2 (c.x + std::cos (a) * r * 0.62f, c.y + std::sin (a) * r * 0.62f);
    g.setColour (Col::text);
    g.drawLine (juce::Line<float> (p1, p2), 2.f);
}

//==============================================================================
VozEditor::VozEditor (VozProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (860, 520);

    struct Spec { const char* id; const char* name; };
    struct PanelDef { const char* title; std::vector<Spec> items; };

    const std::vector<PanelDef> defs
    {
        { "PREAMP / OUT", { { "preamp", "Preamp" }, { "out", "Output" } } },
        { "VOZ EQ",       { { "eqLow", "Low" }, { "eqMid", "Mid" }, { "eqHigh", "High" } } },
        { "DYN",          { { "dynThresh", "Thresh" }, { "dynRatio", "Ratio" } } },
        { "SPACE",        { { "spaceSize", "Room" }, { "spaceMix", "Mix" } } },
        { "DELAY",        { { "delayTime", "Time" }, { "delayFb", "Feedback" }, { "delayMix", "Mix" } } },
    };

    for (const auto& def : defs)
    {
        Panel pn;
        pn.title = def.title;

        for (const auto& it : def.items)
        {
            auto k = std::make_unique<Knob>();
            k->slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
            k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
            k->label.setText (it.name, juce::dontSendNotification);
            k->label.setJustificationType (juce::Justification::centred);
            k->label.setColour (juce::Label::textColourId, Col::dim);
            k->label.setFont (juce::Font (11.f));

            addAndMakeVisible (k->slider);
            addAndMakeVisible (k->label);

            k->attach = std::make_unique<Attach> (proc.apvts, it.id, k->slider);

            pn.knobIndices.push_back ((int) knobs.size());
            knobs.push_back (std::move (k));
        }

        panels.push_back (pn);
    }
}

VozEditor::~VozEditor()
{
    setLookAndFeel (nullptr);
}

void VozEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient grad (Col::bg.brighter (0.06f), 0.f, 0.f,
                               Col::bg.darker (0.35f), 0.f, bounds.getHeight(), false);
    g.setGradientFill (grad);
    g.fillAll();

    g.setColour (Col::text);
    g.setFont (juce::Font (24.f, juce::Font::bold));
    g.drawText ("VOZBELLAKA", 24, 14, 300, 30, juce::Justification::centredLeft);

    g.setColour (Col::accent);
    g.setFont (juce::Font (11.f));
    g.drawText ("VOICE PROCESSING CHAIN  ·  v1.0", 26, 40, 300, 14, juce::Justification::centredLeft);

    g.setColour (Col::accent2.withAlpha (0.6f));
    g.fillRect (getWidth() - 140, 26, 116, 2);

    for (const auto& pn : panels)
    {
        auto r = pn.bounds.toFloat();
        g.setColour (Col::panel);
        g.fillRoundedRectangle (r, 10.f);
        g.setColour (Col::accent.withAlpha (0.25f));
        g.drawRoundedRectangle (r, 10.f, 1.f);

        g.setColour (Col::accent);
        g.setFont (juce::Font (13.f, juce::Font::bold));
        g.drawText (pn.title, pn.bounds.reduced (12, 6).withHeight (20), juce::Justification::centredLeft);
    }
}

void VozEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (64);

    auto row1 = area.removeFromTop (area.getHeight() / 2 - 6);
    area.removeFromTop (12);
    auto row2 = area;

    const int w3 = row1.getWidth() / 3;
    std::array<juce::Rectangle<int>, 5> b;
    b[0] = row1.removeFromLeft (w3);
    b[1] = row1.removeFromLeft (w3);
    b[2] = row1;

    const int w2 = row2.getWidth() / 2;
    b[3] = row2.removeFromLeft (w2);
    b[4] = row2;

    for (size_t i = 0; i < panels.size(); ++i)
        panels[i].bounds = b[i].reduced (6);

    for (auto& pn : panels)
    {
        auto body = pn.bounds.reduced (12);
        body.removeFromTop (26);

        const int n = (int) pn.knobIndices.size();
        const int colW = body.getWidth() / n;

        for (int j = 0; j < n; ++j)
        {
            auto cell = body.removeFromLeft (colW);
            auto& k = *knobs[(size_t) pn.knobIndices[(size_t) j]];
            auto labelArea = cell.removeFromBottom (18);
            k.slider.setBounds (cell.reduced (2));
            k.label.setBounds (labelArea);
        }
    }
}
