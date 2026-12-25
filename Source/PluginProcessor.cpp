#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout DrumLooperProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "bpm", 1 }, "Tempo",
                                                       NormalisableRange<float> (40.0f, 300.0f, 0.1f), 120.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master",
                                                       NormalisableRange<float> (0.0f, 1.5f, 0.01f), 0.8f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "play", 1 }, "Afspelen", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "follow", 1 }, "Volg DAW", false));

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto n = String (ch + 1);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "vol" + n, 1 }, "Volume " + n,
                                                           NormalisableRange<float> (0.0f, 1.5f, 0.01f), 0.8f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "pan" + n, 1 }, "Pan " + n,
                                                           NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "mute" + n, 1 }, "Mute " + n, false));
    }
    return layout;
}

DrumLooperProcessor::DrumLooperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    formatManager.registerBasicFormats();

    bpmParam    = apvts.getRawParameterValue ("bpm");
    masterParam = apvts.getRawParameterValue ("master");
    playParam   = apvts.getRawParameterValue ("play");
    followParam = apvts.getRawParameterValue ("follow");

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto n = juce::String (ch + 1);
        volParams[(size_t) ch]  = apvts.getRawParameterValue ("vol" + n);
        panParams[(size_t) ch]  = apvts.getRawParameterValue ("pan" + n);
        muteParams[(size_t) ch] = apvts.getRawParameterValue ("mute" + n);
        pattern[(size_t) ch].store (0);
        previewRequest[(size_t) ch].store (false);
    }

    // Standaardgeluiden: kanaal 1-6 = kick, snare, hi-hat, tom hoog, tom midden, tom laag
    for (int ch = 0; ch < juce::jmin (numChannels, BuiltInDrums::count); ++ch)
        loadBuiltIn (ch, ch);

    // Een simpel startpatroon: kick, snare, hihat
    for (int s = 0; s < numSteps; s += 4) setStep (0, s, true);
    setStep (1, 4, true);
    setStep (1, 12, true);
    for (int s = 0; s < numSteps; s += 2) setStep (2, s, true);
}

bool DrumLooperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DrumLooperProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    samplesToNextStep = 0.0;
    stepIndex = 0;
    wasPlaying = false;
    currentStepDisplay.store (-1);
}

// ---------------------------------------------------------------- samples

bool DrumLooperProcessor::loadSample (int ch, const juce::File& file)
{
    if (ch < 0 || ch >= numChannels)
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    // maximaal 30 seconden per sample
    const auto maxLen = (juce::int64) (reader->sampleRate * 30.0);
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    const int numCh = (int) juce::jmin ((unsigned int) 2, reader->numChannels);

    juce::AudioBuffer<float> temp (numCh, len);
    reader->read (&temp, 0, len, 0, true, numCh > 1);

    const juce::ScopedLock sl (sampleLock);
    auto& c = channels[(size_t) ch];
    c.buffer = std::move (temp);
    c.fileSampleRate = reader->sampleRate;
    c.path = file.getFullPathName();
    c.name = file.getFileNameWithoutExtension();
    c.playing = false;
    return true;
}

void DrumLooperProcessor::loadBuiltIn (int ch, int index)
{
    if (ch < 0 || ch >= numChannels || index < 0 || index >= BuiltInDrums::count)
        return;

    auto buf = BuiltInDrums::make (index);

    const juce::ScopedLock sl (sampleLock);
    auto& c = channels[(size_t) ch];
    c.buffer = std::move (buf);
    c.fileSampleRate = BuiltInDrums::sampleRate;
    c.path = juce::String ("builtin:") + BuiltInDrums::id (index);
    c.name = juce::String (BuiltInDrums::displayName (index)) + " (ingebouwd)";
    c.playing = false;
}

void DrumLooperProcessor::clearSample (int ch)
{
    if (ch < 0 || ch >= numChannels)
        return;

    const juce::ScopedLock sl (sampleLock);
    auto& c = channels[(size_t) ch];
    c.buffer.setSize (0, 0);
    c.path = {};
    c.name = {};
    c.playing = false;
}

juce::String DrumLooperProcessor::getSampleName (int ch) const
{
    const juce::ScopedLock sl (sampleLock);
    return channels[(size_t) ch].name;
}

// ---------------------------------------------------------------- audio

void DrumLooperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    float* outL = buffer.getWritePointer (0);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    // Afspelen: eigen knop, of (optioneel) meelopen met de transportknop van de DAW.
    // Het tempo is altijd het eigen tempo.
    bool shouldPlay = playParam->load() > 0.5f;
    if (followParam->load() > 0.5f)
    {
        shouldPlay = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                shouldPlay = pos->getIsPlaying();
    }

    if (shouldPlay && ! wasPlaying)
    {
        stepIndex = 0;
        samplesToNextStep = 0.0;
    }
    if (! shouldPlay && wasPlaying)
        currentStepDisplay.store (-1);
    wasPlaying = shouldPlay;

    // parameters per blok
    float gainL[numChannels], gainR[numChannels];
    bool muted[numChannels];
    for (int ch = 0; ch < numChannels; ++ch)
    {
        const float vol = volParams[(size_t) ch]->load();
        const float pan = panParams[(size_t) ch]->load();
        const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        muted[ch] = muteParams[(size_t) ch]->load() > 0.5f;
        gainL[ch] = muted[ch] ? 0.0f : std::cos (angle) * 1.4142f * vol;
        gainR[ch] = muted[ch] ? 0.0f : std::sin (angle) * 1.4142f * vol;
    }
    const float master = masterParam->load();
    const double bpm = juce::jmax (20.0, (double) bpmParam->load());
    const double samplesPerStep = currentSampleRate * 60.0 / bpm / 4.0;   // 16e noot

    // Als de UI net een sample laadt, slaan we dit blok het afspelen van samples over (zeldzaam).
    const juce::ScopedTryLock lock (sampleLock);
    const bool canPlay = lock.isLocked();

    auto trigger = [&] (int ch, float velocity, bool ignoreMute)
    {
        auto& c = channels[(size_t) ch];
        if ((muted[ch] && ! ignoreMute) || c.buffer.getNumSamples() < 2)
            return;
        c.pos = 0.0;
        c.velocity = velocity;
        c.playing = true;
    };

    if (canPlay)
        for (int ch = 0; ch < numChannels; ++ch)
            if (previewRequest[(size_t) ch].exchange (false))
                trigger (ch, 1.0f, true);

    auto midiIt = midi.begin();

    for (int i = 0; i < numSamples; ++i)
    {
        // MIDI-noten C1..A1 spelen de 10 kanalen live
        while (midiIt != midi.end() && (*midiIt).samplePosition <= i)
        {
            const auto msg = (*midiIt).getMessage();
            if (msg.isNoteOn() && canPlay)
            {
                const int ch = msg.getNoteNumber() - firstMidiNote;
                if (ch >= 0 && ch < numChannels)
                    trigger (ch, msg.getFloatVelocity(), true);
            }
            ++midiIt;
        }

        // sequencer
        if (shouldPlay)
        {
            if (samplesToNextStep <= 0.0)
            {
                if (canPlay)
                    for (int ch = 0; ch < numChannels; ++ch)
                        if (getStep (ch, stepIndex))
                            trigger (ch, 1.0f, false);

                currentStepDisplay.store (stepIndex);
                stepIndex = (stepIndex + 1) % numSteps;
                samplesToNextStep += samplesPerStep;
            }
            samplesToNextStep -= 1.0;
        }

        // voices renderen
        float l = 0.0f, r = 0.0f;
        if (canPlay)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& c = channels[(size_t) ch];
                if (! c.playing)
                    continue;

                const int len = c.buffer.getNumSamples();
                const int idx = (int) c.pos;
                if (idx >= len - 1)
                {
                    c.playing = false;
                    continue;
                }

                const float frac = (float) (c.pos - idx);
                const float* d0 = c.buffer.getReadPointer (0);
                const float* d1 = c.buffer.getNumChannels() > 1 ? c.buffer.getReadPointer (1) : d0;
                const float sL = d0[idx] + frac * (d0[idx + 1] - d0[idx]);
                const float sR = d1[idx] + frac * (d1[idx + 1] - d1[idx]);

                l += sL * gainL[ch] * c.velocity;
                r += sR * gainR[ch] * c.velocity;
                c.pos += c.fileSampleRate / currentSampleRate;
            }
        }

        if (outR != nullptr)
        {
            outL[i] = l * master;
            outR[i] = r * master;
        }
        else
        {
            outL[i] = 0.5f * (l + r) * master;
        }
    }

    midi.clear();
}

// ---------------------------------------------------------------- state

void DrumLooperProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());

    auto* seq = xml->createNewChildElement ("SEQUENCE");
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* c = seq->createNewChildElement ("CH");
        c->setAttribute ("index", ch);
        c->setAttribute ("pattern", (int) pattern[(size_t) ch].load());
        {
            const juce::ScopedLock sl (sampleLock);
            c->setAttribute ("path", channels[(size_t) ch].path);
        }
    }
    copyXmlToBinary (*xml, destData);
}

void DrumLooperProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr)
        return;

    if (auto* seq = xml->getChildByName ("SEQUENCE"))
    {
        for (auto* c : seq->getChildWithTagNameIterator ("CH"))
        {
            const int ch = c->getIntAttribute ("index", -1);
            if (ch < 0 || ch >= numChannels)
                continue;

            pattern[(size_t) ch].store ((uint32_t) c->getIntAttribute ("pattern", 0));

            const auto path = c->getStringAttribute ("path");
            if (path.startsWith ("builtin:"))
            {
                loadBuiltIn (ch, BuiltInDrums::indexFromId (path.fromFirstOccurrenceOf (":", false, false)));
            }
            else if (path.isEmpty())
            {
                clearSample (ch);   // kanaal was bewust leeggemaakt
            }
            else
            {
                juce::File f (path);
                if (f.existsAsFile())
                    loadSample (ch, f);
            }
        }
        xml->removeChildElement (seq, true);
    }

    if (xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* DrumLooperProcessor::createEditor()
{
    return new DrumLooperEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrumLooperProcessor();
}
