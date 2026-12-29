#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

class SilqProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    static constexpr int maxBins = 4097, nodes = 4;
    SilqProcessor();
    ~SilqProcessor() override { cancelPendingUpdate(); }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return N / getSampleRateSafe(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    float value (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    void set (const juce::String& id, float v);
    // Curve in dB (<= 0): the maximum reduction allowed at frequency f
    float curveDb (float f) const;
    void applyPreset (int);
    static juce::StringArray presetNames();
    void toggleAB (int slot);
    double getSampleRateSafe() const { return getSampleRate() > 0 ? getSampleRate() : 44100.0; }

    juce::AudioProcessorValueTreeState apvts;
    std::array<std::atomic<float>, maxBins> specDb {}, redDb {};
    std::atomic<int> fftSize { 2048 };
    int abSlot = 0, preset = 0;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void processFrame (int channels);
    void makeMinimumPhase();
    float liveSample (int channel, float x, float fade);
    void resetState();
    void handleAsyncUpdate() override { setLatencySamples (live ? 0 : N); }
    // Live mode: zero-latency minimum-phase FIR driven by the same analysis
    std::atomic<bool> live { false };
    int L = 512, hpos = 0, fadePos = 0;
    std::vector<float> firOld, firNew, hist[2], smoothGain;
    std::vector<juce::dsp::Complex<float>> cA, cB;
    std::unique_ptr<juce::dsp::FFT> fft;
    int N = 2048, hop = 512, pos = 0;
    std::vector<float> window, in[2], ola[2], work[2], gr, db, prefix;
    juce::SmoothedValue<float> wetAmt, deltaAmt, activeAmt, outGain;
    juce::ValueTree other;
};
