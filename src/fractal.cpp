#include "fractal.h"
#include "palette.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
  #define FRACTAL_RESTRICT __restrict__
#elif defined(_MSC_VER)
  #define FRACTAL_RESTRICT __restrict
#else
  #define FRACTAL_RESTRICT
#endif

namespace {

// Escape radius squared.  Values well above 4 keep the smooth-colouring term
// accurate; 1e4 matches the original viewer.
constexpr double kEscape2 = 1e4;

// ---------------------------------------------------------------------------
// Per-fractal escape-time kernels
// ---------------------------------------------------------------------------
// The type is a compile-time parameter so the inner loop is branch free: GCC and
// Clang can unroll it and vectorise the independent pixels of a row.

template <FractalType T>
inline double escapeKernel(double x, double y, double jr, double ji,
                           int maxIter, double lnLogBase) noexcept
{
    static_assert(T != FractalType::Newton, "Newton is handled by its own kernel");

    double cr = x, ci = y, zr = 0.0, zi = 0.0;
    if constexpr (T == FractalType::Julia) { cr = jr; ci = ji; zr = x; zi = y; }

    // Exact interior tests for the Mandelbrot set: skip the two largest bulbs
    // instead of iterating them to maxIter.  This is the single biggest win when
    // the whole set is on screen.
    if constexpr (T == FractalType::Mandelbrot) {
        const double ci2 = ci * ci;
        const double xm = cr - 0.25;
        const double q = xm * xm + ci2;
        if (q * (q + xm) <= 0.25 * ci2) return -1.0;         // main cardioid
        const double xp = cr + 1.0;
        if (xp * xp + ci2 <= 0.0625) return -1.0;            // period-2 bulb
    }

    double r2 = zr * zr + zi * zi;
    for (int i = 0; i < maxIter; ++i) {
        double nr, ni;
        if constexpr (T == FractalType::BurningShip) {
            const double ar = std::fabs(zr), ai = std::fabs(zi);
            nr = ar * ar - ai * ai + cr;
            ni = 2.0 * ar * ai + ci;
        } else if constexpr (T == FractalType::Tricorn) {
            nr = zr * zr - zi * zi + cr;
            ni = -2.0 * zr * zi + ci;
        } else if constexpr (T == FractalType::Multibrot3) {
            const double zr2 = zr * zr, zi2 = zi * zi;       // z^3 = z*(z^2)
            nr = zr * (zr2 - 3.0 * zi2) + cr;
            ni = zi * (3.0 * zr2 - zi2) + ci;
        } else {                                             // Mandelbrot, Julia
            nr = zr * zr - zi * zi + cr;
            ni = 2.0 * zr * zi + ci;
        }
        zr = nr;
        zi = ni;
        r2 = zr * zr + zi * zi;
        if (r2 > kEscape2)
            return double(i + 1) + 1.0 - std::log(0.5 * std::log(r2)) / lnLogBase;
    }
    return -1.0;                                             // inside the set
}

// Newton's method on z^3 - 1, coloured by whichever root is reached.  Written
// with plain doubles: std::complex overhead is measurable at this density.
inline std::uint32_t newtonShade(double x, double y, int maxIter) noexcept
{
    constexpr double rootR[3] = {1.0, -0.5, -0.5};
    constexpr double rootI[3] = {0.0, 0.8660254037844386, -0.8660254037844386};
    constexpr double tintR[3] = {0.95, 0.30, 0.30};
    constexpr double tintG[3] = {0.35, 0.80, 0.50};
    constexpr double tintB[3] = {0.30, 0.45, 0.95};

    double zr = x, zi = y;
    const int limit = std::min(maxIter, 200);
    for (int i = 0; i < limit; ++i) {
        const double zr2 = zr * zr - zi * zi;
        const double zi2 = 2.0 * zr * zi;
        const double n2 = zr2 * zr2 + zi2 * zi2;
        if (n2 < 1e-18) return 0xFF000000u;

        const double invR = zr2 / n2, invI = -zi2 / n2;      // 1 / z^2
        zr = (2.0 * zr + invR) * (1.0 / 3.0);
        zi = (2.0 * zi + invI) * (1.0 / 3.0);

        for (int k = 0; k < 3; ++k) {
            const double dr = zr - rootR[k], di = zi - rootI[k];
            if (dr * dr + di * di < 1e-12) {
                const double s = 0.30 + 0.70 * std::exp(-0.12 * i);
                const std::uint32_t r = std::uint32_t(std::min(1.0, tintR[k] * s) * 255.0 + 0.5);
                const std::uint32_t g = std::uint32_t(std::min(1.0, tintG[k] * s) * 255.0 + 0.5);
                const std::uint32_t b = std::uint32_t(std::min(1.0, tintB[k] * s) * 255.0 + 0.5);
                return 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        }
    }
    return 0xFF000000u;
}

// ---------------------------------------------------------------------------
// Row scheduling
// ---------------------------------------------------------------------------

struct RowJob {
    const Params* p;
    int w, h, maxIter;
    std::uint32_t* FRACTAL_RESTRICT out;
    double x0, dx;              // pixel 0 centre, complex delta per pixel
    double y0, dy;              // row 0 centre, complex delta per row
    double lnBase;              // log(2) or log(3) for smooth colouring
    const PaletteLut* lut;
};

template <FractalType T>
void renderRows(const RowJob& j, int rowBegin, int rowEnd) noexcept
{
    const double jr = j.p->jr, ji = j.p->ji;
    const int w = j.w;
    for (int py = rowBegin; py < rowEnd; ++py) {
        const double screenY = j.y0 - py * j.dy;
        const double y = (T == FractalType::BurningShip) ? -screenY : screenY;
        std::uint32_t* FRACTAL_RESTRICT row = j.out + std::size_t(py) * w;
        double x = j.x0;
        for (int px = 0; px < w; ++px, x += j.dx) {
            const double v = escapeKernel<T>(x, y, jr, ji, j.maxIter, j.lnBase);
            row[px] = (v < 0.0) ? 0xFF000000u : j.lut->sample(v * 0.035);
        }
    }
}

void renderNewtonRows(const RowJob& j, int rowBegin, int rowEnd) noexcept
{
    const int w = j.w;
    for (int py = rowBegin; py < rowEnd; ++py) {
        const double y = j.y0 - py * j.dy;
        std::uint32_t* FRACTAL_RESTRICT row = j.out + std::size_t(py) * w;
        double x = j.x0;
        for (int px = 0; px < w; ++px, x += j.dx)
            row[px] = newtonShade(x, y, j.maxIter);
    }
}

// Work-stealing over row chunks: one atomic per chunk instead of one per row,
// which keeps large frames from serialising on the counter.
template <FractalType T>
void renderParallel(const RowJob& job, int threads)
{
    const int h = job.h;
    const int chunk = std::max(1, h / (threads * 8));
    std::atomic<int> next{0};

    auto worker = [&]() noexcept {
        for (;;) {
            const int begin = next.fetch_add(chunk, std::memory_order_relaxed);
            if (begin >= h) return;
            const int end = std::min(h, begin + chunk);
            if constexpr (T == FractalType::Newton) renderNewtonRows(job, begin, end);
            else                                    renderRows<T>(job, begin, end);
        }
    };

    if (threads <= 1) { worker(); return; }

    std::vector<std::thread> pool;
    pool.reserve(std::size_t(threads - 1));
    for (int i = 1; i < threads; ++i) pool.emplace_back(worker);
    worker();
    for (auto& t : pool) t.join();
}

} // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

const char* fractalName(FractalType t) noexcept
{
    switch (t) {
    case FractalType::Mandelbrot:  return "Mandelbrot";
    case FractalType::Julia:       return "Julia";
    case FractalType::BurningShip: return "Burning Ship";
    case FractalType::Tricorn:     return "Tricorn";
    case FractalType::Multibrot3:  return "Multibrot (z^3)";
    case FractalType::Newton:      return "Newton (z^3-1)";
    }
    return "Mandelbrot";
}

bool fractalFromName(const char* name, FractalType& out) noexcept
{
    static constexpr struct { const char* name; FractalType type; } kNames[] = {
        {"mandelbrot", FractalType::Mandelbrot},
        {"julia",      FractalType::Julia},
        {"ship",       FractalType::BurningShip},
        {"burningship", FractalType::BurningShip},
        {"tricorn",    FractalType::Tricorn},
        {"multibrot",  FractalType::Multibrot3},
        {"newton",     FractalType::Newton},
    };
    if (!name) return false;
    for (const auto& e : kNames) {
        if (std::strcmp(name, e.name) == 0) { out = e.type; return true; }
    }
    return false;
}

Params defaultParams(FractalType t) noexcept
{
    Params p;
    p.type = t;
    switch (t) {
    case FractalType::Julia:       p.cx = 0;    p.cy = 0;   p.scale = 3.2; break;
    case FractalType::BurningShip: p.cx = -0.4; p.cy = 0.8; p.scale = 4.2; break;
    case FractalType::Tricorn:     p.cx = -0.3; p.cy = 0;   p.scale = 3.8; break;
    case FractalType::Multibrot3:  p.cx = 0;    p.cy = 0;   p.scale = 3.2; break;
    case FractalType::Newton:      p.cx = 0;    p.cy = 0;   p.scale = 3.0; break;
    default:                       p.cx = -0.5; p.cy = 0;   p.scale = 3.5; break;
    }
    return p;
}

int effectiveIterations(const Params& p) noexcept
{
    const double zoom = std::log2(3.5 / std::max(p.scale, 1e-300));
    return p.maxIter + int(60.0 * std::max(0.0, zoom));
}

void renderFractal(const Params& p, int w, int h, std::uint32_t* out, int threads)
{
    if (w <= 0 || h <= 0 || !out) return;

    const int maxIter = effectiveIterations(p);
    const PaletteLut lut(p.palette);

    const double dx = p.scale / w;                 // square pixels
    const RowJob job{
        &p, w, h, maxIter, out,
        p.cx - 0.5 * p.scale, dx,                  // x0, dx
        p.cy + 0.5 * h * dx, dx,                   // y0, dy
        std::log(p.type == FractalType::Multibrot3 ? 3.0 : 2.0),
        &lut
    };

    int n = threads > 0 ? threads : int(std::max(1u, std::thread::hardware_concurrency()));
    n = std::min(n, std::max(1, h));

    switch (p.type) {
    case FractalType::Mandelbrot:  renderParallel<FractalType::Mandelbrot>(job, n); break;
    case FractalType::Julia:       renderParallel<FractalType::Julia>(job, n); break;
    case FractalType::BurningShip: renderParallel<FractalType::BurningShip>(job, n); break;
    case FractalType::Tricorn:     renderParallel<FractalType::Tricorn>(job, n); break;
    case FractalType::Multibrot3:  renderParallel<FractalType::Multibrot3>(job, n); break;
    case FractalType::Newton:      renderParallel<FractalType::Newton>(job, n); break;
    }
}
