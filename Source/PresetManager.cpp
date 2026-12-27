#include "PresetManager.h"
#include "SharedMixBus.h"

namespace CyberLens
{
    PresetManager::PresetManager(juce::AudioProcessorValueTreeState& apvtsRef)
        : apvts(apvtsRef)
    {
        initFactoryPresets();
    }

    void PresetManager::initFactoryPresets()
    {
        factoryPresets.clear();
        factoryPresets.push_back(FactoryPreset { "01. Vocal Priority Lead",   0.50f, 0.55f, 12.0f, 120.0f, 0.0f, static_cast<int>(InstrumentRole::Vocals),     static_cast<int>(OperatingMode::PrioritySource) });
        factoryPresets.push_back(FactoryPreset { "02. Bass Carve for Kick",   0.65f, 0.65f,  8.0f,  95.0f, 0.0f, static_cast<int>(InstrumentRole::Bass),       static_cast<int>(OperatingMode::CarveReceive) });
        factoryPresets.push_back(FactoryPreset { "03. Kick Punch Source",     0.45f, 0.60f,  5.0f,  80.0f, 0.0f, static_cast<int>(InstrumentRole::Kick),       static_cast<int>(OperatingMode::PrioritySource) });
        factoryPresets.push_back(FactoryPreset { "04. Guitars Vocal Pocket",  0.55f, 0.58f, 15.0f, 150.0f, 0.0f, static_cast<int>(InstrumentRole::Guitars),    static_cast<int>(OperatingMode::CarveReceive) });
        factoryPresets.push_back(FactoryPreset { "05. Strings Smooth Space",  0.48f, 0.50f, 25.0f, 220.0f, 0.0f, static_cast<int>(InstrumentRole::Strings),    static_cast<int>(OperatingMode::CarveReceive) });
        factoryPresets.push_back(FactoryPreset { "06. Winds & Brass Clarity", 0.52f, 0.55f, 18.0f, 160.0f, 0.0f, static_cast<int>(InstrumentRole::Winds),      static_cast<int>(OperatingMode::CarveReceive) });
        factoryPresets.push_back(FactoryPreset { "07. Keys Midrange Pocket",  0.50f, 0.52f, 20.0f, 180.0f, 0.0f, static_cast<int>(InstrumentRole::Keys),       static_cast<int>(OperatingMode::CarveReceive) });
        factoryPresets.push_back(FactoryPreset { "08. Drums Bus Glue",        0.40f, 0.45f, 10.0f, 110.0f, 0.0f, static_cast<int>(InstrumentRole::Drums),      static_cast<int>(OperatingMode::CarveReceive) });
        factoryPresets.push_back(FactoryPreset { "09. Master Hub Monitor",    0.00f, 0.50f, 15.0f, 140.0f, 0.0f, static_cast<int>(InstrumentRole::MasterHub),  static_cast<int>(OperatingMode::MasterHub) });
        factoryPresets.push_back(FactoryPreset { "10. Gentle Unmasking",      0.30f, 0.40f, 22.0f, 200.0f, 0.0f, static_cast<int>(InstrumentRole::AutoMix),    static_cast<int>(OperatingMode::CarveReceive) });
        factoryPresets.push_back(FactoryPreset { "11. Aggressive Separation", 0.85f, 0.80f,  6.0f,  85.0f, 0.0f, static_cast<int>(InstrumentRole::AutoMix),    static_cast<int>(OperatingMode::CarveReceive) });
        factoryPresets.push_back(FactoryPreset { "12. Percussion Air Carve",  0.42f, 0.50f,  7.0f,  90.0f, 0.0f, static_cast<int>(InstrumentRole::Percussion), static_cast<int>(OperatingMode::CarveReceive) });

        presetNames.clear();
        for (const auto& p : factoryPresets)
            presetNames.add(p.name);
    }

    void PresetManager::loadPresetByIndex(int index)
    {
        if (index < 0 || index >= static_cast<int>(factoryPresets.size()))
            return;

        currentIndex = index;
        const auto& p = factoryPresets[static_cast<size_t>(index)];

        auto setParam = [this](const juce::String& id, float rawValue)
        {
            if (auto* param = apvts.getParameter(id))
                param->setValueNotifyingHost(param->convertTo0to1(rawValue));
        };

        setParam("amount", p.amount * 100.0f);
        setParam("sensitivity", p.sensitivity * 100.0f);
        setParam("attack", p.attackMs);
        setParam("release", p.releaseMs);
        setParam("output", p.outputDb);
        setParam("role", static_cast<float>(p.role));
        setParam("mode", static_cast<float>(p.mode));
        setParam("delta", 0.0f);
        setParam("bypass", 0.0f);
    }

    void PresetManager::loadNextPreset()
    {
        if (factoryPresets.empty())
            return;
        const int total = static_cast<int>(factoryPresets.size());
        loadPresetByIndex((currentIndex + 1) % total);
    }

    void PresetManager::loadPreviousPreset()
    {
        if (factoryPresets.empty())
            return;
        const int total = static_cast<int>(factoryPresets.size());
        loadPresetByIndex((currentIndex - 1 + total) % total);
    }

    bool PresetManager::savePresetToFile(const juce::File& file)
    {
        auto state = apvts.copyState();
        if (auto xml = state.createXml())
            return xml->writeTo(file);
        return false;
    }

    bool PresetManager::loadPresetFromFile(const juce::File& file)
    {
        if (auto xml = juce::XmlDocument::parse(file))
        {
            if (xml->hasTagName(apvts.state.getType()))
            {
                apvts.replaceState(juce::ValueTree::fromXml(*xml));
                return true;
            }
        }
        return false;
    }
}
