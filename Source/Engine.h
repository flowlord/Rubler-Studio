#pragma once
#include "Analysis.h"

namespace rubler
{
enum class Type { on, off, bend, cc };
struct Event
{
    Type type;
    int channel, key, value;
    bool drum = false;
};

class Engine
{
    Analysis analysis;
    Settings s;
    struct Playing { int note = -1, ch = 1, remaining = 0; };
    std::array<Playing, 7> active {};
    std::array<Playing, 8> drums {};
    std::array<int, 4> lastCC {};
    int playing = 0, pending = -1, stable = 0, lost = 0, lastWheel = 8192;
    int suppress = 0, audition = 0, auditionNote = -1, ccTick = 0, ignore = 0;
    float threshold = 0.005f, inputGain = 1;
    std::array<float, 13> recent {};
    int filled = 0;
    double rate = 48000;

    template<class Send> void release(Send& send)
    {
        for (int i = 0; i < playing; ++i)
        {
            auto& v = active[size_t(i)];
            send(Event {Type::off, v.ch, v.note, 0});
        }
        playing = 0;
        if (lastWheel != 8192) send(Event {Type::bend, s.channel, 0, 8192});
        lastWheel = 8192;
        current = -1;
        filled = 0;
    }
    template<class Send> void start(int n, int velocity, Send& send)
    {
        release(send);
        current = n;
        auto add = [&](int note, int channel)
        {
            if (note < 0 || note > 127) return;
            for (int j = 0; j < playing; ++j)
                if (active[size_t(j)].ch == channel && active[size_t(j)].note == note) return;
            active[size_t(playing++)] = {note, channel, 0};
            send(Event {Type::on, channel, note, velocity});
        };
        if (s.harmony == 0 || s.separate) add(n, s.channel);
        if (s.harmony != 0)
        {
            int base = s.fixed ? n - pc(n - s.root) : n;
            const auto harmony = makeChord(base, s.harmony, s.mask(), s.inversion, s.open,
                                           s.voicings[size_t(pc(base))]);
            for (int j = 0; j < harmony.count; ++j)
                add(harmony.notes[size_t(j)], s.separate ? s.chordChannel : s.channel);
        }
    }
    template<class Send> void follow(float pitch, Send& send)
    {
        if (pitch < 0)
        {
            stable = 0;
            if (++lost >= 5 + int(s.stick * 9)) { if (playing) release(send); lost = 20; }
            return;
        }
        lost = 0;
        pitch += s.octave * 12;
        std::move(recent.begin()+1, recent.end(), recent.begin());
        recent.back() = pitch;
        filled = std::min(filled+1, 13);
        auto ordered = recent;
        const int length = std::min(filled, 1 + 2 * int(6 * std::sqrt(s.stick)));
        auto middle = ordered.end() - (length+1)/2;
        std::nth_element(ordered.end()-length, middle, ordered.end());
        const auto centre = *middle;
        int n = std::clamp(snap(centre, s.mask()), 0, 127);
        if (current >= 0)
        {
            const float distance = std::abs(pitch - current);
            if ((s.bend == 2 && distance < s.range - 0.03f)
                || std::abs(centre - current) < std::abs(centre - n) + std::min(0.30f, 0.1f + s.stick * 0.68f))
                n = current;
        }
        if (pending != n) { stable = 0; pending = n; }
        if (stable < 100) ++stable;
        // A new syllable needs a fast attack. Within one syllable, wait
        // longer before following slides or a temporary subharmonic.
        int frames = 2 + int(s.stick * 6);
        if (current >= 0)
        {
            const int step = std::abs(n - current);
            frames += int(s.stick * (step >= 11 ? 67 : step == 1 ? 42 : 26));
        }
        // The high-stability end also filters glides at syllable onset.
        frames += int(std::max(0.f, s.stick - 0.50f) * 55);
        if (n != current && stable >= frames)
            start(n, std::clamp(int(38 + std::sqrt(frame.rms) * 157), 25, 124), send);
        if (current >= 0 && s.bend != 0)
        {
            const int wheel = std::clamp(8192 + int((pitch - current) * 8192 / s.range), 0, 16383);
            if (std::abs(wheel - lastWheel) > 20 || (wheel == 8192 && lastWheel != 8192))
            {
                send(Event {Type::bend, s.channel, 0, wheel});
                lastWheel = wheel;
            }
        }
    }
public:
    Frame frame;
    Transients trigger;
    int current = -1, hit = -1;
    float meter = 0;
    std::array<float, 4> controls {};
    void prepare(double sampleRate)
    {
        auto models = trigger.models;
        *this = Engine {};
        trigger.models = models;
        rate = sampleRate;
        analysis.reset(rate);
        lastCC.fill(-1);
    }
    template<class Send> void panic(Send& send)
    {
        release(send);
        for (auto& d : drums)
        {
            if (d.remaining) send(Event { Type::off, d.ch, d.note, 0, true });
            d = {};
        }
        for (size_t i = 0; i < lastCC.size(); ++i)
            if (s.maps[i].cc >= 0 && lastCC[i] > 0) send(Event {Type::cc, s.channel, s.maps[i].cc, 0});
        lastCC.fill(-1);
        pending = auditionNote = -1;
        stable = lost = audition = 0;
        ignore = 42;
    }
    template<class Send> void configure(const Settings& next, Send& send)
    {
        bool remap = false;
        for (size_t i = 0; i < s.maps.size(); ++i) remap |= s.maps[i].cc != next.maps[i].cc;
        if (remap || next.channel != s.channel || next.chordChannel != s.chordChannel || next.drumChannel != s.drumChannel
            || next.pitch != s.pitch || next.triggers != s.triggers || next.octave != s.octave || next.bend != s.bend
            || next.range != s.range || next.mask() != s.mask() || next.harmony != s.harmony || next.root != s.root
            || next.separate != s.separate || next.open != s.open || next.fixed != s.fixed
            || next.inversion != s.inversion || next.voicings != s.voicings || next.pads != s.pads)
        {
            panic(send);
            ignore = 0;
        }
        s = next;
        inputGain = std::pow(10.f, s.gain / 20);
        threshold = std::pow(10.f, s.gate / 20);
    }
    template<class Send> void auditionKey(int note, Send& send)
    {
        if (note < 0)
        {
            if (audition > 0) release(send);
            audition = 0;
            return;
        }
        auditionNote = note;
        audition = int(rate * 0.65);
        start(note, 99, send);
    }
    template<class Send> void playPad(int pad, int velocity, Send& send)
    {
        for (auto& d : drums)
            if (d.remaining && d.note == s.pads[size_t(pad)])
            {
                send(Event {Type::off, d.ch, d.note, 0, true});
                d = {};
            }
        auto& d = drums[size_t(pad)];
        d = {s.pads[size_t(pad)], s.drumChannel, int(rate * 0.085)};
        send(Event {Type::on, d.ch, d.note, velocity, true});
        hit = pad;
    }
    template<class Send> bool sample(float x, Send& send)
    {
        for (auto& d : drums)
            if (d.remaining && --d.remaining == 0) send(Event {Type::off, d.ch, d.note, 0, true});
        if (audition && --audition == 0)
        {
            release(send);
            stable = 0; pending = -1;
        }
        if (!analysis.push(x * inputGain, threshold * (current >= 0 ? 0.72f : 1.f), s.low, s.high, frame)) return false;
        meter = std::max(meter * 0.935f, frame.rms);
        for (size_t i = 0; i < controls.size(); ++i)
            controls[i] += (frame.shape[i] - controls[i]) * (frame.shape[i] > controls[i] ? 0.32f : 0.1f);
        if (ignore > 0) { --ignore; return true; }
        if (++ccTick >= 3)
        {
            ccTick = 0;
            for (size_t i = 0; i < s.maps.size(); ++i)
            {
                const auto& m = s.maps[i];
                if (m.cc < 0) continue;
                const int v = int(std::round(m.low + controls[i] * (m.high - m.low)));
                if (v == lastCC[i]) continue;
                lastCC[i] = v;
                send(Event {Type::cc, s.channel, m.cc, v});
            }
        }
        if (s.triggers || trigger.train >= 0)
        {
            const int pad = trigger.push(frame, threshold, s.sensitivity);
            if (pad >= 0)
            {
                playPad(pad, int(trigger.velocity * 127), send);
                suppress = 11;
            }
        }
        if (suppress) --suppress;
        if (!audition) follow(s.pitch && !suppress && trigger.train < 0 ? frame.midi : -1, send);
        return true;
    }
};
} // namespace rubler
