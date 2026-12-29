#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <atomic>

struct ScaleDefinition
{
    const char* name;
    std::vector<int> intervals;
    std::array<float, 12> profile;
};

struct PitchNoteBlock
{
    float startNorm = 0.0f;
    float endNorm   = 0.0f;
    float midiNote  = 60.0f;
    float origMidi  = 60.0f;
};

class AfinadorLittleAudioProcessor : public juce::AudioProcessor
{
public:
    AfinadorLittleAudioProcessor();
    ~AfinadorLittleAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Afinador Little"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static const std::vector<ScaleDefinition>& getScales();
    static bool isMidiNoteInScale (int midiNote, int rootNote, int scaleIndex);
    static float snapMidiToScale (float midiNote, int rootNote, int scaleIndex);

    // Cargar vocal real (WAV, MP3, FLAC, AIFF, OGG) o grabar desde la pista
    bool loadVocalFile (const juce::File& file);
    void startRecordingVocal();
    void stopRecordingAndAnalyze();
    void clearVocal();
    bool hasVocalLoaded() const;
    juce::String getLoadedVocalName() const;

    // Transporte real con Pausa y Stop
    void playVocal();
    void pauseVocal();
    void stopVocal();
    bool isPlaying() const { return isPlayingVocal.load(); }
    bool isRecording() const { return isRecordingVocal.load(); }
    float getPlayheadNorm() const { return lastPlayNorm.load(); }
    void setPlayheadNorm (float norm);

    // Deteccion automatica de escala (Krumhansl-Schmuckler)
    void detectScaleFromVocal();

    // Edicion manual de bloques tipo NewTone
    void setManualNotes (const std::vector<PitchNoteBlock>& newNotes);
    std::vector<PitchNoteBlock> getManualNotes() const;
    void sliceNoteAt (int index, float splitNorm);

    // Lecturas atomicas para la UI
    std::atomic<bool>  isPlayingVocal   { false };
    std::atomic<bool>  isRecordingVocal { false };
    std::atomic<bool>  hasPitchLock     { false };
    std::atomic<float> lastPlayNorm     { 0.0f };
    std::atomic<float> currentInputMidi { 0.0f };

private:
    float detectPitchAutocorr (const float* data, int numSamples, double sr);
    void analyzeBufferIntoNotes (const std::vector<float>& mono, double sr);
    float getShiftRatioForNormPos (float normPos, int rootNote, int scaleIndex,
                                   float centerPct, float varPct) const;

    juce::AudioFormatManager formatManager;
    double currentSampleRate = 44100.0;

    mutable juce::CriticalSection vocalLock;
    std::vector<float> vocalBuffer;
    double vocalSampleRate = 44100.0;
    juce::String loadedVocalName;
    double playPosSamples = 0.0;

    std::vector<float> recordTemp;
    std::vector<float> analysisBuffer;
    int analysisWritePos = 0;

    // Dual-grain pitch shifter para audio real (reproduccion o paso en vivo)
    std::vector<float> grainBuffer;
    int grainWritePos = 0;
    double grainPhase = 0.0;
    float smoothedRatio = 1.0f;
    float vibratoPhase = 0.0f;

    std::array<float, 12> pitchClassHistogram {};
    mutable juce::CriticalSection notesLock;
    std::vector<PitchNoteBlock> manualNotes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AfinadorLittleAudioProcessor)
};
