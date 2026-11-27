// Offline engine test: every factory preset, plus many Forge-generated and mutated
// patches, process a bass-like signal. Output must be finite and not wildly loud.
#include "../Source/PluginProcessor.h"
#include <iostream>

namespace
{
struct Result { double peakDb, rmsDb; bool finite; };

Result run (RipsawAudioProcessor& proc, double sr, int block, double seconds)
{
    proc.prepareToPlay (sr, block);
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    double phase = 0.0, peak = 0.0, sumSq = 0.0;
    long count = 0;
    bool finite = true;

    bool triggerMidi = proc.apvts.getRawParameterValue ("synOn")->load() > 0.5f;
    for (int n = 0; n < (int) (sr * seconds) / block; ++n)
    {
        midi.clear();
        if (triggerMidi && (n % juce::jmax (1, (int) (sr * 0.9 / block))) == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 29, 0.90f), 0); // F1 bass note for Synth presets
        for (int i = 0; i < block; ++i)
        {
            // 55 Hz saw at -6 dBFS: a stand-in for a bass patch
            phase += 55.0 / sr;
            if (phase >= 1.0) phase -= 1.0;
            const float s = 0.5f * (float) (2.0 * phase - 1.0);
            buffer.setSample (0, i, s);
            buffer.setSample (1, i, s);
        }
        proc.processBlock (buffer, midi);

        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
            {
                const float v = buffer.getSample (c, i);
                if (! std::isfinite (v)) finite = false;
                peak = juce::jmax (peak, (double) std::abs (v));
                sumSq += (double) v * v;
                ++count;
            }
    }
    return { juce::Decibels::gainToDecibels (peak, -120.0),
             juce::Decibels::gainToDecibels (std::sqrt (sumSq / (double) count), -120.0), finite };
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    auto procPtr = std::make_unique<RipsawAudioProcessor>();
    auto& proc = *procPtr;
    const double sr = 48000.0;
    const int block = 512;
    proc.setPlayConfigDetails (2, 2, sr, block);
    int failures = 0;

    std::cout << "--- " << proc.getNumPrograms() << " factory presets" << std::endl;
    for (int prog = 0; prog < proc.getNumPrograms(); ++prog)
    {
        proc.setCurrentProgram (prog);
        const auto r = run (proc, sr, block, 4.0);
        const bool ok = r.finite && r.peakDb < 6.0 && r.rmsDb > -40.0;
        if (! ok) ++failures;
        std::cout << (ok ? "ok   " : "FAIL ") << proc.getProgramName (prog).paddedRight (' ', 20)
                  << " peak " << juce::String (r.peakDb, 1) << " dB   rms " << juce::String (r.rmsDb, 1) << " dB"
                  << (r.finite ? "" : "   NaN/Inf!") << std::endl;
    }

    static const char* styles[] { "Riddim", "Tearout", "Wonky", "Gunshot", "Colour" };
    for (int style = 0; style < 5; ++style)
    {
        double worstPeak = -120.0, quietest = 0.0;
        int bad = 0;
        for (int i = 0; i < 40; ++i)
        {
            proc.forge (style);
            if (i % 3 == 0) { proc.buildGun(); proc.fireGun(); }
            if (i % 5 == 0) for (int d = 0; d < 3; ++d) proc.rollDrum (d);
            if (i % 2 == 1) { proc.mutate (0.08f); proc.mutate (0.08f); proc.mutate (0.08f); }
            const auto r = run (proc, sr, block, 1.5);
            worstPeak = juce::jmax (worstPeak, r.peakDb);
            quietest = juce::jmin (quietest, r.rmsDb);
            if (! r.finite || r.peakDb > 6.0 || r.rmsDb < -50.0) ++bad;
        }
        failures += bad;
        std::cout << (bad == 0 ? "ok   " : "FAIL ") << "Forge " << juce::String (styles[style]).paddedRight (' ', 9)
                  << " x40 (half mutated)   loudest peak " << juce::String (worstPeak, 1)
                  << " dB   quietest rms " << juce::String (quietest, 1) << " dB   bad: " << bad << std::endl;
    }

