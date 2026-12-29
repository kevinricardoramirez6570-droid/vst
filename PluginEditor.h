#pragma once

#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

class FuturisticKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
};

class AfinadorLittleAudioProcessorEditor : public juce::AudioProcessorEditor,
                                           public juce::FileDragAndDropTarget,
                                           private juce::Timer
{
public:
    explicit AfinadorLittleAudioProcessorEditor (AfinadorLittleAudioProcessor&);
    ~AfinadorLittleAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void timerCallback() override;
    void openVocalFileChooser();
    juce::Rectangle<int> getGridArea() const;
    juce::Rectangle<int> getPianoArea() const;
    float midiToY (float midi) const;

    AfinadorLittleAudioProcessor& audioProcessor;
    FuturisticKnobLookAndFeel knobLAF;
    std::unique_ptr<juce::FileChooser> fileChooser;

    // Fila 1: Carga de vocal y transporte con Play / Pausa / Stop
    juce::TextButton loadVocalBtn   { "Cargar vocal" };
    juce::TextButton recordBtn      { "Grabar" };
    juce::TextButton playPauseBtn   { "Play" };
    juce::TextButton stopBtn        { "Stop" };
    juce::TextButton clearBtn       { "Limpiar" };
    juce::Label      statusLbl;

    // Fila 2: Escalas, color y edicion manual
    juce::ComboBox   rootBox, scaleBox, colorBox;
    juce::TextButton detectScaleBtn { "Detectar escala" };
    juce::TextButton cutModeBtn     { "Recortar vocal" };
    juce::TextButton snapAllBtn     { "Ajustar a escala" };

    juce::Slider centerSlider, speedSlider, variationSlider, vibratoSlider, vibRateSlider, mixSlider;
    juce::Label  centerLbl, speedLbl, variationLbl, vibratoLbl, vibRateLbl, mixLbl;

    using ChoiceAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;

    std::unique_ptr<ChoiceAtt> rootAtt, scaleAtt, colorAtt;
    std::unique_ptr<SliderAtt> centerAtt, speedAtt, variationAtt, vibratoAtt, vibRateAtt, mixAtt;

    bool cutModeActive = false;
    int draggingNoteIdx = -1;
    float dragStartMidi = 60.0f;
    float dragStartY = 0.0f;

    static constexpr int kMinMidi = 48;
    static constexpr int kMaxMidi = 72;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AfinadorLittleAudioProcessorEditor)
};
