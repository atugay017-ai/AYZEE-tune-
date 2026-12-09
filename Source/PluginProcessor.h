#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "TuneEngine.h"

namespace Scales
{
    // intervals relative to key, bit i = semitone i above key
    struct Def { const char* name; uint16_t bits; };
    inline const Def list[] = {
        { "Chromatisch",       0xFFF },
        { "Dur",               0xAB5 }, // 0 2 4 5 7 9 11
        { "Moll",              0x5AD }, // 0 2 3 5 7 8 10
        { "Harmonisch Moll",   0x9AD }, // 0 2 3 5 7 8 11
        { "Pentatonik Dur",    0x295 }, // 0 2 4 7 9
        { "Pentatonik Moll",   0x4A9 }, // 0 3 5 7 10
        { "Blues",             0x4E9 }, // 0 3 5 6 7 10
        { "Dorisch",           0x6AD }, // 0 2 3 5 7 9 10
        { "Phrygisch",         0x5AB }, // 0 1 3 5 7 8 10
        { "Mixolydisch",       0x6B5 }, // 0 2 4 5 7 9 10
        { "Eigene Noten",      0x000 }, // uses the 12 note switches
    };
    inline constexpr int count = (int) (sizeof (list) / sizeof (list[0]));
    inline constexpr int customIndex = count - 1;

    inline uint16_t absoluteMask (int key, int scaleIndex)
    {
        const uint16_t rel = list[scaleIndex].bits;
        uint16_t m = 0;
        for (int i = 0; i < 12; ++i)
            if ((rel >> i) & 1)
                m |= (uint16_t) (1u << ((i + key) % 12));
        return m;
    }

    inline const char* noteName (int pc)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "H" };
        return names[((pc % 12) + 12) % 12];
    }
}

class AyzeeTuneProcessor : public juce::AudioProcessor
{
public:
    AyzeeTuneProcessor();
    ~AyzeeTuneProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AYZEE Tune"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // current set of allowed notes (absolute pitch classes)
    uint16_t currentMask() const;

    // UI helpers
    void toggleNote (int pc);
    void applyPreset (int which);

    juce::AudioProcessorValueTreeState apvts;
    ayz::TuneEngine engine;
    std::atomic<int> midiMaskForUi { 0 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void setParam (const juce::String& id, float plainValue);

    std::array<int, 128> heldNotes {};

    std::atomic<float>* pKey = nullptr;
    std::atomic<float>* pScale = nullptr;
    std::atomic<float>* pRetune = nullptr;
    std::atomic<float>* pAmount = nullptr;
    std::atomic<float>* pHumanize = nullptr;
    std::atomic<float>* pTranspose = nullptr;
    std::atomic<float>* pFormant = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pMidi = nullptr;
    std::atomic<float>* pNote[12] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AyzeeTuneProcessor)
};
