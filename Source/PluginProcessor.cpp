#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

std::atomic<uint64_t> CyberLensProAudioProcessor::nextInstanceId { 1 };

CyberLensProAudioProcessor::CyberLensProAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "CYBERLENS_PRO_STATE", createParameterLayout()),
      presetManager(apvts)
{
    myInstanceId = nextInstanceId.fetch_add(1, std::memory_order_relaxed);
    currentTrackName = "Track " + juce::String(static_cast<int>(myInstanceId));
    mySlotIndex = mixRegistry->registerInstance(myInstanceId, currentTrackName);
}

CyberLensProAudioProcessor::~CyberLensProAudioProcessor()
{
    mixRegistry->unregisterInstance(mySlotIndex, myInstanceId);
}

juce::AudioProcessorValueTreeState::ParameterLayout CyberLensProAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("amount", 1), "Amount",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("sensitivity", 1), "Sensitivity",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 55.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("attack", 1), "Attack",
        juce::NormalisableRange<float>(1.0f, 100.0f, 0.5f, 0.5f), 15.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("release", 1), "Release",
        juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f, 0.5f), 120.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("output", 1), "Output",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("role", 1), "Instrument",
        CyberLens::getInstrumentRoleNames(), 0));

    juce::StringArray modeNames;
    modeNames.add("Carve (Receive)");
    modeNames.add("Priority Source");
    modeNames.add("Master Hub");

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("mode", 1), "Mode",
        modeNames, 0));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("delta", 1), "Delta Solo", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("bypass", 1), "Bypass", false));

    return { params.begin(), params.end() };
}

void CyberLensProAudioProcessor::updateTrackProperties(const TrackProperties& properties)
{
    if (properties.name.has_value() && properties.name->isNotEmpty())
    {
        {
            const juce::SpinLock::ScopedLockType lock(trackNameLock);
            currentTrackName = *properties.name;
        }
        mixRegistry->updateTrackName(mySlotIndex, myInstanceId, *properties.name);
    }
}

juce::String CyberLensProAudioProcessor::getCurrentTrackName() const
{
    const juce::SpinLock::ScopedLockType lock(trackNameLock);
    return currentTrackName;
}

void CyberLensProAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, samplesPerBlock);
}

void CyberLensProAudioProcessor::releaseResources()
{
    engine.reset();
}

bool CyberLensProAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    if (out != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void CyberLensProAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused(midiMessages);

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    if (mySlotIndex < 0)
        mySlotIndex = mixRegistry->registerInstance(myInstanceId, getCurrentTrackName());

    CyberLens::EngineParams p;
    p.amount       = apvts.getRawParameterValue("amount")->load() * 0.01f;
    p.sensitivity  = apvts.getRawParameterValue("sensitivity")->load() * 0.01f;
    p.attackMs     = apvts.getRawParameterValue("attack")->load();
    p.releaseMs    = apvts.getRawParameterValue("release")->load();
    p.outputGainDb = apvts.getRawParameterValue("output")->load();
    p.role         = static_cast<int>(std::round(apvts.getRawParameterValue("role")->load()));
    p.mode         = static_cast<int>(std::round(apvts.getRawParameterValue("mode")->load()));
    p.deltaSolo    = apvts.getRawParameterValue("delta")->load() > 0.5f;
    p.bypass       = apvts.getRawParameterValue("bypass")->load() > 0.5f;

    const int myPriority = CyberLens::getDefaultPriorityForRole(static_cast<CyberLens::InstrumentRole>(p.role));

    std::array<float, CyberLens::kNumBands> maskEnergy {};
    int activeCount = 1;
    mixRegistry->getMaskingSpectrumFor(mySlotIndex, myPriority, maskEnergy, activeCount);
    activeInstanceCount.store(activeCount, std::memory_order_relaxed);

    bool isPlaying = false;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
            isPlaying = pos->getIsPlaying();
    }

    engine.processBlock(buffer, p, maskEnergy, isPlaying);

    mixRegistry->publishSpectrum(mySlotIndex, myInstanceId, p.role, p.mode, myPriority,
                                 engine.getOverallRms(), engine.getMyBandEnergy());
}

juce::AudioProcessorEditor* CyberLensProAudioProcessor::createEditor()
{
    return new CyberLensProAudioProcessorEditor(*this);
}

void CyberLensProAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void CyberLensProAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xmlState = getXmlFromBinary(data, sizeInBytes))
    {
        if (xmlState->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CyberLensProAudioProcessor();
}
