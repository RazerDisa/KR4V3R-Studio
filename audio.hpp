#pragma once
#include <array>
#include <algorithm>
#include <cstddef>

namespace studio {
struct Stereo { float left{}, right{}; };
enum Bus { Headphones, Live, Recording, BusCount };
using Levels = std::array<float, BusCount>;
using Outputs = std::array<Stereo*, BusCount>;
inline constexpr Levels music{.15f, .60f, 0.f};
inline constexpr Levels alerts{.25f, .80f, 0.f};

// One strip per source, owned by the audio thread. Pass a control
// snapshot at each block boundary. Zero output buffers once per block.
// Inputs and outputs are disjoint, equally sized and time-aligned.
class Strip {
    Levels current;
public:
    explicit Strip(Levels initial = {}) : current(initial) {}
    void mix(const Stereo* input, Outputs out, std::size_t frames,
             Levels target) noexcept {
        if (!frames) return;
        for (int b = 0; b < BusCount; ++b) {
            const float end = std::clamp(target[b], 0.f, 1.f);
            const float step = (end - current[b]) / static_cast<float>(frames);
            for (std::size_t i = 0; i < frames; ++i) {
                const float gain = i+1 == frames ? end : current[b] + step * (i+1);
                out[b][i].left += input[i].left * gain;
                out[b][i].right += input[i].right * gain;
            }
            current[b] = end;
        }
    }
};

// Apply only after all strips have contributed.
inline void finish(Outputs out, std::size_t frames) noexcept {
    for (auto bus : out)
        for (std::size_t i = 0; i < frames; ++i) {
            bus[i].left = std::clamp(bus[i].left, -1.f, 1.f);
            bus[i].right = std::clamp(bus[i].right, -1.f, 1.f);
        }
}
}
