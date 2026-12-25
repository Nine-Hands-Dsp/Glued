#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "GluedDsp.h"
#include "NineHandsSize.h"

//==============================================================================
//  GLUED (NINE HANDS | DSP) : compresseur de bus à VCA, rétroaction (moteur : GluedDsp.h)
//==============================================================================
class GluedProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    GluedProcessor();
    ~GluedProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentPreset.load()); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }   // interface uniquement

    //------------------------------------------------------------------ mesures (thread audio -> interface)
    std::atomic<float> grNow { 0.0f };                      // réduction moyenne (dB)
    std::atomic<float> outPeak { -1.0f }, clipPeak { -1.0f };   // max atomiques, -1 = aucun bloc reçu depuis la lecture
    std::atomic<int>   blockCount { 0 };
    std::atomic<int>   presetSerial { 0 };

    //------------------------------------------------------------------ interface (enregistrés avec le projet)
    NineHandsSize::OwnSize ownSize;          // taille choisie pour cette fenêtre, enregistrée avec le projet
    std::atomic<int> glowIdx { 3 }, currentPreset { 0 };
    std::atomic<bool> presetDirty { false };
    juce::String presetName { "Default" };

    //------------------------------------------------------------------ presets
    struct FactoryPreset { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<FactoryPreset>& factoryPresets();
    void loadFactoryPreset (int index);
    juce::ValueTree savePresetTree() const;
    void loadPresetTree (const juce::ValueTree& t, const juce::String& name);
    void setParam (const juce::String& id, float realValue);

    //------------------------------------------------------------------ comparaison A / B (thread de messages)
    int  abSlot = 0;
    void switchAB();
    void copyToOther();

    //------------------------------------------------------------------ MIDI Learn (aucun CC par défaut)
    static constexpr int kMaxParams = 32;
    std::atomic<int> learnParam { -1 }, lastLearnedCc { -1 };
    std::atomic<int> ccMap[128];
    int  paramIndexOf (const juce::String& id) const;
    int  ccForParam (int paramIndex) const;
    void clearMidiFor (int paramIndex);

private:
    void timerCallback() override;
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int num);
    glued::Params readParams() const;
    std::atomic<float> pendingValue[kMaxParams];
    std::atomic<bool>  pendingSet[kMaxParams];
    std::atomic<int>   ccMin[128], ccMax[128];

    std::atomic<float> *pPower, *pTh, *pRange, *pMk, *pAtt, *pRel, *pRatio, *pMix, *pHp, *pLink, *pIn, *pClip, *pExt, *pDc, *pOs;

    double sr = 48000.0;
    static constexpr int kNumOs = 5;                         // Off, 2X, 4X, 8X, 16X : tous prêts, aucune allocation à la bascule
    glued::Processor eng[kNumOs];
    std::atomic<int> osLatency[kNumOs];
    int osIdx = 2, osSettle = 0;                             // osSettle : silence le temps que le nouveau moteur se remplisse
    double osFade = 1.0, sPower = 1.0;
    juce::AudioBuffer<double> dryDelay; int dryPos = 0;

    struct Slot { juce::ValueTree tree; juce::String name; int preset = 0; bool dirty = false; } otherSlot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GluedProcessor)
};
