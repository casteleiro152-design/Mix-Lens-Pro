#include "UnmaskingEngine.h"

namespace CyberLens
{
    UnmaskingEngine::UnmaskingEngine()
    {
        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            uiMyBands[b].store(0.0f, std::memory_order_relaxed);
            uiMaskBands[b].store(0.0f, std::memory_order_relaxed);
            uiCutDb[b].store(0.0f, std::memory_order_relaxed);
        }
    }

    void UnmaskingEngine::prepare(double sampleRate, int samplesPerBlock)
    {
        sr = sampleRate > 0.0 ? sampleRate : 44100.0;
        maxBlockSize = juce::jmax(64, samplesPerBlock);

        dryBuffer.setSize(2, maxBlockSize, false, true, true);

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            analyzerFilters[b].reset();
            analyzerFilters[b].setBandPass(sr, kBandFreqs[b], 1.4f);

            eqFiltersL[b].reset();
            eqFiltersR[b].reset();
            eqFiltersL[b].setPeakEQ(sr, kBandFreqs[b], 1.6f, 0.0f);
            eqFiltersR[b].setPeakEQ(sr, kBandFreqs[b], 1.6f, 0.0f);

            bandEnvelope[b] = 0.0f;
            smoothedCutDb[b] = 0.0f;
            uiMyBands[b].store(0.0f, std::memory_order_relaxed);
            uiMaskBands[b].store(0.0f, std::memory_order_relaxed);
            uiCutDb[b].store(0.0f, std::memory_order_relaxed);
        }

        smoothedOutGain.reset(sr, 0.02);
        smoothedOutGain.setCurrentAndTargetValue(1.0f);

        smoothedBypassMix.reset(sr, 0.02);
        smoothedBypassMix.setCurrentAndTargetValue(1.0f);

        smoothedDeltaMix.reset(sr, 0.02);
        smoothedDeltaMix.setCurrentAndTargetValue(0.0f);

        resetAnalysisSession();
    }

    void UnmaskingEngine::reset()
    {
        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            analyzerFilters[b].reset();
            eqFiltersL[b].reset();
            eqFiltersR[b].reset();
            bandEnvelope[b] = 0.0f;
            smoothedCutDb[b] = 0.0f;
        }
    }

    void UnmaskingEngine::resetAnalysisSession()
    {
        analyzedBlocks = 0;
        sessionEnergySum.fill(0.0);
        sessionCutSum.fill(0.0);
    }

    void UnmaskingEngine::finalizeEqReport()
    {
        if (analyzedBlocks < 12)
            return;

        double maxCutAvg = 0.0;
        int worstBand = -1;
        double maxEnergy = 0.0;
        double minEnergy = 1e9;
        int brightestBand = -1;
        int weakestBand = -1;

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const double avgCut = sessionCutSum[b] / static_cast<double>(analyzedBlocks);
            const double avgE = sessionEnergySum[b] / static_cast<double>(analyzedBlocks);

            if (avgCut > maxCutAvg)
            {
                maxCutAvg = avgCut;
                worstBand = static_cast<int>(b);
            }
            if (avgE > maxEnergy)
            {
                maxEnergy = avgE;
                brightestBand = static_cast<int>(b);
            }
            if (b >= 3 && avgE < minEnergy)
            {
                minEnergy = avgE;
                weakestBand = static_cast<int>(b);
            }
        }

        juce::String summary;
        if (worstBand >= 0 && maxCutAvg > 0.35)
        {
            const float recCut = juce::jlimit(0.5f, 6.0f, static_cast<float>(maxCutAvg * 1.2));
            summary << "Conflicto principal: -" << juce::String(recCut, 1) << " dB @ "
                    << juce::String(static_cast<int>(kBandFreqs[static_cast<size_t>(worstBand)])) << " Hz";
        }
        else if (brightestBand >= 0)
        {
            summary << "Balance limpio. Zona dominante: "
                    << juce::String(static_cast<int>(kBandFreqs[static_cast<size_t>(brightestBand)])) << " Hz";
        }

        if (weakestBand >= 0 && maxEnergy > 0.002)
        {
            summary << "  |  Sugerencia claridad: +1.5 dB @ "
                    << juce::String(static_cast<int>(kBandFreqs[static_cast<size_t>(weakestBand)])) << " Hz";
        }

        const juce::SpinLock::ScopedLockType lock(reportLock);
        eqReport = summary;
    }

    juce::String UnmaskingEngine::getEqRecommendationSummary() const
    {
        const juce::SpinLock::ScopedLockType lock(reportLock);
        return eqReport;
    }

    void UnmaskingEngine::processBlock(juce::AudioBuffer<float>& buffer,
                                       const EngineParams& params,
                                       const std::array<float, kNumBands>& externalMaskEnergy,
                                       bool isTransportPlaying)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0)
            return;

        if (dryBuffer.getNumSamples() < numSamples)
            dryBuffer.setSize(2, numSamples, false, true, true);

        float pkL = 0.0f;
        float pkR = 0.0f;
        double sumSq = 0.0;

        const float* inL = buffer.getReadPointer(0);
        const float* inR = numChannels > 1 ? buffer.getReadPointer(1) : inL;

        dryBuffer.copyFrom(0, 0, inL, numSamples);
        dryBuffer.copyFrom(1, 0, inR, numSamples);

        std::array<double, kNumBands> bandSumSq {};

        for (int n = 0; n < numSamples; ++n)
        {
            const float l = inL[n];
            const float r = inR[n];
            pkL = juce::jmax(pkL, std::abs(l));
            pkR = juce::jmax(pkR, std::abs(r));
            const float mono = 0.5f * (l + r);
            sumSq += static_cast<double>(mono * mono);

            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            {
                const float bp = analyzerFilters[b].processSample(mono);
                bandSumSq[b] += static_cast<double>(bp * bp);
            }
        }

        const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(numSamples)));
        inPeakL.store(pkL, std::memory_order_relaxed);
        inPeakR.store(pkR, std::memory_order_relaxed);
        currentRms.store(rms, std::memory_order_relaxed);

        const float blockTimeSec = static_cast<float>(numSamples) / static_cast<float>(sr);
        const float atkCoeff = 1.0f - std::exp(-blockTimeSec / juce::jmax(0.001f, params.attackMs * 0.001f));
        const float relCoeff = 1.0f - std::exp(-blockTimeSec / juce::jmax(0.005f, params.releaseMs * 0.001f));

        const bool shouldCarve = (params.mode == static_cast<int>(OperatingMode::CarveReceive)) && !params.bypass;
        const float maxCutDb = 12.0f * juce::jlimit(0.0f, 1.0f, params.amount);
        const float sensGain = 0.5f + 4.5f * juce::jlimit(0.0f, 1.0f, params.sensitivity);

        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
        {
            const float bandRms = static_cast<float>(std::sqrt(bandSumSq[b] / static_cast<double>(numSamples)));
            bandEnvelope[b] = bandEnvelope[b] * 0.72f + bandRms * 0.28f;

            const float maskE = externalMaskEnergy[b];
            uiMyBands[b].store(bandEnvelope[b], std::memory_order_relaxed);
            uiMaskBands[b].store(maskE, std::memory_order_relaxed);

            float targetCut = 0.0f;
            if (shouldCarve && maskE > 0.0005f && bandEnvelope[b] > 0.0005f)
            {
                const float clash = juce::jmin(bandEnvelope[b], maskE) * sensGain;
                const float normClash = juce::jlimit(0.0f, 1.0f, clash * 6.0f);
                targetCut = -maxCutDb * normClash;
            }

            const float coeff = (targetCut < smoothedCutDb[b]) ? atkCoeff : relCoeff;
            smoothedCutDb[b] += coeff * (targetCut - smoothedCutDb[b]);
            uiCutDb[b].store(smoothedCutDb[b], std::memory_order_relaxed);

            eqFiltersL[b].setPeakEQ(sr, kBandFreqs[b], 1.6f, smoothedCutDb[b]);
            eqFiltersR[b].setPeakEQ(sr, kBandFreqs[b], 1.6f, smoothedCutDb[b]);
        }

        if (isTransportPlaying)
        {
            if (!wasPlaying)
                resetAnalysisSession();

            if (rms > 0.001f)
            {
                ++analyzedBlocks;
                for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
                {
                    sessionEnergySum[b] += static_cast<double>(bandEnvelope[b]);
                    sessionCutSum[b] += static_cast<double>(std::abs(smoothedCutDb[b]));
                }
            }
        }
        else if (wasPlaying)
        {
            finalizeEqReport();
        }
        wasPlaying = isTransportPlaying;

        smoothedOutGain.setTargetValue(juce::Decibels::decibelsToGain(params.outputGainDb));
        smoothedBypassMix.setTargetValue(params.bypass ? 0.0f : 1.0f);
        smoothedDeltaMix.setTargetValue(params.deltaSolo ? 1.0f : 0.0f);

        float* outL = buffer.getWritePointer(0);
        float* outR = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
        const float* dL = dryBuffer.getReadPointer(0);
        const float* dR = dryBuffer.getReadPointer(1);

        float opkL = 0.0f;
        float opkR = 0.0f;

        for (int n = 0; n < numSamples; ++n)
        {
            float wetL = dL[n];
            float wetR = dR[n];

            for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            {
                wetL = eqFiltersL[b].processSample(wetL);
                wetR = eqFiltersR[b].processSample(wetR);
            }

            const float activeMix = smoothedBypassMix.getNextValue();
            const float deltaMix = smoothedDeltaMix.getNextValue();
            const float outGain = smoothedOutGain.getNextValue();

            const float diffL = dL[n] - wetL;
            const float diffR = dR[n] - wetR;

            const float processedL = wetL * (1.0f - deltaMix) + diffL * deltaMix;
            const float processedR = wetR * (1.0f - deltaMix) + diffR * deltaMix;

            const float finalL = (dL[n] * (1.0f - activeMix) + processedL * activeMix) * outGain;
            const float finalR = (dR[n] * (1.0f - activeMix) + processedR * activeMix) * outGain;

            outL[n] = finalL;
            opkL = juce::jmax(opkL, std::abs(finalL));

            if (outR != nullptr)
            {
                outR[n] = finalR;
                opkR = juce::jmax(opkR, std::abs(finalR));
            }
            else
            {
                opkR = opkL;
            }
        }

        outPeakL.store(opkL, std::memory_order_relaxed);
        outPeakR.store(opkR, std::memory_order_relaxed);
    }

    std::array<float, kNumBands> UnmaskingEngine::getMyBandEnergy() const noexcept
    {
        std::array<float, kNumBands> out {};
        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            out[b] = uiMyBands[b].load(std::memory_order_relaxed);
        return out;
    }

    std::array<float, kNumBands> UnmaskingEngine::getMaskBandEnergy() const noexcept
    {
        std::array<float, kNumBands> out {};
        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            out[b] = uiMaskBands[b].load(std::memory_order_relaxed);
        return out;
    }

    std::array<float, kNumBands> UnmaskingEngine::getBandCutDb() const noexcept
    {
        std::array<float, kNumBands> out {};
        for (size_t b = 0; b < static_cast<size_t>(kNumBands); ++b)
            out[b] = uiCutDb[b].load(std::memory_order_relaxed);
        return out;
    }
}