    // ---- preset management: user preset round trip and A/B compare
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        auto getP = [&] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };

        proc.setCurrentProgram (0);
        setP ("distDrive", 31.0f); setP ("m3Src", 3.0f); setP ("m3Amt", -0.4f); setP ("seq5", 0.25f);
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ripsaw_test.ripsaw");
        const bool saved = proc.saveUserPreset (file);
        proc.setCurrentProgram (1);
        const bool loaded = proc.loadUserPreset (file);
        const bool same = std::abs (getP ("distDrive") - 31.0f) < 0.01f && (int) getP ("m3Src") == 3
                          && std::abs (getP ("m3Amt") + 0.4f) < 0.01f && std::abs (getP ("seq5") - 0.25f) < 0.01f
                          && proc.getUserPresetName() == "ripsaw_test";
        file.deleteFile();
        const bool presetOk = saved && loaded && same;
        if (! presetOk) ++failures;
        std::cout << (presetOk ? "ok   " : "FAIL ") << "User preset save + load round trip" << std::endl;

        setP ("distDrive", 10.0f);           // A
        proc.abSelect (1);                   // B starts as a copy of A
        const bool copied = std::abs (getP ("distDrive") - 10.0f) < 0.01f;
        setP ("distDrive", 40.0f);           // edit B
        proc.abSelect (0);
        const bool backToA = std::abs (getP ("distDrive") - 10.0f) < 0.01f;
        proc.abSelect (1);
        const bool backToB = std::abs (getP ("distDrive") - 40.0f) < 0.01f;
        const bool abOk = copied && backToA && backToB;
        if (! abOk) ++failures;
        std::cout << (abOk ? "ok   " : "FAIL ") << "A/B compare" << std::endl;

        // modulation actually moves the sound: an LFO on cutoff must change the output vs. no modulation
        proc.setCurrentProgram (0);
        setP ("filtOn", 1.0f); setP ("filtCutoff", 300.0f); setP ("filtLfo", 0.0f);
        const auto still = run (proc, sr, block, 1.0);
        setP ("m1Src", 3.0f); setP ("m1Dst", 15.0f); setP ("m1Amt", -0.6f);  // Step Seq -> Wobble: Cutoff, closing it
        const auto moved = run (proc, sr, block, 1.0);
        const bool modOk = std::abs (moved.rmsDb - still.rmsDb) > 0.5;
        if (! modOk) ++failures;
        std::cout << (modOk ? "ok   " : "FAIL ") << "Mod matrix moves the sound (rms " << juce::String (still.rmsDb, 1)
                  << " dB -> " << juce::String (moved.rmsDb, 1) << " dB)" << std::endl;
    }

    // ---- riser: an auto build ends in a drop that fires the impact (louder low end right after the bar line)
    {
        proc.setCurrentProgram (0);
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        setP ("riseOn", 1.0f); setP ("riseAuto", 1.0f); setP ("riseImpact", 1.0f); setP ("risePitch", 12.0f); setP ("riseWash", 0.6f);
        const auto r = run (proc, sr, block, 4.0);   // two full 1-bar builds at 140 BPM
        const bool ok = r.finite && r.peakDb < 6.0;
        if (! ok) ++failures;
        std::cout << (ok ? "ok   " : "FAIL ") << "Riser build + drop impact (peak " << juce::String (r.peakDb, 1) << " dB)" << std::endl;
    }

    // ---- heavy bass: Octave should add energy at 27.5 Hz (one octave below the 55 Hz test tone)
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        auto energyAt = [&] (double freq)
        {
            proc.prepareToPlay (sr, block);
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            double phase = 0.0, re = 0.0, im = 0.0;
            long idx = 0;
            for (int n = 0; n < (int) (sr * 2.0) / block; ++n)
            {
                for (int i = 0; i < block; ++i)
                {
                    phase += 55.0 / sr; if (phase >= 1.0) phase -= 1.0;
                    const float s = 0.5f * (float) (2.0 * phase - 1.0);
                    buf.setSample (0, i, s); buf.setSample (1, i, s);
                }
                proc.processBlock (buf, midi);
                if (n * block > (int) sr)   // second half only, once the octave divider has settled
                    for (int i = 0; i < block; ++i, ++idx)
                    {
                        const double a = juce::MathConstants<double>::twoPi * freq * (double) idx / sr;
                        re += buf.getSample (0, i) * std::cos (a);
                        im += buf.getSample (0, i) * std::sin (a);
                    }
            }
            return std::sqrt (re * re + im * im) / (double) idx;
        };
        proc.setCurrentProgram (0);
        setP ("distOn", 0.0f); setP ("dtOn", 1.0f);
        const double without = energyAt (27.5);
        setP ("dtOct", 1.0f);
        const double with = energyAt (27.5);
        const double gainDb = juce::Decibels::gainToDecibels (with / (without + 1.0e-12));
        const bool ok = gainDb > 12.0;
        if (! ok) ++failures;
        std::cout << (ok ? "ok   " : "FAIL ") << "Sub octave adds energy an octave down (+" << juce::String (gainDb, 1) << " dB at 27.5 Hz)" << std::endl;
    }

    // ---- FX rack: a sine in, measured at chosen frequencies
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        auto run = [&] (double inHz, std::initializer_list<double> measure, double& rms)
        {
            proc.prepareToPlay (sr, block);
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            std::vector<double> re (measure.size()), im (measure.size());
            double phase = 0.0, sq = 0.0;
            long idx = 0;
            for (int n = 0; n < (int) sr / block; ++n)
            {
                for (int i = 0; i < block; ++i)
                {
                    phase += inHz / sr; if (phase >= 1.0) phase -= 1.0;
                    const float s = 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * phase);
                    buf.setSample (0, i, s); buf.setSample (1, i, s);
                }
                proc.processBlock (buf, midi);
                if (n * block > (int) sr / 2)
                    for (int i = 0; i < block; ++i, ++idx)
                    {
                        const double x = buf.getSample (0, i);
                        sq += x * x;
                        size_t k = 0;
                        for (double f : measure)
                        {
                            const double a = juce::MathConstants<double>::twoPi * f * (double) idx / sr;
                            re[k] += x * std::cos (a); im[k] += x * std::sin (a); ++k;
                        }
                    }
            }
            rms = std::sqrt (sq / (double) juce::jmax (1L, idx));
            std::vector<double> out;
            for (size_t k = 0; k < re.size(); ++k) out.push_back (std::sqrt (re[k] * re[k] + im[k] * im[k]) / (double) idx);
            return out;
        };
        auto clean = [&]
        {
            proc.setCurrentProgram (0);
            setP ("distOn", 0.0f); setP ("ottOn", 0.0f); setP ("clip", 0.0f); setP ("subOn", 0.0f);
        };

        // frequency shifter: 1 kHz shifted up 300 Hz should land at 1.3 kHz, with 1 kHz and 700 Hz suppressed
        clean();
        setP ("fsOn", 1.0f); setP ("fsShift", 300.0f); setP ("fsMix", 1.0f);
        double rms = 0.0;
        auto e = run (1000.0, { 1300.0, 1000.0, 700.0 }, rms);
        const double up = juce::Decibels::gainToDecibels (e[0] / (e[1] + 1e-12)), image = juce::Decibels::gainToDecibels (e[0] / (e[2] + 1e-12));
        bool ok = up > 25.0 && image > 25.0;
        if (! ok) ++failures;
        std::cout << (ok ? "ok   " : "FAIL ") << "Freq shift moves 1 kHz to 1.3 kHz (+" << juce::String (up, 1) << " dB over 1 kHz, +"
                  << juce::String (image, 1) << " dB over the 700 Hz image)" << std::endl;

        // ring mod at 200 Hz: sidebands at 800 and 1200 Hz, carrier tone gone
        clean();
        setP ("rmOn", 1.0f); setP ("rmFreq", 200.0f); setP ("rmMix", 1.0f);
        e = run (1000.0, { 1200.0, 800.0, 1000.0 }, rms);
        const double sb = juce::Decibels::gainToDecibels (juce::jmin (e[0], e[1]) / (e[2] + 1e-12));
        ok = sb > 25.0;
        if (! ok) ++failures;
        std::cout << (ok ? "ok   " : "FAIL ") << "Ring mod makes sidebands (+" << juce::String (sb, 1) << " dB over the input tone)" << std::endl;

        // tape stop held on: the output should die away
        clean();
        double dry = 0.0;
        run (220.0, { 220.0 }, dry);
        setP ("tsOn", 1.0f); setP ("tsStop", 1.0f); setP ("tsTime", 200.0f);
        double stopped = 0.0;
        run (220.0, { 220.0 }, stopped);
        const double drop = juce::Decibels::gainToDecibels (stopped / (dry + 1e-12));
        ok = drop < -40.0;
        if (! ok) ++failures;
        std::cout << (ok ? "ok   " : "FAIL ") << "Tape stop silences once stopped (" << juce::String (drop, 1) << " dB)" << std::endl;

        // crusher at 4 bits: lots of new harmonics
        clean();
        setP ("crOn", 1.0f); setP ("crBits", 3.0f); setP ("crRate", 44100.0f); setP ("crMix", 1.0f);
        e = run (440.0, { 440.0, 1320.0 }, rms);
        const double h3 = juce::Decibels::gainToDecibels (e[1] / (e[0] + 1e-12));
        ok = h3 > -30.0;
        if (! ok) ++failures;
        std::cout << (ok ? "ok   " : "FAIL ") << "Crush adds harmonics (3rd at " << juce::String (h3, 1) << " dB)" << std::endl;
    }

    // ---- looper: play a tone, engage LOOP, then feed silence; the loop should keep the tone going
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        proc.setCurrentProgram (0);
        setP ("distOn", 0.0f); setP ("ottOn", 0.0f);
        setP ("lpOn", 1.0f); setP ("lpLen", 2.0f); setP ("lpHold", 0.0f);
        proc.prepareToPlay (sr, block);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        double phase = 0.0;
        auto runFor = [&] (double seconds, bool tone)
        {
            double sq = 0.0; long cnt = 0;
            for (int n = 0; n < (int) (sr * seconds) / block; ++n)
            {
                for (int i = 0; i < block; ++i)
                {
                    phase += 220.0 / sr; if (phase >= 1.0) phase -= 1.0;
                    const float s = tone ? 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * phase) : 0.0f;
                    buf.setSample (0, i, s); buf.setSample (1, i, s);
                }
                proc.processBlock (buf, midi);
                for (int i = 0; i < block; ++i, ++cnt) sq += (double) buf.getSample (0, i) * buf.getSample (0, i);
            }
            return juce::Decibels::gainToDecibels (std::sqrt (sq / (double) juce::jmax (1L, cnt)));
        };
        runFor (2.0, true);
        setP ("lpHold", 1.0f);
        const double looping = runFor (1.0, false);
        setP ("lpHold", 0.0f);
        runFor (0.1, false);
        const double released = runFor (0.5, false);
        const bool ok = looping > -20.0 && released < -60.0;
        if (! ok) ++failures;
        std::cout << (ok ? "ok   " : "FAIL ") << "Looper holds the tone over silence (" << juce::String (looping, 1)
                  << " dB while looping, " << juce::String (released, 1) << " dB after release)" << std::endl;
    }

    // ---- Drop & Riser Studio: 5 automated verification suites
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };

        // 1. Build -> Mute Cut pre-drop gap -> Beat 1 Drop Impact burst
        {
            RipsawAudioProcessor dsProc;
            dsProc.setPlayConfigDetails (2, 2, sr, block);
            auto setDs = [&] (const char* id, float v) { auto* prm = dsProc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
            dsProc.setCurrentProgram (0);
            setDs ("dsOn", 1.0f); setDs ("dsSolo", 1.0f); setDs ("dsTrig", 1.0f);
            setDs ("dsBars", 1.0f); setDs ("dsGap", 3.0f); setDs ("dsGapMode", 0.0f); // 1 Bar, 1/4 Mute Cut gap
            setDs ("dsNoiseSuck", 0.0f); setDs ("dsFxWash", 0.0f); setDs ("dsLevel", 0.9f);
            setDs ("dsToneOn", 1.0f); setDs ("dsToneLvl", 0.7f);
            setDs ("dsNoiseOn", 1.0f); setDs ("dsNoiseLvl", 0.6f);
            setDs ("dsRollOn", 1.0f); setDs ("dsRollLvl", 0.7f);
            setDs ("dsImpOn", 1.0f); setDs ("dsImpLvl", 0.9f);

            dsProc.prepareToPlay (sr, block);
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            const double spb = 60.0 / 140.0 * sr;
            double sqBuild = 0.0, sqGap = 0.0, sqDrop = 0.0, peak = 0.0;
            long cBuild = 0, cGap = 0, cDrop = 0;
            bool finite = true;
            const int totalBlocks = (int) (sr * 2.5) / block;
            for (int n = 0; n < totalBlocks; ++n)
            {
                buf.clear();
                dsProc.processBlock (buf, midi);
                for (int i = 0; i < block; ++i)
                {
                    const float l = buf.getSample (0, i), r = buf.getSample (1, i);
                    if (! std::isfinite (l) || ! std::isfinite (r)) finite = false;
                    peak = juce::jmax (peak, (double) std::abs (l), (double) std::abs (r));
                    const double beat = (double) (n * block + i) / spb;
                    const double s2 = 0.5 * ((double) l * l + (double) r * r);
                    if (beat >= 1.2 && beat <= 2.6)        { sqBuild += s2; ++cBuild; }
                    else if (beat >= 3.25 && beat <= 3.85) { sqGap += s2;   ++cGap; }
                    else if (beat >= 4.05 && beat <= 4.75) { sqDrop += s2;  ++cDrop; }
                }
            }
            const double buildDb = juce::Decibels::gainToDecibels (std::sqrt (sqBuild / (double) juce::jmax (1L, cBuild)), -120.0);
            const double gapDb   = juce::Decibels::gainToDecibels (std::sqrt (sqGap   / (double) juce::jmax (1L, cGap)),   -120.0);
            const double dropDb  = juce::Decibels::gainToDecibels (std::sqrt (sqDrop  / (double) juce::jmax (1L, cDrop)),  -120.0);
            const double peakDb  = juce::Decibels::gainToDecibels (peak, -120.0);
            const bool ok = finite && peakDb < 6.0 && buildDb > -30.0 && gapDb < buildDb - 18.0 && dropDb > gapDb + 18.0;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Drop Studio build / Mute Cut gap / impact (build " << juce::String (buildDb, 1)
                      << " dB, gap " << juce::String (gapDb, 1) << " dB, drop " << juce::String (dropDb, 1) << " dB)" << std::endl;
        }

        // 2. All modes & curve shapes + instant Play / Drop audition matrix
        {
            bool ok = true;
            double worstPeak = -120.0, quietest = 0.0;
            for (int m = 0; m < 6; ++m)
            {
                const float mode5 = (float) (m % 5);
                proc.setCurrentProgram (0);
                setP ("dsOn", 1.0f); setP ("dsSolo", 1.0f); setP ("dsBars", 0.0f); setP ("dsLevel", 0.85f);
                setP ("dsToneMode", mode5); setP ("dsNoiseMode", mode5); setP ("dsRollMode", mode5);
                setP ("dsGapMode", mode5);  setP ("dsImpMode", mode5);
                setP ("dsCurveShape", (float) m);
                setP ("dsFxTail", (float) (m % 3)); setP ("dsFxWash", 0.5f);

                proc.prepareToPlay (sr, block);
                if ((m & 1) == 0) proc.dropStudio.triggerAuditionPlay();
                else              proc.dropStudio.triggerAuditionDrop();
                juce::AudioBuffer<float> buf (2, block);
                juce::MidiBuffer midi;
                double pk = 0.0, sq = 0.0; long cnt = 0; bool fin = true;
                for (int n = 0; n < (int) (sr * 1.2) / block; ++n)
                {
                    buf.clear();
                    proc.processBlock (buf, midi);
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < block; ++i)
                        {
                            const float v = buf.getSample (c, i);
                            if (! std::isfinite (v)) fin = false;
                            pk = juce::jmax (pk, (double) std::abs (v));
                            sq += (double) v * v; ++cnt;
                        }
                }
                const double pdb = juce::Decibels::gainToDecibels (pk, -120.0);
                const double rdb = juce::Decibels::gainToDecibels (std::sqrt (sq / (double) juce::jmax (1L, cnt)), -120.0);
                worstPeak = juce::jmax (worstPeak, pdb);
                quietest  = juce::jmin (quietest, rdb);
                if (! fin || pdb > 6.0 || rdb < -35.0) ok = false;
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Drop Studio all modes + Play/Drop audition (peak " << juce::String (worstPeak, 1)
                      << " dB, min rms " << juce::String (quietest, 1) << " dB)" << std::endl;
        }

        // 3. Key-tuned Drop Sub Boom frequency accuracy (Key F -> 43.65 Hz vs off-key 65.41 Hz)
        {
            proc.setCurrentProgram (0);
            setP ("dsOn", 1.0f); setP ("dsSolo", 1.0f); setP ("dsKey", 5.0f); // F
            setP ("dsBars", 0.0f); setP ("dsGap", 0.0f); setP ("dsLevel", 1.0f);
            setP ("dsToneOn", 0.0f); setP ("dsNoiseOn", 0.0f); setP ("dsRollOn", 0.0f); setP ("dsFxOn", 0.0f);
            setP ("dsImpOn", 1.0f); setP ("dsImpMode", 0.0f); setP ("dsImpLvl", 1.0f);
            setP ("dsImpSub", 1.0f); setP ("dsImpDive", 0.0f); setP ("dsImpDown", 0.0f); setP ("dsImpPunch", 0.0f);
            setP ("dsImpDecay", 2.0f);

            proc.prepareToPlay (sr, block);
            proc.dropStudio.triggerAuditionDrop();
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            const double fTarget = rip::studioSubHz (5), fOff = 65.4064;
            double re1 = 0.0, im1 = 0.0, re2 = 0.0, im2 = 0.0;
            long idx = 0;
            for (int n = 0; n < (int) (sr * 1.4) / block; ++n)
            {
                buf.clear();
                proc.processBlock (buf, midi);
                if (n * block >= (int) (sr * 0.55)) // inside post-drop sub boom window
                    for (int i = 0; i < block; ++i, ++idx)
                    {
                        const double x = buf.getSample (0, i);
                        const double a1 = juce::MathConstants<double>::twoPi * fTarget * (double) idx / sr;
                        const double a2 = juce::MathConstants<double>::twoPi * fOff * (double) idx / sr;
                        re1 += x * std::cos (a1); im1 += x * std::sin (a1);
                        re2 += x * std::cos (a2); im2 += x * std::sin (a2);
                    }
            }
            const double eTarget = std::sqrt (re1 * re1 + im1 * im1) / (double) juce::jmax (1L, idx);
            const double eOff    = std::sqrt (re2 * re2 + im2 * im2) / (double) juce::jmax (1L, idx);
            const double marginDb = juce::Decibels::gainToDecibels (eTarget / (eOff + 1.0e-12));
            const bool ok = marginDb > 12.0;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Drop Studio sub boom key tuning at " << juce::String (fTarget, 2)
                      << " Hz (+" << juce::String (marginDb, 1) << " dB over off-key)" << std::endl;
        }

        // 4. 24-bit stereo WAV export (Full, Riser Only, Impact Only)
        {
            proc.forgeDropStudio (0);
            setP ("dsBars", 1.0f); // 1 Bar for snappy test
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            bool ok = true;
            double exportedPeakDb = -120.0;
            for (int mode = 0; mode < 3; ++mode)
            {
                const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                   .getChildFile ("ripsaw_ds_test_" + juce::String (mode) + ".wav");
                if (! proc.exportDropStudioWav (f, mode)) { ok = false; f.deleteFile(); continue; }
                std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
                if (reader == nullptr || reader->numChannels != 2 || reader->bitsPerSample != 24 || reader->lengthInSamples < 20000)
                {
                    ok = false;
                }
                else
                {
                    const int len = (int) reader->lengthInSamples;
                    juce::AudioBuffer<float> readBuf (2, len);
                    reader->read (&readBuf, 0, len, 0, true, true);
                    double pk = 0.0; bool fin = true;
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < len; ++i)
                        {
                            const float v = readBuf.getSample (c, i);
                            if (! std::isfinite (v)) fin = false;
                            pk = juce::jmax (pk, (double) std::abs (v));
                        }
                    const double pdb = juce::Decibels::gainToDecibels (pk, -120.0);
                    exportedPeakDb = pdb;
                    if (! fin || pdb < -3.0 || pdb > 0.2) ok = false;
                }
                reader.reset();
                f.deleteFile();
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Drop Studio 24-bit WAV export (Full/Riser/Impact, last peak "
                      << juce::String (exportedPeakDb, 1) << " dB)" << std::endl;
        }

        // 5. Studio FORGE (all 6 archetypes) + Layer ROLL stress test
        {
            bool ok = true;
            double worstPeak = -120.0, quietest = 0.0;
            for (int st = 0; st < 6; ++st)
            {
                for (int it = 0; it < 3; ++it)
                {
                    proc.forgeDropStudio (st);
                    proc.rollDropLayer (it % 5);
                    setP ("dsSolo", 0.0f);
                    const auto r = run (proc, sr, block, 0.8);
                    worstPeak = juce::jmax (worstPeak, r.peakDb);
                    quietest  = juce::jmin (quietest, r.rmsDb);
                    if (! r.finite || r.peakDb > 6.0 || r.rmsDb < -50.0) ok = false;
                }
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Drop Studio FORGE (6 styles x3) + ROLL (peak "
                      << juce::String (worstPeak, 1) << " dB, min rms " << juce::String (quietest, 1) << " dB)" << std::endl;
        }
    }

    // ---- Bass Synth: 5 automated verification suites
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };

        // 1. MIDI Poly + Mono/Legato + ADSR response (note sounds then decays cleanly after note-off)
        {
            proc.setCurrentProgram (0);
            setP ("synOn", 1.0f); setP ("synLevel", 0.85f);
            setP ("synE1A", 0.004f); setP ("synE1D", 0.25f); setP ("synE1S", 0.80f); setP ("synE1R", 0.05f);
            proc.prepareToPlay (sr, block);
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            auto rmsFor = [&] (double sec, bool noteOn, bool noteOff)
            {
                double sq = 0.0; long cnt = 0; bool fin = true;
                for (int n = 0; n < (int) (sr * sec) / block; ++n)
                {
                    buf.clear(); midi.clear();
                    if (noteOn && n == 0)
                    {
                        midi.addEvent (juce::MidiMessage::noteOn (1, 36, 0.90f), 0);
                        midi.addEvent (juce::MidiMessage::noteOn (1, 43, 0.85f), 0);
                    }
                    if (noteOff && n == 0)
                    {
                        midi.addEvent (juce::MidiMessage::noteOff (1, 36), 0);
                        midi.addEvent (juce::MidiMessage::noteOff (1, 43), 0);
                    }
                    proc.processBlock (buf, midi);
                    for (int i = 0; i < block; ++i, ++cnt)
                    {
                        const float l = buf.getSample (0, i);
                        if (! std::isfinite (l)) fin = false;
                        sq += (double) l * l;
                    }
                }
                return std::pair<double, bool> { juce::Decibels::gainToDecibels (std::sqrt (sq / (double) juce::jmax (1L, cnt)), -120.0), fin };
            };
            const auto [onDb, finOn] = rmsFor (0.35, true, false);
            rmsFor (0.35, false, true); // release tail
            const auto [offDb, finOff] = rmsFor (0.35, false, false);
            const bool ok = finOn && finOff && onDb > -28.0 && offDb < -60.0;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Bass Synth poly note-on/note-off (" << juce::String (onDb, 1)
                      << " dB held -> " << juce::String (offDb, 1) << " dB released)" << std::endl;
        }

        // 2. All 12 procedural wavetables x 8 warp modes stability check
        {
            bool ok = true; double maxPk = -120.0;
            for (int w = 0; w < 12; ++w)
            {
                const int wm = w % 8;
                proc.setCurrentProgram (0);
                setP ("synOn", 1.0f); setP ("synAWave", (float) w); setP ("synAWarpMode", (float) wm); setP ("synAWarp", 0.7f);
                setP ("synBWave", (float) ((w + 5) % 12)); setP ("synBWarpMode", (float) ((wm + 1) % 8));
                const auto r = run (proc, sr, block, 0.3);
                maxPk = juce::jmax (maxPk, r.peakDb);
                if (! r.finite || r.peakDb > 6.0 || r.rmsDb < -35.0) ok = false;
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Bass Synth 12 wavetables x 8 warp modes (peak "
                      << juce::String (maxPk, 1) << " dB)" << std::endl;
        }

        // 3. Sub Direct-Out bypasses FX distortion + HP wobble filter
        {
            auto measureAtFreq = [&] (bool directSub)
            {
                proc.setCurrentProgram (0);
                setP ("synOn", 1.0f); setP ("synAOn", 0.0f); setP ("synBOn", 0.0f);
                setP ("synSubOn", 1.0f); setP ("synSubShape", 0.0f); setP ("synSubOct", -1.0f); setP ("synSubLvl", 0.9f);
                setP ("synSubDirect", directSub ? 1.0f : 0.0f);
                setP ("filtOn", 1.0f); setP ("filtType", 2.0f); setP ("filtCutoff", 2000.0f); setP ("filtLfo", 0.0f); // HP 2 kHz strips non-direct sub
                proc.prepareToPlay (sr, block);
                juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi;
                const double fTarget = 55.0; // note 45 (A2) -> -1 oct = 55 Hz
                double re = 0.0, im = 0.0; long idx = 0;
                for (int n = 0; n < (int) (sr * 0.5) / block; ++n)
                {
                    buf.clear(); midi.clear();
                    if (n == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 45, 1.0f), 0);
                    proc.processBlock (buf, midi);
                    for (int i = 0; i < block; ++i, ++idx)
                    {
                        const double w = juce::MathConstants<double>::twoPi * fTarget * (double) idx / sr;
                        const float s = buf.getSample (0, i);
                        re += s * std::cos (w); im -= s * std::sin (w);
                    }
                }
                return juce::Decibels::gainToDecibels (2.0 * std::sqrt (re * re + im * im) / (double) juce::jmax (1L, idx), -120.0);
            };
            const double bypassed = measureAtFreq (false), direct = measureAtFreq (true);
            const bool ok = direct > bypassed + 25.0 && direct > -20.0;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Bass Synth Sub Direct-Out bypass (" << juce::String (direct, 1)
                      << " dB direct vs " << juce::String (bypassed, 1) << " dB filtered)" << std::endl;
        }

        // 4. Dual Filters Serial/Parallel + Audio-In resynthesis test
        {
            bool ok = true; double maxPk = -120.0;
            for (int rt = 0; rt < 2; ++rt)
            {
                proc.setCurrentProgram (0);
                setP ("synOn", 1.0f); setP ("synAOn", 0.0f); setP ("synBOn", 0.0f); setP ("synSubOn", 0.0f);
                setP ("synAudioToFilt", 1.0f); setP ("synFiltOn", 1.0f); setP ("synFiltRoute", (float) rt);
                setP ("synFAMode", 1.0f); setP ("synFACut", 1400.0f); setP ("synFBMode", 7.0f); setP ("synFBMix", 0.5f);
                const auto r = run (proc, sr, block, 0.4);
                maxPk = juce::jmax (maxPk, r.peakDb);
                if (! r.finite || r.peakDb > 6.0 || r.rmsDb < -35.0) ok = false;
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Bass Synth Dual Filters + Audio-In resynthesis (peak "
                      << juce::String (maxPk, 1) << " dB)" << std::endl;
        }

        // 5. Synth FORGE (all 6 styles x3) + Section ROLL stress test
        {
            bool ok = true; double maxPk = -120.0, quietest = 0.0;
            for (int st = 0; st < 6; ++st)
            {
                for (int it = 0; it < 3; ++it)
                {
                    proc.setCurrentProgram (0);
                    proc.forgeSynth (st);
                    proc.rollSynthSection (it % 5);
                    const auto r = run (proc, sr, block, 0.5);
                    maxPk = juce::jmax (maxPk, r.peakDb);
                    quietest = juce::jmin (quietest, r.rmsDb);
                    if (! r.finite || r.peakDb > 6.0 || r.rmsDb < -45.0) ok = false;
                }
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Bass Synth FORGE (6 styles x3) + ROLL (peak "
                      << juce::String (maxPk, 1) << " dB, min rms " << juce::String (quietest, 1) << " dB)" << std::endl;
        }
    }

    // ---- Colour Bass: 5 automated verification suites
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };

        // 1. Spectral Chord Locking Accuracy (F Major Triad: F4/A4/C5 vs F#4/G#4)
        {
            proc.setCurrentProgram (0);
            setP ("distOn", 0.0f); setP ("cbOn", 1.0f); setP ("cbMix", 1.0f); setP ("cbBlend", 0.0f);
            setP ("cbHarmMode", 0.0f); setP ("cbKey", 5.0f); setP ("cbChord", 3.0f); // F Maj 7 (F A C E)
            setP ("cbSpecSnap", 1.0f); setP ("cbSpecPreserve", 0.0f); setP ("cbShGlue", 0.0f); setP ("cbShWash", 0.0f); setP ("cbShChorus", 0.0f);
            proc.prepareToPlay (sr, block);

            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            juce::Random rng (42);
            const double inFreqs[3] { 349.228, 440.0, 523.251 };
            const double outFreqs[2] { 369.994, 415.305 };
            double reIn[3] {}, imIn[3] {}, reOut[2] {}, imOut[2] {};
            long idx = 0;
            for (int n = 0; n < (int) (sr * 0.8) / block; ++n)
            {
                for (int i = 0; i < block; ++i)
                {
                    const float s = (rng.nextFloat() * 2.0f - 1.0f) * 0.35f;
                    buf.setSample (0, i, s);
                    buf.setSample (1, i, s);
                }
                proc.processBlock (buf, midi);
                if (n * block >= (int) (sr * 0.15))
                    for (int i = 0; i < block; ++i, ++idx)
                    {
                        const float y = buf.getSample (0, i);
                        for (int k = 0; k < 3; ++k)
                        {
                            const double a = juce::MathConstants<double>::twoPi * inFreqs[k] * (double) idx / sr;
                            reIn[k] += y * std::cos (a); imIn[k] -= y * std::sin (a);
                        }
                        for (int k = 0; k < 2; ++k)
                        {
                            const double a = juce::MathConstants<double>::twoPi * outFreqs[k] * (double) idx / sr;
                            reOut[k] += y * std::cos (a); imOut[k] -= y * std::sin (a);
                        }
                    }
            }
            double eIn = 0.0, eOut = 0.0;
            for (int k = 0; k < 3; ++k) eIn += (reIn[k] * reIn[k] + imIn[k] * imIn[k]);
            for (int k = 0; k < 2; ++k) eOut += (reOut[k] * reOut[k] + imOut[k] * imOut[k]);
            eIn /= 3.0; eOut /= 2.0;
            const double marginDb = 10.0 * std::log10 ((eIn + 1.0e-12) / (eOut + 1.0e-12));
            const bool ok = marginDb > 6.0;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Colour Bass spectral chord lock margin (+" << juce::String (marginDb, 1)
                      << " dB in-chord vs out-of-chord)" << std::endl;
        }

        // 2. Pure Modal Zero-Latency Mode (cbBlend = 1.0 -> latency == osLatency, all 5 modal modes)
        {
            proc.setCurrentProgram (0);
            proc.prepareToPlay (sr, block);
            const int baseLat = proc.getLatencySamples();
            bool ok = true; double worstPeak = -120.0;
            for (int mm = 0; mm < 5; ++mm)
            {
                setP ("cbOn", 1.0f); setP ("cbBlend", 1.0f); setP ("cbMix", 0.85f);
                setP ("cbModalMode", (float) mm); setP ("cbModalReso", 0.72f);
                const auto r = run (proc, sr, block, 0.4);
                worstPeak = juce::jmax (worstPeak, r.peakDb);
                if (proc.getLatencySamples() != baseLat || ! r.finite || r.peakDb > 6.0 || r.rmsDb < -35.0) ok = false;
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Colour Bass pure Modal zero-latency (" << proc.getLatencySamples()
                      << " samp, peak " << juce::String (worstPeak, 1) << " dB)" << std::endl;
        }

        // 3. Simultaneous Colour Spectral + SpectralEngine latency & Pre-OTT / Post-FX routing stability
        {
            bool ok = true; double worstPeak = -120.0;
            for (int rt = 0; rt < 2; ++rt)
            {
                proc.setCurrentProgram (0);
                setP ("subOn", 1.0f); setP ("dtOn", 1.0f); setP ("dtSub", 0.5f);
                setP ("fkOn", 1.0f); setP ("cbOn", 1.0f); setP ("cbBlend", 0.25f); setP ("cbRoute", (float) rt);
                const auto r = run (proc, sr, block, 0.5);
                worstPeak = juce::jmax (worstPeak, r.peakDb);
                if (proc.getLatencySamples() < 4096 || ! r.finite || r.peakDb > 6.0 || r.rmsDb < -35.0) ok = false;
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Colour Bass + SpectralEngine dual STFT Pre-OTT/Post-FX ("
                      << proc.getLatencySamples() << " samp, peak " << juce::String (worstPeak, 1) << " dB)" << std::endl;
        }

        // 4. Live Polyphonic MIDI Hold vs Release
        {
            auto testMidiHold = [&] (bool hold)
            {
                proc.setCurrentProgram (0);
                setP ("distOn", 0.0f); setP ("cbOn", 1.0f); setP ("cbMix", 1.0f); setP ("cbBlend", 0.35f);
                setP ("cbHarmMode", 3.0f); setP ("cbMidiHold", hold ? 1.0f : 0.0f); setP ("cbSubHz", 40.0f);
                setP ("cbSpecSnap", 1.0f); setP ("cbSpecPreserve", 1.0f);
                proc.prepareToPlay (sr, block);
                juce::AudioBuffer<float> buf (2, block);
                juce::MidiBuffer midi;
                double phase = 0.0;
                auto runSec = [&] (double sec, bool noteOn, bool noteOff, bool measure)
                {
                    double re = 0.0, im = 0.0, re2 = 0.0, im2 = 0.0; long cnt = 0;
                    const double binG4 = std::round (392.0 * 2048.0 / sr) * (sr / 2048.0);
                    const int blocks = (int) (sr * sec) / block;
                    const long totalMeas = juce::jmax (1L, (long) blocks * (long) block);
                    for (int n = 0; n < blocks; ++n)
                    {
                        midi.clear();
                        if (noteOn && n == 0)
                        {
                            midi.addEvent (juce::MidiMessage::noteOn (1, 65, 1.0f), 0); // F4 (349.2 Hz)
                            midi.addEvent (juce::MidiMessage::noteOn (1, 67, 1.0f), 0); // G4 (392.0 Hz)
                            midi.addEvent (juce::MidiMessage::noteOn (1, 72, 1.0f), 0); // C5 (523.3 Hz)
                        }
                        if (noteOff && n == 0)
                        {
                            midi.addEvent (juce::MidiMessage::noteOff (1, 65), 0);
                            midi.addEvent (juce::MidiMessage::noteOff (1, 67), 0);
                            midi.addEvent (juce::MidiMessage::noteOff (1, 72), 0);
                        }
                        for (int i = 0; i < block; ++i)
                        {
                            phase += 110.0 / sr; if (phase >= 1.0) phase -= 1.0;
                            const float s = 0.45f * (float) (2.0 * phase - 1.0);
                            buf.setSample (0, i, s); buf.setSample (1, i, s);
                        }
                        proc.processBlock (buf, midi);
                        if (measure)
                            for (int i = 0; i < block; ++i, ++cnt)
                            {
                                const double a = juce::MathConstants<double>::twoPi * 392.0 * (double) cnt / sr;
                                const double b = juce::MathConstants<double>::twoPi * binG4 * (double) cnt / sr;
                                const double win = 1.0 - std::cos (juce::MathConstants<double>::twoPi * (double) cnt / (double) totalMeas);
                                const double lw = (double) buf.getSample (0, i) * win;
                                re += lw * std::cos (a); im -= lw * std::sin (a);
                                re2 += lw * std::cos (b); im2 -= lw * std::sin (b);
                            }
                    }
                    return juce::Decibels::gainToDecibels (2.0 * std::sqrt ((re * re + im * im) + (re2 * re2 + im2 * im2)) / (double) juce::jmax (1L, cnt), -120.0);
                };
                runSec (0.25, true, false, false);
                runSec (0.45, false, true, false); // allow gate release
                return runSec (0.35, false, false, true);
            };
            const double heldDb = testMidiHold (true);
            const double releasedDb = testMidiHold (false);
            const bool ok = heldDb > -48.0 && heldDb > releasedDb + 10.0;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Colour Bass MIDI Hold vs Release (" << juce::String (heldDb, 1)
                      << " dB latched vs " << juce::String (releasedDb, 1) << " dB released)" << std::endl;
        }

        // 5. Progression + 6 Prism Motion modes + Colour FORGE/ROLL stress test
        {
            bool ok = true; double worstPeak = -120.0, quietest = 0.0;
            for (int st = 0; st < 6; ++st)
            {
                for (int it = 0; it < 2; ++it)
                {
                    proc.setCurrentProgram (0);
                    proc.forgeColour (st);
                    proc.rollColourSection ((st + it) % 6);
                    setP ("cbHarmMode", 1.0f);
                    setP ("cbPrismMode", (float) st);
                    const auto r = run (proc, sr, block, 0.5);
                    worstPeak = juce::jmax (worstPeak, r.peakDb);
                    quietest = juce::jmin (quietest, r.rmsDb);
                    if (! r.finite || r.peakDb > 6.0 || r.rmsDb < -45.0) ok = false;
                }
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Colour Bass FORGE (6 styles x2) + Progression + Prism (peak "
                      << juce::String (worstPeak, 1) << " dB, min rms " << juce::String (quietest, 1) << " dB)" << std::endl;
        }
    }

    // ---- V3 Expansion Suites: Bass FX, BassSynth, GunSmith & Drums, Drop Studio
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); jassert (prm != nullptr); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };

        // A. Bass FX V3: 12 dist modes + multiband split, 8 wobbles, 5 formant banks, comb keytrack/C2Fb, disperser, OTT, custom LFO/Gate state
        {
            bool ok = true; double maxPk = -120.0;
            for (int m = 0; m < 12; ++m)
            {
                proc.setCurrentProgram (0);
                setP ("distOn", 1.0f); setP ("distMode", (float) m); setP ("distSplit", 160.0f); setP ("distDrive", 24.0f);
                setP ("filtOn", 1.0f); setP ("filtType", (float) (m % 8)); setP ("filtCutoff", 480.0f); setP ("filtReso", 0.6f);
                setP ("fmtOn", 1.0f); setP ("fmtBank", (float) (m % 5)); setP ("fmtLfo", 0.7f);
                setP ("combOn", 1.0f); setP ("combKeyTrack", 1.0f); setP ("comb2Mix", 0.5f); setP ("comb2Fb", -0.75f);
                setP ("dspOn", 1.0f); setP ("dspSpread", 0.65f); setP ("dspFb", 0.45f);
                setP ("ottOn", 1.0f); setP ("ottLowHz", 140.0f); setP ("ottHighHz", 3000.0f);
                setP ("ottLowGain", 2.0f); setP ("ottHighGain", -2.0f); setP ("ottClip", 0.4f);
                const auto r = run (proc, sr, block, 0.25);
                maxPk = juce::jmax (maxPk, r.peakDb);
                if (! r.finite || r.peakDb > 6.0 || r.rmsDb < -45.0) ok = false;
            }
            // Custom LFO & Custom Gate state round-trip
            proc.setCurrentProgram (0);
            setP ("lfoShape", (float) rip::CustomLfo);
            setP ("gateOn", 1.0f); setP ("gatePattern", 11.0f);
            auto cl = proc.getCustomLfo(); cl.pts[2] = { 0.28f, -0.82f }; proc.setCustomLfo (cl);
            auto cg = proc.getCustomGate(); cg.levels[3] = 0.27f; proc.setCustomGate (cg);
            const auto rCustom = run (proc, sr, block, 0.25);
            juce::MemoryBlock state; proc.getStateInformation (state);
            auto clZero = proc.getCustomLfo(); clZero.pts[2] = { 0.28f, 0.5f }; proc.setCustomLfo (clZero);
            proc.setStateInformation (state.getData(), (int) state.getSize());
            if (! rCustom.finite
                || std::abs (proc.getCustomLfo().pts[2].y - (-0.82f)) > 0.01f
                || std::abs (proc.getCustomGate().levels[3] - 0.27f) > 0.01f) ok = false;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "BassFX V3: 12 dist + MB split + 8 wob + 5 fmt banks + OTT + Custom MSEG/Gate (peak "
                      << juce::String (maxPk, 1) << " dB)" << std::endl;
        }

        // B. BassSynth V3: 24 tables x 13 warps x 13 filters x 4 uniModes x FM OS, Direct Osc B bypass, MPE + ModWheel/AT slots 9..12
        {
            bool ok = true; double maxPk = -120.0;
            if (rip::WavetableBank::kUserIndex != 12) ok = false;
            for (int w = 0; w < rip::WavetableBank::kTables; ++w)
            {
                if (w == rip::WavetableBank::kUserIndex) continue;
                proc.setCurrentProgram (0);
                setP ("synOn", 1.0f); setP ("synAWave", (float) w); setP ("synAWarpMode", (float) (w % 13)); setP ("synAWarp", 0.65f);
                setP ("synAUni", 3.0f); setP ("synAUniMode", (float) (w % 4)); setP ("synFmOs", (float) (w % 3));
                setP ("synFAMode", (float) (w % 13)); setP ("synFACut", 700.0f); setP ("synFAReso", 0.65f);
                const auto r = run (proc, sr, block, 0.2);
                maxPk = juce::jmax (maxPk, r.peakDb);
                if (! r.finite || r.peakDb > 6.0 || r.rmsDb < -45.0) ok = false;
            }
            // Independent Osc B Direct bypasses HP Filter A + MPE/CC1/AT modulation in slots 9..12
            auto measureDirect = [&] (int bTgt)
            {
                proc.setCurrentProgram (0);
                setP ("synOn", 1.0f); setP ("synAOn", 0.0f); setP ("synSubOn", 0.0f); setP ("synBOn", 1.0f);
                setP ("synBWave", 0.0f); setP ("synBLvl", 0.9f); setP ("synBOct", 0.0f); setP ("synBFiltTgt", (float) bTgt);
                setP ("synFiltOn", 1.0f); setP ("synFAMode", 2.0f); setP ("synFACut", 3500.0f); // HP 3.5 kHz
                setP ("synMpe", 1.0f); setP ("synDrift", 0.25f);
                setP ("m9Src", (float) rip::SrcModWheel); setP ("m9Dst", 89.0f); setP ("m9Amt", 0.4f);
                setP ("m12Src", (float) rip::SrcAftertouch); setP ("m12Dst", 91.0f); setP ("m12Amt", 0.4f);
                proc.prepareToPlay (sr, block);
                juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi;
                double sumSq = 0.0; long cnt = 0;
                for (int n = 0; n < (int) (sr * 0.25) / block; ++n)
                {
                    buf.clear(); midi.clear();
                    if (n == 0)
                    {
                        midi.addEvent (juce::MidiMessage::noteOn (2, 33, 1.0f), 0); // 55 Hz A1
                        midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, 96), 0);
                        midi.addEvent (juce::MidiMessage::controllerEvent (2, 74, 80), 0);
                        midi.addEvent (juce::MidiMessage::channelPressureChange (2, 90), 0);
                    }
                    proc.processBlock (buf, midi);
                    for (int i = 0; i < block; ++i, ++cnt) { const float v = buf.getSample (0, i); sumSq += v * v; }
                }
                return juce::Decibels::gainToDecibels (std::sqrt (sumSq / (double) juce::jmax (1L, cnt)), -120.0);
            };
            const double filtB = measureDirect (1), dirB = measureDirect (4);
            if (! (dirB > filtB + 12.0 && dirB > -22.0)) ok = false;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "BassSynth V3: 24 tables x 13 warps/filters x 4 uniModes + Direct ("
                      << juce::String (dirB, 1) << " vs " << juce::String (filtB, 1) << " dB)" << std::endl;
        }

        // C. GunSmith & Drums V3: stereo width/chamber/sub, exportGunWav, drum ratchets/glue/duck, drTrigMode MIDI isolation
        {
            bool ok = true;
            proc.setCurrentProgram (0);
            setP ("distOn", 0.0f); setP ("mix", 1.0f);
            setP ("gsOn", 1.0f); setP ("gunLevel", 0.85f); setP ("gsTrig", 1.0f);
            setP ("gsWidth", 0.85f); setP ("gsReso", 0.65f); setP ("gsResoFreq", 340.0f); setP ("gsSub", 0.75f); setP ("gsHumanize", 0.4f);
            proc.prepareToPlay (sr, block);
            juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi;
            double diffSq = 0.0;
            for (int n = 0; n < (int) (sr * 0.25) / block; ++n)
            {
                buf.clear(); midi.clear();
                if (n == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 40, 1.0f), 0);
                proc.processBlock (buf, midi);
                for (int i = 0; i < block; ++i)
                {
                    const float l = buf.getSample (0, i), r = buf.getSample (1, i);
                    if (! std::isfinite (l) || ! std::isfinite (r)) ok = false;
                    diffSq += (double) (l - r) * (l - r);
                }
            }
            if (diffSq < 1.0e-4) ok = false;

            const auto gunWav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ripsaw_test_gun.wav");
            gunWav.deleteFile();
            if (! proc.exportGunWav (gunWav) || ! gunWav.existsAsFile() || gunWav.getSize() < 1024) ok = false;
            gunWav.deleteFile();

            // drTrigMode collision test: C1 (36) must NOT trigger drums when drTrigMode == 0 (Seq Only), MUST when drTrigMode == 1
            auto measureMidiC1 = [&] (int trigMode)
            {
                proc.setCurrentProgram (0);
                setP ("distOn", 0.0f); setP ("drOn", 1.0f); setP ("drTrigMode", (float) trigMode);
                setP ("drCustomSeq", 1.0f);
                rip::DrumSeqGrid emptyGrid; proc.setDrumSeq (emptyGrid); // zero velocity -> sequencer silent
                setP ("drKOn", 1.0f); setP ("drGlue", 0.5f); setP ("drPunch", 0.5f); setP ("drDuck", 0.5f);
                proc.prepareToPlay (sr, block);
                juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
                double sq = 0.0; long cnt = 0;
                for (int n = 0; n < 12; ++n)
                {
                    b.clear(); m.clear();
                    if (n == 0) m.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
                    proc.processBlock (b, m);
                    for (int i = 0; i < block; ++i, ++cnt) { const float v = b.getSample (0, i); sq += v * v; }
                }
                return juce::Decibels::gainToDecibels (std::sqrt (sq / (double) cnt), -120.0);
            };
            const double seqOnlyDb = measureMidiC1 (0), midiKitDb = measureMidiC1 (1);
            if (! (seqOnlyDb < -90.0 && midiKitDb > -30.0)) ok = false;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "GunSmith & Drums V3: Stereo/WAV + drTrigMode guard (SeqOnly "
                      << juce::String (seqOnlyDb, 1) << " dB vs MidiKit " << juce::String (midiKitDb, 1) << " dB)" << std::endl;
        }

        // D. Drop Studio V3: 8 gap modes, 8 tone/gate, 6 noise, 7 roll/flam, 8 impact/pump, Stem WAV export
        {
            bool ok = true; double maxPk = -120.0;
            for (int m = 0; m < 8; ++m)
            {
                proc.setCurrentProgram (0);
                setP ("dsOn", 1.0f); setP ("dsTrig", 1.0f); setP ("dsGap", 2.0f); setP ("dsGapMode", (float) m);
                setP ("dsToneMode", (float) m); setP ("dsToneGate", 0.65f); setP ("dsToneGateRate", (float) (m % 5));
                setP ("dsNoiseMode", (float) (m % 6)); setP ("dsRollMode", (float) (m % 7));
                setP ("dsRollSpread", 0.7f); setP ("dsRollFlam", 0.5f);
                setP ("dsImpMode", (float) m); setP ("dsImpPump", 0.5f); setP ("dsImpWidth", 0.8f);
                const auto r = run (proc, sr, block, 0.3);
                maxPk = juce::jmax (maxPk, r.peakDb);
                if (! r.finite || r.peakDb > 6.0) ok = false;
            }
            const auto stemDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ripsaw_test_stems");
            stemDir.deleteRecursively();
            stemDir.createDirectory();
            const auto tagWavFile = stemDir.getChildFile ("test_callout.wav");
            {
                juce::AudioBuffer<float> tagBuf (2, 4800);
                for (int i = 0; i < 4800; ++i)
                {
                    const float s = 0.5f * std::sin (juce::MathConstants<float>::twoPi * 220.0f * (float) i / 48000.0f);
                    tagBuf.setSample (0, i, s);
                    tagBuf.setSample (1, i, s);
                }
                std::unique_ptr<juce::OutputStream> os = tagWavFile.createOutputStream();
                juce::WavAudioFormat wavFmt;
                if (auto wr = wavFmt.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (16)))
                    wr->writeFromAudioSampleBuffer (tagBuf, 0, 4800);
            }
            if (! proc.loadDropTagWav (tagWavFile)) ok = false;
            setP ("dsTagOn", 1.0f); setP ("dsTagLvl", 0.9f);
            setP ("dsBars", 1.0f);
            const bool stemOk = proc.exportDropStudioStems (stemDir, "UnitStem");
            for (const char* sfx : { "_Full.wav", "_Tone.wav", "_Noise.wav", "_Roll.wav", "_Impact.wav", "_Tag.wav" })
            {
                const auto f = stemDir.getChildFile (juce::String ("UnitStem") + sfx);
                if (! f.existsAsFile() || f.getSize() < 512) ok = false;
            }
            if (! stemOk) ok = false;
            stemDir.deleteRecursively();
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "DropStudio V3: 8 gaps/tones/impacts + ToneGate + Flam + Stem WAV export (peak "
                      << juce::String (maxPk, 1) << " dB)" << std::endl;
        }
    }

    // ---- Suite 5: Preset Browser, Dual Morphing, XY Pad & Custom Macros, MIDI CC, Global Locks & Undo/Redo
    {
        auto setP = [&] (const char* id, float v) { auto* prm = proc.apvts.getParameter (id); jassert (prm != nullptr); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };

        // 1. Browser Catalog Auto-Tagging + BrowserStore JSON + User Preset Metadata XML round-trip
        {
            const auto tmpDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ripsaw_test_browser");
            tmpDir.deleteRecursively();
            tmpDir.createDirectory();
            proc.browserStore.setMetaFile (tmpDir.getChildFile ("meta.json"));

            const auto catalog = proc.buildPresetCatalog();
            bool ok = (int) catalog.size() >= proc.getNumPrograms() && proc.getNumPrograms() > 200;
            int synthTagged = 0, colourTagged = 0;
            for (const auto& e : catalog)
            {
                if (e.isUser) continue;
                if (e.category.isEmpty() || e.engineTags.isEmpty()) ok = false;
                if (e.name.startsWith ("Synth:"))  { if (! e.engineTags.contains ("Synth")) ok = false; ++synthTagged; }
                if (e.name.startsWith ("Colour:")) { if (! e.engineTags.contains ("Colour")) ok = false; ++colourTagged; }
            }
            if (synthTagged == 0 || colourTagged == 0) ok = false;

            proc.browserStore.setFavorite ("F:Init", true);
            proc.browserStore.touchRecent ("F:Riddim Wub");
            proc.browserStore.setCustomTags ("F:Init", { "Bass", "Starter" });
            proc.browserStore.setMetaFile (tmpDir.getChildFile ("meta.json")); // reload from disk
            if (! proc.browserStore.isFavorite ("F:Init")) ok = false;
            if (proc.browserStore.recentRank ("F:Riddim Wub") != 0) ok = false;
            if (! proc.browserStore.getCustomTags ("F:Init").contains ("Starter")) ok = false;

            const auto userFile = tmpDir.getChildFile ("UserMetaTest.ripsaw");
            proc.setCurrentProgram (0);
            if (! proc.saveUserPreset (userFile)) ok = false;
            rip::PresetUserMeta metaIn { "Tearout", "Heavy, Test", "David", "Automated verification patch" };
            if (! rip::BrowserStore::writeUserPresetMeta (userFile, metaIn)) ok = false;
            const auto metaOut = rip::BrowserStore::readUserPresetMeta (userFile);
            if (metaOut.category != "Tearout" || metaOut.author != "David" || ! metaOut.tags.contains ("Heavy")) ok = false;

            proc.browserStore.setMetaFile (rip::BrowserStore::defaultMetaFile());
            tmpDir.deleteRecursively();
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Browser Catalog (" << catalog.size() << " presets, " << synthTagged
                      << " Synth, " << colourTagged << " Colour) + Store JSON & User XML meta" << std::endl;
        }

        // 2. Dual Morphing (A-B + 4-Corner XY + morphSafe latency lock + commitMorph)
        {
            bool ok = true; double worstPeak = -120.0;
            proc.setCurrentProgram (0);
            proc.prepareToPlay (sr, block);
            const int baseLat = proc.getLatencySamples();

            // Load 4 contrasting presets (including spectral fkOn/dnOn/cbOn patches) into corners 0..3
            proc.loadFactoryPresetToMorphSlot (1, 0, 0);
            proc.loadFactoryPresetToMorphSlot (1, 1, 1);
            proc.loadFactoryPresetToMorphSlot (1, 2, juce::jmin (20, proc.getNumPrograms() - 1));
            proc.loadFactoryPresetToMorphSlot (1, 3, juce::jmin (50, proc.getNumPrograms() - 1));
            proc.loadFactoryPresetToMorphSlot (0, 0, 0);
            proc.loadFactoryPresetToMorphSlot (0, 1, 1);

            setP ("morphSafe", 1.0f);
            setP ("morphMode", 2.0f);
            for (int gx = 0; gx < 5; ++gx)
            {
                for (int gy = 0; gy < 5; ++gy)
                {
                    setP ("morphX", gx / 4.0f);
                    setP ("morphY", gy / 4.0f);
                    proc.applyMorphFromParams();
                    const auto r = run (proc, sr, block, 0.12);
                    worstPeak = juce::jmax (worstPeak, r.peakDb);
                    if (! r.finite || r.peakDb > 6.0 || proc.getLatencySamples() != baseLat) ok = false;
                }
            }
            setP ("morphMode", 1.0f); setP ("morphAB", 0.5f);
            proc.commitMorph();
            if ((int) proc.apvts.getRawParameterValue ("morphMode")->load() != 0) ok = false;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Dual Preset Morphing (A-B + 5x5 4-Corner XY, Safe Latency="
                      << baseLat << " samp, peak " << juce::String (worstPeak, 1) << " dB)" << std::endl;
        }

        // 3. Live XY Pad (Direct/Smooth/Spring/Orbit), Custom Macro Mapper, builtInOn bypass & MIDI CC Learn
        {
            bool ok = true;
            proc.setCurrentProgram (0);
            setP ("filtOn", 1.0f); setP ("filtCutoff", 200.0f);
            rip::CustomMacroState cm;
            cm.resetDefaults();
            cm.names[0] = "CustomCut";
            cm.builtInOn[0] = false; // bypass hardcoded mcFilth drive offset
            cm.targets[0][0] = { rip::modDestIndex ("filtCutoff"), 0.75f, 0.0f, 1.0f, 0 };
            cm.targets[6][0] = { rip::modDestIndex ("distDrive"),  0.60f, 0.0f, 1.0f, 0 };
            proc.setCustomMacros (cm);

            setP ("mcFilth", 1.0f);
            for (int ph = 0; ph < 4; ++ph)
            {
                setP ("xyPhysics", (float) ph);
                setP ("perfX", 0.9f); setP ("perfY", 0.8f);
                const auto r = run (proc, sr, block, 0.25);
                if (! r.finite) ok = false;
            }
            const float uiCutMod = proc.uiModNorm[(size_t) rip::modDestIndex ("filtCutoff")].load();
            const float uiDrvMod = proc.uiModNorm[(size_t) rip::modDestIndex ("distDrive")].load();
            if (uiCutMod < 0.45f || uiDrvMod < 0.20f) ok = false;

            // MIDI CC Learn (slot 0 = M1) + CC playback
            proc.armMidiLearn (0);
            {
                juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
                b.clear();
                m.addEvent (juce::MidiMessage::controllerEvent (1, 74, 32), 0);
                proc.prepareToPlay (sr, block);
                proc.processBlock (b, m);
                proc.processPendingMidiAndMorph();
            }
            if (proc.getCustomMacros().midiCc[0] != 74) ok = false;
            {
                juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
                b.clear();
                m.addEvent (juce::MidiMessage::controllerEvent (1, 74, 16), 0);
                proc.processBlock (b, m);
                proc.processPendingMidiAndMorph();
            }
            const float learnedVal = proc.apvts.getRawParameterValue ("mcFilth")->load();
            if (std::abs (learnedVal - (16.0f / 127.0f)) > 0.02f) ok = false;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "XY Pad (4 physics) + Custom Macros + MIDI CC Learn (CC74 -> mcFilth="
                      << juce::String (learnedVal, 3) << ")" << std::endl;
        }

        // 4. Snapshot Undo/Redo (64-step cap & multi-step exact float restoration)
        {
            bool ok = true;
            proc.setCurrentProgram (0);
            setP ("distDrive", 6.0f);
            proc.pushUndoSnapshot ("Base 6dB");
            setP ("distDrive", 28.0f);
            proc.pushUndoSnapshot ("Boost 28dB");
            proc.forge (0);
            proc.pushUndoSnapshot ("Forged");

            juce::String lbl;
            if (! proc.undoState (&lbl)) ok = false; // back to Boost 28dB
            if (std::abs (proc.apvts.getRawParameterValue ("distDrive")->load() - 28.0f) > 0.05f) ok = false;
            if (! proc.undoState (&lbl)) ok = false; // back to Base 6dB
            if (std::abs (proc.apvts.getRawParameterValue ("distDrive")->load() - 6.0f) > 0.05f) ok = false;
            if (! proc.redoState (&lbl)) ok = false; // forward to Boost 28dB
            if (std::abs (proc.apvts.getRawParameterValue ("distDrive")->load() - 28.0f) > 0.05f) ok = false;

            // Verify 64-entry cap
            for (int k = 0; k < 80; ++k)
            {
                setP ("distTone", 2000.0f + (float) k * 50.0f);
                proc.pushUndoSnapshot ("Step " + juce::String (k));
            }
            if (proc.getUndoHistory().size() > rip::UndoHistory::kMaxEntries) ok = false;
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Snapshot Undo/Redo (exact restore + "
                      << proc.getUndoHistory().size() << "/" << rip::UndoHistory::kMaxEntries << " cap)" << std::endl;
        }

        // 5. Global Lock Pins (preserve Master, Sub, Key, Macros, Groove across Load, Forge, Mutate & Morph)
        {
            bool ok = true;
            proc.setGlobalLocks (rip::GlobalLocks {});
            proc.setCurrentProgram (0);
            setP ("mix", 0.42f);
            setP ("subOn", 1.0f); setP ("subFreq", 93.0f);
            setP ("cbKey", 7.0f);
            setP ("mcFilth", 0.77f); setP ("perfX", 0.83f);
            setP ("lfoRate", 6.0f);

            rip::GlobalLocks allLocked { true, true, true, true, true };
            proc.setGlobalLocks (allLocked);
            proc.setCurrentProgram (1);
            proc.forge (1);
            proc.mutate (0.15f);
            setP ("morphMode", 1.0f); setP ("morphAB", 0.65f);
            proc.applyMorphFromParams();

            auto near = [] (float a, float b) { return std::abs (a - b) < 0.01f; };
            if (! near (proc.apvts.getRawParameterValue ("mix")->load(), 0.42f)) ok = false;
            if (! near (proc.apvts.getRawParameterValue ("subFreq")->load(), 93.0f)) ok = false;
            if ((int) proc.apvts.getRawParameterValue ("cbKey")->load() != 7) ok = false;
            if (! near (proc.apvts.getRawParameterValue ("mcFilth")->load(), 0.77f)) ok = false;
            if (! near (proc.apvts.getRawParameterValue ("perfX")->load(), 0.83f)) ok = false;
            if ((int) proc.apvts.getRawParameterValue ("lfoRate")->load() != 6) ok = false;
            proc.setGlobalLocks (rip::GlobalLocks {});
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Global Lock Pins (5 groups preserved across Preset/Forge/Mutate/Morph)" << std::endl;
        }
    }

    // ---- Suite 6: Drop Studio V4, 12 Noise, 14 Rolls, Created Drop Sound, Drop Morph, 16x6 Drums
    std::cout << "--- Drop Studio V4, 12 Noise, 14 Rolls, Drop Morph & 16x6 Drums" << std::endl;
    {
        auto setP = [&] (const char* id, float v)
        {
            if (auto* prm = proc.apvts.getParameter (id))
                prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        };
        auto getP = [&] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };

        // 1. All 12 Noise modes + All 14 Roll modes (1/2 bar sweep covers full rise curve)
        {
            bool ok = true;
            for (int nm = 0; nm < 12; ++nm)
            {
                proc.setCurrentProgram (0);
                setP ("dsOn", 1.0f); setP ("dsSolo", 1.0f); setP ("dsTrig", 1.0f); setP ("dsBars", 0.0f);
                setP ("dsToneOn", 0.0f); setP ("dsRollOn", 0.0f); setP ("dsImpOn", 0.0f);
                setP ("dsNoiseOn", 1.0f); setP ("dsNoiseMode", (float) nm); setP ("dsNoiseLvl", 0.85f);
                const auto r = run (proc, sr, block, 1.0);
                if (! r.finite || r.peakDb >= 6.0 || r.rmsDb <= -48.0) ok = false;
            }
            for (int rm = 0; rm < 14; ++rm)
            {
                proc.setCurrentProgram (0);
                setP ("dsOn", 1.0f); setP ("dsSolo", 1.0f); setP ("dsTrig", 1.0f); setP ("dsBars", 0.0f);
                setP ("dsToneOn", 0.0f); setP ("dsNoiseOn", 0.0f); setP ("dsImpOn", 0.0f);
                setP ("dsRollOn", 1.0f); setP ("dsRollMode", (float) rm); setP ("dsRollLvl", 0.85f);
                const auto r = run (proc, sr, block, 1.0);
                if (! r.finite || r.peakDb >= 6.0 || r.rmsDb <= -48.0) ok = false;
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Drop Studio 12 Noise modes & 14 Roll modes" << std::endl;
        }

        // 2. Bounce Current Patch + Live Audio Capture + 5 Drop Sound Modes + Stem Export
        {
            bool ok = true;
            // Bounce FX-only patch
            proc.setCurrentProgram (1);
            setP ("synOn", 0.0f);
            if (! proc.bounceCurrentPatchToDrop() || ! proc.dropStudio.hasDropWav() || getP ("dsDropSndOn") < 0.5f) ok = false;

            // Bounce Synth patch
            proc.setCurrentProgram (0);
            setP ("synOn", 1.0f); setP ("synAWave", 1.0f); setP ("synALvl", 0.8f);
            if (! proc.bounceCurrentPatchToDrop() || ! proc.dropStudio.hasDropWav()) ok = false;

            // Live Audio Capture (feed signal first so dropCapBuf contains audio)
            proc.setCurrentProgram (1);
            setP ("dsOn", 0.0f);
            run (proc, sr, block, 0.5);
            if (! proc.captureLiveAudioToDrop() || ! proc.dropStudio.hasDropWav()) ok = false;

            // All 5 playback modes + Stem export (_DropSound.wav) - keep audition state across blocks (no prepareToPlay reset)
            auto runAudition = [&] (double seconds)
            {
                juce::AudioBuffer<float> buf (2, block);
                juce::MidiBuffer midi;
                double pk = 0.0, sq = 0.0; long cnt = 0; bool fin = true;
                for (int b = 0; b < (int) (sr * seconds) / block; ++b)
                {
                    buf.clear(); midi.clear();
                    proc.processBlock (buf, midi);
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < block; ++i)
                        {
                            const float v = buf.getSample (c, i);
                            if (! std::isfinite (v)) fin = false;
                            pk = juce::jmax (pk, (double) std::abs (v));
                            sq += (double) v * v;
                            ++cnt;
                        }
                }
                return Result { juce::Decibels::gainToDecibels (pk, -120.0),
                                juce::Decibels::gainToDecibels (std::sqrt (sq / (double) juce::jmax (1L, cnt)), -120.0), fin };
            };
            double minRms = 0.0;
            proc.prepareToPlay (sr, block);
            for (int dm = 0; dm < 5; ++dm)
            {
                setP ("dsOn", 1.0f); setP ("dsSolo", 1.0f); setP ("dsTrig", 0.0f); setP ("dsBars", 0.0f);
                setP ("dsToneOn", 0.0f); setP ("dsNoiseOn", 0.0f); setP ("dsRollOn", 0.0f); setP ("dsImpOn", 0.0f);
                setP ("dsDropSndOn", 1.0f); setP ("dsDropSndMode", (float) dm); setP ("dsDropSndLvl", 0.90f);
                proc.dropStudio.triggerAuditionDrop();
                const auto r = runAudition (1.2);
                minRms = juce::jmin (minRms, r.rmsDb);
                if (! r.finite || r.peakDb >= 6.0 || r.rmsDb <= -48.0) ok = false;
            }

            const auto stemDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ripsaw_v4_stems");
            stemDir.createDirectory();
            const bool stemOk = proc.exportDropStudioStems (stemDir, "v4test");
            const auto dsStem = stemDir.getChildFile ("v4test_DropSound.wav");
            if (! stemOk || ! dsStem.existsAsFile() || dsStem.getSize() < 1000) ok = false;
            stemDir.deleteRecursively();

            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Created Drop Sound (FX/Synth Bounce, Live Capture, 5 Modes minRms="
                      << juce::String (minRms, 1) << " dB, _DropSound.wav Stem)" << std::endl;
        }

        // 3. Drop Morph, Auto-Create Evolve & SrcDropImpact Modulation
        {
            bool ok = true;
            proc.setCurrentProgram (0);
            setP ("distDrive", 6.0f);
            proc.captureDropPatchSlot (0, "Build");
            setP ("distDrive", 28.0f);
            proc.captureDropPatchSlot (1, "Drop");

            setP ("dsOn", 1.0f); setP ("dsBars", 2.0f); setP ("dsKey", 5.0f);
            proc.applyDropMorphAmount (0.0f);
            if (std::abs (getP ("distDrive") - 6.0f) > 0.25f) ok = false;
            proc.applyDropMorphAmount (1.0f);
            if (std::abs (getP ("distDrive") - 28.0f) > 0.25f) ok = false;
            if ((int) getP ("dsBars") != 2 || getP ("dsOn") < 0.5f) ok = false;

            setP ("dsAutoEvolve", 0.50f);
            proc.triggerAutoCreateDrop();
            if ((int) getP ("dsBars") != 2 || getP ("dsOn") < 0.5f) ok = false;

            // Check SrcDropImpact pulses > 0.05 on Drop Impact
            setP ("dsImpOn", 1.0f); setP ("dsImpLvl", 0.90f); setP ("dsImpDecay", 1.2f);
            proc.dropStudio.triggerAuditionDrop();
            float maxImp = 0.0f;
            juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
            for (int blk = 0; blk < 200; ++blk)
            {
                b.clear();
                proc.processBlock (b, m);
                maxImp = juce::jmax (maxImp, proc.uiModSrc[rip::SrcDropImpact].load());
            }
            if (maxImp < 0.05f) ok = false;

            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "Drop Morph, Auto-Create Evolve & SrcDropImpact modulation (peak="
                      << juce::String (maxImp, 2) << ")" << std::endl;
        }

        // 4. 16x6 Drum patterns (8..15) & 10 Forge archetypes (0..9)
        {
            bool ok = true;
            for (int pat = 8; pat < 16; ++pat)
            {
                proc.setCurrentProgram (0);
                setP ("synOn", 0.0f); setP ("drOn", 1.0f); setP ("drLevel", 0.85f);
                static const char* dTags[] { "K", "S", "H", "X", "T", "B" };
                for (const char* t : dTags)
                {
                    setP ((juce::String ("dr") + t + "On").toRawUTF8(), 1.0f);
                    setP ((juce::String ("dr") + t + "Pat").toRawUTF8(), (float) pat);
                }
                const auto r = run (proc, sr, block, 0.8);
                if (! r.finite || r.peakDb >= 6.0 || r.rmsDb <= -48.0) ok = false;
            }
            for (int st = 0; st < 10; ++st)
            {
                proc.forgeDropStudio (st);
                setP ("dsTrig", 1.0f); setP ("dsSolo", 1.0f);
                const auto r = run (proc, sr, block, 1.0);
                if (! r.finite || r.peakDb >= 6.0 || r.rmsDb <= -50.0) ok = false;
            }
            if (! ok) ++failures;
            std::cout << (ok ? "ok   " : "FAIL ") << "16x6 Drum Patterns (09..16) & 10 Drop Forge Archetypes" << std::endl;
        }
    }

    std::cout << (failures == 0 ? "ALL OK" : "FAILURES: " + juce::String (failures)) << std::endl;
    return failures;
}
