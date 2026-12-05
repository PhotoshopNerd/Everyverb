#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

class VintageReverbDSP {
public:
    enum class Mode { ConcertHall = 0, Plate, Room, Chamber };
    enum class Color { Era1970s = 0, Era1980s, EraNow };

    struct Params {
        float mix = 0.35f;        // 0.0 - 1.0
        float preDelayMs = 20.0f; // 0 - 500 ms
        float decay = 0.75f;      // 0.0 - 0.98
        float size = 1.0f;        // 0.5 - 2.0
        float damping = 0.4f;     // 0.0 (bright) - 0.95 (dark)
        float lowCutHz = 80.0f;   // 20 - 1000 Hz
        float highCutHz = 12000.0f;
        float modRate = 0.8f;     // 0.1 - 5.0 Hz
        float modDepth = 0.4f;    // 0.0 - 1.0
        Mode mode = Mode::ConcertHall;
        Color color = Color::Era1970s;
    };

    void prepare(double sampleRate) {
        sr = static_cast<float>(sampleRate);
        preDelayLine.resize(65536);
        for (auto& ap : inputAP) ap.resize(2048);
        for (int i = 0; i < 2; ++i) {
            tankModAP[i].resize(4096);
            tankDelay1[i].resize(16384);
            tankAP2[i].resize(4096);
            tankDelay2[i].resize(16384);
        }
        reset();
    }

    void reset() {
        preDelayLine.clear();
        for (auto& ap : inputAP) ap.clear();
        for (int i = 0; i < 2; ++i) {
            tankModAP[i].clear();
            tankDelay1[i].clear();
            tankAP2[i].clear();
            tankDelay2[i].clear();
            dampState[i] = 0.0f;
            colorLPState[i] = 0.0f;
            lowCutState[i] = 0.0f;
        }
        tankFeedbackL = tankFeedbackR = 0.0f;
        lfoPhase = 0.0f;
    }

    void setParameters(const Params& p) { params = p; }

