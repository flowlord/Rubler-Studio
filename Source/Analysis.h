#pragma once
#include "Music.h"

namespace rubler
{
struct Frame
{
    float midi = -1, clarity = 0, rms = 0;
    std::array<float, 4> shape {};
    std::array<float, 7> features {};
};

// All detector timings use the decimated rate. A fixed analysis budget keeps
// 48 kHz and 192 kHz device blocks close in cost.
class Analysis
{
    static constexpr int ringSize = 1024, window = 216, maxLag = 225;
    struct Band
    {
        float a1 = 0, a2 = 0, b = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        void init(double rate, double hz)
        {
            const double w = 6.28318530718 * hz / rate, alpha = std::sin(w) / 3.2;
            b = float(alpha / (1 + alpha));
            a1 = float(2 * std::cos(w) / (1 + alpha));
            a2 = float((alpha - 1) / (1 + alpha));
        }
        float tick(float x)
        {
            float y = b * (x - x2) + a1 * y1 + a2 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            return y;
        }
    };
    float rate = 12000, lowPass = 0, highPass = 0, dc = 0, l1 = 0, l2 = 0;
    int decimation = 4, phase = 0, head = 0, untilNext = 0, hop = 48, crosses = 0;
    float energy = 0;
    std::array<float, ringSize * 2> ring {};
    std::array<float, maxLag + 2> diff {};
    std::array<Band, 6> bands {};
    std::array<float, 6> powers {}, smooth {};

    void detect(Frame& f, int low, int high)
    {
        const auto period = [this](int n) { return rate / (440.f * std::exp2((n - 69) / 12.f)); };
        const int from = std::max(3, int(period(high + 1)));
        const int to = std::min(maxLag, int(std::ceil(period(low - 1))));
        if (from >= to) return;
        const float* end = ring.data() + ringSize + head;
        const float* x = end - window;
        float sum = 0;
        int choice = 0;
        diff[0] = 1;
        for (int lag = 1; lag <= to + 1; ++lag)
        {
            const float* y = x - lag;
            float d = 0;
            for (int i = 0; i < window; ++i)
            {
                const float v = x[i] - y[i];
                d += v * v;
            }
            sum += d;
            diff[size_t(lag)] = (sum > 1e-10f) ? d * lag / sum : 1.f;
            const auto k = size_t(lag - 1);
            if (lag > from && diff[k] < 0.145f && diff[k] <= diff[k - 1] && diff[k] <= diff[k + 1])
            {
                choice = lag - 1;
                break;
            }
        }
        if (!choice) choice = int(std::min_element(diff.begin() + from, diff.begin() + to + 1) - diff.begin());
        const size_t k = size_t(choice);
        float a = diff[k - 1], b = diff[k], c = diff[k + 1];
        f.clarity = std::clamp(1.f - b, 0.f, 1.f);
        if (b > 0.245f) return;
        const float correction = std::clamp(0.5f * (a - c) / std::max(1e-7f, a - 2 * b + c), -0.5f, 0.5f);
        const float pitch = 69 + 12 * std::log2(rate / ((choice + correction) * 440.f));
        if (pitch >= low - 0.5f && pitch <= high + 0.5f) f.midi = pitch;
    }
public:
    void reset(double sampleRate)
    {
        *this = Analysis {};
        decimation = std::max(1, int(std::round(sampleRate / 12000.0)));
        rate = float(sampleRate / decimation);
        hop = untilNext = int(std::round(rate / 250));
        lowPass = float(1 - std::exp(-6.28318530718 * 3950 / sampleRate));
        highPass = float(1 - std::exp(-6.28318530718 * 41 / sampleRate));
        constexpr double centers[] = {160, 340, 620, 980, 1520, 2650};
        for (size_t i = 0; i < bands.size(); ++i) bands[i].init(rate, centers[i]);
    }
    bool push(float input, float threshold, int low, int high, Frame& out)
    {
        float x = std::isfinite(input) ? std::clamp(input, -4.f, 4.f) : 0.f;
        dc += highPass * (x - dc);
        l1 += lowPass * (x - dc - l1);
        l2 += lowPass * (l1 - l2);
        if (++phase < decimation) return false;
        phase = 0;
        if ((l2 > 0) != (ring[size_t(head + ringSize - 1)] > 0)) ++crosses;
        ring[size_t(head)] = ring[size_t(head + ringSize)] = l2;
        head = (head + 1) % ringSize;
        energy += l2 * l2;
        for (size_t i = 0; i < bands.size(); ++i)
        {
            const float y = bands[i].tick(l2);
            powers[i] += y * y;
        }
        if (--untilNext) return false;
        untilNext = hop;
        out = Frame {};
        out.rms = std::sqrt(energy / hop);
        float total = 1.e-10f;
        for (size_t i = 0; i < powers.size(); ++i)
        {
            smooth[i] += 0.25f * (powers[i] - smooth[i]);
            out.features[i] = std::sqrt(powers[i] / (energy + 1.e-10f));
            total += smooth[i];
            powers[i] = 0;
        }
        out.features[6] = float(crosses) / hop;
        crosses = 0; energy = 0;
        if (out.rms >= threshold)
        {
            detect(out, low, high);
            const auto& p = smooth;
            out.shape[0] = std::min(1.f, 2.0f * (p[2] + p[3] * 0.6f) / total);
            out.shape[1] = std::min(1.f, 3.0f * (p[5] + p[4] * 0.3f) / total);
            out.shape[2] = std::min(1.f, 1.65f * (p[1] + p[0] * 0.35f) / total);
            out.shape[3] = std::clamp(std::sqrt(out.rms * 3.4f), 0.f, 1.f);
        }
        return true;
    }
};

struct PadModel
{
    int samples = 0;
    std::array<float, 7> centroid {};
    void learn(const std::array<float, 7>& v)
    {
        samples = std::min(64, samples + 1);
        for (size_t i = 0; i < v.size(); ++i) centroid[i] += (v[i] - centroid[i]) / samples;
    }
};
class Transients
{
    float slow = 0, peak = 0;
    int cooldown = 0, remaining = 0;
    std::array<float, 7> sum {};
public:
    std::array<PadModel, 8> models {};
    int train = -1;
    float velocity = 0;
    int push(const Frame& f, float gate, float sensitivity)
    {
        if (cooldown > 0) --cooldown;
        const bool onset = f.rms > std::max(gate * 1.5f, 0.005f + (1 - sensitivity) * 0.055f)
                        && f.rms > slow * (4.1f - 2.25f * sensitivity);
        slow += (f.rms > slow ? 0.19f : 0.08f) * (f.rms - slow);
        if (!cooldown && onset)
        {
            remaining = 6; cooldown = 21; peak = 0; sum.fill(0);
        }
        if (!remaining) return -1;
        peak = std::max(peak, f.rms);
        for (size_t i = 0; i < sum.size(); ++i) sum[i] += f.features[i] / 6;
        if (--remaining) return -1;
        velocity = std::clamp(std::sqrt(peak * 4.f), 0.18f, 1.f);
        if (train >= 0 && train < 8)
        {
            models[size_t(train)].learn(sum);
            return train;
        }
        float best = 0.11f + 0.25f * sensitivity;
        int hit = -1;
        for (size_t j = 0; j < models.size(); ++j)
        {
            if (!models[j].samples) continue;
            float distance = 0;
            for (size_t i = 0; i < sum.size(); ++i)
            {
                float d = sum[i] - models[j].centroid[i];
                distance += d * d;
            }
            if (distance < best) { hit = int(j); best = distance; }
        }
        return hit;
    }
};
} // namespace rubler
