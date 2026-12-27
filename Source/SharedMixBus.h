#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace CyberLens
{
    static constexpr int kNumBands = 8;
    static constexpr int kMaxInstances = 32;
    static constexpr int64_t kStaleTimeoutMs = 1500;

    static constexpr std::array<float, kNumBands> kBandFreqs = {
        60.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f
    };

    enum class InstrumentRole : int
    {
        AutoMix = 0,
        Vocals,
        Bass,
        Kick,
        Drums,
        Guitars,
        Strings,
        Winds,
        Keys,
        Percussion,
        MasterHub,
        NumRoles
    };

    inline juce::StringArray getInstrumentRoleNames()
    {
        juce::StringArray names;
        names.add("Auto / Full");
        names.add("Vocals");
        names.add("Bass");
        names.add("Kick");
        names.add("Drums");
        names.add("Guitars");
        names.add("Strings (Cuerdas)");
        names.add("Winds (Vientos)");
        names.add("Keys (Teclados)");
        names.add("Percussion");
        names.add("Master Hub");
        return names;
    }

    inline int getDefaultPriorityForRole(InstrumentRole role) noexcept
    {
        switch (role)
        {
            case InstrumentRole::Vocals:     return 100;
            case InstrumentRole::Kick:       return 90;
            case InstrumentRole::Bass:       return 85;
            case InstrumentRole::Drums:      return 75;
            case InstrumentRole::Strings:    return 65;
            case InstrumentRole::Winds:      return 65;
            case InstrumentRole::Guitars:    return 60;
            case InstrumentRole::Keys:       return 55;
            case InstrumentRole::Percussion: return 50;
            case InstrumentRole::MasterHub:  return 10;
            case InstrumentRole::AutoMix:
            case InstrumentRole::NumRoles:
            default:                         return 50;
        }
    }

    enum class OperatingMode : int
    {
        CarveReceive = 0,
        PrioritySource,
        MasterHub
    };

    struct TrackSlot
    {
        std::atomic<bool> inUse { false };
        std::atomic<uint64_t> instanceId { 0 };
        std::atomic<int64_t> lastHeartbeatMs { 0 };
        std::atomic<int> role { 0 };
        std::atomic<int> mode { 0 };
        std::atomic<int> priority { 50 };
        std::atomic<float> overallRms { 0.0f };
        std::array<std::atomic<float>, kNumBands> bandEnergy;

        juce::SpinLock nameLock;
        juce::String trackName { "Track" };

        TrackSlot()
        {
            for (auto& b : bandEnergy)
                b.store(0.0f, std::memory_order_relaxed);
        }

        void clear()
        {
            inUse.store(false, std::memory_order_release);
            instanceId.store(0, std::memory_order_relaxed);
            lastHeartbeatMs.store(0, std::memory_order_relaxed);
            overallRms.store(0.0f, std::memory_order_relaxed);
            for (auto& b : bandEnergy)
                b.store(0.0f, std::memory_order_relaxed);

            const juce::SpinLock::ScopedLockType lock(nameLock);
            trackName = "Track";
        }
    };

    struct TrackSnapshot
    {
        uint64_t instanceId = 0;
        juce::String name;
        int role = 0;
        int mode = 0;
        int priority = 50;
        float rms = 0.0f;
        std::array<float, kNumBands> bands {};
    };

    class MixRegistry
    {
    public:
        MixRegistry() = default;

        int registerInstance(uint64_t id, const juce::String& initialName)
        {
            const int64_t nowMs = static_cast<int64_t>(juce::Time::getMillisecondCounterHiRes());
            purgeStaleSlots(nowMs);

            for (size_t i = 0; i < static_cast<size_t>(kMaxInstances); ++i)
            {
                bool expected = false;
                if (slots[i].inUse.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
                {
                    slots[i].instanceId.store(id, std::memory_order_relaxed);
                    slots[i].lastHeartbeatMs.store(nowMs, std::memory_order_relaxed);
                    slots[i].overallRms.store(0.0f, std::memory_order_relaxed);
                    for (auto& b : slots[i].bandEnergy)
                        b.store(0.0f, std::memory_order_relaxed);

                    const juce::SpinLock::ScopedLockType lock(slots[i].nameLock);
                    slots[i].trackName = initialName.isNotEmpty()
                                             ? initialName
                                             : ("Track " + juce::String(static_cast<int>(i) + 1));
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        void unregisterInstance(int slotIndex, uint64_t id)
        {
            if (slotIndex < 0 || slotIndex >= kMaxInstances)
                return;

            auto& slot = slots[static_cast<size_t>(slotIndex)];
            if (slot.instanceId.load(std::memory_order_relaxed) == id)
                slot.clear();
        }

        void updateTrackName(int slotIndex, uint64_t id, const juce::String& newName)
        {
            if (slotIndex < 0 || slotIndex >= kMaxInstances)
                return;

            auto& slot = slots[static_cast<size_t>(slotIndex)];
            if (slot.inUse.load(std::memory_order_acquire) &&
                slot.instanceId.load(std::memory_order_relaxed) == id)
            {
                const juce::SpinLock::ScopedLockType lock(slot.nameLock);
                slot.trackName = newName;
            }
        }

        void publishSpectrum(int slotIndex, uint64_t id, int role, int mode, int priority,
                             float overallRms, const std::array<float, kNumBands>& bands)
        {
            if (slotIndex < 0 || slotIndex >= kMaxInstances)
                return;

            auto& s = slots[static_cast<size_t>(slotIndex)];
            if (!s.inUse.load(std::memory_order_acquire) || s.instanceId.load(std::memory_order_relaxed) != id)
                return;

            const int64_t nowMs = static_cast<int64_t>(juce::Time::getMillisecondCounterHiRes());
            s.lastHeartbeatMs.store(nowMs, std::memory_order_relaxed);
            s.role.store(role, std::memory_order_relaxed);
            s.mode.store(mode, std::memory_order_relaxed);
            s.priority.store(priority, std::memory_order_relaxed);
            s.overallRms.store(overallRms, std::memory_order_relaxed);

            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
                s.bandEnergy[b].store(bands[b], std::memory_order_relaxed);
        }

        void getMaskingSpectrumFor(int mySlotIndex, int myPriority,
                                   std::array<float, kNumBands>& outMaskEnergy,
                                   int& outActiveCount)
        {
            outMaskEnergy.fill(0.0f);
            outActiveCount = 0;

            const int64_t nowMs = static_cast<int64_t>(juce::Time::getMillisecondCounterHiRes());

            for (size_t i = 0; i < static_cast<size_t>(kMaxInstances); ++i)
            {
                auto& s = slots[i];
                if (!s.inUse.load(std::memory_order_acquire))
                    continue;

                const int64_t age = nowMs - s.lastHeartbeatMs.load(std::memory_order_relaxed);
                if (age > kStaleTimeoutMs)
                {
                    s.clear();
                    continue;
                }

                ++outActiveCount;

                if (static_cast<int>(i) == mySlotIndex)
                    continue;

                const int otherMode = s.mode.load(std::memory_order_relaxed);
                if (otherMode == static_cast<int>(OperatingMode::MasterHub))
                    continue;

                const float otherRms = s.overallRms.load(std::memory_order_relaxed);
                if (otherRms < 0.0003f)
                    continue;

                const int otherPriority = s.priority.load(std::memory_order_relaxed);
                const bool isPrioritySource = (otherMode == static_cast<int>(OperatingMode::PrioritySource));

                if (isPrioritySource || otherPriority >= myPriority)
                {
                    const float weight = isPrioritySource ? 1.15f : 0.9f;
                    for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
                    {
                        const float e = s.bandEnergy[b].load(std::memory_order_relaxed) * weight;
                        if (e > outMaskEnergy[b])
                            outMaskEnergy[b] = e;
                    }
                }
            }
        }

        std::vector<TrackSnapshot> getActiveSnapshots()
        {
            std::vector<TrackSnapshot> result;
            const int64_t nowMs = static_cast<int64_t>(juce::Time::getMillisecondCounterHiRes());

            for (size_t i = 0; i < static_cast<size_t>(kMaxInstances); ++i)
            {
                auto& s = slots[i];
                if (!s.inUse.load(std::memory_order_acquire))
                    continue;

                const int64_t age = nowMs - s.lastHeartbeatMs.load(std::memory_order_relaxed);
                if (age > kStaleTimeoutMs)
                {
                    s.clear();
                    continue;
                }

                TrackSnapshot snap;
                snap.instanceId = s.instanceId.load(std::memory_order_relaxed);
                snap.role = s.role.load(std::memory_order_relaxed);
                snap.mode = s.mode.load(std::memory_order_relaxed);
                snap.priority = s.priority.load(std::memory_order_relaxed);
                snap.rms = s.overallRms.load(std::memory_order_relaxed);

                for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
                    snap.bands[b] = s.bandEnergy[b].load(std::memory_order_relaxed);

                {
                    const juce::SpinLock::ScopedLockType lock(s.nameLock);
                    snap.name = s.trackName;
                }
                result.push_back(snap);
            }
            return result;
        }

    private:
        void purgeStaleSlots(int64_t nowMs)
        {
            for (size_t i = 0; i < static_cast<size_t>(kMaxInstances); ++i)
            {
                if (slots[i].inUse.load(std::memory_order_acquire))
                {
                    const int64_t age = nowMs - slots[i].lastHeartbeatMs.load(std::memory_order_relaxed);
                    if (age > kStaleTimeoutMs)
                        slots[i].clear();
                }
            }
        }

        std::array<TrackSlot, kMaxInstances> slots;
    };
}
