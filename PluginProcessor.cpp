#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <numeric>
#include <algorithm>

static constexpr int kAnalysisSize = 2048;
static constexpr int kGrainSize = 8192;
static constexpr int kMaxVocalSeconds = 30;

const std::vector<ScaleDefinition>& AfinadorLittleAudioProcessor::getScales()
{
    static const std::vector<ScaleDefinition> scales = {
        { "Mayor",           {0,2,4,5,7,9,11},            {6.35f,2.23f,3.48f,2.33f,4.38f,4.09f,2.52f,5.19f,2.39f,3.66f,2.29f,2.88f} },
        { "Menor natural",   {0,2,3,5,7,8,10},            {6.33f,2.68f,3.52f,5.38f,2.60f,3.53f,2.54f,4.75f,3.98f,2.69f,3.34f,3.17f} },
        { "Menor armonica",  {0,2,3,5,7,8,11},            {6.33f,2.50f,3.52f,5.38f,2.60f,3.53f,2.40f,4.75f,4.00f,2.50f,2.30f,4.10f} },
        { "Menor melodica",  {0,2,3,5,7,9,11},            {6.33f,2.40f,3.52f,5.38f,2.60f,3.53f,2.40f,4.75f,2.50f,3.60f,2.30f,3.90f} },
        { "Dorica",          {0,2,3,5,7,9,10},            {6.10f,2.20f,3.70f,5.10f,2.40f,3.60f,2.30f,4.80f,2.30f,4.10f,3.50f,2.40f} },
        { "Frigia",          {0,1,3,5,7,8,10},            {6.10f,4.10f,2.20f,5.00f,2.40f,3.60f,2.20f,4.80f,3.90f,2.30f,3.30f,2.10f} },
        { "Pentatonica m",   {0,3,5,7,10},                {6.30f,1.00f,1.20f,5.20f,1.00f,4.10f,1.00f,5.00f,1.00f,1.20f,4.00f,1.00f} },
        { "Pentatonica May", {0,2,4,7,9},                 {6.30f,1.00f,4.10f,1.00f,5.10f,1.20f,1.00f,5.00f,1.00f,4.00f,1.00f,1.00f} },
        { "Cromatica",       {0,1,2,3,4,5,6,7,8,9,10,11}, {1,1,1,1,1,1,1,1,1,1,1,1} }
    };
    return scales;
}

bool AfinadorLittleAudioProcessor::isMidiNoteInScale (int midiNote, int rootNote, int scaleIndex)
{
    const auto& scales = getScales();
    const auto idx = juce::jlimit (0, (int) scales.size() - 1, scaleIndex);
    const int pc = ((midiNote - rootNote) % 12 + 12) % 12;
    for (int interval : scales[(size_t) idx].intervals)
        if (interval == pc) return true;
    return false;
}

float AfinadorLittleAudioProcessor::snapMidiToScale (float midiNote, int rootNote, int scaleIndex)
{
    int nearest = juce::roundToInt (midiNote);
    float bestDist = 100.0f;
    float bestNote = midiNote;

    for (int cand = nearest - 6; cand <= nearest + 6; ++cand)
    {
        if (isMidiNoteInScale (cand, rootNote, scaleIndex))
        {
            const float d = std::abs ((float) cand - midiNote);
            if (d < bestDist)
            {
                bestDist = d;
                bestNote = (float) cand;
            }
        }
    }
    return bestNote;
}

