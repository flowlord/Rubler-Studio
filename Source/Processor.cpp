#include "Processor.h"

namespace rubler
{
using namespace juce;
State::ParameterLayout Processor::layout()
{
    State::ParameterLayout list;
    auto number = [&](String id, String label, int low, int high, int initial)
    {
        list.add(std::make_unique<AudioParameterInt>(ParameterID(id, 1), label, low, high, initial));
    };
    auto toggle = [&](String id, String label, bool initial)
    {
        list.add(std::make_unique<AudioParameterBool>(ParameterID(id, 1), label, initial));
    };
    auto options = [&](String id, String label, StringArray items)
    {
        list.add(std::make_unique<AudioParameterChoice>(ParameterID(id, 1), label, items, 0));
    };
    number("gain", "Input gain dB", -18, 30, 0);
    number("gate", "Noise gate dB", -75, -15, -46);
    number("stick", "Stickiness", 0, 100, 32);
    number("sensitivity", "Trigger sensitivity", 0, 100, 52);
    options("root", "Key", StringArray(names, 12));
    options("scale", "Scale", StringArray(scales, int(std::size(scales))));
    number("mask", "Custom scale", 1, 4095, 4095);
    number("octave", "Octave", -3, 3, 0);
    options("bend", "Pitch bend", {"Off","Direct","Anchored"});
    number("range", "Bend range", 1, 24, 2);
    options("harmony", "Chords", StringArray(harmonies, int(std::size(harmonies))));
    number("inversion", "Inversion", 0, 3, 0);
    number("channel", "Pitch channel", 1, 16, 1);
    number("chordChannel", "Chord channel", 1, 16, 2);
    number("drumChannel", "Trigger channel", 1, 16, 10);
    toggle("pitch", "Pitch", true);
    toggle("triggers", "Triggers", false);
    toggle("open", "Spread", false);
    toggle("separate", "Split melody", false);
    toggle("fixed", "Fixed root", false);
    number("low", "Lowest note", 36, 68, 36);
    number("high", "Highest note", 69, 90, 84);
    toggle("audio", "Audio", true);
    toggle("midi", "MIDI out", true);
    number("level", "Output level", 0, 100, 62);
    options("preset", "Sound", {"Keys","Sine","Warm pad","Bass"});
    options("source", "Microphone", {"Left","Right","Mix"});
    toggle("sync", "Follow DAW", false);
    number("tempo", "BPM", 40, 260, 120);
    Settings defaults;
    for (int i = 0; i < 12; ++i)
        number("voice" + String(i), String(names[i]) + " intervals", 1, 8191, defaults.voicings[size_t(i)]);
    for (int i = 0; i < 8; ++i)
        number("pad" + String(i), "Pad " + String(i + 1), 0, 127, defaults.pads[size_t(i)]);
    for (int i = 0; i < 4; ++i)
    {
        String name = StringArray{"AAA", "EEE", "OOO", "ENV"}[i];
        number("cc" + String(i), name + " CC", -1, 119, -1);
        number("min" + String(i), name + " min", 0, 127, 0);
        number("max" + String(i), name + " max", 0, 127, 127);
    }
    return list;
}
Processor::Processor()
    : AudioProcessor(BusesProperties().withInput("Mic", AudioChannelSet::stereo(), true)
                                      .withOutput("Output", AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "Rubler2", layout())
{
    auto get = [&](String key) { return state.getRawParameterValue(key); };
    p.gate = get("gate"); p.gain = get("gain"); p.stick = get("stick"); p.sensitivity = get("sensitivity");
    p.root = get("root"); p.scale = get("scale"); p.custom = get("mask"); p.octave = get("octave");
    p.bend = get("bend"); p.range = get("range"); p.harmony = get("harmony"); p.inversion = get("inversion");
    p.channel = get("channel"); p.chordChannel = get("chordChannel"); p.drumChannel = get("drumChannel");
    p.pitch = get("pitch"); p.triggers = get("triggers"); p.open = get("open"); p.separate = get("separate");
    p.fixed = get("fixed"); p.low = get("low"); p.high = get("high"); p.audio = get("audio"); p.midi = get("midi");
    p.level = get("level"); p.preset = get("preset"); p.source = get("source"); p.sync = get("sync"); p.tempo = get("tempo");
    for (int i = 0; i < 12; ++i) p.voicings[size_t(i)] = get("voice" + String(i));
    for (int i = 0; i < 8; ++i) p.pads[size_t(i)] = get("pad" + String(i));
    for (int i = 0; i < 4; ++i)
    {
        p.cc[size_t(i)] = get("cc" + String(i));
        p.min[size_t(i)] = get("min" + String(i));
        p.max[size_t(i)] = get("max" + String(i));
    }
    take.events.reserve(Take::capacity);
}
Processor::~Processor() { unloadInstrument(); }

Settings Processor::readParameters() const
{
    Settings x;
    x.gate = *p.gate; x.gain = *p.gain; x.stick = *p.stick * 0.01f; x.sensitivity = *p.sensitivity * 0.01f;
    x.root = int(*p.root); x.scale = int(*p.scale); x.custom = int(*p.custom); x.octave = int(*p.octave);
    x.bend = int(*p.bend); x.range = int(*p.range); x.harmony = int(*p.harmony); x.inversion = int(*p.inversion);
    x.channel = int(*p.channel); x.chordChannel = int(*p.chordChannel); x.drumChannel = int(*p.drumChannel);
    x.pitch = *p.pitch > 0; x.triggers = *p.triggers > 0; x.open = *p.open > 0; x.separate = *p.separate > 0;
    x.fixed = *p.fixed > 0; x.low = int(*p.low); x.high = int(*p.high);
    for (size_t i = 0; i < 12; ++i) x.voicings[i] = int(*p.voicings[i]);
    for (size_t i = 0; i < 8; ++i) x.pads[i] = int(*p.pads[i]);
    for (size_t i = 0; i < 4; ++i) x.maps[i] = {int(*p.cc[i]),int(*p.min[i]),int(*p.max[i])};
    return x;
}
void Processor::set(const String& key, float v)
{
    if (auto* param = state.getParameter(key))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1(v));
        param->endChangeGesture();
    }
}

