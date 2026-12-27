#pragma once
#include <JuceHeader.h>

namespace CyberLens
{
    namespace Palette
    {
        inline const juce::Colour bgDark        { 0xFF0A0B14 };
        inline const juce::Colour panelDark     { 0xFF131526 };
        inline const juce::Colour panelBorder   { 0xFF3E456B };
        inline const juce::Colour neonPurple    { 0xFF9D34FF };
        inline const juce::Colour electricBlue  { 0xFF0088FF };
        inline const juce::Colour cyberCyan     { 0xFF00E5FF };
        inline const juce::Colour deltaMagenta  { 0xFFFF2A85 };
        inline const juce::Colour textPrimary   { 0xFFEAF0FF };
        inline const juce::Colour textDim       { 0xFF8B95B8 };
        inline const juce::Colour metalLight    { 0xFF6B7499 };
        inline const juce::Colour metalDark     { 0xFF1F233A };
    }

    class CyberLensLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        CyberLensLookAndFeel();

        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPosProportional, float rotaryStartAngle,
                              float rotaryEndAngle, juce::Slider& slider) override;

        void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                  const juce::Colour& backgroundColour,
                                  bool shouldDrawButtonAsHighlighted,
                                  bool shouldDrawButtonAsDown) override;

        void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                          int buttonX, int buttonY, int buttonW, int buttonH,
                          juce::ComboBox& box) override;
    };
}
