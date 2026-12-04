#pragma once
#include "NodeFactory.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace Everyverb
{

class OrbitVerbNode final : public ReverbNodeBase
{
public:
    enum ParamID : int
    {
        TapeTime       = 0,
        TapeFeedback   = 1,
        CathedralDecay = 2,
        OrbitRate      = 3,
        OrbitDepth     = 4,
        EchoVerbMix    = 5
    };

    ReverbNodeType getType() const noexcept override { return ReverbNodeType::OrbitVerb; }

    void prepare(double sr, int maxBlockSize) override
    {
        sampleRate = std::max(8000.0, sr);
        srScale    = static_cast<float>(sampleRate / 44100.0);

        const int maxTapeLen = static_cast<int>(1.0 * sampleRate) + 32;
        for (int ch = 0; ch < 2; ++ch)
        {
            tapeBuf[ch].assign(static_cast<size_t>(maxTapeLen), 0.0f);
            dopplerBuf[ch].assign(static_cast<size_t>(static_cast<int>(0.025 * sampleRate) + 32), 0.0f);
        }

        for (size_t i = 0; i < NumFDN; ++i)
        {
            const int len = static_cast<int>(cathedralDelays[i] * 1.45f * srScale) + 64;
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
            std::fill(tapeBuf[ch].begin(), tapeBuf[ch].end(), 0.0f);
            std::fill(dopplerBuf[ch].begin(), dopplerBuf[ch].end(), 0.0f);
            tapeWritePos[ch]    = 0;
            dopplerWritePos[ch] = 0;
            tapeLpfState[ch]    = 0.0f;
        }
        for (size_t i = 0; i < NumFDN; ++i)
        {
            std::fill(fdnBuffers[i].begin(), fdnBuffers[i].end(), 0.0f);
            fdnWritePos[i] = 0;
            fdnLpfState[i] = 0.0f;
            fdnDcIn[i]     = 0.0f;
            fdnDcOut[i]    = 0.0f;
        }
        orbitPhase   = 0.0f;
        flutterPhase = 0.0f;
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

        const float pTapeTime = params[TapeTime].load(std::memory_order_relaxed);
        const float pTapeFb   = params[TapeFeedback].load(std::memory_order_relaxed);
        const float pCath     = params[CathedralDecay].load(std::memory_order_relaxed);
        const float pRate     = params[OrbitRate].load(std::memory_order_relaxed);
        const float pDepth    = params[OrbitDepth].load(std::memory_order_relaxed);
        const float pEvMix    = params[EchoVerbMix].load(std::memory_order_relaxed);

        const float baseTapeSmp = (0.060f + pTapeTime * 0.790f) * static_cast<float>(sampleRate);
        const float tapeFbGain  = std::clamp(pTapeFb * 0.88f, 0.0f, 0.88f);
        const float rt60Sec     = 0.5f + pCath * 13.5f;
        const float orbitHz     = 0.05f + pRate * pRate * 3.95f;
        const float orbitInc    = (TwoPi * orbitHz) / static_cast<float>(sampleRate);
        const float flutterInc  = (TwoPi * 3.1f) / static_cast<float>(sampleRate);

        std::array<float, NumFDN> delaySamples {};
        std::array<float, NumFDN> fdnGains {};
        for (size_t i = 0; i < NumFDN; ++i)
        {
            delaySamples[i] = cathedralDelays[i] * srScale;
            const float delaySec = delaySamples[i] / static_cast<float>(sampleRate);
            fdnGains[i] = std::min(0.992f, std::pow(10.0f, -3.0f * delaySec / rt60Sec));
        }

        const float lfoInc    = (TwoPi * 0.28f) / static_cast<float>(sampleRate);
        const float modDepth  = 9.0f * srScale;
        const float maxItdSmp = 0.0014f * static_cast<float>(sampleRate) * pDepth;

        for (int n = 0; n < numSamples; ++n)
        {
            flutterPhase += flutterInc;
            if (flutterPhase >= TwoPi) flutterPhase -= TwoPi;
            const float wowFlutter = std::sin(flutterPhase) * (3.5f * srScale);

            // Stereo Saturated Tape Echo
            const float tapL = readLinear(tapeBuf[0], tapeWritePos[0], std::max(8.0f, baseTapeSmp + wowFlutter));
            const float tapR = readLinear(tapeBuf[1], tapeWritePos[1], std::max(8.0f, baseTapeSmp * 1.03f - wowFlutter));

            tapeLpfState[0] += 0.32f * (tapL - tapeLpfState[0]);
            tapeLpfState[1] += 0.32f * (tapR - tapeLpfState[1]);

            pushSample(tapeBuf[0], tapeWritePos[0], std::tanh(inL[n] + tapeLpfState[1] * tapeFbGain));
            pushSample(tapeBuf[1], tapeWritePos[1], std::tanh(inR[n] + tapeLpfState[0] * tapeFbGain));

            // Cathedral FDN fed by both dry input and tape repeats
            const float verbInL = inL[n] * 0.65f + tapeLpfState[0] * 0.55f;
            const float verbInR = inR[n] * 0.65f + tapeLpfState[1] * 0.55f;

            std::array<float, NumFDN> x {};
            for (size_t i = 0; i < NumFDN; ++i)
            {
                lfoPhases[i] += lfoInc * (1.0f + 0.05f * static_cast<float>(i));
                if (lfoPhases[i] >= TwoPi) lfoPhases[i] -= TwoPi;

                const float offset = std::max(2.0f, delaySamples[i] + std::sin(lfoPhases[i]) * modDepth);
                const float sig    = readLinear(fdnBuffers[i], fdnWritePos[i], offset);

                fdnLpfState[i] = sig * 0.72f + fdnLpfState[i] * 0.28f;
                const float dcOut = fdnLpfState[i] - fdnDcIn[i] + dcCoeff * fdnDcOut[i];
                fdnDcIn[i]  = fdnLpfState[i];
                fdnDcOut[i] = dcOut;
                x[i] = dcOut;
            }

            std::array<float, NumFDN> mixed = x;
            applyHadamard8(mixed);

            for (size_t i = 0; i < NumFDN; ++i)
            {
                const float chIn = (i % 2 == 0) ? verbInL : verbInR;
                pushSample(fdnBuffers[i], fdnWritePos[i], chIn * 0.28f + mixed[i] * fdnGains[i]);
            }

            const float cathL = (x[0] + x[2] - x[4] + x[6]) * 0.36f;
            const float cathR = (x[1] - x[3] + x[5] + x[7]) * 0.36f;

            const float preOrbitL = tapeLpfState[0] * (1.0f - pEvMix) + cathL * pEvMix;
            const float preOrbitR = tapeLpfState[1] * (1.0f - pEvMix) + cathR * pEvMix;

            // 3D Doppler Orbit Panner (Azimuth ILD + Interaural Time Delay + Doppler Pitch Shift)
            orbitPhase += orbitInc;
            if (orbitPhase >= TwoPi) orbitPhase -= TwoPi;

            const float panX   = std::sin(orbitPhase) * pDepth; // -1 (Left) .. +1 (Right)
            const float depthZ = std::cos(orbitPhase) * pDepth; // -1 (Back) .. +1 (Front)

            const float delayDopplerL = 12.0f + maxItdSmp * (1.0f + panX) + (1.0f - depthZ) * maxItdSmp * 0.6f;
            const float delayDopplerR = 12.0f + maxItdSmp * (1.0f - panX) + (1.0f - depthZ) * maxItdSmp * 0.6f;

            pushSample(dopplerBuf[0], dopplerWritePos[0], preOrbitL);
            pushSample(dopplerBuf[1], dopplerWritePos[1], preOrbitR);

            const float dopL = readLinear(dopplerBuf[0], dopplerWritePos[0], delayDopplerL);
            const float dopR = readLinear(dopplerBuf[1], dopplerWritePos[1], delayDopplerR);

            const float gainL = 1.0f - std::max(0.0f, panX) * 0.42f;
            const float gainR = 1.0f - std::max(0.0f, -panX) * 0.42f;

            outL[n] = dopL * gainL;
            outR[n] = dopR * gainR;
        }
    }

private:
    static constexpr size_t NumFDN  = 8;
    static constexpr float TwoPi    = 6.28318530718f;
    static constexpr float InvSqrt8 = 0.35355339059f;

    static constexpr std::array<float, NumFDN> cathedralDelays {
        1451.0f, 1741.0f, 2053.0f, 2381.0f,
        2719.0f, 3083.0f, 3467.0f, 3881.0f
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

    static inline void applyHadamard8(std::array<float, 8>& v) noexcept
    {
        for (int i = 0; i < 8; i += 2) { const float a = v[i], b = v[i+1]; v[i] = a+b; v[i+1] = a-b; }
        for (int i = 0; i < 8; i += 4)
            for (int j = 0; j < 2; ++j) { const float a = v[i+j], b = v[i+j+2]; v[i+j] = a+b; v[i+j+2] = a-b; }
        for (int j = 0; j < 4; ++j) { const float a = v[j], b = v[j+4]; v[j] = (a+b)*InvSqrt8; v[j+4] = (a-b)*InvSqrt8; }
    }

    double sampleRate   = 44100.0;
    float  srScale      = 1.0f;
    float  dcCoeff      = 0.997f;
    float  orbitPhase   = 0.0f;
    float  flutterPhase = 0.0f;

    std::array<std::vector<float>, 2> tapeBuf;
    std::array<int, 2>   tapeWritePos { 0, 0 };
    std::array<float, 2> tapeLpfState { 0.0f, 0.0f };

    std::array<std::vector<float>, 2> dopplerBuf;
    std::array<int, 2> dopplerWritePos { 0, 0 };

    std::array<std::vector<float>, NumFDN> fdnBuffers;
    std::array<int, NumFDN>   fdnWritePos {};
    std::array<float, NumFDN> fdnLpfState {};
    std::array<float, NumFDN> fdnDcIn     {};
    std::array<float, NumFDN> fdnDcOut    {};
    std::array<float, NumFDN> lfoPhases   {};

    std::array<std::atomic<float>, 6> params {
        std::atomic<float>(0.35f),
        std::atomic<float>(0.45f),
        std::atomic<float>(0.55f),
        std::atomic<float>(0.30f),
        std::atomic<float>(0.72f),
        std::atomic<float>(0.60f)
    };
};

} // namespace Everyverb
