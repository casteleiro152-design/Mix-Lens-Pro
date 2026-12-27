#include "PluginEditor.h"

CyberLensProAudioProcessorEditor::CyberLensProAudioProcessorEditor(CyberLensProAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&lookAndFeel);
    setSize(860, 540);

    addAndMakeVisible(prevPresetBtn);
    addAndMakeVisible(presetBox);
    addAndMakeVisible(nextPresetBtn);
    addAndMakeVisible(savePresetBtn);
    addAndMakeVisible(loadPresetBtn);

    const auto& names = audioProcessor.getPresetManager().getPresetNames();
    for (int i = 0; i < names.size(); ++i)
        presetBox.addItem(names[i], i + 1);
    presetBox.setSelectedId(1, juce::dontSendNotification);

    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0)
            audioProcessor.getPresetManager().loadPresetByIndex(idx);
    };
    prevPresetBtn.onClick = [this]
    {
        audioProcessor.getPresetManager().loadPreviousPreset();
        presetBox.setSelectedItemIndex(audioProcessor.getPresetManager().getCurrentPresetIndex(), juce::dontSendNotification);
    };
    nextPresetBtn.onClick = [this]
    {
        audioProcessor.getPresetManager().loadNextPreset();
        presetBox.setSelectedItemIndex(audioProcessor.getPresetManager().getCurrentPresetIndex(), juce::dontSendNotification);
    };

    savePresetBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser>("Guardar Preset CyberLens Pro", juce::File(), "*.xml");
        fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f != juce::File())
                    audioProcessor.getPresetManager().savePresetToFile(f.withFileExtension(".xml"));
            });
    };

    loadPresetBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser>("Cargar Preset CyberLens Pro", juce::File(), "*.xml");
        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f.existsAsFile())
                    audioProcessor.getPresetManager().loadPresetFromFile(f);
            });
    };

    addAndMakeVisible(roleBox);
    const auto roleNames = CyberLens::getInstrumentRoleNames();
    for (int i = 0; i < roleNames.size(); ++i)
        roleBox.addItem(roleNames[i], i + 1);

    addAndMakeVisible(modeBox);
    modeBox.addItem("Carve (Receive)", 1);
    modeBox.addItem("Priority Source", 2);
    modeBox.addItem("Master Hub", 3);

    deltaBtn.setName("DELTA");
    deltaBtn.setClickingTogglesState(true);
    addAndMakeVisible(deltaBtn);

    bypassBtn.setName("BYPASS");
    bypassBtn.setClickingTogglesState(true);
    addAndMakeVisible(bypassBtn);

    addAndMakeVisible(resetEqBtn);
    resetEqBtn.onClick = [this]
    {
        audioProcessor.getEngine().resetAnalysisSession();
    };

    configureKnob(amountSlider, amountLabel, "AMOUNT", " %");
    configureKnob(sensSlider, sensLabel, "SENSITIVITY", " %");
    configureKnob(attackSlider, attackLabel, "ATTACK", " ms");
    configureKnob(releaseSlider, releaseLabel, "RELEASE", " ms");
    configureKnob(outputSlider, outputLabel, "OUTPUT", " dB");

    auto& apvts = audioProcessor.getAPVTS();
    amountAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "amount", amountSlider);
    sensAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "sensitivity", sensSlider);
    attackAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "attack", attackSlider);
    releaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "release", releaseSlider);
    outputAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, "output", outputSlider);

    roleAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, "role", roleBox);
    modeAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, "mode", modeBox);
    deltaAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, "delta", deltaBtn);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, "bypass", bypassBtn);

    startTimerHz(30);
}

CyberLensProAudioProcessorEditor::~CyberLensProAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void CyberLensProAudioProcessorEditor::configureKnob(juce::Slider& slider, juce::Label& titleLabel,
                                                     const juce::String& title, const juce::String& suffix)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 18);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::textBoxTextColourId, CyberLens::Palette::cyberCyan);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(slider);

    titleLabel.setText(title, juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centred);
    titleLabel.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    titleLabel.setColour(juce::Label::textColourId, CyberLens::Palette::textDim);
    addAndMakeVisible(titleLabel);
}

