#pragma once
#include <JuceHeader.h>
#include <vector>

namespace CyberLens
{
    struct FactoryPreset
    {
        juce::String name;
        float amount = 0.5f;
        float sensitivity = 0.5f;
        float attackMs = 15.0f;
        float releaseMs = 120.0f;
        float outputDb = 0.0f;
        int role = 0;
        int mode = 0;
    };

    class PresetManager
    {
    public:
        explicit PresetManager(juce::AudioProcessorValueTreeState& apvtsRef);

        const juce::StringArray& getPresetNames() const noexcept { return presetNames; }
        int getCurrentPresetIndex() const noexcept { return currentIndex; }

        void loadPresetByIndex(int index);
        void loadNextPreset();
        void loadPreviousPreset();

        bool savePresetToFile(const juce::File& file);
        bool loadPresetFromFile(const juce::File& file);

    private:
        void initFactoryPresets();

        juce::AudioProcessorValueTreeState& apvts;
        std::vector<FactoryPreset> factoryPresets;
        juce::StringArray presetNames;
        int currentIndex = 0;
    };
}
