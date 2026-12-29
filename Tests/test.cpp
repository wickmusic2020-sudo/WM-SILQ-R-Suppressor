#include "../Source/Processor.h"
#include <iostream>
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    int fails = 0;
    auto check = [&] (bool ok, const juce::String& what) { std::cout << (ok ? "OK   " : "FAIL ") << what << std::endl; fails += ! ok; };
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        auto run = [&] (float depth, float& err, float& toneDb) {
            SilqProcessor p; p.set ("depth", depth); p.prepareToPlay (sr, 512);
            const int lat = p.getLatencySamples(), total = (int) sr * 2;
            juce::Random r (1); std::vector<float> x (total), y; juce::MidiBuffer midi;
            for (int i = 0; i < total; ++i)
                x[i] = 0.05f * (r.nextFloat() - 0.5f) + 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * 3000 * i / sr);
            for (int i = 0; i < total;) { // irregular block sizes, as FL Studio sends
                const int n = juce::jmin (total - i, 1 + r.nextInt (700));
                juce::AudioBuffer<float> b (2, n);
                for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, x.data() + i, n);
                p.processBlock (b, midi);
                y.insert (y.end(), b.getReadPointer (0), b.getReadPointer (0) + n); i += n;
            }
            err = 0; double re = 0, im = 0; int count = 0;
            for (int i = total / 2; i < total; ++i, ++count) {
                err = juce::jmax (err, std::abs (y[i] - x[i - lat]));
                re += y[i] * std::cos (juce::MathConstants<double>::twoPi * 3000 * i / sr);
                im += y[i] * std::sin (juce::MathConstants<double>::twoPi * 3000 * i / sr);
            }
            toneDb = juce::Decibels::gainToDecibels ((float) (2 * std::sqrt (re * re + im * im) / count));
        };
        float err, tone, err2, tone2;
        run (0, err, tone); run (12, err2, tone2);
        check (err < 1.0e-4f, juce::String (sr) + " Hz: depth 0 is transparent, max error " + juce::String (err, 7));
        check (tone - tone2 > 4.f, juce::String (sr) + " Hz: resonance reduced by " + juce::String (tone - tone2, 1) + " dB");
    }
    SilqProcessor p; p.set ("depth", 11); juce::MemoryBlock m; p.getStateInformation (m);
    SilqProcessor q; q.setStateInformation (m.getData(), (int) m.getSize());
    check (std::abs (q.value ("depth") - 11.f) < 0.01f, "state is saved and restored");
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        auto run = [&] (float depth, float& err) {
            SilqProcessor s; s.set ("live", 1); s.set ("depth", depth); s.prepareToPlay (sr, 128);
            check (s.getLatencySamples() == 0, "live latency is 0");
            juce::Random r (1); juce::MidiBuffer midi; juce::AudioBuffer<float> b (2, 128);
            double re = 0, im = 0; int t = 0, count = 0; err = 0;
            while (t < (int) sr * 2) {
                std::vector<float> x (128);
                for (int i = 0; i < 128; ++i) {
                    x[i] = 0.05f * (r.nextFloat() - 0.5f) + 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * 3000 * (t + i) / sr);
                    b.setSample (0, i, x[i]); b.setSample (1, i, x[i]);
                }
                s.processBlock (b, midi);
                for (int i = 0; i < 128; ++i, ++t) if (t > sr) {
                    const float y = b.getSample (0, i); ++count;
                    err = juce::jmax (err, std::abs (y - x[i]));
                    re += y * std::cos (juce::MathConstants<double>::twoPi * 3000 * t / sr);
                    im += y * std::sin (juce::MathConstants<double>::twoPi * 3000 * t / sr);
                }
            }
            return juce::Decibels::gainToDecibels ((float) (2 * std::sqrt (re * re + im * im) / count));
        };
        float e0, e1; const float a = run (0, e0), c = run (12, e1);
        check (e0 < 1.0e-4f, juce::String (sr) + " Hz live: depth 0 transparent, error " + juce::String (e0, 7));
        check (a - c > 3.f, juce::String (sr) + " Hz live: resonance reduced by " + juce::String (a - c, 1) + " dB");
    }
    if (argc > 1) { // GUI snapshot
        p.prepareToPlay (48000, 512); juce::AudioBuffer<float> b (2, 48000); juce::Random r; juce::MidiBuffer midi;
        float lp = 0;
        for (int i = 0; i < 48000; ++i) { lp = 0.8f * lp + 0.1f * (r.nextFloat() - 0.5f);
            for (int c = 0; c < 2; ++c) b.setSample (c, i, lp); }
        p.processBlock (b, midi);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto img = e->createComponentSnapshot (e->getLocalBounds());
        juce::File f (argv[1]); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    return fails;
}
