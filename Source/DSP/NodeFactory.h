#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace Everyverb
{

enum class ReverbNodeType : int
{
    // Acoustic
    Hall = 0,
    Room,
    Chamber,
    Cathedral,
    Stadium,
    Orchestral,

    // Convolution & Hybrid
    TrueStereoConvolution,
    SyntheticIR,
    HybridReverb,

    // Electro-Mechanical
    Plate,
    Spring,
    OilCan,
    TapeEchoVerb,
    TapeVerb = TapeEchoVerb,

    // Algorithmic
    FDN,
    Dattorro,
    Schroeder,
    Lexicon80s,
    Rack90s,
    LoFi,

    // Creative / FX
    Shimmer,
    Reverse,
    Bloom,
    Cloud,
    Chorale,
    Granular,
    SpectralFreeze,
    Freeze = SpectralFreeze,
    Gated,

    // Mashup Lab (2 Reverbs + Stolen Mechanic)
    ChoirVerb,
    OttVerb,
    OrbitVerb,
    StepVerb,
    FuzzVerb,

    // Utility
    GainTrim,
    TiltEQ
};

//==============================================================================
class ReverbNodeBase
{
public:
    virtual ~ReverbNodeBase() = default;

    virtual ReverbNodeType getType() const noexcept = 0;
    virtual void prepare(double sampleRate, int maxBlockSize) = 0;
    virtual void reset() = 0;
    virtual void setNormalizedParam(int paramId, float value) noexcept = 0;
    virtual void process(const juce::AudioBuffer<float>& input,
                         juce::AudioBuffer<float>& output,
                         int numSamples) noexcept = 0;
};

//==============================================================================
class CoreReverbEngine final : public ReverbNodeBase
{
public:
    struct EngineSpec
    {
        ReverbNodeType type;
        float minRt60Sec    = 0.3f;
        float maxRt60Sec    = 6.0f;
        float delayScale    = 1.0f;
        float modDepthSmp   = 6.0f;
        float modRateHz     = 0.45f;
        float baseDamping   = 0.35f;
        float drive         = 1.0f;
        bool  isUtility     = false;
    };

    explicit CoreReverbEngine(EngineSpec engineSpec)
        : spec(engineSpec)
    {
    }

    ReverbNodeType getType() const noexcept override { return spec.type; }

    void prepare(double sr, int maxBlockSize) override
    {
        sampleRate = std::max(8000.0, sr);
        srScale    = static_cast<float>(sampleRate / 44100.0);

        const int maxPreDelay = static_cast<int>(0.25 * sampleRate) + 16;
        preDelayBuf[0].assign(static_cast<size_t>(maxPreDelay), 0.0f);
        preDelayBuf[1].assign(static_cast<size_t>(maxPreDelay), 0.0f);

        for (size_t i = 0; i < NumFDN; ++i)
        {
            const int len = static_cast<int>(basePrimeDelays[i] * spec.delayScale * 1.45f * srScale) + 64;
            fdnBuffers[i].assign(static_cast<size_t>(len), 0.0f);
            lfoPhases[i] = static_cast<float>(i) * (TwoPi / static_cast<float>(NumFDN));
        }

        dcCoeff = std::clamp(1.0f - static_cast<float>(125.6637 / sampleRate), 0.95f, 0.9995f);
        reset();
        juce::ignoreUnused(maxBlockSize);
    }

    void reset() override
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill(preDelayBuf[ch].begin(), preDelayBuf[ch].end(), 0.0f);
            preDelayWritePos[ch] = 0;
            tiltLowState[ch]     = 0.0f;
        }

        for (size_t i = 0; i < NumFDN; ++i)
        {
            std::fill(fdnBuffers[i].begin(), fdnBuffers[i].end(), 0.0f);
            fdnWritePos[i] = 0;
            fdnLpfState[i] = 0.0f;
            fdnDcIn[i]     = 0.0f;
            fdnDcOut[i]    = 0.0f;
        }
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

        const float p0 = params[0].load(std::memory_order_relaxed);
        const float p1 = params[1].load(std::memory_order_relaxed);
        const float p2 = params[2].load(std::memory_order_relaxed);
        const float p3 = params[3].load(std::memory_order_relaxed);

        if (spec.isUtility)
        {
            const float gain = (spec.type == ReverbNodeType::GainTrim)
                                   ? std::pow(10.0f, ((p0 - 0.5f) * 24.0f) * 0.05f)
                                   : 1.0f;
            const float tilt = (p1 - 0.5f) * 2.0f;

            for (int n = 0; n < numSamples; ++n)
            {
                tiltLowState[0] += 0.08f * (inL[n] - tiltLowState[0]);
                tiltLowState[1] += 0.08f * (inR[n] - tiltLowState[1]);

                const float hiL = inL[n] - tiltLowState[0];
                const float hiR = inR[n] - tiltLowState[1];

                outL[n] = (inL[n] + tilt * (hiL - tiltLowState[0]) * 0.65f) * gain;
                outR[n] = (inR[n] + tilt * (hiR - tiltLowState[1]) * 0.65f) * gain;
            }
            return;
        }

        const float sizeScale   = spec.delayScale * (0.65f + p0 * 0.75f);
        const float rt60Sec     = spec.minRt60Sec + p1 * (spec.maxRt60Sec - spec.minRt60Sec);
        const float dampCoeff   = std::clamp(spec.baseDamping * 0.4f + p2 * 0.78f, 0.02f, 0.88f);
        const float preDelaySmp = std::max(1.0f, p3 * 0.18f * static_cast<float>(sampleRate));

        std::array<float, NumFDN> delaySamples {};
        std::array<float, NumFDN> fdnGains {};
        for (size_t i = 0; i < NumFDN; ++i)
        {
            delaySamples[i] = basePrimeDelays[i] * sizeScale * srScale;
            const float delaySec = delaySamples[i] / static_cast<float>(sampleRate);
            fdnGains[i] = std::min(0.992f, std::pow(10.0f, -3.0f * delaySec / rt60Sec));
        }

        const float lfoInc      = (TwoPi * spec.modRateHz) / static_cast<float>(sampleRate);
        const float modDepthSmp = spec.modDepthSmp * srScale;

        for (int n = 0; n < numSamples; ++n)
        {
            const float pdL = pushAndReadLinear(preDelayBuf[0], preDelayWritePos[0], inL[n], preDelaySmp);
            const float pdR = pushAndReadLinear(preDelayBuf[1], preDelayWritePos[1], inR[n], preDelaySmp);

            std::array<float, NumFDN> x {};
            for (size_t i = 0; i < NumFDN; ++i)
            {
                lfoPhases[i] += lfoInc * (1.0f + 0.06f * static_cast<float>(i));
                if (lfoPhases[i] >= TwoPi) lfoPhases[i] -= TwoPi;

                const float readOffset = std::max(2.0f, delaySamples[i] + std::sin(lfoPhases[i]) * modDepthSmp);
                const float sig = readLinear(fdnBuffers[i], fdnWritePos[i], readOffset);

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
                const float inCh = (i % 2 == 0) ? pdL : pdR;
                float nextVal = inCh * 0.30f + mixed[i] * fdnGains[i];
                if (spec.drive > 1.01f)
                    nextVal = std::tanh(nextVal * spec.drive) / std::tanh(spec.drive);

                pushSample(fdnBuffers[i], fdnWritePos[i], nextVal);
            }

            outL[n] = (x[0] + x[2] - x[4] + x[6]) * 0.38f;
            outR[n] = (x[1] - x[3] + x[5] + x[7]) * 0.38f;
        }
    }

