#pragma once
#include <cstdint>

// Supported escape-time families.  The numeric values are part of the public
// ABI: the QML layer and the CLI both index menus by these values.
enum class FractalType : int {
    Mandelbrot = 0,
    Julia,
    BurningShip,
    Tricorn,
    Multibrot3,
    Newton
};

inline constexpr int kFractalTypeCount = 6;

// View parameters.  All angles are in the complex plane; `scale` is the visible
// width and the screen-up direction maps to +cy.
struct Params {
    FractalType type = FractalType::Mandelbrot;
    double cx = -0.5, cy = 0.0;
    double scale = 3.5;
    int    maxIter = 200;
    int    palette = 0;
    double jr = -0.8, ji = 0.156;
};

Params      defaultParams(FractalType t) noexcept;
const char* fractalName(FractalType t) noexcept;

// Resolves a CLI identifier ("mandelbrot", "ship", ...).  Returns false and
// leaves `out` untouched when the name is unknown.
bool fractalFromName(const char* name, FractalType& out) noexcept;

// Base iterations plus a detail boost proportional to log2(zoom).
int effectiveIterations(const Params& p) noexcept;

// Renders into `out` as 0xFFRRGGBB pixels (matches QImage::Format_RGB32).
// threads <= 0 means "use all cores".  Pixels are square, so height only
// controls how much of the vertical axis is covered.
void renderFractal(const Params& p, int w, int h, uint32_t* out, int threads = 0);