bool Processor::isBusesLayoutSupported(const BusesLayout& b) const
{
    const auto in = b.getMainInputChannelSet(), out = b.getMainOutputChannelSet();
    return (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo())
        && (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo());
}
void Processor::prepareToPlay(double rate, int samples)
{
    const ScopedLock lock(getCallbackLock());
    sr = rate; maxBlock = std::max(32, samples);
    engine.prepare(sr);
    preview.reset(sr);
    instrumentMidi.ensureSize(size_t(maxBlock * 10 + 4096));
    instrumentAudio.setSize(2, maxBlock);
    live = {}; wasRunning = false; prepared = true;
    if (instrument)
    {
        instrument->prepareToPlay(sr, maxBlock);
        setLatencySamples(instrument->getLatencySamples());
    }
}
void Processor::releaseResources()
{
    const ScopedLock lock(getCallbackLock());
    if (instrument && prepared) instrument->releaseResources();
    prepared = false;
    live.recording = false;
}
Snapshot Processor::snapshot()
{
    const ScopedLock lock(getCallbackLock());
    return live;
}
Take Processor::copyTake()
{
    Take result;
    result.events.reserve(Take::capacity);
    const ScopedLock lock(getCallbackLock());
    result = take;
    return result;
}
void Processor::processBlock(AudioBuffer<float>& buffer, MidiBuffer& messages)
{
    ScopedNoDenormals noDenormals;
    messages.clear();
    const int size = buffer.getNumSamples(), channels = buffer.getNumChannels();
    if (!size || !channels || !prepared) { buffer.clear(); return; }
    const auto cfg = readParameters();
    const bool audible = *p.audio > 0, sending = *p.midi > 0;
    const int source = int(*p.source), sound = int(*p.preset);
    const float volume = audible ? float(*p.level) * 0.01f : 0;
    double tempo = *p.tempo;
    bool running = false;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (auto bpm = pos->getBpm()) tempo = std::clamp(*bpm, 20., 500.);
            running = pos->getIsPlaying();
        }
    live.bpm = tempo;
    auto command = capture.exchange(0);
    if (*p.sync > 0 && running != wasRunning) command = running ? 1 : 2;
    wasRunning = running;
    if (command)
    {
        if (command == 1 || command == 3) take.clear(tempo);
        live.recording = command == 1;
    }
    if (clearKey.exchange(false)) live.histogram.fill(0);
    const int cleared = clearPad.exchange(-1);
    if (cleared >= 0 && cleared < 8) engine.trigger.models[size_t(cleared)] = {};
    engine.trigger.train = learn.load();
    const int in = std::min(channels, getTotalNumInputChannels());
    float peak = 0;
    for (int base = 0; base < size; base += maxBlock)
    {
        const int length = std::min(maxBlock, size - base);
        int i = 0;
        instrumentMidi.clear();
        auto emit = [&](Event e)
        {
            MidiMessage message;
            switch (e.type)
            {
                case Type::on: message = MidiMessage::noteOn(e.channel, e.key, uint8(e.value)); break;
                case Type::off: message = MidiMessage::noteOff(e.channel, e.key); break;
                case Type::bend: message = MidiMessage::pitchWheel(e.channel, e.value); break;
                case Type::cc: message = MidiMessage::controllerEvent(e.channel, e.key, e.value); break;
            }
            if (sending || (wasSending && e.type != Type::on))
            {
                messages.addEvent(message, base + i);
                if (e.type == Type::on) ++live.sent;
            }
            if (instrument) instrumentMidi.addEvent(message, i);
            preview.event(e, cfg.range);
            if (live.recording) take.add(e);
            if (e.type == Type::on || e.type == Type::off) live.held[size_t(e.key)] = e.type == Type::on;
            if (e.drum && e.type == Type::on) ++live.hitSerial;
        };
        if (base == 0)
        {
            engine.configure(cfg, emit);
            if (wasSending != sending || stop.exchange(false))
            {
                engine.panic(emit);
                preview.reset(sr);
                live.held.fill(false);
            }
            wasSending = sending;
            int k = audition.exchange(-2);
            if (k >= -1 && k <= 127) engine.auditionKey(k, emit);
            int padIndex = pad.exchange(-1);
            if (padIndex >= 0 && padIndex < 8) engine.playPad(padIndex, 108, emit);
        }
        const float initialVolume = outputGain;
        for (; i < length; ++i)
        {
            const int pos = base + i;
            const auto left = in ? buffer.getSample(0, pos) : 0.f;
            const auto right = in > 1 ? buffer.getSample(1, pos) : left;
            if (engine.sample(source == 0 ? left : source == 1 ? right : (left + right) * 0.5f, emit))
            {
                if (engine.frame.midi >= 0 && engine.frame.clarity >= 0.82f && engine.trigger.train < 0)
                {
                    auto& count = live.histogram[size_t(pc(int(std::round(engine.frame.midi))))];
                    count = std::min(10000000, count + 1);
                }
            }
            if (live.recording) take.end += tempo / (60. * sr);
            const auto v = preview.render(sound);
            if (!instrument)
            {
                outputGain += 0.004f * (volume - outputGain);
                for (int ch = 0; ch < channels; ++ch) buffer.setSample(ch, pos, v * outputGain);
                peak = std::max(peak, std::abs(v * outputGain));
            }
        }
        if (instrument)
        {
            instrumentAudio.setSize(2, length, false, false, true);
            instrumentAudio.clear();
            instrument->processBlock(instrumentAudio, instrumentMidi);
            outputGain = initialVolume;
            for (int j = 0; j < length; ++j)
            {
                outputGain += 0.004f * (volume - outputGain);
                for (int ch = 0; ch < channels; ++ch)
                {
                    float v = instrumentAudio.getSample(std::min(ch, 1), j) * outputGain;
                    v = std::isfinite(v) ? std::clamp(v, -1.f, 1.f) : 0.f;
                    buffer.setSample(ch, base + j, v);
                    peak = std::max(peak, std::abs(v));
                }
            }
        }
    }
    live.rms = engine.meter; live.pitch = engine.frame.midi; live.clarity = engine.frame.clarity;
    live.peak = std::max(live.peak * float(std::exp(-size / (sr * 0.1))), peak);
    live.note = engine.current; live.hit = engine.hit;
    live.events = int(take.events.size()); live.beats = take.end; live.full = take.full;
    if (live.full) live.recording = false;
    live.shape = engine.controls;
    for (size_t j = 0; j < 8; ++j) live.examples[j] = engine.trigger.models[j].samples;
}

