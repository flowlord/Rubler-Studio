#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace rubler
{
inline constexpr const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
inline constexpr const char* scales[] = { "Chromatic", "Major", "Natural minor", "Harmonic minor",
    "Melodic minor", "Major pentatonic", "Minor pentatonic", "Blues", "Dorian", "Phrygian",
    "Lydian", "Mixolydian", "Locrian", "Whole tone", "Custom" };
inline constexpr int masks[] = { 0xfff, 0xab5, 0x5ad, 0x9ad, 0xaad, 0x295, 0x4a9,
    0x4e9, 0x6ad, 0x5ab, 0xad5, 0x6b5, 0x56b, 0x555 };
inline constexpr int customScale = int(std::size(masks));
inline constexpr const char* harmonies[] = { "Single", "Triads", "Sevenths", "Power", "Major", "Minor",
    "Maj 7", "Min 7", "Dom 7", "Sus 2", "Sus 4", "Dim", "Aug", "Octaves", "Custom" };
inline constexpr int customChord = int(std::size(harmonies)) - 1;
inline constexpr int pc(int n) { return (n % 12 + 12) % 12; }
inline int maskFor(int scale, int root, int custom)
{
    if (scale == customScale) return custom > 0 ? (custom & 4095) : 4095;
    const auto m = masks[std::clamp(scale, 0, customScale - 1)];
    return ((m << pc(root)) | (m >> (12 - pc(root)))) & 4095;
}
inline int snap(float pitch, int mask)
{
    int best = int(std::round(pitch));
    if (mask == 0 || (mask & (1 << pc(best)))) return best;
    float distance = 100.f;
    for (int n = int(std::floor(pitch)) - 6; n <= int(std::ceil(pitch)) + 6; ++n)
        if ((mask & (1 << pc(n))) && std::abs(n - pitch) < distance)
        {
            best = n;
            distance = std::abs(n - pitch);
        }
    return best;
}
struct Chord
{
    std::array<int, 6> notes {};
    int count = 0;
    void add(int n)
    {
        if (n >= 0 && n < 128 && count < int(notes.size())
            && std::find(notes.begin(), notes.begin() + count, n) == notes.begin() + count)
            notes[size_t(count++)] = n;
    }
};
inline Chord makeChord(int base, int kind, int mask, int inversion, bool open, int custom)
{
    Chord chord;
    if (kind == 1 || kind == 2)
    {
        int degree = 0;
        for (int n = base; n <= base + 36 && chord.count < kind + 2; ++n)
            if ((mask & (1 << pc(n))) && (degree++ % 2 == 0)) chord.add(n);
    }
    else
    {
        static constexpr int intervals[] = {1, 0, 0, 0x081, 0x091, 0x089, 0x891, 0x489,
                                            0x491, 0x085, 0x0a1, 0x049, 0x111, 0x1001};
        const int bits = kind == customChord ? custom : intervals[std::clamp(kind, 0, customChord - 1)];
        for (int i = 0; i <= 12; ++i) if (bits & (1 << i)) chord.add(base + i);
    }
    if (chord.count > 1)
    {
        for (int i = 0; i < std::min(inversion, chord.count - 1); ++i)
        {
            auto& note = chord.notes[size_t(i)];
            while (note <= chord.notes[size_t(chord.count - 1)]) note += 12;
        }
        if (open && chord.count >= 3)
        {
            for (int i = 1; i < chord.count; ++i)
                for (int j = i; j > 0 && chord.notes[size_t(j)] < chord.notes[size_t(j - 1)]; --j)
                    std::swap(chord.notes[size_t(j)], chord.notes[size_t(j - 1)]);
            chord.notes[1] += 12;
        }
    }
    Chord result;
    for (int i = 0; i < chord.count; ++i) result.add(chord.notes[size_t(i)]);
    return result;
}

struct Suggestion { int root, scale; double score; };
inline std::array<Suggestion, 24> suggest(const std::array<int, 12>& histogram)
{
    constexpr double weights[][12] = {
        {6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88},
        {6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17}
    };
    std::array<Suggestion, 24> result {};
    for (int i = 0; i < 24; ++i)
    {
        const int root = i % 12, mode = i / 12;
        double score = 0, norm = 0;
        for (int j = 0; j < 12; ++j)
        {
            const auto v = weights[mode][j] - (mode ? 3.709 : 3.482);
            norm += v * v;
            score += histogram[size_t(pc(j + root))] * v;
        }
        result[size_t(i)] = { root, mode + 1, score / std::sqrt(norm) };
    }
    std::stable_sort(result.begin(), result.end(), [](auto a, auto b) { return a.score > b.score; });
    return result;
}
struct Mapping { int cc = -1, low = 0, high = 127; };
struct Settings
{
    float gate = -46, gain = 0, stick = 0.32f, sensitivity = 0.5f;
    int root = 0, scale = 0, custom = 4095, octave = 0, bend = 0, range = 2;
    int harmony = 0, inversion = 0, channel = 1, chordChannel = 2, drumChannel = 10;
    bool pitch = true, triggers = false, open = false, separate = false, fixed = false;
    int low = 36, high = 84;
    std::array<int, 12> voicings {145,145,137,145,137,145,145,145,145,137,145,73};
    std::array<int, 8> pads {36,38,42,46,39,45,50,51};
    std::array<Mapping,4> maps {};
    int mask() const { return maskFor(scale, root, custom); }
};
} // namespace rubler
