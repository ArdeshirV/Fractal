#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// Pre-computed colour ramp.  Building the ramp once per render replaces three
// std::cos calls per pixel with a single table lookup.
class PaletteLut {
public:
    static constexpr int kSize = 4096;   // must stay a power of two

    explicit PaletteLut(int palette) : m_lut(kSize) { build(palette); }

    // `t` is a smooth iteration count scaled by the caller; only the fractional
    // part matters because every palette is periodic with period 1.
    std::uint32_t sample(double t) const noexcept
    {
        const double f = t - std::floor(t);
        return m_lut[static_cast<std::size_t>(f * kSize) & std::size_t(kSize - 1)];
    }

private:
    void build(int palette);

    std::vector<std::uint32_t> m_lut;
};
