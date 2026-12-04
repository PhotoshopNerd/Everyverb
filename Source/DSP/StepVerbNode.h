#pragma once
#include "NodeFactory.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace Everyverb
{

class StepVerbNode final : public ReverbNodeBase
{
public:
    static constexpr int NumSteps = 16;

    enum ParamID : int
    {
        ChamberSize = 0,
        Freeze      = 1,
        StepRate    = 2,
        GateChop    = 3,
        PitchSeq    = 4,
        BrightTone  = 5
    };

    StepVerbNode()
    {
        constexpr std::array<float, NumSteps> initGates {
            1.0f, 0.35f, 0.90f, 0.30f, 1.0f, 0.45f, 0.85f, 0.35f,
            1.0f, 0.40f, 0.90f, 0.55f, 1.0f, 0.70f, 0.95f, 0.50f
        };
        constexpr std::array<float, NumSteps> initSemis {
            0.0f, 12.0f, 7.0f, 12.0f, 0.0f, 12.0f, 19.0f, 12.0f,
            0.0f, 7.0f, 12.0f, 15.0f, 24.0f, 19.0f, 12.0f, 7.0f
        };

        for (int i = 0; i < NumSteps; ++i)
        {
            stepGates[static_cast<size_t>(i)].store(initGates[static_cast<size_t>(i)], std::memory_order_relaxed);
            stepSemitones[static_cast<size_t>(i)].store(initSemis[static_cast<size_t>(i)], std::memory_order_relaxed);
        }
    }

    ReverbNodeType getType() const noexcept override { return ReverbNodeType::StepVerb; }

    void prepare(double sr, int maxBlockSize) override
    {
        sampleRate = std::max(8000.0, sr);
        srScale    = static_cast<float>(sampleRate / 44100.0);

        for (size_t i = 0; i < NumFDN; ++i)
        {
            const int len = static_cast<int>(chamberDelays[i] * 1.4f * srScale) + 64;
            fdnBuffers[i].assign(static_cast<size_t>(len), 0.0f);
            lfoPhases[i] = static_cast<float>(i) * (TwoPi / static_cast<float>(NumFDN));
        }

        const int freezeLen = static_cast<int>(0.35 * sampleRate) + 32;
        const int pitchLen  = static_cast<int>(0.09 * sampleRate) + 32;
        for (int ch = 0; ch < 2; ++ch)
        {
            freezeBuf[ch].assign(static_cast<size_t>(freezeLen), 0.0f);
            pitchBuf[ch].assign(static_cast<size_t>(pitchLen), 0.0f);
        }

        dcCoeff = std::clamp(1.0f - static_cast<float>(125.6637 / sampleRate), 0.95f, 0.9995f);
        reset();
        juce::ignoreUnused(maxBlockSize);
    }

    void reset() override
    {
        for (size_t i = 0; i < NumFDN; ++i)
        {
            std::fill(fdnBuffers[i].begin(), fdnBuffers[i].end(), 0.0f);
            fdnWritePos[i] = 0;
            fdnLpfState[i] = 0.0f;
            fdnDcIn[i]     = 0.0f;
            fdnDcOut[i]    = 0.0f;
        }
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill(freezeBuf[ch].begin(), freezeBuf[ch].end(), 0.0f);
            std::fill(pitchBuf[ch].begin(), pitchBuf[ch].end(), 0.0f);
            freezeWritePos[ch] = 0;
            freezeReadPos[ch]  = 0;
            pitchWritePos[ch]  = 0;
            pitchPhase[ch]     = static_cast<float>(ch) * 0.5f;
        }
        stepPhase        = 0.0;
        gateSmoothed     = 1.0f;
        semitoneSmoothed = 0.0f;
        activeStep.store(0, std::memory_order_relaxed);
    }

    void setNormalizedParam(int paramId, float value) noexcept override
    {
        const float v = std::clamp(value, 0.0f, 1.0f);
        if (paramId >= 0 && paramId < 6)
            params[static_cast<size_t>(paramId)].store(v, std::memory_order_relaxed);
    }

    void setHostBpm(double bpm) noexcept
    {
        hostBpm.store(std::clamp(bpm, 30.0, 300.0), std::memory_order_relaxed);
    }

    void setStepGate(int stepIndex, float gateLevel) noexcept
    {
        if (stepIndex >= 0 && stepIndex < NumSteps)
            stepGates[static_cast<size_t>(stepIndex)].store(std::clamp(gateLevel, 0.0f, 1.0f),
                                                            std::memory_order_relaxed);
    }

    float getStepGate(int stepIndex) const noexcept
    {
        if (stepIndex >= 0 && stepIndex < NumSteps)
            return stepGates[static_cast<size_t>(stepIndex)].load(std::memory_order_relaxed);
        return 0.0f;
    }

    void setStepSemitones(int stepIndex, float semitones) noexcept
    {
        if (stepIndex >= 0 && stepIndex < NumSteps)
            stepSemitones[static_cast<size_t>(stepIndex)].store(std::clamp(semitones, -24.0f, 24.0f),
                                                                std::memory_order_relaxed);
    }

    float getStepSemitones(int stepIndex) const noexcept
    {
        if (stepIndex >= 0 && stepIndex < NumSteps)
            return stepSemitones[static_cast<size_t>(stepIndex)].load(std::memory_order_relaxed);
        return 0.0f;
    }

    int getCurrentStep() const noexcept
    {
        return activeStep.load(std::memory_order_relaxed);
    }

    void process(const juce::AudioBuffer<float>& input,
                 juce::AudioBuffer<float>& output,
                 int numSamples) noexcept override
    {
        juce::ScopedNoDenormals noDenormals;

        if (numSamples <= 0 || output.getNumChannels() < 2 || input.getNumChannels() < 1)
            return;

        const float* inL = input.getReadPointer(0);
        const float* inR = (input.getNumChannels() > 1) ? input.getReadPointer(1) : inL;
        float* outL      = output.getWritePointer(0);
        float* outR      = output.getWritePointer(1);

        const float pSize   = params[ChamberSize].load(std::memory_order_relaxed);
        const float pFreeze = params[Freeze].load(std::memory_order_relaxed);
        const float pRate   = params[StepRate].load(std::memory_order_relaxed);
        const float pChop   = params[GateChop].load(std::memory_order_relaxed);
        const float pPitch  = params[PitchSeq].load(std::memory_order_relaxed);
        const float pTone   = params[BrightTone].load(std::memory_order_relaxed);

        // Musical step subdivision: 1/4, 1/8, 1/8T, 1/16, 1/32
        double stepsPerBeat = 4.0;
        if      (pRate < 0.20f) stepsPerBeat = 1.0;
        else if (pRate < 0.40f) stepsPerBeat = 2.0;
        else if (pRate < 0.60f) stepsPerBeat = 3.0;
        else if (pRate < 0.80f) stepsPerBeat = 4.0;
        else                    stepsPerBeat = 8.0;

        const double bpm     = hostBpm.load(std::memory_order_relaxed);
        const double stepInc = (bpm / 60.0) * stepsPerBeat / sampleRate;

        const float sizeScale = 0.65f + pSize * 0.70f;
        const float rt60Sec   = 0.4f + pSize * 4.2f + pFreeze * 8.0f;
        const float dampCoeff = std::clamp(0.45f - pTone * 0.38f, 0.04f, 0.55f);

        std::array<float, NumFDN> delaySamples {};
        std::array<float, NumFDN> fdnGains {};
        for (size_t i = 0; i < NumFDN; ++i)
        {
            delaySamples[i] = chamberDelays[i] * sizeScale * srScale;
            const float delaySec = delaySamples[i] / static_cast<float>(sampleRate);
            fdnGains[i] = std::min(0.994f, std::pow(10.0f, -3.0f * delaySec / rt60Sec));
        }

        const float lfoInc    = (TwoPi * 0.52f) / static_cast<float>(sampleRate);
        const float modDepth  = 5.5f * srScale;
        const float grainSpan = static_cast<float>(pitchBuf[0].size() - 4);
        const int   frzSize   = static_cast<int>(freezeBuf[0].size());

        for (int n = 0; n < numSamples; ++n)
        {
            stepPhase += stepInc;
            if (stepPhase >= static_cast<double>(NumSteps))
                stepPhase -= static_cast<double>(NumSteps);

            const int stepIdx = std::clamp(static_cast<int>(stepPhase), 0, NumSteps - 1);
            activeStep.store(stepIdx, std::memory_order_relaxed);

            const float rawGate = stepGates[static_cast<size_t>(stepIdx)].load(std::memory_order_relaxed);
            const float rawSemi = stepSemitones[static_cast<size_t>(stepIdx)].load(std::memory_order_relaxed);

            const float targetGate = 1.0f - pChop * (1.0f - rawGate);
            const float targetSemi = rawSemi * pPitch;

            gateSmoothed     += 0.012f * (targetGate - gateSmoothed);
            semitoneSmoothed += 0.015f * (targetSemi - semitoneSmoothed);

            // Lively Stereo Chamber FDN
            std::array<float, NumFDN> x {};
            for (size_t i = 0; i < NumFDN; ++i)
            {
                lfoPhases[i] += lfoInc * (1.0f + 0.06f * static_cast<float>(i));
                if (lfoPhases[i] >= TwoPi) lfoPhases[i] -= TwoPi;

                const float offset = std::max(2.0f, delaySamples[i] + std::sin(lfoPhases[i]) * modDepth);
                const float sig    = readLinear(fdnBuffers[i], fdnWritePos[i], offset);

                fdnLpfState[i] = sig * (1.0f - dampCoeff) + fdnLpfState[i] * dampCoeff;
                const float dcOut = fdnLpfState[i] - fdnDcIn[i] + dcCoeff * fdnDcOut[i];
                fdnDcIn[i]  = fdnLpfState[i];
                fdnDcOut[i] = dcOut;
                x[i] = dcOut;
            }

            std::array<float, NumFDN> mixed = x;
            applyHadamard8(mixed);

            for (size_t i = 0; i < NumFDN; ++i)
            {
                const float chIn = (i % 2 == 0) ? inL[n] : inR[n];
                pushSample(fdnBuffers[i], fdnWritePos[i], chIn * 0.34f + mixed[i] * fdnGains[i]);
            }

            const float chamL = (x[0] + x[2] - x[4] + x[6]) * 0.38f;
            const float chamR = (x[1] - x[3] + x[5] + x[7]) * 0.38f;

            // Circular Freeze Capture Loop
            const float frzReadL = freezeBuf[0][static_cast<size_t>(freezeReadPos[0])];
            const float frzReadR = freezeBuf[1][static_cast<size_t>(freezeReadPos[1])];
            freezeReadPos[0] = (freezeReadPos[0] + 1) % frzSize;
            freezeReadPos[1] = (freezeReadPos[1] + 1) % frzSize;

            const float writeMix = 1.0f - pFreeze * 0.94f;
            pushSample(freezeBuf[0], freezeWritePos[0], chamL * writeMix + frzReadL * (pFreeze * 0.94f));
            pushSample(freezeBuf[1], freezeWritePos[1], chamR * writeMix + frzReadR * (pFreeze * 0.94f));

            const float frozenL = chamL * (1.0f - pFreeze * 0.65f) + frzReadL * (pFreeze * 0.85f);
            const float frozenR = chamR * (1.0f - pFreeze * 0.65f) + frzReadR * (pFreeze * 0.85f);

            // Step-Sequenced Dual-Head Crossfaded Pitch Shifter + Gate Chopper
            const float ratio     = std::pow(2.0f, semitoneSmoothed / 12.0f);
            const float phaseStep = std::abs(1.0f - ratio) / std::max(64.0f, grainSpan * 0.5f);

            const float pitchedL = (std::abs(semitoneSmoothed) < 0.05f)
                                       ? frozenL
                                       : processPitchGrain(0, frozenL, ratio, phaseStep, grainSpan);
            const float pitchedR = (std::abs(semitoneSmoothed) < 0.05f)
                                       ? frozenR
                                       : processPitchGrain(1, frozenR, ratio, phaseStep, grainSpan);

            outL[n] = pitchedL * gateSmoothed;
            outR[n] = pitchedR * gateSmoothed;
        }
    }

private:
    static constexpr size_t NumFDN  = 8;
    static constexpr float TwoPi    = 6.28318530718f;
    static constexpr float InvSqrt8 = 0.35355339059f;

    static constexpr std::array<float, NumFDN> chamberDelays {
        887.0f,  1069.0f, 1277.0f, 1493.0f,
        1723.0f, 1987.0f, 2269.0f, 2579.0f
    };

    float processPitchGrain(int ch, float inSample, float ratio, float step, float maxSpan) noexcept
    {
        auto& buf = pitchBuf[static_cast<size_t>(ch)];
        int& wp   = pitchWritePos[static_cast<size_t>(ch)];
        float& ph = pitchPhase[static_cast<size_t>(ch)];

        pushSample(buf, wp, inSample);
        ph += step;
        if (ph >= 1.0f) ph -= 1.0f;

        const float ph2 = (ph + 0.5f >= 1.0f) ? (ph - 0.5f) : (ph + 0.5f);
        const float halfSpan = maxSpan * 0.5f;

        float d1 = 4.0f, d2 = 4.0f;
        if (ratio >= 1.0f)
        {
            d1 = 4.0f + (1.0f - ph) * halfSpan;
            d2 = 4.0f + (1.0f - ph2) * halfSpan;
        }
        else
        {
            d1 = 4.0f + ph * halfSpan;
            d2 = 4.0f + ph2 * halfSpan;
        }

        const float w1 = std::sin(3.14159265f * ph);
        const float w2 = std::sin(3.14159265f * ph2);

        return readLinear(buf, wp, d1) * (w1 * w1) + readLinear(buf, wp, d2) * (w2 * w2);
    }

    static inline void pushSample(std::vector<float>& buf, int& wp, float val) noexcept
    {
        const int size = static_cast<int>(buf.size());
        buf[static_cast<size_t>(wp)] = val;
        if (++wp >= size) wp = 0;
    }

    static inline float readLinear(const std::vector<float>& buf, int wp, float delaySamples) noexcept
    {
        const int size = static_cast<int>(buf.size());
        const int iDelay = static_cast<int>(delaySamples);
        const float frac = delaySamples - static_cast<float>(iDelay);

        int idx0 = wp - 1 - iDelay;
        while (idx0 < 0) idx0 += size;
        const int idx1 = (idx0 - 1 + size) % size;

        const float s0 = buf[static_cast<size_t>(idx0)];
        const float s1 = buf[static_cast<size_t>(idx1)];
        return s0 + frac * (s1 - s0);
    }

    static inline void applyHadamard8(std::array<float, 8>& v) noexcept
    {
        for (int i = 0; i < 8; i += 2) { const float a = v[i], b = v[i+1]; v[i] = a+b; v[i+1] = a-b; }
        for (int i = 0; i < 8; i += 4)
            for (int j = 0; j < 2; ++j) { const float a = v[i+j], b = v[i+j+2]; v[i+j] = a+b; v[i+j+2] = a-b; }
        for (int j = 0; j < 4; ++j) { const float a = v[j], b = v[j+4]; v[j] = (a+b)*InvSqrt8; v[j+4] = (a-b)*InvSqrt8; }
    }

    double sampleRate       = 44100.0;
    float  srScale          = 1.0f;
    float  dcCoeff          = 0.997f;
    double stepPhase        = 0.0;
    float  gateSmoothed     = 1.0f;
    float  semitoneSmoothed = 0.0f;

    std::atomic<double> hostBpm    { 120.0 };
    std::atomic<int>    activeStep { 0 };

    std::array<std::vector<float>, NumFDN> fdnBuffers;
    std::array<int, NumFDN>   fdnWritePos {};
    std::array<float, NumFDN> fdnLpfState {};
    std::array<float, NumFDN> fdnDcIn     {};
    std::array<float, NumFDN> fdnDcOut    {};
    std::array<float, NumFDN> lfoPhases   {};

    std::array<std::vector<float>, 2> freezeBuf;
    std::array<int, 2> freezeWritePos { 0, 0 };
    std::array<int, 2> freezeReadPos  { 0, 0 };

    std::array<std::vector<float>, 2> pitchBuf;
    std::array<int, 2>   pitchWritePos { 0, 0 };
    std::array<float, 2> pitchPhase    { 0.0f, 0.5f };

    std::array<std::atomic<float>, 6> params {
        std::atomic<float>(0.45f),
        std::atomic<float>(0.50f),
        std::atomic<float>(0.65f),
        std::atomic<float>(0.68f),
        std::atomic<float>(0.60f),
        std::atomic<float>(0.72f)
    };

    std::array<std::atomic<float>, NumSteps> stepGates {};
    std::array<std::atomic<float>, NumSteps> stepSemitones {};
};

} // namespace Everyverb
