#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Licenca.h"
#include "Presets.h"

constexpr int kBands = 6, kOrder = 11, kSize = 1 << kOrder, kHop = kSize / 4, kBins = kSize / 2 + 1;
enum AnalysisState { Idle, Requested, Running, Done };

class PrismaProcessor : public juce::AudioProcessor
{
public:
    PrismaProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DAVI EQ e Supressor"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static std::array<float, 6> makeBand (int type, double sr, float f, float q, float gainDb);
    // Cortes (HPF/LPF): 1, 2 ou 4 biquads em cascata = 12, 24 ou 48 dB/oitava.
    int stagesFor (int band, int type) const
    {
        if (type < 3 || (band != 0 && band != kBands - 1)) return 1;
        return 1 << (int) value (band == 0 ? "hpslope" : "lpslope");
    }
    // Q de Butterworth por estagio; o Q do usuario ajusta a ressonancia do ultimo.
    static float stageQ (int count, int k, float userQ)
    {
        const float base = 0.5f / std::cos ((float) (2 * k + 1) * juce::MathConstants<float>::pi / (float) (4 * count));
        return k == count - 1 ? base * userQ / 0.7071f : base;
    }
    float value (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    void setValue (const juce::String& id, float v);

    void startAnalysis (int seconds);
    void cancelAnalysis() { state = Idle; }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> state { Idle };
    std::atomic<float> progress { 0.0f };
    std::array<std::atomic<float>, kBins> spectrumDb {}, reductionDb {};
    juce::String report;
    std::atomic<bool> licensed { false };
    std::atomic<int> solo { -1 };
    void applyPreset (int index);
    void applySuggestions();
    int analysisSeconds() const { return seconds; }
    std::atomic<float> outLevel { -90.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    using Raw = std::atomic<float>*;
    struct BandParams { Raw on, type, f, g, q, sd; } bandPrm[kBands] {};
    struct GlobalParams { Raw hpslope, lpslope, power, supon, saton, autoOn, delta, out, drive, smix, stype, mode, sharp, sel, atk, rel; } prm {};
    float lastEq[kBands][5] {};
    juce::dsp::IIR::Filter<float> extra[2][2][3]; // canal, HPF/LPF, estagios 2 a 4
    int stageCount[kBands] {};
    std::array<float, kBins> depthMap {}, gains {};
    float mapKey[kBands][5] {};
    double lastRate = 0.0;
    int satHold = 0; // amostras restantes de saturacao apos desligar (evita estalo)
    void processFrame (int channels);
    void saturate (juce::AudioBuffer<float>&, int channels, bool bypass);
    void updateEq();

    juce::dsp::FFT fft { kOrder };
    std::array<float, kSize> window {};
    std::array<std::array<float, kSize>, 2> inFifo {}, outFifo {};
    std::array<std::array<float, 2 * kSize>, 2> freq {};
    std::array<float, kBins> smoothedRed {};
    std::array<double, kBins> accum {};
    int pos = 0, hopCount = 0, frames = 0, targetFrames = 1;
    std::atomic<int> seconds { 30 };
    juce::dsp::IIR::Filter<float> eq[2][kBands];
    std::unique_ptr<juce::dsp::Oversampling<float>> over;
    juce::dsp::DryWetMixer<float> mixer { 512 };
    juce::SmoothedValue<float> drive;
    float dcIn[2] {}, dcOut[2] {};
    float smooth[kBands][3] {};
    juce::dsp::IIR::Filter<float> soloFilter[2];
    float inPow = 0.0f, outPow = 0.0f, autoGain = 1.0f, outGain = 1.0f;
    int maxBlock = 512;
};
