#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace Everyverb
{

enum class LfoShape : int
{
    Sine = 0,
    Triangle,
    SawUp,
    Square,
    SampleAndHold
};

enum class ModSource : int
{
    None = 0,
    LFO1,
    LFO2,
    EnvFollowerDry,
    EnvFollowerSidechain,

    // Expressive MIDI Performance Sources
    MidiModWheel,
    MidiPitchBend,
    MidiAftertouch,
    MidiVelocity,

    // DAW-Automatable Macro Knobs (APVTS)
    Macro1,
    Macro2,
    Macro3,
    Macro4,
    Macro5,
    Macro6,
    Macro7,
    Macro8
};

enum class ModDest : int
{
    None = 0,
    WetGainDucking,
    GlobalFeedback,
    DryWetMix
};

//==============================================================================
class ModLFO
{
public:
    void prepare(double sr) noexcept
    {
        sampleRate = std::max(8000.0, sr);
        phase      = 0.0;
        heldValue  = 0.0f;
    }

    void setParameters(float newRateHz, LfoShape newShape) noexcept
    {
        rateHz = std::clamp(newRateHz, 0.05f, 20.0f);
        shape  = newShape;
    }

    void advance(int numSamples) noexcept
    {
        const double inc = (static_cast<double>(rateHz) / sampleRate) * static_cast<double>(numSamples);
        phase += inc;
        if (phase >= 1.0)
        {
            phase -= std::floor(phase);
            rngState = rngState * 1664525u + 1013904223u;
            heldValue = (static_cast<float>(rngState & 0xFFFFu) / 32767.5f) - 1.0f;
        }

        const float p = static_cast<float>(phase);
        switch (shape)
        {
            case LfoShape::Sine:
                currentValue = std::sin(6.28318530718f * p);
                break;
            case LfoShape::Triangle:
                currentValue = 1.0f - 4.0f * std::abs(std::round(p - 0.25f) - (p - 0.25f));
                break;
            case LfoShape::SawUp:
                currentValue = 2.0f * p - 1.0f;
                break;
            case LfoShape::Square:
                currentValue = (p < 0.5f) ? 1.0f : -1.0f;
                break;
            case LfoShape::SampleAndHold:
                currentValue = heldValue;
                break;
        }
    }

    float getCurrentValue() const noexcept { return currentValue; }

private:
    double   sampleRate   = 44100.0;
    double   phase        = 0.0;
    float    rateHz       = 0.5f;
    LfoShape shape        = LfoShape::Sine;
    float    currentValue = 0.0f;
    float    heldValue    = 0.0f;
    uint32_t rngState     = 0x12345678u;
};

//==============================================================================
class EnvelopeFollower
{
public:
    void prepare(double sr) noexcept
    {
        sampleRate   = std::max(8000.0, sr);
        envelope     = 0.0f;
        currentValue = 0.0f;
        updateCoeffs();
    }

    void setThresholdDb(float db) noexcept
    {
        thresholdLin = std::pow(10.0f, std::clamp(db, -60.0f, 0.0f) * 0.05f);
    }

    void setTimesMs(float atkMs, float relMs) noexcept
    {
        attackMs  = std::clamp(atkMs, 1.0f, 200.0f);
        releaseMs = std::clamp(relMs, 10.0f, 1500.0f);
        updateCoeffs();
    }

    void processSample(float absIn) noexcept
    {
        const float coeff = (absIn > envelope) ? attackCoeff : releaseCoeff;
        envelope += coeff * (absIn - envelope);

        if (envelope > thresholdLin)
        {
            const float over = (envelope - thresholdLin) / std::max(0.001f, 1.0f - thresholdLin);
            currentValue = std::clamp(over * 2.2f, 0.0f, 1.0f);
        }
        else
        {
            currentValue = 0.0f;
        }
    }

    float getCurrentValue() const noexcept { return currentValue; }

private:
    void updateCoeffs() noexcept
    {
        attackCoeff  = 1.0f - std::exp(-1.0f / std::max(1.0f, (attackMs * 0.001f) * static_cast<float>(sampleRate)));
        releaseCoeff = 1.0f - std::exp(-1.0f / std::max(1.0f, (releaseMs * 0.001f) * static_cast<float>(sampleRate)));
    }

    double sampleRate   = 44100.0;
    float  thresholdLin = 0.063f;
    float  attackMs     = 8.0f;
    float  releaseMs    = 180.0f;
    float  attackCoeff  = 0.01f;
    float  releaseCoeff = 0.001f;
    float  envelope     = 0.0f;
    float  currentValue = 0.0f;
};

//==============================================================================
class ModulationMatrix
{
public:
    static constexpr int NumSlots = 4;

    void prepare(double sr) noexcept
    {
        lfo1.prepare(sr);
        lfo2.prepare(sr);
        dryFollower.prepare(sr);
        scFollower.prepare(sr);
        smoothedDuckGain = 1.0f;
    }

    ModLFO&           getLFO1() noexcept              { return lfo1; }
    ModLFO&           getLFO2() noexcept              { return lfo2; }
    EnvelopeFollower& getDryEnvFollower() noexcept    { return dryFollower; }
    EnvelopeFollower& getSidechainFollower() noexcept { return scFollower; }

    void setSlot(int slotIndex, ModSource src, ModDest dst, float depth, bool enabled) noexcept
    {
        if (slotIndex < 0 || slotIndex >= NumSlots)
            return;
        auto& s = slots[static_cast<size_t>(slotIndex)];
        s.source  = src;
        s.dest    = dst;
        s.depth   = std::clamp(depth, -1.0f, 1.0f);
        s.enabled = enabled;
    }

    void processBlock(const juce::AudioBuffer<float>& dryBuffer,
                      const juce::AudioBuffer<float>* sidechainBuffer,
                      int numSamples) noexcept
    {
        lfo1.advance(numSamples);
        lfo2.advance(numSamples);

        const float* dryL = dryBuffer.getReadPointer(0);
        const float* dryR = (dryBuffer.getNumChannels() > 1) ? dryBuffer.getReadPointer(1) : dryL;

        for (int n = 0; n < numSamples; ++n)
        {
            const float dryAbs = 0.5f * (std::abs(dryL[n]) + std::abs(dryR[n]));
            dryFollower.processSample(dryAbs);

            if (sidechainBuffer != nullptr && sidechainBuffer->getNumChannels() > 0)
            {
                const float* scL = sidechainBuffer->getReadPointer(0);
                const float* scR = (sidechainBuffer->getNumChannels() > 1) ? sidechainBuffer->getReadPointer(1) : scL;
                scFollower.processSample(0.5f * (std::abs(scL[n]) + std::abs(scR[n])));
            }
        }
    }

    void applyWetDucking(juce::AudioBuffer<float>& wetBuffer, int numSamples) noexcept
    {
        float duckReduction = 0.0f;
        for (const auto& s : slots)
        {
            if (!s.enabled || s.dest != ModDest::WetGainDucking)
                continue;

            float envVal = 0.0f;
            if (s.source == ModSource::EnvFollowerDry)
                envVal = dryFollower.getCurrentValue();
            else if (s.source == ModSource::EnvFollowerSidechain)
                envVal = scFollower.getCurrentValue();

            if (s.depth < 0.0f)
                duckReduction = std::max(duckReduction, envVal * (-s.depth));
        }

        const float targetGain = std::clamp(1.0f - duckReduction * 0.85f, 0.12f, 1.0f);

        for (int n = 0; n < numSamples; ++n)
        {
            smoothedDuckGain += 0.008f * (targetGain - smoothedDuckGain);
            for (int ch = 0; ch < wetBuffer.getNumChannels(); ++ch)
                wetBuffer.setSample(ch, n, wetBuffer.getSample(ch, n) * smoothedDuckGain);
        }
    }

private:
    struct Slot
    {
        ModSource source  = ModSource::None;
        ModDest   dest    = ModDest::None;
        float     depth   = 0.0f;
        bool      enabled = false;
    };

    ModLFO           lfo1;
    ModLFO           lfo2;
    EnvelopeFollower dryFollower;
    EnvelopeFollower scFollower;
    float            smoothedDuckGain = 1.0f;

    std::array<Slot, NumSlots> slots {};
};

} // namespace Everyverb
