#include "Processor.h"
using APF = juce::AudioParameterFloat;

juce::AudioProcessorValueTreeState::ParameterLayout SilqProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&] (const juce::String& id, const juce::String& name, juce::NormalisableRange<float> r, float def) {
        l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, r, def)); };
    auto skew = [] (float lo, float hi, float mid) { juce::NormalisableRange<float> r (lo, hi); r.setSkewForCentre (mid); return r; };
    add ("depth", "Depth", { 0.f, 18.f, 0.1f }, 6.f);
    add ("sharp", "Sharpness", { 0.f, 10.f, 0.1f }, 4.f);
    add ("mix", "Mix", { 0.f, 100.f, 1.f }, 100.f);
    add ("sens", "Sensitivity", { 0.f, 10.f, 0.1f }, 5.f);
    add ("attack", "Attack", skew (0.5f, 100.f, 10.f), 10.f);
    add ("release", "Release", skew (5.f, 1000.f, 150.f), 250.f);
    add ("output", "Output", { -12.f, 12.f, 0.1f }, 0.f);
    const float f[] { 150, 800, 3500, 13000 }, g[] { 2.f, -2.5f, 1.f, -3.f };
    for (int i = 0; i < nodes; ++i) {
        add ("f" + juce::String (i), "Node " + juce::String (i + 1) + " Freq", skew (40.f, 18000.f, 1000.f), f[i]);
        add ("g" + juce::String (i), "Node " + juce::String (i + 1) + " Gain", { -12.f, 12.f }, g[i]);
    }
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "live", 1 }, "Live Mode", false));
    for (auto* id : { "hard", "delta", "bypass" })
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 },
               juce::String (id) == "hard" ? "Hard Mode" : juce::String (id) == "delta" ? "Delta" : "Bypass", false));
    return l;
}

SilqProcessor::SilqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SILQ", layout()) { other = apvts.copyState(); }

bool SilqProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    auto o = b.getMainOutputChannelSet();
    return o == b.getMainInputChannelSet() && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
}

void SilqProcessor::prepareToPlay (double sr, int)
{
    const int order = sr > 100000 ? 13 : sr > 50000 ? 12 : 11;
    N = 1 << order; hop = N / 4; pos = 0; fftSize = N;
    fft = std::make_unique<juce::dsp::FFT> (order);
    window.resize (N);
    for (int i = 0; i < N; ++i) // sqrt-Hann, periodic
        window[i] = std::sin (juce::MathConstants<float>::pi * i / N);
    for (int c = 0; c < 2; ++c) { in[c].assign (N, 0); ola[c].assign (N, 0); work[c].assign (2 * N, 0); }
    gr.assign (N / 2 + 1, 0); db.assign (N / 2 + 1, -120); prefix.assign (N / 2 + 2, 0);
    for (auto* s : { &wetAmt, &deltaAmt, &activeAmt, &outGain }) s->reset (sr, 0.02);
    wetAmt.setCurrentAndTargetValue (value ("mix") / 100.f);
    deltaAmt.setCurrentAndTargetValue (value ("delta"));
    activeAmt.setCurrentAndTargetValue (1.f - value ("bypass"));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (value ("output")));
    L = N / 4;
    firOld.assign (L, 0); firNew.assign (L, 0); smoothGain.assign (N / 2 + 1, 0);
    for (auto& h : hist) h.assign (2 * L, 0);
    cA.assign (N, {}); cB.assign (N, {});
    live = value ("live") > 0.5f;
    resetState();
    setLatencySamples (live ? 0 : N);
}

void SilqProcessor::resetState()
{
    pos = hpos = fadePos = 0;
    for (int c = 0; c < 2; ++c) {
        std::fill (in[c].begin(), in[c].end(), 0.f); std::fill (ola[c].begin(), ola[c].end(), 0.f);
        std::fill (hist[c].begin(), hist[c].end(), 0.f);
    }
    std::fill (gr.begin(), gr.end(), 0.f);
    std::fill (firOld.begin(), firOld.end(), 0.f); std::fill (firNew.begin(), firNew.end(), 0.f);
    firOld[0] = firNew[0] = 1.f;
}

