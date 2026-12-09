#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout AyzeeTuneProcessor::createLayout()
{
    APVTS::ParameterLayout layout;
    using namespace juce;

    StringArray keys;
    for (int i = 0; i < 12; ++i) keys.add (Scales::noteName (i));
    StringArray scales;
    for (int i = 0; i < Scales::count; ++i) scales.add (Scales::list[i].name);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Tonart", keys, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Skala", scales, 0));

    NormalisableRange<float> retuneRange (0.0f, 400.0f, 0.1f);
    retuneRange.setSkewForCentre (40.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "retune", 1 }, "Retune Speed", retuneRange, 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, juce::String::fromUTF8 ("Stärke"),
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                       AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "humanize", 1 }, "Humanize",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "transpose", 1 }, "Transpose", -12, 12, 0,
                                                     AudioParameterIntAttributes().withLabel ("st")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "formant", 1 }, "Formant",
                                                       NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("st")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                       AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "midi", 1 }, "MIDI-Steuerung", false));

    for (int i = 0; i < 12; ++i)
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "note" + String (i), 1 },
                                                          String ("Note ") + Scales::noteName (i), true));
    return layout;
}

AyzeeTuneProcessor::AyzeeTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AYZEE_TUNE", createLayout())
{
    pKey       = apvts.getRawParameterValue ("key");
    pScale     = apvts.getRawParameterValue ("scale");
    pRetune    = apvts.getRawParameterValue ("retune");
    pAmount    = apvts.getRawParameterValue ("amount");
    pHumanize  = apvts.getRawParameterValue ("humanize");
    pTranspose = apvts.getRawParameterValue ("transpose");
    pFormant   = apvts.getRawParameterValue ("formant");
    pMix       = apvts.getRawParameterValue ("mix");
    pMidi      = apvts.getRawParameterValue ("midi");
    for (int i = 0; i < 12; ++i)
        pNote[i] = apvts.getRawParameterValue ("note" + juce::String (i));
}

bool AyzeeTuneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void AyzeeTuneProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (1, getTotalNumOutputChannels()));
    setLatencySamples (engine.getLatency());
    heldNotes.fill (0);
}

uint16_t AyzeeTuneProcessor::currentMask() const
{
    const int scale = (int) pScale->load();
    if (scale == Scales::customIndex)
    {
        uint16_t m = 0;
        for (int i = 0; i < 12; ++i)
            if (pNote[i]->load() > 0.5f) m |= (uint16_t) (1u << i);
        return m;
    }
    return Scales::absoluteMask ((int) pKey->load(), scale);
}

void AyzeeTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
            heldNotes[(size_t) m.getNoteNumber()]++;
        else if (m.isNoteOff())
            heldNotes[(size_t) m.getNoteNumber()] = juce::jmax (0, heldNotes[(size_t) m.getNoteNumber()] - 1);
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            heldNotes.fill (0);
    }
    uint16_t midiMask = 0;
    for (int n = 0; n < 128; ++n)
        if (heldNotes[(size_t) n] > 0) midiMask |= (uint16_t) (1u << (n % 12));
    engine.setMidiMask (midiMask);
    midiMaskForUi.store (midiMask);

    ayz::TuneParams p;
    p.key       = (int) pKey->load();
    p.noteMask  = currentMask();
    p.retuneMs  = pRetune->load();
    p.amount    = pAmount->load() / 100.0f;
    p.humanize  = pHumanize->load() / 100.0f;
    p.transpose = pTranspose->load();
    p.formant   = pFormant->load();
    p.mix       = pMix->load() / 100.0f;
    p.midiMode  = pMidi->load() > 0.5f;
    engine.setParams (p);

    engine.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
}

void AyzeeTuneProcessor::setParam (const juce::String& id, float plainValue)
{
    if (auto* param = apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
        param->endChangeGesture();
    }
}

void AyzeeTuneProcessor::toggleNote (int pc)
{
    // switching to custom: copy the current scale into the note switches first
    if ((int) pScale->load() != Scales::customIndex)
    {
        const uint16_t m = currentMask();
        for (int i = 0; i < 12; ++i)
            setParam ("note" + juce::String (i), ((m >> i) & 1) ? 1.0f : 0.0f);
        setParam ("scale", (float) Scales::customIndex);
    }
    const bool on = pNote[pc]->load() > 0.5f;
    setParam ("note" + juce::String (pc), on ? 0.0f : 1.0f);
}

void AyzeeTuneProcessor::applyPreset (int which)
{
    switch (which)
    {
        case 0: // Hard-Tune (T-Pain / Robot)
            setParam ("retune", 0.0f);   setParam ("amount", 100.0f); setParam ("humanize", 0.0f);  break;
        case 1: // Modern Pop
            setParam ("retune", 18.0f);  setParam ("amount", 100.0f); setParam ("humanize", 15.0f); break;
        case 2: // Natural
            setParam ("retune", 90.0f);  setParam ("amount", 85.0f);  setParam ("humanize", 60.0f); break;
        default: break;
    }
}

void AyzeeTuneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void AyzeeTuneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AyzeeTuneProcessor::createEditor()
{
    return new AyzeeTuneEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AyzeeTuneProcessor();
}
