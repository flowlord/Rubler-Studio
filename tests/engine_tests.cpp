#include "Engine.h"
#include <iostream>
#include <random>
#include <vector>
#include <cstdlib>

using namespace rubler;
#define CHECK(v) do { if (!(v)) { std::cerr << "Failed line " << __LINE__ << " " << #v << '\n'; std::exit(1); } } while (0)
int main()
{
    int checks = 0;
    double longest = 0;
    std::mt19937 prng(27);
    std::uniform_real_distribution<float> noise(-1, 1);
    for (double rate : {32000., 44100., 48000., 88200., 96000., 192000.})
    {
        for (int n : {36, 38, 42, 48, 55, 60, 65, 69, 73, 79, 84})
        {
            Engine engine;
            engine.prepare(rate);
            Settings settings;
            std::vector<Event> events;
            auto emit = [&](Event e){ events.push_back(e); };
            engine.configure(settings, emit);
            double onset = 0;
            for (int i = 0; i < int(rate * 0.21); ++i)
            {
                const double w = 6.28318530718 * 440 * std::exp2((n - 69) / 12.) * i / rate;
                engine.sample(float(0.14 * std::sin(w) + 0.045 * std::sin(2 * w) + 0.021 * std::sin(3 * w)
                                  + 0.003 * noise(prng)), emit);
                if (!onset && engine.current == n) onset = 1000 * (i + 1) / rate;
            }
            if (engine.current != n || events.size() != 1) std::cerr << "rate " << rate << " note " << n
                << " got " << engine.current << " events " << events.size() << "\n";
            CHECK(engine.current == n && events.size() == 1);
            CHECK(events[0].key == n && events[0].type == Type::on && onset > 0 && onset < 70);
            longest = std::max(longest, onset);
            for (int i = 0; i < rate * 0.1; ++i) engine.sample(0, emit);
            CHECK(engine.current == -1 && events.size() == 2 && events[1].type == Type::off);
            ++checks;
        }
    }
    std::cout << checks << " pitched inputs, longest onset " << longest << " ms\n";
    for (int k = 0; k < customScale; ++k)
        for (int r = 0; r < 12; ++r)
            for (int n = 30; n <= 94; ++n)
            {
                const int mask = maskFor(k, r, 0);
                CHECK(mask & (1 << r));
                CHECK(mask & (1 << pc(snap(float(n), mask))));
            }
    CHECK(snap(61.7f, 0xab5) == 62);
    auto chord = makeChord(62, 1, 0xab5, 0, false, 0);
    CHECK(chord.count == 3 && chord.notes[1] == 65 && chord.notes[2] == 69);
    CHECK(makeChord(60, 2, 0xab5, 0, false, 0).notes[3] == 71);
    CHECK(makeChord(60, customChord, 0xfff, 0, false, 0x089).notes[1] == 63);
    auto suggested = suggest({20,0,10,0,16,10,0,17,0,8,0,8});
    CHECK(suggested[0].root == 0 && suggested[0].scale == 1);
    Engine e;
    e.prepare(48000);
    Settings s;
    std::vector<Event> events;
    auto emit = [&](Event v) { events.push_back(v); };
    e.configure(s, emit);
    for (int i = 0; i < 48000; ++i) e.sample(noise(prng) * 0.06f, emit);
    CHECK(events.empty());
    s.separate = true; s.harmony = 4;
    e.configure(s, emit);
    e.auditionKey(60, emit);
    CHECK(events.size() == 4 && events[0].channel == 1 && events[1].channel == 2);
    s.channel = 3;
    e.configure(s, emit);
    CHECK(events.size() == 8 && events[4].channel == 1 && events[7].type == Type::off);
    e.playPad(0,90,emit);
    CHECK(events.back().channel == 10 && events.back().key == 36);
    e.panic(emit);
    CHECK(events.back().type == Type::off && events.back().key == 36);
    Transients t;
    t.train = 2;
    Frame f;
    f.features[3] = 0.9f; f.rms = 0.2f;
    for (int j = 0; j < 6; ++j) t.push(f, 0.015f, 0.5f);
    CHECK(t.models[2].samples == 1);
    t.train = -1;
    for (int j = 0; j < 50; ++j) t.push({}, 0.015f, 0.5f);
    int hit = -1;
    for (int j = 0; j < 6; ++j) hit = t.push(f, 0.015f, 0.5f);
    CHECK(hit == 2);
    e.prepare(48000);
    s = {};
    s.bend = 2; s.maps[3] = {11, 0, 100};
    e.configure(s, emit);
    events.clear();
    for (int i = 0; i < 18000; ++i)
        e.sample(0.17f * std::sin(i * 6.2831853f * 450.f / 48000.f), emit);
    CHECK(std::any_of(events.begin(), events.end(), [](auto v){return v.type == Type::bend && v.value > 8200;}));
    CHECK(std::any_of(events.begin(), events.end(), [](auto v){return v.type == Type::cc && v.key == 11 && v.value > 4;}));
    e.panic(emit);
    CHECK(e.current == -1);
    std::cout << "Scales, chords, channels, noise, triggers, pitch bend, CC and panic passed\n";
}