void CyberLensProAudioProcessorEditor::timerCallback()
{
    auto& eng = audioProcessor.getEngine();
    uiInL  = uiInL  * 0.65f + eng.getInputPeakL()  * 0.35f;
    uiInR  = uiInR  * 0.65f + eng.getInputPeakR()  * 0.35f;
    uiOutL = uiOutL * 0.65f + eng.getOutputPeakL() * 0.35f;
    uiOutR = uiOutR * 0.65f + eng.getOutputPeakR() * 0.35f;

    uiMyBands     = eng.getMyBandEnergy();
    uiMaskBands   = eng.getMaskBandEnergy();
    uiCutDb       = eng.getBandCutDb();
    uiTracks      = audioProcessor.getActiveTracksSnapshot();
    uiTrackName   = audioProcessor.getCurrentTrackName();
    uiActiveCount = audioProcessor.getActiveInstanceCount();
    uiEqSummary   = eng.getEqRecommendationSummary();

    repaint();
}

void CyberLensProAudioProcessorEditor::drawLedMeter(juce::Graphics& g, juce::Rectangle<int> bounds,
                                                    float levelL, float levelR, const juce::String& title)
{
    g.setColour(CyberLens::Palette::panelDark);
    g.fillRoundedRectangle(bounds.toFloat(), 6.0f);
    g.setColour(CyberLens::Palette::panelBorder);
    g.drawRoundedRectangle(bounds.toFloat(), 6.0f, 1.2f);

    auto titleArea = bounds.removeFromTop(20);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.setColour(CyberLens::Palette::textDim);
    g.drawText(title, titleArea, juce::Justification::centred);

    auto meterArea = bounds.reduced(8, 6);
    const int numLeds = 16;
    const float ledH = (static_cast<float>(meterArea.getHeight()) - static_cast<float>(numLeds - 1) * 2.0f) / static_cast<float>(numLeds);
    const float colW = (static_cast<float>(meterArea.getWidth()) - 4.0f) * 0.5f;

    const float normL = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(levelL, -60.0f) + 60.0f) / 60.0f);
    const float normR = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(levelR, -60.0f) + 60.0f) / 60.0f);

    for (int i = 0; i < numLeds; ++i)
    {
        const float thresh = static_cast<float>(i + 1) / static_cast<float>(numLeds);
        const float y = static_cast<float>(meterArea.getBottom()) - static_cast<float>(i + 1) * (ledH + 2.0f);

        juce::Colour c = CyberLens::Palette::electricBlue;
        if (i >= 13) c = CyberLens::Palette::deltaMagenta;
        else if (i >= 9) c = CyberLens::Palette::neonPurple;

        g.setColour(normL >= thresh ? c : c.withAlpha(0.14f));
        g.fillRoundedRectangle(static_cast<float>(meterArea.getX()), y, colW, ledH, 2.0f);

        g.setColour(normR >= thresh ? c : c.withAlpha(0.14f));
        g.fillRoundedRectangle(static_cast<float>(meterArea.getX()) + colW + 4.0f, y, colW, ledH, 2.0f);
    }
}