bool Processor::loadInstrument(const File& file, String& error)
{
    if (!file.exists() || !file.hasFileExtension("vst3")
        || file.getFileName().containsIgnoreCase("Rubler Studio"))
    {
        error = "Choose a VST3 instrument such as Surge XT.";
        return false;
    }
    VST3PluginFormat format;
    OwnedArray<PluginDescription> types;
    format.findAllTypesForFile(types, file.getFullPathName());
    for (auto* desc : types)
    {
        if (!desc->isInstrument || desc->name.containsIgnoreCase("Rubler Studio")) continue;
        double rate;
        int block;
        {
            const ScopedLock lock(getCallbackLock());
            rate = sr; block = maxBlock;
        }
        auto next = format.createInstanceFromDescription(*desc, rate, block, error);
        if (!next) return false;
        next->disableNonMainBuses();
        if (!next->acceptsMidi() || next->getTotalNumOutputChannels() != 2 || next->getTotalNumInputChannels() > 2)
        {
            error = "Use an instrument with MIDI input and a stereo main bus.";
            return false;
        }
        std::unique_ptr<AudioPluginInstance> previous;
        {
            const ScopedLock lock(getCallbackLock());
            if (prepared) next->prepareToPlay(sr, maxBlock);
            if (savedName == desc->name && savedData.getSize() > 0)
                next->setStateInformation(savedData.getData(), int(savedData.getSize()));
            if (instrument && prepared) instrument->releaseResources();
            previous = std::move(instrument);
            instrument = std::move(next);
            savedName = desc->name;
            savedData.reset();
            setLatencySamples(instrument->getLatencySamples());
            stop = true;
        }
        return true;
    }
    error = "No compatible VST3 instrument found.";
    return false;
}
void Processor::unloadInstrument()
{
    std::unique_ptr<AudioPluginInstance> previous;
    {
        const ScopedLock lock(getCallbackLock());
        if (instrument && prepared) instrument->releaseResources();
        previous = std::move(instrument);
        savedName.clear(); savedData.reset();
        setLatencySamples(0);
        stop = true;
    }
}
String Processor::instrumentName()
{
    const ScopedLock lock(getCallbackLock());
    return instrument ? instrument->getName() : String();
}
String Processor::rememberedName()
{
    const ScopedLock lock(getCallbackLock());
    return instrument ? String() : savedName;
}
AudioProcessorEditor* Processor::instrumentEditor()
{
    if (!instrument) return nullptr;
    if (auto* ed = instrument->createEditorAndMakeActive()) return ed;
    return new GenericAudioProcessorEditor(*instrument);
}
void Processor::getStateInformation(MemoryBlock& dest)
{
    auto xml = state.copyState().createXml();
    if (!xml) return;
    std::array<PadModel, 8> models;
    MemoryBlock data;
    String name;
    {
        const ScopedLock lock(getCallbackLock());
        models = engine.trigger.models;
        name = savedName;
        if (instrument) instrument->getStateInformation(data); else data = savedData;
    }
    for (size_t j = 0; j < models.size(); ++j)
    {
        auto* m = xml->createNewChildElement("Training");
        m->setAttribute("slot", int(j));
        m->setAttribute("samples", models[j].samples);
        for (size_t i = 0; i < 7; ++i) m->setAttribute("band" + String(int(i)), models[j].centroid[i]);
    }
    if (name.isNotEmpty())
    {
        xml->setAttribute("instrument", name);
        xml->setAttribute("data", data.toBase64Encoding());
    }
    copyXmlToBinary(*xml, dest);
}
void Processor::setStateInformation(const void* ptr, int bytes) { restore(ptr, bytes); }
bool Processor::restore(const void* ptr, int bytes)
{
    if (!ptr || bytes < 8 || bytes > 64 * 1024 * 1024) return false;
    auto xml = getXmlFromBinary(ptr, bytes);
    if (!xml || !xml->hasTagName("Rubler2")) return false;
    std::array<PadModel, 8> models {};
    for (auto* m : xml->getChildWithTagNameIterator("Training"))
    {
        const int j = m->getIntAttribute("slot", -1);
        if (j < 0 || j >= 8) return false;
        auto& model = models[size_t(j)];
        model.samples = std::clamp(m->getIntAttribute("samples"), 0, 64);
        for (size_t i = 0; i < 7; ++i)
        {
            double v = m->getDoubleAttribute("band" + String(int(i)));
            if (!std::isfinite(v)) return false;
            model.centroid[i] = float(std::clamp(v, 0., 100.));
        }
    }
    const auto name = xml->getStringAttribute("instrument");
    MemoryBlock data;
    if (xml->hasAttribute("data") && !data.fromBase64Encoding(xml->getStringAttribute("data"))) return false;
    xml->deleteAllChildElementsWithTagName("Training");
    xml->removeAttribute("instrument"); xml->removeAttribute("data");
    auto tree = ValueTree::fromXml(*xml);
    for (auto v : tree)
        if (!v.hasType("PARAM") || !v.hasProperty("value") || !std::isfinite(double(v["value"]))) return false;
    if (!tree.getNumChildren()) return false;
    state.replaceState(tree);
    const ScopedLock lock(getCallbackLock());
    engine.trigger.models = models;
    // A project may contain untrusted paths. Restore only an instrument the user selected.
    if (instrument && savedName == name && data.getSize())
        instrument->setStateInformation(data.getData(), int(data.getSize()));
    else if (!instrument)
    {
        savedName = name;
        savedData = data;
    }
    learn = -1; stop = true;
    return true;
}
} // namespace rubler

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new rubler::Processor; }
