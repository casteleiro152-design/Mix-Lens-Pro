#pragma once
#include <JuceHeader.h>
#include "SharedMixBus.h"
#include "UnmaskingEngine.h"
#include "PresetManager.h"
#include <vector>

class CyberLensProAudioProcessor : public juce::AudioProcessor
{
public:
    CyberLensProAudioProcessor();
    ~CyberLensProAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void updateTrackProperties(const TrackProperties& properties) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    CyberLens::UnmaskingEngine& getEngine() noexcept { return engine; }
    CyberLens::PresetManager& getPresetManager() noexcept { return presetManager; }

    juce::String getCurrentTrackName() const;
    int getActiveInstanceCount() const noexcept { return activeInstanceCount.load(std::memory_order_relaxed); }
    std::vector<CyberLens::TrackSnapshot> getActiveTracksSnapshot() { return mixRegistry->getActiveSnapshots(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static std::atomic<uint64_t> nextInstanceId;

    juce::AudioProcessorValueTreeState apvts;
    CyberLens::UnmaskingEngine engine;
    CyberLens::PresetManager presetManager;

    juce::SharedResourcePointer<CyberLens::MixRegistry> mixRegistry;
    uint64_t myInstanceId = 0;
    int mySlotIndex = -1;
    std::atomic<int> activeInstanceCount { 1 };

    mutable juce::SpinLock trackNameLock;
    juce::String currentTrackName { "Track" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CyberLensProAudioProcessor)
};
