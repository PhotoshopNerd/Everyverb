#pragma once
#include "NodeFactory.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace Everyverb
{

class ChoirVerbNode final : public ReverbNodeBase
{
public:
    enum ParamID : int
    {
        Decay      = 0,
        Shimmer    = 1,
        Vowel      = 2,
        VowelSweep = 3,
        FormantMix = 4,
        Damping    = 5
    };

    ReverbNodeType getType() const noexcept override { return ReverbNodeType::ChoirVerb; }

    void prepare(double sr, int maxBlockSize) override
    {
        sampleRate = std::max(8000.0, sr);
        srScale    = static_cast<float>(sampleRate / 44100.0);

        for (size_t i = 0; i < NumFDN; ++i)
        {
            const int len = static_cast<int>(primeDelays[i] * 1.35f * srScale) + 64;
            fdnBuffers[i].assign(static_cast<size_t>(len), 0.0f);
            lfoPhases[i] = static_cast<float>(i) * (TwoPi / static_cast<float>(NumFDN));
        }

        const int shimLen = static_cast<int>(0.085 * sampleRate) + 16;
        for (int ch = 0; ch < 2; ++ch)
            shimmerBuf[ch].assign(static_cast<size_t>(shimLen), 0.0f);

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
            std::fill(shimmerBuf[ch].begin(), shimmerBuf[ch].end(), 0.0f);
            shimWritePos[ch] = 0;
            shimPhase[ch]    = static_cast<float>(ch) * 0.5f;
            for (int f = 0; f < 3; ++f)
            {
                svfLow[ch][f]  = 0.0f;
                svfBand[ch][f] = 0.0f;
            }
        }
        envState = 0.0f;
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
        const float pShimmer = params[Shimmer].load(std::memory_order_relaxed);
        const float pVowel   = params[Vowel].load(std::memory_order_relaxed);
        const float pSweep   = params[VowelSweep].load(std::memory_order_relaxed);
        const float pFMix    = params[FormantMix].load(std::memory_order_relaxed);
        const float pDamp    = params[Damping].load(std::memory_order_relaxed);

        const float rt60Sec   = 0.4f + pDecay * 11.6f;
        const float dampCoeff = std::clamp(0.05f + pDamp * 0.78f, 0.02f, 0.86f);

        std::array<float, NumFDN> delaySamples {};
        std::array<float, NumFDN> fdnGains {};
        for (size_t i = 0; i < NumFDN; ++i)
        {
            delaySamples[i] = primeDelays[i] * srScale;
            const float delaySec = delaySamples[i] / static_cast<float>(sampleRate);
            fdnGains[i] = std::min(0.992f, std::pow(10.0f, -3.0f * delaySec / rt60Sec));
        }

        const float lfoInc    = (TwoPi * 0.42f) / static_cast<float>(sampleRate);
        const float modDepth  = 7.5f * srScale;
        const float grainSpan = static_cast<float>(shimmerBuf[0].size() - 4);
        const float shimStep  = 1.0f / std::max(64.0f, grainSpan * 0.5f);

        for (int n = 0; n < numSamples; ++n)
        {
            const float monoAbs = 0.5f * (std::abs(inL[n]) + std::abs(inR[n]));
            const float envCoeff = (monoAbs > envState) ? 0.015f : 0.0006f;
            envState += envCoeff * (monoAbs - envState);

            // Octave-up granular pitch shifter feeding shimmer into the hall
            const float shimL = processOctaveUp(0, inL[n], shimStep, grainSpan);
            const float shimR = processOctaveUp(1, inR[n], shimStep, grainSpan);

            const float injL = inL[n] + shimL * (pShimmer * 0.65f);
            const float injR = inR[n] + shimR * (pShimmer * 0.65f);

            std::array<float, NumFDN> x {};
            for (size_t i = 0; i < NumFDN; ++i)
            {
                lfoPhases[i] += lfoInc * (1.0f + 0.05f * static_cast<float>(i));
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
                const float chIn = (i % 2 == 0) ? injL : injR;
                const float fbIn = (i % 2 == 0) ? shimR : shimL;
                const float next = chIn * 0.28f + mixed[i] * fdnGains[i] + fbIn * (pShimmer * 0.08f);
                pushSample(fdnBuffers[i], fdnWritePos[i], next);
            }

            const float hallL = (x[0] + x[2] - x[4] + x[6]) * 0.36f;
            const float hallR = (x[1] - x[3] + x[5] + x[7]) * 0.36f;

            // Morphing 3-band vocal formant resonator (U -> O -> A -> E -> I)
            const float vowelPos = std::clamp(pVowel + envState * pSweep * 2.2f, 0.0f, 1.0f) * 4.0f;
            const int vIdx0 = std::clamp(static_cast<int>(vowelPos), 0, 3);
            const int vIdx1 = vIdx0 + 1;
            const float vFrac = vowelPos - static_cast<float>(vIdx0);

            std::array<float, 3> freqs {};
            std::array<float, 3> gains {};
            for (int f = 0; f < 3; ++f)
            {
                freqs[static_cast<size_t>(f)] =
                    vowelFreqs[static_cast<size_t>(vIdx0)][static_cast<size_t>(f)] * (1.0f - vFrac) +
                    vowelFreqs[static_cast<size_t>(vIdx1)][static_cast<size_t>(f)] * vFrac;
                gains[static_cast<size_t>(f)] =
                    vowelGains[static_cast<size_t>(vIdx0)][static_cast<size_t>(f)] * (1.0f - vFrac) +
                    vowelGains[static_cast<size_t>(vIdx1)][static_cast<size_t>(f)] * vFrac;
            }

            const float choirL = processFormantBank(0, hallL, freqs, gains);
            const float choirR = processFormantBank(1, hallR, freqs, gains);

            outL[n] = hallL * (1.0f - pFMix * 0.55f) + choirL * (pFMix * 1.15f);
            outR[n] = hallR * (1.0f - pFMix * 0.55f) + choirR * (pFMix * 1.15f);
        }
    }

private:
    static constexpr size_t NumFDN  = 8;
    static constexpr float TwoPi    = 6.28318530718f;
    static constexpr float InvSqrt8 = 0.35355339059f;

    static constexpr std::array<float, NumFDN> primeDelays {
        1223.0f, 1481.0f, 1747.0f, 2029.0f,
        2333.0f, 2663.0f, 3001.0f, 3371.0f
    };

    // 5 Choir Vowels (U, O, A, E, I) x 3 Formants (F1, F2, F3 Hz)
    static constexpr std::array<std::array<float, 3>, 5> vowelFreqs {{
        { 320.0f, 800.0f,  2240.0f }, // U
        { 450.0f, 880.0f,  2450.0f }, // O
        { 730.0f, 1180.0f, 2550.0f }, // A
        { 530.0f, 1840.0f, 2480.0f }, // E
        { 300.0f, 2290.0f, 2950.0f }  // I
    }};

    static constexpr std::array<std::array<float, 3>, 5> vowelGains {{
        { 1.00f, 0.45f, 0.25f },
        { 1.00f, 0.58f, 0.32f },
        { 1.00f, 0.72f, 0.42f },
        { 0.85f, 0.82f, 0.52f },
        { 0.78f, 0.90f, 0.65f }
    }};

    float processOctaveUp(int ch, float inSample, float step, float maxSpan) noexcept
    {
        auto& buf = shimmerBuf[static_cast<size_t>(ch)];
        int& wp   = shimWritePos[static_cast<size_t>(ch)];
        float& ph = shimPhase[static_cast<size_t>(ch)];

        pushSample(buf, wp, inSample);
        ph += step;
        if (ph >= 1.0f) ph -= 1.0f;

        const float ph2 = (ph + 0.5f >= 1.0f) ? (ph - 0.5f) : (ph + 0.5f);
        const float d1  = 4.0f + (1.0f - ph) * (maxSpan * 0.5f);
        const float d2  = 4.0f + (1.0f - ph2) * (maxSpan * 0.5f);

        const float w1 = std::sin(3.14159265f * ph);
        const float w2 = std::sin(3.14159265f * ph2);

        return readLinear(buf, wp, d1) * (w1 * w1) + readLinear(buf, wp, d2) * (w2 * w2);
    }

    float processFormantBank(int ch, float x,
                             const std::array<float, 3>& freqs,
                             const std::array<float, 3>& gains) noexcept
    {
        float sum = 0.0f;
        constexpr float q = 6.5f;
        const float damp = 1.0f / q;

        for (int f = 0; f < 3; ++f)
        {
            const float fc = std::min(freqs[static_cast<size_t>(f)], static_cast<float>(sampleRate) * 0.42f);
            const float g  = 2.0f * std::sin(3.14159265f * fc / static_cast<float>(sampleRate));

            float& low  = svfLow[static_cast<size_t>(ch)][static_cast<size_t>(f)];
            float& band = svfBand[static_cast<size_t>(ch)][static_cast<size_t>(f)];

            const float high = x - low - damp * band;
            band += g * high;
            low  += g * band;

            sum += band * gains[static_cast<size_t>(f)] * 0.55f;
        }
        return sum;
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

    double sampleRate = 44100.0;
    float  srScale    = 1.0f;
    float  dcCoeff    = 0.997f;
    float  envState   = 0.0f;

    std::array<std::vector<float>, NumFDN> fdnBuffers;
    std::array<int, NumFDN>   fdnWritePos {};
    std::array<float, NumFDN> fdnLpfState {};
    std::array<float, NumFDN> fdnDcIn     {};
    std::array<float, NumFDN> fdnDcOut    {};
    std::array<float, NumFDN> lfoPhases   {};

    std::array<std::vector<float>, 2> shimmerBuf;
    std::array<int, 2>   shimWritePos { 0, 0 };
    std::array<float, 2> shimPhase    { 0.0f, 0.5f };

    std::array<std::array<float, 3>, 2> svfLow  {};
    std::array<std::array<float, 3>, 2> svfBand {};

    std::array<std::atomic<float>, 6> params {
        std::atomic<float>(0.45f),
        std::atomic<float>(0.55f),
        std::atomic<float>(0.50f),
        std::atomic<float>(0.65f),
        std::atomic<float>(0.72f),
        std::atomic<float>(0.35f)
    };
};

} // namespace Everyverb
