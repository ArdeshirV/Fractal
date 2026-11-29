#include "palette.h"
#include <algorithm>

namespace {
constexpr double kPi = 3.14159265358979323846;

inline std::uint32_t pack(double r, double g, double b) noexcept
{
    auto channel = [](double v) noexcept {
        const double c = std::clamp(v, 0.0, 1.0) * 255.0 + 0.5;
        return static_cast<std::uint32_t>(c);
    };
    return 0xFF000000u | (channel(r) << 16) | (channel(g) << 8) | channel(b);
}

std::uint32_t shade(double t, int palette) noexcept
{
    auto wave = [](double o) noexcept { return 0.5 + 0.5 * std::cos(2.0 * kPi * o); };
    switch (((palette % 4) + 4) % 4) {
    case 0:  return pack(wave(t + 0.00), wave(t + 0.10), wave(t + 0.20));
    case 1:  return pack(wave(t + 0.00), wave(t + 0.33), wave(t + 0.67));
    case 2: {
        const double f = 1.0 - std::fabs(2.0 * t - 1.0);
        return pack(f * 2.2, f * f, f * f * f * 0.3);
    }
    default: {
        const double v = wave(t);
        return pack(v, v, v);
    }
    }
}
} // namespace

void PaletteLut::build(int palette)
{
    for (int i = 0; i < kSize; ++i)
        m_lut[static_cast<std::size_t>(i)] = shade(double(i) / kSize, palette);
}
