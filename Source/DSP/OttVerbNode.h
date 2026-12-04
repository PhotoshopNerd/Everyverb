#pragma once
#include "NodeFactory.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace Everyverb
{

class OttVerbNode final : public ReverbNodeBase
{
public:
    enum ParamID : int
    {
        Decay       = 0,
        OttDepth    = 1,
        GateHold    = 2,
        GateRelease = 3,
        GateThresh  = 4,
        Tone        = 5
    };

    ReverbNodeType getType() const noexcept override { return ReverbNodeType::OttVerb; }

    void prepare(double sr, int maxBlockSize) override
    {
        sampleRate = std::max(8000.0, sr);
        srScale    = static_cast<float>(sampleRate / 44100.0);

        for (size_t i = 0; i < NumFDN; ++i)
        {
            const int len = static_cast<int>(plateDelays[i] * 1.3f * srScale) + 64;
            fdnBuffers[i].assign(static_cast<size_t>(len), 0.0f);
            lfoPhases[i] = static_cast<float>(i) * (TwoPi / static_cast<float>(NumFDN));
        }

        lowCrossCoeff  = std::clamp(2.0f * std::sin(3.14159265f * 250.0f / static_cast<float>(sampleRate)), 0.005f, 0.5f);
        highCrossCoeff = std::clamp(2.0f * std::sin(3.14159265f * 2600.0f / static_cast<float>(sampleRate)), 0.05f, 0.85f);
        dcCoeff        = std::clamp(1.0f - static_cast<float>(125.6637 / sampleRate), 0.95f, 0.9995f);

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
            lp1[ch] = lp2[ch] = 0.0f;
            bandEnv[ch] = { 0.0f, 0.0f, 0.0f };
        }
        inputEnv         = 0.0f;
        holdCounterSmp   = 0;
        gateGainSmoothed = 0.0f;
    }

    void setNormalizedParam(int paramId, float value) noexcept override
    {
        const float v = std::clamp(value, 0.0f, 1.0f);
        if (paramId >= 0 && paramId < 6)
            params[static_cast<size_t>(paramId)].store(v, std::memory_order_relaxed);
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

        const float pDecay   = params[Decay].load(std::memory_order_relaxed);
        const float pOtt     = params[OttDepth].load(std::memory_order_relaxed);
        const float pHold    = params[GateHold].load(std::memory_order_relaxed);
        const float pRel     = params[GateRelease].load(std::memory_order_relaxed);
        const float pThresh  = params[GateThresh].load(std::memory_order_relaxed);
        const float pTone    = params[Tone].load(std::memory_order_relaxed);

        const float rt60Sec     = 0.3f + pDecay * 7.7f;
        const float dampCoeff   = std::clamp(0.45f - pTone * 0.38f, 0.03f, 0.55f);
        const int   holdSamples = static_cast<int>((0.010f + pHold * 0.490f) * static_cast<float>(sampleRate));
        const float relTimeSec  = 0.005f + pRel * 0.395f;
        const float gateRelCoef = std::exp(-1.0f / std::max(1.0f, relTimeSec * static_cast<float>(sampleRate)));
        const float threshLin   = std::pow(10.0f, (-48.0f + pThresh * 48.0f) * 0.05f);

        std::array<float, NumFDN> delaySamples {};
        std::array<float, NumFDN> fdnGains {};
        for (size_t i = 0; i < NumFDN; ++i)
        {
            delaySamples[i] = plateDelays[i] * srScale;
            const float delaySec = delaySamples[i] / static_cast<float>(sampleRate);
            fdnGains[i] = std::min(0.992f, std::pow(10.0f, -3.0f * delaySec / rt60Sec));
        }

        const float lfoInc   = (TwoPi * 0.85f) / static_cast<float>(sampleRate);
        const float modDepth = 8.0f * srScale;

        for (int n = 0; n < numSamples; ++n)
        {
            // Transient detector for 80s Non-Linear Gate
            const float peakIn = std::max(std::abs(inL[n]), std::abs(inR[n]));
            inputEnv = (peakIn > inputEnv) ? peakIn : (inputEnv * 0.996f);

            if (inputEnv >= threshLin)
                holdCounterSmp = holdSamples;

            float targetGate = 0.0f;
            if (holdCounterSmp > 0)
            {
                --holdCounterSmp;
                targetGate = 1.0f;
            }
            gateGainSmoothed = (targetGate > gateGainSmoothed)
                                   ? (0.15f * targetGate + 0.85f * gateGainSmoothed)
                                   : (gateGainSmoothed * gateRelCoef);

            // Dense Plate 8-Channel FDN
            std::array<float, NumFDN> x {};
            for (size_t i = 0; i < NumFDN; ++i)
            {
                lfoPhases[i] += lfoInc * (1.0f + 0.07f * static_cast<float>(i));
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

            const float rawL = (x[0] + x[2] - x[4] + x[6]) * 0.38f;
            const float rawR = (x[1] - x[3] + x[5] + x[7]) * 0.38f;

            // 3-Band OTT Upward/Downward Multiband Compression + 80s Gate
            const float ottL = processOtt3Band(0, rawL, pOtt, pTone);
            const float ottR = processOtt3Band(1, rawR, pOtt, pTone);

            outL[n] = ottL * gateGainSmoothed;
            outR[n] = ottR * gateGainSmoothed;
        }
    }

private:
    static constexpr size_t NumFDN  = 8;
    static constexpr float TwoPi    = 6.28318530718f;
    static constexpr float InvSqrt8 = 0.35355339059f;

    static constexpr std::array<float, NumFDN> plateDelays {
        787.0f,  941.0f,  1123.0f, 1307.0f,
        1511.0f, 1733.0f, 1979.0f, 2237.0f
    };

    float processOtt3Band(int ch, float x, float ottDepth, float tone) noexcept
    {
        const size_t c = static_cast<size_t>(ch);
        lp1[c] += lowCrossCoeff * (x - lp1[c]);
        lp2[c] += highCrossCoeff * (x - lp2[c]);

        const float low  = lp1[c];
        const float mid  = lp2[c] - lp1[c];
        const float high = x - lp2[c];

        const std::array<float, 3> bands { low, mid, high };
        const std::array<float, 3> bandWeights {
            0.85f + (1.0f - tone) * 0.35f,
            1.00f,
            0.75f + tone * 0.65f
        };

        float sum = 0.0f;
        for (int b = 0; b < 3; ++b)
        {
            const float absB = std::abs(bands[static_cast<size_t>(b)]);
            float& env = bandEnv[c][static_cast<size_t>(b)];
            env += ((absB > env) ? 0.02f : 0.0012f) * (absB - env);

            // Upward boost on quiet tails + downward limiting on loud peaks
            float ottGain = 1.0f;
            if (env < 0.08f)
            {
                const float boost = 1.0f + (0.08f - env) * 28.0f;
                ottGain = std::min(3.2f, boost);
            }
            else if (env > 0.28f)
            {
                ottGain = 0.28f / env;
            }

            const float blendedGain = 1.0f + ottDepth * (ottGain - 1.0f);
            sum += bands[static_cast<size_t>(b)] * blendedGain * bandWeights[static_cast<size_t>(b)];
        }
        return std::tanh(sum * 0.85f);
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

    double sampleRate     = 44100.0;
    float  srScale        = 1.0f;
    float  lowCrossCoeff  = 0.035f;
    float  highCrossCoeff = 0.34f;
    float  dcCoeff        = 0.997f;

    std::array<std::vector<float>, NumFDN> fdnBuffers;
    std::array<int, NumFDN>   fdnWritePos {};
    std::array<float, NumFDN> fdnLpfState {};
    std::array<float, NumFDN> fdnDcIn     {};
    std::array<float, NumFDN> fdnDcOut    {};
    std::array<float, NumFDN> lfoPhases   {};

    std::array<float, 2> lp1 { 0.0f, 0.0f };
    std::array<float, 2> lp2 { 0.0f, 0.0f };
    std::array<std::array<float, 3>, 2> bandEnv {};

    float inputEnv         = 0.0f;
    int   holdCounterSmp   = 0;
    float gateGainSmoothed = 0.0f;

    std::array<std::atomic<float>, 6> params {
        std::atomic<float>(0.72f),
        std::atomic<float>(0.75f),
        std::atomic<float>(0.35f),
        std::atomic<float>(0.20f),
        std::atomic<float>(0.45f),
        std::atomic<float>(0.78f)
    };
};

} // namespace Everyverb
