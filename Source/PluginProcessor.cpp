#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

static const juce::StringArray kKeyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const juce::StringArray kRangeNames { "Standard  70-1000 Hz", "Low Voice  50-500 Hz", "High Voice  150-1200 Hz", "Wide  50-1200 Hz" };

APVTS::ParameterLayout TearedTuneProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout l;

    StringArray scales;
    for (int i = 0; i < tt::kNumScales; ++i) scales.add (tt::scaleName (i));

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", kKeyNames, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scales, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "speed", 1 }, "Retune Speed",
                                                  NormalisableRange<float> (0.0f, 400.0f, 0.1f, 0.4f), 20.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "humanize", 1 }, "Humanize",
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, "Amount",
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "transpose", 1 }, "Transpose", -12, 12, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "detune", 1 }, "Detune",
                                                  NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "range", 1 }, "Voice Range", kRangeNames, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                                                  NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "midi", 1 }, "MIDI Notes", false));
    for (int i = 0; i < 12; ++i)
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "n" + String (i), 1 },
                                                     "Custom " + kKeyNames[i], true));
    return l;
}

TearedTuneProcessor::TearedTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pKey = apvts.getRawParameterValue ("key");           pScale = apvts.getRawParameterValue ("scale");
    pSpeed = apvts.getRawParameterValue ("speed");       pHumanize = apvts.getRawParameterValue ("humanize");
    pAmount = apvts.getRawParameterValue ("amount");     pTranspose = apvts.getRawParameterValue ("transpose");
    pDetune = apvts.getRawParameterValue ("detune");     pRange = apvts.getRawParameterValue ("range");
    pMix = apvts.getRawParameterValue ("mix");           pOutput = apvts.getRawParameterValue ("output");
    pMidi = apvts.getRawParameterValue ("midi");
    for (int i = 0; i < 12; ++i) pNote[i] = apvts.getRawParameterValue ("n" + juce::String (i));
}

bool TearedTuneProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == l.getMainInputChannelSet();
}

uint16_t TearedTuneProcessor::getScaleMask() const
{
    const int scale = (int) pScale->load();
    if (scale == tt::kCustomScale)
    {
        uint16_t m = 0;
        for (int i = 0; i < 12; ++i) if (pNote[i]->load() > 0.5f) m = (uint16_t) (m | (1u << i));
        return m;
    }
    return tt::absoluteMask (tt::scaleIntervals (scale), (int) pKey->load());
}

void TearedTuneProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (engine.getLatencySamples());
    std::fill (std::begin (heldNotes), std::end (heldNotes), false);
    midiMask = 0;
}

void TearedTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())       heldNotes[m.getNoteNumber()] = true;
        else if (m.isNoteOff()) heldNotes[m.getNoteNumber()] = false;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) std::fill (std::begin (heldNotes), std::end (heldNotes), false);
    }
    midiMask = 0;
    for (int i = 0; i < 128; ++i) if (heldNotes[i]) midiMask = (uint16_t) (midiMask | (1u << (i % 12)));

    uint16_t mask = getScaleMask();
    if (pMidi->load() > 0.5f && midiMask != 0) mask = midiMask;

    static const float rangeLo[] = { 70.0f, 50.0f, 150.0f, 50.0f };
    static const float rangeHi[] = { 1000.0f, 500.0f, 1200.0f, 1200.0f };
    const int ri = juce::jlimit (0, 3, (int) pRange->load());

    tt::Params p;
    p.mask = mask;
    p.retuneMs = pSpeed->load();
    p.humanize = pHumanize->load() * 0.01f;
    p.amount = pAmount->load() * 0.01f;
    p.transpose = pTranspose->load();
    p.detune = pDetune->load();
    p.minHz = rangeLo[ri]; p.maxHz = rangeHi[ri];
    p.mix = pMix->load() * 0.01f;
    p.outGainDb = pOutput->load();
    engine.setParams (p);

    const int nCh = juce::jmin (2, buffer.getNumChannels());
    if (nCh > 0)
        engine.process (buffer.getWritePointer (0), nCh > 1 ? buffer.getWritePointer (1) : nullptr, n);

    meterInMidi.store (engine.getInputMidi());
    meterOutMidi.store (engine.getOutputMidi());
    meterShiftCents.store (engine.getShiftCents());
    meterTarget.store (engine.getTargetNote());
    effectiveMask.store ((int) mask);
}

juce::AudioProcessorEditor* TearedTuneProcessor::createEditor() { return new TearedTuneEditor (*this); }

void TearedTuneProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void TearedTuneProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TearedTuneProcessor(); }