juce::AudioProcessorValueTreeState::ParameterLayout AfinadorLittleAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray notes { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    juce::StringArray scaleNames;
    for (const auto& s : getScales()) scaleNames.add (s.name);

    params.push_back (std::make_unique<juce::AudioParameterChoice> ("root", "Tonica", notes, 4));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("scale", "Escala", scaleNames, 1));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("gridColor", "Color grilla", juce::StringArray { "Azul", "Blanco" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("center", "Center", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 85.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("speed", "Speed", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 72.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("variation", "Variation", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("vibrato", "Vibrato", juce::NormalisableRange<float> (0.0f, 65.0f, 0.1f), 12.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("vibRate", "Vibrato Rate", juce::NormalisableRange<float> (2.5f, 8.5f, 0.05f), 5.6f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("mix", "Mix", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("output", "Output dB", juce::NormalisableRange<float> (-12.0f, 6.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

AfinadorLittleAudioProcessor::AfinadorLittleAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AFINADOR_LITTLE_STATE", createParameterLayout())
{
    formatManager.registerBasicFormats();
    pitchClassHistogram.fill (0.0f);
}

void AfinadorLittleAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    analysisBuffer.assign (kAnalysisSize, 0.0f);
    grainBuffer.assign (kGrainSize, 0.0f);
    analysisWritePos = 0;
    grainWritePos = 0;
    grainPhase = 0.0;
    smoothedRatio = 1.0f;
    vibratoPhase = 0.0f;
}

void AfinadorLittleAudioProcessor::releaseResources() {}

bool AfinadorLittleAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

float AfinadorLittleAudioProcessor::detectPitchAutocorr (const float* data, int n, double sr)
{
    float rms = 0.0f;
    for (int i = 0; i < n; ++i) rms += data[i] * data[i];
    rms = std::sqrt (rms / (float) n);
    if (rms < 0.012f) return 0.0f;

    const int minLag = std::max (20, (int) (sr / 950.0));
    const int maxLag = std::min (n / 2, (int) (sr / 75.0));

    float bestCorr = 0.0f;
    int bestLag = 0;

    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        float num = 0.0f;
        float e1 = 0.0f;
        float e2 = 0.0f;
        const int limit = n - lag;
        for (int i = 0; i < limit; i += 2)
        {
            const float a = data[i];
            const float b = data[i + lag];
            num += a * b;
            e1 += a * a;
            e2 += b * b;
        }
        const float denom = std::sqrt (e1 * e2) + 1e-9f;
        const float corr = num / denom;
        if (corr > bestCorr)
        {
            bestCorr = corr;
            bestLag = lag;
        }
    }

    if (bestCorr < 0.62f || bestLag <= 0) return 0.0f;
    return (float) (sr / (double) bestLag);
}

void AfinadorLittleAudioProcessor::analyzeBufferIntoNotes (const std::vector<float>& mono, double sr)
{
    std::vector<PitchNoteBlock> detected;
    pitchClassHistogram.fill (0.0f);

    const int total = (int) mono.size();
    if (total < kAnalysisSize)
    {
        const juce::ScopedLock sl (notesLock);
        manualNotes.clear();
        return;
    }

    const int hop = std::max (kAnalysisSize / 2, (int) (sr * 0.06));
    bool inNote = false;
    PitchNoteBlock active {};
    int countInNote = 0;
    float midiSum = 0.0f;

    for (int pos = 0; pos + kAnalysisSize <= total; pos += hop)
    {
        const float freq = detectPitchAutocorr (mono.data() + pos, kAnalysisSize, sr);
        const float normPos = (float) pos / (float) total;

        if (freq > 75.0f && freq < 950.0f)
        {
            const float midi = juce::jlimit (48.0f, 72.0f, 69.0f + 12.0f * std::log2 (freq / 440.0f));
            const int pc = ((juce::roundToInt (midi) % 12) + 12) % 12;
            pitchClassHistogram[(size_t) pc] += 1.0f;

            if (!inNote)
            {
                inNote = true;
                active.startNorm = normPos;
                active.endNorm = normPos + (float) hop / (float) total;
                midiSum = midi;
                countInNote = 1;
            }
            else
            {
                const float avg = midiSum / (float) countInNote;
                if (std::abs (midi - avg) < 0.85f)
                {
                    active.endNorm = std::min (1.0f, normPos + (float) hop / (float) total);
                    midiSum += midi;
                    countInNote++;
                }
                else
                {
                    active.origMidi = avg;
                    active.midiNote = avg;
                    if (active.endNorm - active.startNorm >= 0.015f)
                        detected.push_back (active);

                    active.startNorm = normPos;
                    active.endNorm = std::min (1.0f, normPos + (float) hop / (float) total);
                    midiSum = midi;
                    countInNote = 1;
                }
            }
        }
        else if (inNote)
        {
            const float avg = midiSum / (float) countInNote;
            active.origMidi = avg;
            active.midiNote = avg;
            if (active.endNorm - active.startNorm >= 0.015f)
                detected.push_back (active);
            inNote = false;
        }
    }

    if (inNote && countInNote > 0)
    {
        const float avg = midiSum / (float) countInNote;
        active.origMidi = avg;
        active.midiNote = avg;
        if (active.endNorm - active.startNorm >= 0.015f)
            detected.push_back (active);
    }

    const juce::ScopedLock sl (notesLock);
    manualNotes = std::move (detected);
}

bool AfinadorLittleAudioProcessor::loadVocalFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const int maxSamples = (int) (reader->sampleRate * (double) kMaxVocalSeconds);
    const int numSamples = (int) juce::jmin<juce::int64> (reader->lengthInSamples, maxSamples);
    const int numCh = (int) juce::jlimit (1u, 2u, reader->numChannels);

    juce::AudioBuffer<float> temp (numCh, numSamples);
    if (!reader->read (&temp, 0, numSamples, 0, true, numCh > 1))
        return false;

    std::vector<float> mono ((size_t) numSamples, 0.0f);
    for (int i = 0; i < numSamples; ++i)
    {
        float v = temp.getSample (0, i);
        if (numCh > 1) v = 0.5f * (v + temp.getSample (1, i));
        mono[(size_t) i] = v;
    }

    analyzeBufferIntoNotes (mono, reader->sampleRate);

    {
        const juce::ScopedLock vl (vocalLock);
        vocalBuffer = std::move (mono);
        vocalSampleRate = reader->sampleRate;
        loadedVocalName = file.getFileName();
        playPosSamples = 0.0;
    }

    isRecordingVocal.store (false);
    isPlayingVocal.store (false);
    lastPlayNorm.store (0.0f);
    return true;
}

void AfinadorLittleAudioProcessor::startRecordingVocal()
{
    isPlayingVocal.store (false);
    {
        const juce::ScopedLock vl (vocalLock);
        recordTemp.clear();
        recordTemp.reserve ((size_t) (currentSampleRate * 12.0));
        loadedVocalName = "Grabando vocal...";
    }
    isRecordingVocal.store (true);
}

void AfinadorLittleAudioProcessor::stopRecordingAndAnalyze()
{
    isRecordingVocal.store (false);
    std::vector<float> captured;
    {
        const juce::ScopedLock vl (vocalLock);
        captured = std::move (recordTemp);
        recordTemp.clear();
        if (captured.size() >= kAnalysisSize)
        {
            vocalBuffer = captured;
            vocalSampleRate = currentSampleRate;
            loadedVocalName = "Vocal grabada";
            playPosSamples = 0.0;
        }
        else
        {
            loadedVocalName.clear();
        }
    }

    if (captured.size() >= kAnalysisSize)
        analyzeBufferIntoNotes (captured, currentSampleRate);

    lastPlayNorm.store (0.0f);
}

void AfinadorLittleAudioProcessor::clearVocal()
{
    isPlayingVocal.store (false);
    isRecordingVocal.store (false);
    {
        const juce::ScopedLock vl (vocalLock);
        vocalBuffer.clear();
        recordTemp.clear();
        loadedVocalName.clear();
        playPosSamples = 0.0;
    }
    {
        const juce::ScopedLock nl (notesLock);
        manualNotes.clear();
    }
    pitchClassHistogram.fill (0.0f);
    lastPlayNorm.store (0.0f);
}

bool AfinadorLittleAudioProcessor::hasVocalLoaded() const
{
    const juce::ScopedLock vl (vocalLock);
    return !vocalBuffer.empty();
}

juce::String AfinadorLittleAudioProcessor::getLoadedVocalName() const
{
    const juce::ScopedLock vl (vocalLock);
    return loadedVocalName;
}

void AfinadorLittleAudioProcessor::playVocal()
{
    if (!hasVocalLoaded()) return;
    isRecordingVocal.store (false);
    {
        const juce::ScopedLock vl (vocalLock);
        if (playPosSamples >= (double) vocalBuffer.size() - 1.0)
            playPosSamples = 0.0;
    }
    isPlayingVocal.store (true);
}

void AfinadorLittleAudioProcessor::pauseVocal()
{
    isPlayingVocal.store (false);
}

void AfinadorLittleAudioProcessor::stopVocal()
{
    isPlayingVocal.store (false);
    {
        const juce::ScopedLock vl (vocalLock);
        playPosSamples = 0.0;
    }
    lastPlayNorm.store (0.0f);
}

void AfinadorLittleAudioProcessor::setPlayheadNorm (float norm)
{
    const float c = juce::jlimit (0.0f, 1.0f, norm);
    const juce::ScopedLock vl (vocalLock);
    if (!vocalBuffer.empty())
        playPosSamples = (double) c * (double) (vocalBuffer.size() - 1);
    lastPlayNorm.store (c);
}

void AfinadorLittleAudioProcessor::detectScaleFromVocal()
{
    float total = std::accumulate (pitchClassHistogram.begin(), pitchClassHistogram.end(), 0.0f);
    if (total < 1.0f)
    {
        const juce::ScopedLock sl (notesLock);
        for (const auto& note : manualNotes)
        {
            const int pc = ((juce::roundToInt (note.midiNote) % 12) + 12) % 12;
            pitchClassHistogram[(size_t) pc] += std::max (0.1f, note.endNorm - note.startNorm) * 10.0f;
        }
    }

    const auto& scales = getScales();
    float bestScore = -1e9f;
    int bestRoot = 4;
    int bestScale = 1;

    for (int s = 0; s < 4; ++s)
    {
        const auto& prof = scales[(size_t) s].profile;
        for (int root = 0; root < 12; ++root)
        {
            float score = 0.0f;
            for (int pc = 0; pc < 12; ++pc)
                score += pitchClassHistogram[(size_t) ((root + pc) % 12)] * prof[(size_t) pc];
            if (score > bestScore)
            {
                bestScore = score;
                bestRoot = root;
                bestScale = s;
            }
        }
    }

    if (auto* rp = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("root")))
        rp->setValueNotifyingHost (rp->convertTo0to1 ((float) bestRoot));
    if (auto* sp = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("scale")))
        sp->setValueNotifyingHost (sp->convertTo0to1 ((float) bestScale));
}

void AfinadorLittleAudioProcessor::setManualNotes (const std::vector<PitchNoteBlock>& newNotes)
{
    const juce::ScopedLock sl (notesLock);
    manualNotes = newNotes;
}

std::vector<PitchNoteBlock> AfinadorLittleAudioProcessor::getManualNotes() const
{
    const juce::ScopedLock sl (notesLock);
    return manualNotes;
}

void AfinadorLittleAudioProcessor::sliceNoteAt (int index, float splitNorm)
{
    const juce::ScopedLock sl (notesLock);
    if (index < 0 || index >= (int) manualNotes.size()) return;
    auto orig = manualNotes[(size_t) index];
    const float margin = 0.015f;
    if (splitNorm <= orig.startNorm + margin || splitNorm >= orig.endNorm - margin) return;

    PitchNoteBlock left { orig.startNorm, splitNorm - 0.002f, orig.midiNote, orig.origMidi };
    PitchNoteBlock right { splitNorm + 0.002f, orig.endNorm, orig.midiNote, orig.origMidi };
    manualNotes[(size_t) index] = left;
    manualNotes.insert (manualNotes.begin() + index + 1, right);
}

float AfinadorLittleAudioProcessor::getShiftRatioForNormPos (float normPos, int rootNote, int scaleIndex,
                                                             float centerPct, float varPct) const
{
    const juce::ScopedTryLock tl (notesLock);
    if (!tl.isLocked()) return 1.0f;

    for (const auto& n : manualNotes)
    {
        if (normPos >= n.startNorm && normPos <= n.endNorm)
        {
            const float target = snapMidiToScale (n.midiNote, rootNote, scaleIndex);
            const float blend = centerPct * (1.0f - varPct * 0.35f);
            const float semitoneShift = (target - n.origMidi) * blend;
            return std::pow (2.0f, juce::jlimit (-12.0f, 12.0f, semitoneShift) / 12.0f);
        }
    }
    return 1.0f;
}

void AfinadorLittleAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (numSamples == 0 || numCh == 0) return;

    const int rootNote    = (int) apvts.getRawParameterValue ("root")->load();
    const int scaleIndex  = (int) apvts.getRawParameterValue ("scale")->load();
    const float centerPct = apvts.getRawParameterValue ("center")->load() * 0.01f;
    const float speedPct  = apvts.getRawParameterValue ("speed")->load() * 0.01f;
    const float varPct    = apvts.getRawParameterValue ("variation")->load() * 0.01f;
    const float vibCents  = apvts.getRawParameterValue ("vibrato")->load();
    const float vibRate   = apvts.getRawParameterValue ("vibRate")->load();
    const float mixWet    = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const float outGain   = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());

    const float* inL = buffer.getReadPointer (0);
    const float* inR = numCh > 1 ? buffer.getReadPointer (1) : inL;
    float* outL = buffer.getWritePointer (0);
    float* outR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    // 1. Grabacion desde la pista de FL Studio
    if (isRecordingVocal.load())
    {
        const juce::ScopedTryLock tl (vocalLock);
        if (tl.isLocked())
        {
            const size_t maxCap = (size_t) (currentSampleRate * (double) kMaxVocalSeconds);
            for (int i = 0; i < numSamples && recordTemp.size() < maxCap; ++i)
                recordTemp.push_back (0.5f * (inL[i] + inR[i]));
        }
    }

    const float smoothAlpha = juce::jmap (speedPct, 0.0f, 1.0f, 0.0003f, 0.02f);
    const float vibInc = (float) (2.0 * juce::MathConstants<double>::pi * vibRate / currentSampleRate);
    const float maxWindow = (float) kGrainSize * 0.25f;

    auto processGrain = [&] (float drySample, float targetRatio) -> float
    {
        grainBuffer[(size_t) grainWritePos] = drySample;

        const float vibRatio = std::pow (2.0f, (std::sin (vibratoPhase) * vibCents) / 1200.0f);
        vibratoPhase += vibInc;
        if (vibratoPhase >= juce::MathConstants<float>::twoPi)
            vibratoPhase -= juce::MathConstants<float>::twoPi;

        smoothedRatio += (targetRatio * vibRatio - smoothedRatio) * smoothAlpha;

        const float readOffsetRate = 1.0f - smoothedRatio;
        grainPhase += (double) readOffsetRate;
        grainPhase -= std::floor (grainPhase);

        const double ph1 = grainPhase;
        const double ph2 = ph1 >= 0.5 ? ph1 - 0.5 : ph1 + 0.5;
        const float w1 = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * (float) ph1));
        const float w2 = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * (float) ph2));

        auto readInterp = [&] (double delaySamples) -> float
        {
            double rp = (double) grainWritePos - delaySamples;
            while (rp < 0.0) rp += (double) kGrainSize;
            const int i0 = ((int) rp) % kGrainSize;
            const int i1 = (i0 + 1) % kGrainSize;
            const float frac = (float) (rp - std::floor (rp));
            return grainBuffer[(size_t) i0] * (1.0f - frac) + grainBuffer[(size_t) i1] * frac;
        };

        const float wet = readInterp (ph1 * maxWindow) * w1 + readInterp (ph2 * maxWindow) * w2;
        grainWritePos = (grainWritePos + 1) % kGrainSize;
        return (drySample * (1.0f - mixWet) + wet * mixWet) * outGain;
    };

    // 2. Si esta reproduciendo la vocal cargada/grabada, reproduce SOLO la vocal real con afinacion manual
    if (isPlayingVocal.load())
    {
        const juce::ScopedTryLock tl (vocalLock);
        if (tl.isLocked() && !vocalBuffer.empty())
        {
            const double srRatio = vocalSampleRate / currentSampleRate;
            const double totalLen = (double) vocalBuffer.size();

            for (int i = 0; i < numSamples; ++i)
            {
                if (playPosSamples >= totalLen - 1.0)
                {
                    playPosSamples = 0.0;
                    isPlayingVocal.store (false);
                    lastPlayNorm.store (0.0f);
                    for (int j = i; j < numSamples; ++j)
                    {
                        outL[j] = 0.0f;
                        if (outR != nullptr) outR[j] = 0.0f;
                    }
                    break;
                }

                const int idx0 = (int) playPosSamples;
                const float frac = (float) (playPosSamples - (double) idx0);
                const float dry = vocalBuffer[(size_t) idx0] * (1.0f - frac)
                                + vocalBuffer[(size_t) (idx0 + 1)] * frac;

                const float normPos = (float) (playPosSamples / totalLen);
                lastPlayNorm.store (normPos);

                const float targetRatio = getShiftRatioForNormPos (normPos, rootNote, scaleIndex, centerPct, varPct);
                const float outSample = processGrain (dry, targetRatio);

                outL[i] = outSample;
                if (outR != nullptr) outR[i] = outSample;

                playPosSamples += srRatio;
            }
            return;
        }
    }

    // 3. En pausa/stop: nunca genera sonido fantasma; si FL Studio envia vocal en vivo, la afina al paso
    float inputPeak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float m = 0.5f * (inL[i] + inR[i]);
        inputPeak = std::max (inputPeak, std::abs (m));
        analysisBuffer[(size_t) analysisWritePos] = m;
        analysisWritePos = (analysisWritePos + 1) % kAnalysisSize;
    }

    if (inputPeak < 0.0005f)
    {
        hasPitchLock.store (false);
        return; // Pasa silencio puro sin ruido
    }

    std::vector<float> linear (kAnalysisSize);
    for (int i = 0; i < kAnalysisSize; ++i)
        linear[(size_t) i] = analysisBuffer[(size_t) ((analysisWritePos + i) % kAnalysisSize)];

    const float freq = detectPitchAutocorr (linear.data(), kAnalysisSize, currentSampleRate);
    float liveRatio = 1.0f;

    if (freq > 75.0f && freq < 950.0f)
    {
        const float midiIn = 69.0f + 12.0f * std::log2 (freq / 440.0f);
        const float snapped = snapMidiToScale (midiIn, rootNote, scaleIndex);
        const float blend = centerPct * (1.0f - varPct * 0.35f);
        const float corrected = midiIn + (snapped - midiIn) * blend;
        currentInputMidi.store (midiIn);
        hasPitchLock.store (true);
        const int pc = ((juce::roundToInt (midiIn) % 12) + 12) % 12;
        pitchClassHistogram[(size_t) pc] += 0.2f;
        liveRatio = std::pow (2.0f, (corrected - midiIn) / 12.0f);
    }
    else
    {
        hasPitchLock.store (false);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        const float dry = 0.5f * (inL[i] + inR[i]);
        const float processed = processGrain (dry, liveRatio);
        outL[i] = processed;
        if (outR != nullptr) outR[i] = processed;
    }
}

juce::AudioProcessorEditor* AfinadorLittleAudioProcessor::createEditor()
{
    return new AfinadorLittleAudioProcessorEditor (*this);
}

void AfinadorLittleAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AfinadorLittleAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AfinadorLittleAudioProcessor();
}