    void process(float* left, float* right, int numSamples) {
        // Mode-specific tuning
        float sizeScale = params.size;
        float inDiff1 = 0.75f, inDiff2 = 0.625f;
        if (params.mode == Mode::Plate)   { sizeScale *= 0.75f; inDiff1 = 0.80f; }
        if (params.mode == Mode::Room)    { sizeScale *= 0.45f; inDiff1 = 0.65f; }
        if (params.mode == Mode::Chamber) { sizeScale *= 0.60f; inDiff1 = 0.72f; }

        // Era Color Bandwidth & Grain
        float eraCutoff = 20000.0f;
        float bitCrushLevels = 0.0f;
        if (params.color == Color::Era1970s) { eraCutoff = 9500.0f;  bitCrushLevels = 2048.0f; }  // 12-bit vibe
        if (params.color == Color::Era1980s) { eraCutoff = 14500.0f; bitCrushLevels = 16384.0f; } // 15-bit vibe

        float effHighCut = std::min(params.highCutHz, eraCutoff);
        float hcCoeff = std::exp(-2.0f * 3.14159265f * effHighCut / sr);
        float lcCoeff = std::exp(-2.0f * 3.14159265f * params.lowCutHz / sr);

        float srScale = sr / 29761.0f; // Dattorro original sample rate reference
        float preDelaySamples = std::clamp(params.preDelayMs * 0.001f * sr, 1.0f, 65000.0f);
        float lfoInc = (2.0f * 3.14159265f * params.modRate) / sr;
        float modExcursion = params.modDepth * 16.0f * srScale;

        for (int n = 0; n < numSamples; ++n) {
            float inL = left[n];
            float inR = right[n];
            float monoIn = (inL + inR) * 0.5f;

            // 1. Pre-delay
            preDelayLine.write(monoIn);
            float x = preDelayLine.read(preDelaySamples);

            // 2. Input Low-Cut & High-Cut
            lowCutState[0] = lcCoeff * lowCutState[0] + (1.0f - lcCoeff) * x;
            x -= lowCutState[0];
            colorLPState[0] = hcCoeff * colorLPState[0] + (1.0f - hcCoeff) * x;
            x = colorLPState[0];

            // 3. Input Diffusion (4 series All-Pass filters)
            x = inputAP[0].process(x, 142.0f * srScale, inDiff1);
            x = inputAP[1].process(x, 107.0f * srScale, inDiff1);
            x = inputAP[2].process(x, 379.0f * srScale, inDiff2);
            x = inputAP[3].process(x, 277.0f * srScale, inDiff2);

            // 4. LFO for Tank Modulation
            lfoPhase += lfoInc;
            if (lfoPhase > 6.2831853f) lfoPhase -= 6.2831853f;
            float lfoL = std::sin(lfoPhase) * modExcursion;
            float lfoR = std::cos(lfoPhase) * modExcursion;

            // 5. Figure-8 Cross-Coupled Tank
            float decay = std::clamp(params.decay, 0.0f, 0.985f);
            float damp = std::clamp(params.damping, 0.0f, 0.95f);

            // Left Tank Branch
            float tL = x + tankFeedbackR * decay;
            tL = tankModAP[0].process(tL, (672.0f * sizeScale * srScale) + lfoL, 0.7f);
            tankDelay1[0].write(tL);
            tL = tankDelay1[0].read(4453.0f * sizeScale * srScale);
            dampState[0] = tL * (1.0f - damp) + dampState[0] * damp;
            tL = tankAP2[0].process(dampState[0] * decay, 1800.0f * sizeScale * srScale, 0.5f);
            tankDelay2[0].write(tL);
            tankFeedbackL = tankDelay2[0].read(3720.0f * sizeScale * srScale);

            // Right Tank Branch
            float tR = x + tankFeedbackL * decay;
            tR = tankModAP[1].process(tR, (908.0f * sizeScale * srScale) + lfoR, 0.7f);
            tankDelay1[1].write(tR);
            tR = tankDelay1[1].read(4217.0f * sizeScale * srScale);
            dampState[1] = tR * (1.0f - damp) + dampState[1] * damp;
            tR = tankAP2[1].process(dampState[1] * decay, 2656.0f * sizeScale * srScale, 0.5f);
            tankDelay2[1].write(tR);
            tankFeedbackR = tankDelay2[1].read(3163.0f * sizeScale * srScale);

            // 6. Multi-Tap Stereo Output
            float wetL = 0.6f * (
                tankDelay1[1].read(266.0f * sizeScale * srScale) +
                tankDelay1[1].read(2974.0f * sizeScale * srScale) -
                tankAP2[1].read(1913.0f * sizeScale * srScale) +
                tankDelay2[1].read(1996.0f * sizeScale * srScale) -
                tankDelay1[0].read(1990.0f * sizeScale * srScale)
            );

            float wetR = 0.6f * (
                tankDelay1[0].read(353.0f * sizeScale * srScale) +
                tankDelay1[0].read(3627.0f * sizeScale * srScale) -
                tankAP2[0].read(1228.0f * sizeScale * srScale) +
                tankDelay2[0].read(2673.0f * sizeScale * srScale) -
                tankDelay1[1].read(2111.0f * sizeScale * srScale)
            );

            // 7. Vintage Era Converter Quantization
            if (bitCrushLevels > 0.0f) {
                wetL = std::round(wetL * bitCrushLevels) / bitCrushLevels;
                wetR = std::round(wetR * bitCrushLevels) / bitCrushLevels;
            }

            // 8. Dry/Wet Mix
            left[n]  = inL * (1.0f - params.mix) + wetL * params.mix;
            right[n] = inR * (1.0f - params.mix) + wetR * params.mix;
        }
    }

private:
    struct DelayLine {
        std::vector<float> buf;
        int mask = 0, writeIdx = 0;

        void resize(int sizePowerOfTwo) {
            buf.assign(sizePowerOfTwo, 0.0f);
            mask = sizePowerOfTwo - 1;
            writeIdx = 0;
        }
        void clear() { std::fill(buf.begin(), buf.end(), 0.0f); }
        inline void write(float v) { buf[writeIdx] = v; writeIdx = (writeIdx + 1) & mask; }
        inline float read(float delaySamples) const {
            float rPos = static_cast<float>(writeIdx) - delaySamples;
            int idx0 = static_cast<int>(std::floor(rPos)) & mask;
            int idx1 = (idx0 + 1) & mask;
            float frac = rPos - std::floor(rPos);
            return buf[idx0] + frac * (buf[idx1] - buf[idx0]);
        }
    };

    struct AllPass {
        DelayLine dl;
        void resize(int size) { dl.resize(size); }
        void clear() { dl.clear(); }
        inline float read(float d) const { return dl.read(d); }
        inline float process(float x, float delaySamples, float g) {
            float delayed = dl.read(delaySamples);
            float v = x - g * delayed;
            dl.write(v);
            return delayed + g * v;
        }
    };

    float sr = 44100.0f;
    Params params;
    DelayLine preDelayLine;
    AllPass inputAP[4];
    AllPass tankModAP[2], tankAP2[2];
    DelayLine tankDelay1[2], tankDelay2[2];
    float dampState[2]{}, colorLPState[2]{}, lowCutState[2]{};
    float tankFeedbackL = 0.0f, tankFeedbackR = 0.0f, lfoPhase = 0.0f;
};
