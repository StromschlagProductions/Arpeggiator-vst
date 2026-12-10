#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout ArpeggiatorProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray rates;
    for (auto& r : arp::kRates) rates.add (r.name);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "rate", 1 }, "Raster", rates, arp::kDefaultRate));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "tempo", 1 }, "Tempo",
                                                        StringArray { "Normal", "Doppelt", "Halb" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "direction", 1 }, "Richtung",
                                                        StringArray { "Auf", "Ab", "Auf/Ab", "Ab/Auf", "Zufall", "Reihenfolge" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "octaves", 1 }, "Oktaven",
                                                        StringArray { "1", "2", "3", "4" }, 0));

    auto percent = AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return String (roundToInt (v)) + " %"; })
        .withValueFromStringFunction ([] (const String& text) { return text.replaceCharacter (',', '.').getFloatValue(); });
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Gate",
                                                       NormalisableRange<float> (5.0f, 100.0f, 1.0f), 80.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, "Swing",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "steps", 1 }, "Schritte", 1, arp::kMaxSteps, arp::kDefaultSteps));
    return layout;
}

ArpeggiatorProcessor::ArpeggiatorProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ARPEGGIATOR", createLayout())
{
    pRate = apvts.getRawParameterValue ("rate");
    pTempo = apvts.getRawParameterValue ("tempo");
    pDirection = apvts.getRawParameterValue ("direction");
    pOctaves = apvts.getRawParameterValue ("octaves");
    pGate = apvts.getRawParameterValue ("gate");
    pSwing = apvts.getRawParameterValue ("swing");
    pSteps = apvts.getRawParameterValue ("steps");
    resetPattern();
}

void ArpeggiatorProcessor::resetPattern()
{
    for (int i = 0; i < arp::kMaxSteps; ++i)
    {
        stepOn[(size_t) i].store (true);
        stepPitch[(size_t) i].store (0);
        stepVelocity[(size_t) i].store (100);
    }
}

bool ArpeggiatorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == AudioChannelSet::stereo() || out == AudioChannelSet::mono();
}

void ArpeggiatorProcessor::prepareToPlay (double rate, int maxBlock)
{
    sampleRate = std::isfinite (rate) && rate >= 8000 && rate <= 384000 ? rate : 48000.0;
    outputMidi.ensureSize ((size_t) jmax (maxBlock, 4096) * 16);
    resetPending.store (false);
    engine.reset();
    freePpq = 0;
    lastWasHost = false;
    currentStep.store (-1);
    heldNotes.store (0);
}

void ArpeggiatorProcessor::reset()
{
    resetPending.store (true);
}

void ArpeggiatorProcessor::readParams (arp::Params& p) const
{
    p.rate = arp::clampInt ((int) pRate->load(), 0, arp::kNumRates - 1);
    p.tempo = (arp::TempoMode) arp::clampInt ((int) pTempo->load(), 0, 2);
    p.direction = (arp::Direction) arp::clampInt ((int) pDirection->load(), 0, arp::kNumDirections - 1);
    p.octaves = arp::clampInt ((int) pOctaves->load() + 1, 1, arp::kMaxOctaves);
    p.gate = pGate->load() * 0.01f;
    p.swing = pSwing->load() * 0.01f;
    p.steps = arp::clampInt ((int) pSteps->load(), 1, arp::kMaxSteps);
    for (int i = 0; i < arp::kMaxSteps; ++i)
        p.pattern[(size_t) i] = { stepOn[(size_t) i].load(), stepPitch[(size_t) i].load(), stepVelocity[(size_t) i].load() };
}

void ArpeggiatorProcessor::emit (const arp::Event* e, int count, MidiBuffer& midi, int offset) const
{
    for (int i = 0; i < count; ++i)
        midi.addEvent (e[i].on ? MidiMessage::noteOn (e[i].channel, e[i].note, (uint8) e[i].velocity)
                               : MidiMessage::noteOff (e[i].channel, e[i].note),
                       offset + e[i].sample);
}

void ArpeggiatorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();

    if (numSamples <= 0) return;
    outputMidi.clear();
    if (resetPending.exchange (false))
    {
        emit (events.data(), engine.flush (events.data()), outputMidi, 0);
        engine.clearHeld();
        lastWasHost = false;
    }

    bool hostPlaying = false;
    double ppq = 0, bpm = 120;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto b = pos->getBpm()) if (std::isfinite (*b) && *b > 1.0) bpm = *b;
            if (auto q = pos->getPpqPosition()) if (std::isfinite (*q)) { ppq = *q; hostPlaying = pos->getIsPlaying(); }
        }
    bpm = jlimit (20.0, 999.0, bpm);
    const double ppqPerSample = bpm / 60.0 / sampleRate;

    if (hostPlaying != lastWasHost)   // Umschalten zwischen Projektzeit und freiem Lauf: nichts darf hängen bleiben
    {
        emit (events.data(), engine.flush (events.data()), outputMidi, 0);
        lastWasHost = hostPlaying;
    }
    double start = ppq;
    if (! hostPlaying) { start = freePpq; freePpq += ppqPerSample * numSamples; }

    arp::Params p;
    readParams (p);
    int rendered = 0;
    auto renderTo = [&] (int end)
    {
        while (rendered < end)
        {
            // Fixed-size engine slices bound its event and sounding storage even
            // when a host sends an unusually large offline block.
            const int count = jmin (256, end - rendered);
            emit (events.data(), engine.process (p, start + ppqPerSample * rendered,
                  ppqPerSample, count, events.data()), outputMidi, rendered);
            rendered += count;
        }
    };
    for (const auto meta : midi)
    {
        renderTo (jlimit (0, numSamples, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getChannel());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber(), m.getChannel());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.clearHeld (m.getChannel());
    }
    renderTo (numSamples);
    midi.clear();
    midi.addEvents (outputMidi, 0, numSamples, 0);

    currentStep.store (engine.getLastStep());
    heldNotes.store (engine.getHeldCount());
    blockCounter.fetch_add (1);
}

void ArpeggiatorProcessor::processBlockBypassed (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    buffer.clear();
    midi.clear();
    engine.clearHeld();
    emit (events.data(), engine.flush (events.data()), midi, 0);
    currentStep.store (-1);
    heldNotes.store (0);
}

AudioProcessorEditor* ArpeggiatorProcessor::createEditor() { return new ArpeggiatorEditor (*this); }

void ArpeggiatorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("theme", uiTheme.load(), nullptr);
    state.setProperty ("uiW", uiWidth.load(), nullptr);
    state.setProperty ("uiH", uiHeight.load(), nullptr);
    StringArray pattern;
    for (int i = 0; i < arp::kMaxSteps; ++i)
        pattern.add (String (getStepOn (i) ? 1 : 0) + ":" + String (getStepPitch (i)) + ":" + String (getStepVelocity (i)));
    state.setProperty ("pattern", pattern.joinIntoString (","), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void ArpeggiatorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = ValueTree::fromXml (*xml);
    uiTheme.store ((int) state.getProperty ("theme", 0));
    uiWidth.store (jlimit (380, 2280, (int) state.getProperty ("uiW", 760)));
    uiHeight.store (jlimit (280, 1680, (int) state.getProperty ("uiH", 560)));
    resetPattern();
    const auto cells = StringArray::fromTokens (state.getProperty ("pattern", "").toString(), ",", "");
    for (int i = 0; i < jmin (cells.size(), arp::kMaxSteps); ++i)
    {
        const auto parts = StringArray::fromTokens (cells[i], ":", "");
        if (parts.size() != 3) continue;
        setStepOn (i, parts[0].getIntValue() != 0);
        setStepPitch (i, parts[1].getIntValue());
        setStepVelocity (i, parts[2].getIntValue());
    }
    apvts.replaceState (state);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ArpeggiatorProcessor(); }
