#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "CyberLensLookAndFeel.h"
#include <vector>

class CyberLensProAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit CyberLensProAudioProcessorEditor(CyberLensProAudioProcessor&);
    ~CyberLensProAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawLedMeter(juce::Graphics& g, juce::Rectangle<int> bounds, float levelL, float levelR, const juce::String& title);
    void drawSpectralDisplay(juce::Graphics& g, juce::Rectangle<int> bounds);
    void drawHubPanel(juce::Graphics& g, juce::Rectangle<int> bounds);
    void configureKnob(juce::Slider& slider, juce::Label& titleLabel, const juce::String& title, const juce::String& suffix);

    CyberLensProAudioProcessor& audioProcessor;
    CyberLens::CyberLensLookAndFeel lookAndFeel;

    juce::TextButton prevPresetBtn { "<" };
    juce::ComboBox presetBox;
    juce::TextButton nextPresetBtn { ">" };
    juce::TextButton savePresetBtn { "SAVE" };
    juce::TextButton loadPresetBtn { "LOAD" };

    juce::ComboBox roleBox;
    juce::ComboBox modeBox;
    juce::TextButton deltaBtn   { "DELTA" };
    juce::TextButton bypassBtn  { "BYPASS" };
    juce::TextButton resetEqBtn { "RESET EQ" };

    juce::Slider amountSlider, sensSlider, attackSlider, releaseSlider, outputSlider;
    juce::Label amountLabel, sensLabel, attackLabel, releaseLabel, outputLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAtt, sensAtt, attackAtt, releaseAtt, outputAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roleAtt, modeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt, bypassAtt;

    std::unique_ptr<juce::FileChooser> fileChooser;

    float uiInL = 0.0f, uiInR = 0.0f, uiOutL = 0.0f, uiOutR = 0.0f;
    std::array<float, CyberLens::kNumBands> uiMyBands {};
    std::array<float, CyberLens::kNumBands> uiMaskBands {};
    std::array<float, CyberLens::kNumBands> uiCutDb {};
    std::vector<CyberLens::TrackSnapshot> uiTracks;
    juce::String uiTrackName;
    juce::String uiEqSummary;
    int uiActiveCount = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CyberLensProAudioProcessorEditor)
};