private:
    static constexpr size_t NumFDN  = 8;
    static constexpr float TwoPi    = 6.28318530718f;
    static constexpr float InvSqrt8 = 0.35355339059f;

    static constexpr std::array<float, NumFDN> basePrimeDelays {
        1117.0f, 1361.0f, 1627.0f, 1913.0f,
        2221.0f, 2557.0f, 2909.0f, 3299.0f
    };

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

    static inline float pushAndReadLinear(std::vector<float>& buf, int& wp, float val, float delaySamples) noexcept
    {
        pushSample(buf, wp, val);
        return readLinear(buf, wp, delaySamples);
    }

    static inline void applyHadamard8(std::array<float, 8>& v) noexcept
    {
        for (int i = 0; i < 8; i += 2)
        {
            const float a = v[i], b = v[i + 1];
            v[i] = a + b; v[i + 1] = a - b;
        }
        for (int i = 0; i < 8; i += 4)
        {
            for (int j = 0; j < 2; ++j)
            {
                const float a = v[i + j], b = v[i + j + 2];
                v[i + j] = a + b; v[i + j + 2] = a - b;
            }
        }
        for (int j = 0; j < 4; ++j)
        {
            const float a = v[j], b = v[j + 4];
            v[j]     = (a + b) * InvSqrt8;
            v[j + 4] = (a - b) * InvSqrt8;
        }
    }

    EngineSpec spec;
    double sampleRate = 44100.0;
    float  srScale    = 1.0f;
    float  dcCoeff    = 0.997f;

    std::array<std::vector<float>, 2> preDelayBuf;
    std::array<int, 2>   preDelayWritePos { 0, 0 };
    std::array<float, 2> tiltLowState     { 0.0f, 0.0f };

    std::array<std::vector<float>, NumFDN> fdnBuffers;
    std::array<int, NumFDN>   fdnWritePos {};
    std::array<float, NumFDN> fdnLpfState {};
    std::array<float, NumFDN> fdnDcIn     {};
    std::array<float, NumFDN> fdnDcOut    {};
    std::array<float, NumFDN> lfoPhases   {};

    std::array<std::atomic<float>, 6> params {
        std::atomic<float>(0.50f),
        std::atomic<float>(0.50f),
        std::atomic<float>(0.40f),
        std::atomic<float>(0.15f),
        std::atomic<float>(0.50f),
        std::atomic<float>(0.50f)
    };
};

