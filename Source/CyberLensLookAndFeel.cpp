#include "CyberLensLookAndFeel.h"

namespace CyberLens
{
    CyberLensLookAndFeel::CyberLensLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Palette::bgDark);
        setColour(juce::ComboBox::backgroundColourId, Palette::panelDark);
        setColour(juce::ComboBox::outlineColourId, Palette::panelBorder);
        setColour(juce::ComboBox::textColourId, Palette::textPrimary);
        setColour(juce::ComboBox::arrowColourId, Palette::cyberCyan);
        setColour(juce::PopupMenu::backgroundColourId, Palette::panelDark);
        setColour(juce::PopupMenu::textColourId, Palette::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::neonPurple.withAlpha(0.45f));
        setColour(juce::Label::textColourId, Palette::textPrimary);
        setColour(juce::TextButton::textColourOffId, Palette::textPrimary);
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    }

    void CyberLensLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                                float sliderPos, float rotaryStartAngle,
                                                float rotaryEndAngle, juce::Slider& slider)
    {
        juce::ignoreUnused(slider);

        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(6.0f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        juce::Path bgArc;
        bgArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(Palette::metalDark);
        g.strokePath(bgArc, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path activeArc;
        activeArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
        juce::ColourGradient arcGrad(Palette::electricBlue, cx - radius, cy, Palette::neonPurple, cx + radius, cy, false);
        g.setGradientFill(arcGrad);
        g.strokePath(activeArc, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float innerR = radius * 0.74f;
        juce::ColourGradient knobGrad(Palette::metalLight.darker(0.3f), cx - innerR, cy - innerR,
                                      Palette::bgDark, cx + innerR, cy + innerR, false);
        g.setGradientFill(knobGrad);
        g.fillEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);

        g.setColour(Palette::panelBorder);
        g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.5f);

        juce::Path pointer;
        const float pLen = innerR * 0.68f;
        pointer.addRoundedRectangle(-1.8f, -innerR + 4.0f, 3.6f, pLen * 0.55f, 1.5f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour(Palette::cyberCyan);
        g.fillPath(pointer);
    }

    void CyberLensLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                                    const juce::Colour& backgroundColour,
                                                    bool isHighlighted, bool isDown)
    {
        juce::ignoreUnused(backgroundColour);

        auto area = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool toggled = button.getToggleState();

        juce::Colour fill = Palette::panelDark;
        juce::Colour border = Palette::panelBorder;

        if (toggled)
        {
            if (button.getName() == "DELTA")
            {
                fill = Palette::deltaMagenta.withAlpha(0.32f);
                border = Palette::deltaMagenta;
            }
            else if (button.getName() == "BYPASS")
            {
                fill = juce::Colours::orange.withAlpha(0.28f);
                border = juce::Colours::orange;
            }
            else
            {
                fill = Palette::neonPurple.withAlpha(0.35f);
                border = Palette::neonPurple;
            }
        }
        else if (isDown)
        {
            fill = Palette::electricBlue.withAlpha(0.35f);
            border = Palette::cyberCyan;
        }
        else if (isHighlighted)
        {
            fill = Palette::metalDark.brighter(0.15f);
            border = Palette::electricBlue;
        }

        g.setColour(fill);
        g.fillRoundedRectangle(area, 5.0f);
        g.setColour(border);
        g.drawRoundedRectangle(area, 5.0f, toggled ? 1.8f : 1.2f);
    }

    void CyberLensLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                                            int buttonX, int buttonY, int buttonW, int buttonH,
                                            juce::ComboBox& box)
    {
        juce::ignoreUnused(isButtonDown, buttonX, buttonY, buttonW, buttonH, box);

        auto area = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(1.0f);
        g.setColour(Palette::panelDark);
        g.fillRoundedRectangle(area, 5.0f);
        g.setColour(Palette::panelBorder);
        g.drawRoundedRectangle(area, 5.0f, 1.2f);

        juce::Path arrow;
        const float cx = static_cast<float>(width) - 14.0f;
        const float cy = static_cast<float>(height) * 0.5f;
        arrow.addTriangle(cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.5f);
        g.setColour(Palette::cyberCyan);
        g.fillPath(arrow);
    }
}
