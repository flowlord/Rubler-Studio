#pragma once
#include "Engine.h"

namespace rubler
{
class Preview
{
    struct Voice
    {
        int key = -1, ch = 1;
        bool fading = false, drum = false;
        float gain = 0, amp = 0, age = 0;
        double phase = 0, delta = 0;
    };
    std::array<Voice, 32> voices {};
    std::array<float, 17> bends {};
    unsigned seed = 1243;
    float dt = 1.f / 48000;
public:
    void reset(double rate)
    {
        voices.fill({});
        bends.fill(1);
        dt = float(1 / rate);
    }
    void event(const Event& e, int range)
    {
        if (e.type == Type::bend)
            bends[size_t(e.channel)] = std::exp2((e.value - 8192) * range / 98304.f);
        if (e.type == Type::off)
            for (auto& v : voices)
                if (v.key == e.key && v.ch == e.channel && v.drum == e.drum) v.fading = true;
        if (e.type != Type::on) return;
        auto& v = *std::min_element(voices.begin(), voices.end(), [](const Voice& a, const Voice& b)
        {
            if ((a.key < 0) != (b.key < 0)) return a.key < 0;
            if (a.fading != b.fading) return a.fading;
            return a.amp < b.amp;
        });
        v = {};
        v.key = e.key; v.ch = e.channel; v.drum = e.drum;
        v.gain = 0.26f * e.value / 127.f;
        v.delta = 440 * std::exp2((v.key - 69) / 12.) * dt;
    }
    float render(int preset)
    {
        float total = 0;
        for (auto& v : voices)
        {
            if (v.key < 0) continue;
            v.age += dt;
            const auto pitch = float(v.phase * 6.28318530718);
            float wave = std::sin(pitch);
            if (v.drum)
            {
                seed = 1664525u * seed + 1013904223u;
                const float noise = (seed >> 8) * (1.f / 8388608.f) - 1.f;
                const bool kick = v.key <= 36;
                const bool hat = v.key == 42 || v.key == 44 || v.key == 46 || v.key > 50;
                const float hz = kick ? 49.f + 126.f * std::exp(-v.age * 44) : 180.f;
                v.phase += hz * dt;
                wave = hat ? noise : kick ? wave : 0.45f * wave + 0.8f * noise;
                v.amp = std::exp(-v.age * (hat ? (v.key == 46 ? 12 : 46) : 17));
                if (v.amp < 0.001f) v.key = -1;
            }
            else
            {
                v.phase += v.delta * bends[size_t(v.ch)];
                v.phase -= std::floor(v.phase);
                const float attack = preset == 2 ? 19.f : 420.f;
                v.amp += ((v.fading ? 0.f : 1.f) - v.amp) * std::min(1.f, dt * (v.fading ? 62.f : attack));
                if (v.fading && v.amp < 0.0005f) v.key = -1;
                if (preset == 0)
                    wave = (wave + 0.29f * std::sin(2 * pitch) + 0.11f * std::sin(3 * pitch))
                         * (0.36f + 0.64f * std::exp(-v.age * 5));
                if (preset == 2)
                    wave = 0.7f * wave + 0.22f * std::sin(2 * pitch + std::sin(4.5f * v.age))
                         + 0.13f * std::sin(3 * pitch);
                if (preset == 3) wave = std::tanh(2.4f * wave + 0.5f * std::sin(2 * pitch));
            }
            total += v.amp * v.gain * wave;
        }
        return total / (1 + std::abs(total));
    }
};
} // namespace rubler
