#pragma once

#include "PluginProcessor.h"

//==============================================================================
// A rotary slider that draws a clean knob cap cut from the artwork and a live
// yellow pointer on top. Optionally draws a dark ring + value arc around it
// (used for the extra controls strip).
class ArtKnob : public juce::Slider
{
public:
    ArtKnob (const juce::Image& capImage, float capRadiusArt, float capHalfArt, float ringRadiusArt);

    void paint (juce::Graphics&) override;
    float extentArt() const { return juce::jmax (capHalf, ring); }

private:
    juce::Image cap;
    float capR, capHalf, ring;
};

//==============================================================================
class DistanceAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit DistanceAudioProcessorEditor (DistanceAudioProcessor&);
    ~DistanceAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp   (const juce::MouseEvent&) override;

private:
    struct KnobEntry
    {
        std::unique_ptr<ArtKnob> knob;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Point<float> centreArt;
        juce::String label;     // only used for the extra strip knobs
        bool inStrip = false;
    };

    float scale() const { return (float) getWidth() / 1536.0f; }
    void  repaintArt (juce::Rectangle<float> artRect);
    void  timerCallback() override;

    void setParam (const char* id, float plainValue);
    float getParam (const char* id) const;
    void  updateFromRadar (juce::Point<float> artPos);

    void drawPresetBar (juce::Graphics&);
    void drawRoom      (juce::Graphics&);
    void drawMode      (juce::Graphics&);
    void drawMeters    (juce::Graphics&);
    void drawRadar     (juce::Graphics&);
    void drawStrip     (juce::Graphics&);

    DistanceAudioProcessor& audioProcessor;

    juce::Image art;
    std::vector<KnobEntry> knobs;

    float meterIn = 0.0f, meterOut = 0.0f;
    float lastSignature = -1.0f;
    bool  radarDrag = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DistanceAudioProcessorEditor)
};