//==============================================================================
class NodeFactory
{
public:
    static std::unique_ptr<ReverbNodeBase> create(ReverbNodeType type);
};

} // namespace Everyverb

#include "ChoirVerbNode.h"
#include "OttVerbNode.h"
#include "OrbitVerbNode.h"
#include "StepVerbNode.h"

namespace Everyverb
{

inline std::unique_ptr<ReverbNodeBase> NodeFactory::create(ReverbNodeType type)
{
    switch (type)
    {
        case ReverbNodeType::ChoirVerb: return std::make_unique<ChoirVerbNode>();
        case ReverbNodeType::OttVerb:   return std::make_unique<OttVerbNode>();
        case ReverbNodeType::OrbitVerb: return std::make_unique<OrbitVerbNode>();
        case ReverbNodeType::StepVerb:  return std::make_unique<StepVerbNode>();

        case ReverbNodeType::Room:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.15f, 1.8f, 0.55f, 3.0f, 0.40f, 0.45f, 1.0f, false });
        case ReverbNodeType::Chamber:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.25f, 3.5f, 0.72f, 4.5f, 0.50f, 0.30f, 1.0f, false });
        case ReverbNodeType::Hall:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.45f, 8.0f, 1.00f, 7.5f, 0.35f, 0.35f, 1.0f, false });
        case ReverbNodeType::Cathedral:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 1.20f, 14.0f, 1.38f, 9.5f, 0.25f, 0.28f, 1.0f, false });
        case ReverbNodeType::Stadium:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 1.50f, 12.0f, 1.45f, 8.0f, 0.20f, 0.50f, 1.0f, false });
        case ReverbNodeType::Orchestral:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.80f, 6.5f, 1.15f, 6.0f, 0.30f, 0.32f, 1.0f, false });

        case ReverbNodeType::Plate:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.35f, 6.5f, 0.82f, 8.5f, 0.85f, 0.22f, 1.12f, false });
        case ReverbNodeType::Spring:
        case ReverbNodeType::FuzzVerb:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.30f, 4.2f, 0.48f, 11.0f, 1.65f, 0.40f, 1.85f, false });
        case ReverbNodeType::OilCan:
        case ReverbNodeType::TapeEchoVerb:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.35f, 5.5f, 1.25f, 12.0f, 0.65f, 0.55f, 1.45f, false });

        case ReverbNodeType::GainTrim:
        case ReverbNodeType::TiltEQ:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.1f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, true });

        default:
            return std::make_unique<CoreReverbEngine>(CoreReverbEngine::EngineSpec { type, 0.40f, 9.0f, 1.05f, 8.0f, 0.45f, 0.35f, 1.05f, false });
    }
}

} // namespace Everyverb