void CyberLensProAudioProcessorEditor::drawSpectralDisplay(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    g.setColour(CyberLens::Palette::panelDark);
    g.fillRoundedRectangle(bounds.toFloat(), 8.0f);
    g.setColour(CyberLens::Palette::panelBorder);
    g.drawRoundedRectangle(bounds.toFloat(), 8.0f, 1.4f);

    auto inner = bounds.reduced(12, 10);
    auto header = inner.removeFromTop(20);

    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.setColour(CyberLens::Palette::cyberCyan);
    g.drawText("SPECTRAL UNMASKING  |  TRACK: " + uiTrackName.toUpperCase(),
               header, juce::Justification::centredLeft);

    g.setColour(CyberLens::Palette::neonPurple);
    g.drawText("ACTIVE INSTANCES: " + juce::String(uiActiveCount),
               header, juce::Justification::centredRight);

    auto labelRow = inner.removeFromBottom(18);
    const float bandW = static_cast<float>(inner.getWidth()) / static_cast<float>(CyberLens::kNumBands);

    g.setColour(CyberLens::Palette::panelBorder.withAlpha(0.35f));
    for (int i = 1; i < 4; ++i)
    {
        const float y = static_cast<float>(inner.getY()) + static_cast<float>(inner.getHeight()) * (static_cast<float>(i) / 4.0f);
        g.drawHorizontalLine(static_cast<int>(y), static_cast<float>(inner.getX()), static_cast<float>(inner.getRight()));
    }

    const char* bandLabels[CyberLens::kNumBands] = { "60", "125", "250", "500", "1k", "2k", "4k", "8k" };

    for (size_t b = 0; b < static_cast<size_t>(CyberLens::kNumBands); ++b)
    {
        const float x = static_cast<float>(inner.getX()) + static_cast<float>(b) * bandW;
        const float barW = bandW * 0.34f;

        const float myH = juce::jlimit(0.0f, 1.0f, uiMyBands[b] * 6.5f) * static_cast<float>(inner.getHeight());
        const float maskH = juce::jlimit(0.0f, 1.0f, uiMaskBands[b] * 6.5f) * static_cast<float>(inner.getHeight());
        const float cutH = juce::jlimit(0.0f, 1.0f, std::abs(uiCutDb[b]) / 12.0f) * static_cast<float>(inner.getHeight());

        g.setColour(CyberLens::Palette::electricBlue.withAlpha(0.85f));
        g.fillRoundedRectangle(x + bandW * 0.12f, static_cast<float>(inner.getBottom()) - myH, barW, myH, 3.0f);

        g.setColour(CyberLens::Palette::neonPurple.withAlpha(0.85f));
        g.fillRoundedRectangle(x + bandW * 0.52f, static_cast<float>(inner.getBottom()) - maskH, barW, maskH, 3.0f);

        if (cutH > 1.0f)
        {
            g.setColour(CyberLens::Palette::deltaMagenta.withAlpha(0.7f));
            g.fillRoundedRectangle(x + bandW * 0.12f, static_cast<float>(inner.getY()), bandW * 0.74f, cutH, 2.0f);
        }

        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.setColour(CyberLens::Palette::textDim);
        g.drawText(bandLabels[b], static_cast<int>(x), labelRow.getY(), static_cast<int>(bandW), labelRow.getHeight(), juce::Justification::centred);
    }
}

void CyberLensProAudioProcessorEditor::drawHubPanel(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    g.setColour(CyberLens::Palette::panelDark);
    g.fillRoundedRectangle(bounds.toFloat(), 8.0f);
    g.setColour(CyberLens::Palette::panelBorder);
    g.drawRoundedRectangle(bounds.toFloat(), 8.0f, 1.4f);

    auto inner = bounds.reduced(10, 8);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.setColour(CyberLens::Palette::neonPurple);
    g.drawText("MASTER HUB - LIVE TRACKS", inner.removeFromTop(20), juce::Justification::centredLeft);

    const auto roleNames = CyberLens::getInstrumentRoleNames();
    g.setFont(juce::Font(juce::FontOptions(11.5f)));

    int rowY = inner.getY() + 4;
    const size_t maxRows = juce::jmin(uiTracks.size(), static_cast<size_t>(7));
    for (size_t i = 0; i < maxRows; ++i)
    {
        const auto& t = uiTracks[i];
        const bool isActiveSignal = t.rms > 0.0005f;

        g.setColour(isActiveSignal ? CyberLens::Palette::cyberCyan : CyberLens::Palette::textDim.withAlpha(0.5f));
        g.fillEllipse(static_cast<float>(inner.getX()), static_cast<float>(rowY + 4), 7.0f, 7.0f);

        const juce::String roleStr = (t.role >= 0 && t.role < roleNames.size()) ? roleNames[t.role] : "Auto";
        g.setColour(CyberLens::Palette::textPrimary);
        g.drawText(t.name + " [" + roleStr + "]", inner.getX() + 13, rowY, inner.getWidth() - 15, 16, juce::Justification::centredLeft, true);

        rowY += 20;
    }
}

