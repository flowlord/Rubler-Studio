#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

namespace rubler
{
struct Take
{
    static constexpr int ticks = 960;
    struct Point { double beat; Event e; };
    static constexpr int capacity = 65536;
    std::vector<Point> events;
    double end = 0, bpm = 120;
    bool full = false;

    void clear(double tempo)
    {
        events.clear(); end = 0; bpm = tempo; full = false;
    }
    void add(Event e)
    {
        if (int(events.size()) >= capacity) { full = true; return; }
        events.push_back({end, e});
    }
    juce::MidiMessageSequence sequence(bool clean, double grid) const
    {
        juce::MidiMessageSequence track;
        std::array<int, 16 * 128> starts {}, velocities {};
        starts.fill(-1);
        auto finish = [&](int ch, int key, int at)
        {
            const size_t k = size_t((ch - 1) * 128 + key);
            const int start = starts[k];
            starts[k] = -1;
            if (start < 0 || (clean && at - start < int(0.038 * bpm / 60 * ticks))) return;
            const int shift = grid > 0 ? int(std::round(start / (grid * ticks)) * grid * ticks) - start : 0;
            track.addEvent(juce::MidiMessage::noteOn(ch, key, juce::uint8(velocities[k])), start + shift);
            track.addEvent(juce::MidiMessage::noteOff(ch, key), std::max(start + shift + 1, at + shift));
        };
        for (auto point : events)
        {
            const auto& e = point.e;
            int at = int(std::round(point.beat * ticks));
            if (e.type == Type::cc)
                track.addEvent(juce::MidiMessage::controllerEvent(e.channel, e.key, e.value), at);
            if (e.type == Type::bend) track.addEvent(juce::MidiMessage::pitchWheel(e.channel, e.value), at);
            if (e.type == Type::on || e.type == Type::off)
            {
                finish(e.channel, e.key, at);
                if (e.type == Type::on)
                {
                    const auto k = size_t((e.channel - 1) * 128 + e.key);
                    starts[k] = at;
                    velocities[k] = e.value;
                }
            }
        }
        for (int i = 0; i < 16 * 128; ++i)
            if (starts[size_t(i)] >= 0) finish(i / 128 + 1, i % 128, int(std::ceil(end * ticks)));
        track.updateMatchedPairs();
        return track;
    }
    bool write(const juce::File& path, bool clean, double grid) const
    {
        auto seq = sequence(clean, grid);
        if (!seq.getNumEvents()) return false;
        juce::MidiFile midi;
        midi.setTicksPerQuarterNote(ticks);
        juce::MidiMessageSequence withTempo;
        withTempo.addEvent(juce::MidiMessage::tempoMetaEvent(int(60000000 / bpm)));
        withTempo.addSequence(seq, 0);
        midi.addTrack(withTempo);
        juce::TemporaryFile temp(path);
        {
            juce::FileOutputStream stream(temp.getFile());
            if (!stream.openedOk() || !midi.writeTo(stream, 0)) return false;
            stream.flush();
            if (stream.getStatus().failed()) return false;
        }
        return temp.overwriteTargetFileWithTemporary();
    }
};
} // namespace rubler