// Turns the per-bin reduction (dB) into a causal filter with the same magnitude (cepstral method)
void SilqProcessor::makeMinimumPhase()
{
    for (int k = 0; k < N; ++k)
        cA[k] = { -smoothGain[k <= N / 2 ? k : N - k] * 0.11512925f, 0.f };
    fft->perform (cA.data(), cB.data(), true);
    for (int i = 0; i < N; ++i)
        cB[i] = { cB[i].real() * (i == 0 || i == N / 2 ? 1.f : i < N / 2 ? 2.f : 0.f), 0.f };
    fft->perform (cB.data(), cA.data(), false);
    for (auto& v : cA) v = std::exp (v);
    fft->perform (cA.data(), cB.data(), true);
    firOld = firNew; // same size: no allocation
    for (int i = 0; i < L; ++i) {
        const float t = juce::jmax (0.f, (i - 0.75f * L) / (0.25f * L));
        firNew[i] = cB[i].real() * (0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * t));
    }
    fadePos = 0;
}

float SilqProcessor::liveSample (int c, float x, float fade)
{
    auto* h = hist[c].data();
    h[hpos] = h[hpos + L] = x;
    const float* recent = h + hpos; // recent[i] is the input i samples ago
    float a = 0, b = 0;
    for (int i = 0; i < L; ++i) { a += firOld[i] * recent[i]; b += firNew[i] * recent[i]; }
    return a + fade * (b - a);
}

float SilqProcessor::curveDb (float f) const
{
    float y = -value ("depth"), off = 0;
    for (int i = 0; i < nodes; ++i) {
        const float d = std::log2 (f / value ("f" + juce::String (i))) / 0.9f;
        off += value ("g" + juce::String (i)) * std::exp (-0.5f * d * d);
    }
    // Depth at zero means no processing, whatever the nodes say
    return juce::jlimit (-24.f, 0.f, y + off * juce::jmin (1.f, value ("depth") / 3.f));
}

void SilqProcessor::processFrame (int channels)
{
    const int bins = N / 2 + 1;
    for (int c = 0; c < channels; ++c) {
        std::fill (work[c].begin(), work[c].end(), 0.f);
        for (int i = 0; i < N; ++i) work[c][i] = in[c][(pos + i) % N] * window[i];
        fft->performRealOnlyForwardTransform (work[c].data(), true);
    }
    const float norm = 4.f / N;
    for (int k = 0; k < bins; ++k) { // linked stereo detection
        float p = 0;
        for (int c = 0; c < channels; ++c)
            p = juce::jmax (p, juce::square (work[c][2 * k]) + juce::square (work[c][2 * k + 1]));
        db[k] = 10.f * std::log10 (p * norm * norm + 1.0e-12f);
        prefix[k + 1] = prefix[k] + db[k];
    }
    const bool hard = value ("hard") > 0.5f;
    const float sharp = value ("sharp") / 10.f;
    const float halfOct = juce::jmap (sharp, 0.9f, 0.15f);       // width of the reference envelope
    const float ratio = std::pow (2.f, halfOct);
    const float threshold = juce::jmap (value ("sens") / 10.f, 12.f, 0.f);
    const float slope = hard ? 2.f : 1.f;
    const float frameSec = hop / (float) getSampleRateSafe();
    const float aAtt = std::exp (-frameSec / (value ("attack") * 0.001f));
    const float aRel = std::exp (-frameSec / (value ("release") * 0.001f));
    const float binHz = (float) getSampleRateSafe() / N;

    // Node curve parameters are read once per frame
    float nf[nodes], ng[nodes];
    for (int i = 0; i < nodes; ++i) { nf[i] = std::log2 (value ("f" + juce::String (i))); ng[i] = value ("g" + juce::String (i)); }
    const float depth = value ("depth"), nodeScale = juce::jmin (1.f, depth / 3.f);

    for (int k = 0; k < bins; ++k) {
        const int lo = juce::jmax (0, juce::jmin (k - 3, (int) (k / ratio)));
        const int hi = juce::jmin (bins - 1, juce::jmax (k + 3, (int) (k * ratio)));
        const float env = (prefix[hi + 1] - prefix[lo]) / (float) (hi - lo + 1);
        const float lf = std::log2 (juce::jmax (20.f, k * binHz));
        float off = 0;
        for (int i = 0; i < nodes; ++i) { const float d = (lf - nf[i]) / 0.9f; off += ng[i] * std::exp (-0.5f * d * d); }
        const float limit = juce::jlimit (0.f, 24.f, depth - off * nodeScale);
        const float excess = db[k] - env - threshold;
        const float target = db[k] > -90.f ? juce::jlimit (0.f, limit, excess * slope) : 0.f;
        const float a = target > gr[k] ? aAtt : aRel;
        gr[k] = target + a * (gr[k] - target);
    }
    for (int k = 0; k < bins; ++k) {
        // 3-bin smoothing to avoid artefacts
        const float r = 0.25f * gr[juce::jmax (0, k - 1)] + 0.5f * gr[k] + 0.25f * gr[juce::jmin (bins - 1, k + 1)];
        smoothGain[k] = r;
        const float gain = std::pow (10.f, -r / 20.f);
        for (int c = 0; c < channels; ++c) { work[c][2 * k] *= gain; work[c][2 * k + 1] *= gain; }
        specDb[k].store (db[k], std::memory_order_relaxed);
        redDb[k].store (r, std::memory_order_relaxed);
    }
    if (live) { makeMinimumPhase(); return; }
    for (int c = 0; c < channels; ++c) {
        fft->performRealOnlyInverseTransform (work[c].data());
        for (int i = 0; i < N; ++i) ola[c][(pos + i) % N] += work[c][i] * window[i] * 0.5f;
    }
}

void SilqProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (2, buf.getNumChannels());
    if (const bool wanted = value ("live") > 0.5f; wanted != live) {
        live = wanted; resetState(); triggerAsyncUpdate();
    }
    wetAmt.setTargetValue (value ("mix") / 100.f);
    deltaAmt.setTargetValue (value ("delta"));
    activeAmt.setTargetValue (1.f - value ("bypass"));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (value ("output")));

    for (int n = 0; n < buf.getNumSamples(); ++n) {
        const float mix = wetAmt.getNextValue(), delta = deltaAmt.getNextValue(),
                    active = activeAmt.getNextValue(), gain = outGain.getNextValue();
        const float fade = juce::jmin (1.f, fadePos / (float) hop);
        for (int c = 0; c < channels; ++c) {
            const float x = buf.getSample (c, n);
            // Studio: dry is delayed by N. Live: no delay
            const float dry = live ? x : in[c][pos], wet = live ? liveSample (c, x, fade) : ola[c][pos];
            in[c][pos] = x; ola[c][pos] = 0;
            const float mixed = dry + mix * (wet - dry);
            const float removed = (dry - wet) * mix;
            const float y = (mixed + delta * (removed - mixed)) * gain;
            buf.setSample (c, n, dry + active * (y - dry));
        }
        pos = (pos + 1) % N;
        hpos = (hpos + L - 1) % L;
        ++fadePos;
        if (pos % hop == 0) processFrame (channels);
    }
}

void SilqProcessor::set (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

juce::StringArray SilqProcessor::presetNames() { return { "Clean Vocal", "De-Harsh", "De-Mud", "Sibilance", "Mix Bus Gentle" }; }

void SilqProcessor::applyPreset (int i)
{
    // depth, sharp, sens, attack, release, g0..g3
    static const float P[5][9] { { 6, 4, 5, 10, 250, 2, -2.5f, 1, -3 },   { 8, 5, 6, 5, 120, 6, 0, -4, -1 },
                                 { 7, 3, 6, 20, 200, -5, 0, 5, 6 },       { 10, 6, 6, 1, 60, 10, 8, -4, -5 },
                                 { 3, 2, 4, 30, 300, 0, 0, 0, 0 } };
    preset = juce::jlimit (0, 4, i);
    const char* ids[] { "depth", "sharp", "sens", "attack", "release", "g0", "g1", "g2", "g3" };
    for (int k = 0; k < 9; ++k) set (ids[k], P[preset][k]);
}

void SilqProcessor::toggleAB (int slot)
{
    if (slot == abSlot) return;
    auto current = apvts.copyState();
    apvts.replaceState (other.createCopy());
    other = current; abSlot = slot;
}

void SilqProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("ROOT");
    root.setProperty ("ab", abSlot, nullptr); root.setProperty ("preset", preset, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (other.createCopy(), nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void SilqProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) {
        auto root = juce::ValueTree::fromXml (*xml);
        if (! root.hasType ("ROOT") || root.getNumChildren() < 2) return;
        abSlot = root["ab"]; preset = root["preset"];
        apvts.replaceState (root.getChild (0).createCopy());
        other = root.getChild (1).createCopy();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SilqProcessor(); }