void CyberLensProAudioProcessorEditor::paint(juce::Graphics& g)
{
    juce::ColourGradient bgGrad(CyberLens::Palette::bgDark, 0.0f, 0.0f,
                                juce::Colour(0xFF130E24), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(bgGrad);
    g.fillAll();

    g.setColour(CyberLens::Palette::panelBorder);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(3.0f), 10.0f, 2.0f);

    auto header = getLocalBounds().reduced(14, 10).removeFromTop(36);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.setColour(CyberLens::Palette::cyberCyan);
    g.drawText("CYBERLENS PRO", header.removeFromLeft(220), juce::Justification::centredLeft);

    g.setColour(CyberLens::Palette::neonPurple.withAlpha(0.75f));
    g.fillRect(14, 52, getWidth() - 28, 2);

    drawLedMeter(g, { 16, 66, 56, 235 }, uiInL, uiInR, "IN");
    drawLedMeter(g, { getWidth() - 72, 66, 56, 235 }, uiOutL, uiOutR, "OUT");

    drawSpectralDisplay(g, { 84, 66, 480, 235 });
    drawHubPanel(g, { 574, 66, 202, 235 });

    juce::Rectangle<int> eqBar(16, 476, getWidth() - 122, 46);
    g.setColour(CyberLens::Palette::panelDark);
    g.fillRoundedRectangle(eqBar.toFloat(), 6.0f);
    g.setColour(CyberLens::Palette::electricBlue.withAlpha(0.75f));
    g.drawRoundedRectangle(eqBar.toFloat(), 6.0f, 1.2f);

    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.setColour(CyberLens::Palette::cyberCyan);
    g.drawText("EQ RECOMMENDATION (POST-PLAY):", eqBar.reduced(10, 4).removeFromTop(16), juce::Justification::centredLeft);

    g.setFont(juce::Font(juce::FontOptions(12.5f)));
    g.setColour(CyberLens::Palette::textPrimary);
    g.drawText(uiEqSummary, eqBar.reduced(10, 4).removeFromBottom(20), juce::Justification::centredLeft, true);
}

void CyberLensProAudioProcessorEditor::resized()
{
    const int topY = 14;
    prevPresetBtn.setBounds(245, topY, 28, 26);
    presetBox.setBounds(277, topY, 215, 26);
    nextPresetBtn.setBounds(496, topY, 28, 26);
    savePresetBtn.setBounds(534, topY, 56, 26);
    loadPresetBtn.setBounds(596, topY, 56, 26);

    deltaBtn.setBounds(670, topY, 82, 26);
    bypassBtn.setBounds(760, topY, 82, 26);

    const int midY = 314;
    roleBox.setBounds(84, midY, 220, 28);
    modeBox.setBounds(316, midY, 200, 28);

    const int knobY = 368;
    const int knobW = 110;
    const int knobH = 92;
    const int startX = 110;
    const int gap = 132;

    auto placeKnob = [&](juce::Slider& s, juce::Label& l, int idx)
    {
        const int x = startX + idx * gap;
        l.setBounds(x, knobY - 18, knobW, 18);
        s.setBounds(x, knobY, knobW, knobH);
    };

    placeKnob(amountSlider,  amountLabel,  0);
    placeKnob(sensSlider,    sensLabel,    1);
    placeKnob(attackSlider,  attackLabel,  2);
    placeKnob(releaseSlider, releaseLabel, 3);
    placeKnob(outputSlider,  outputLabel,  4);

    resetEqBtn.setBounds(getWidth() - 96, 482, 80, 34);
}
