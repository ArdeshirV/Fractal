// Terminal fractal viewer (24-bit half-block glyphs) and PPM exporter.
// Builds on Linux, macOS, Windows (MSYS2/MinGW), Termux.
#include "fractal.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>
#ifdef _WIN32
  #include <windows.h>
#else
  #include <sys/ioctl.h>
  #include <unistd.h>
#endif

namespace {

void usage()
{
    std::puts(
"Usage: fractals-cli [type] [options]\n"
"Types:   mandelbrot (default) | julia | ship | tricorn | multibrot | newton\n"
"Options: --size WxH      image size in pixels (default: fit terminal)\n"
"         --iter N        base iterations (default 200)\n"
"         --center X Y    centre of the view\n"
"         --scale S       width of the view (smaller = zoom in)\n"
"         --julia R I     Julia constant\n"
"         --palette N     0 classic, 1 rainbow, 2 fire, 3 mono\n"
"         --threads N     worker threads (default: all cores)\n"
"         --ppm FILE      write a PPM image instead of the terminal\n"
"Example: fractals-cli mandelbrot --center -0.745 0.113 --scale 0.01 --iter 400");
}

bool termSize(int& cols, int& rows)
{
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO i;
    if (!GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &i))
        return false;
    cols = i.srWindow.Right  - i.srWindow.Left + 1;
    rows = i.srWindow.Bottom - i.srWindow.Top  + 1;
    return true;
#else
    winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0)
        return false;
    cols = ws.ws_col;
    rows = ws.ws_row;
    return true;
#endif
}

// Write an unsigned value into `p` and return the new write position.  Used to
// assemble ANSI sequences far faster than snprintf per pixel.
char* putUint(char* p, unsigned v)
{
    char tmp[3];
    int n = 0;
    do { tmp[n++] = char('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = tmp[--n];
    return p;
}

// '\xe2\x96\x80' is the upper-half block glyph; the top pixel colours the
// foreground and the bottom pixel colours the background of the same cell, so
// each terminal row paints two image rows.
void appendHalfBlock(std::string& s, std::uint32_t top, std::uint32_t bottom)
{
    char buf[48];
    char* p = buf;
    *p++ = '\x1b'; *p++ = '[';
    *p++ = '3'; *p++ = '8'; *p++ = ';'; *p++ = '2'; *p++ = ';';
    p = putUint(p, (top >> 16) & 255); *p++ = ';';
    p = putUint(p, (top >> 8)  & 255); *p++ = ';';
    p = putUint(p,  top        & 255); *p++ = ';';
    *p++ = '4'; *p++ = '8'; *p++ = ';'; *p++ = '2'; *p++ = ';';
    p = putUint(p, (bottom >> 16) & 255); *p++ = ';';
    p = putUint(p, (bottom >> 8)  & 255); *p++ = ';';
    p = putUint(p,  bottom        & 255); *p++ = 'm';
    *p++ = char(0xE2); *p++ = char(0x96); *p++ = char(0x80);
    s.append(buf, std::size_t(p - buf));
}

const char* needVal(int i, int argc, char** argv, const char* opt)
{
    if (i + 1 >= argc) {
        std::fprintf(stderr, "missing value for %s\n", opt);
        std::exit(2);
    }
    return argv[i + 1];
}

} // namespace

int main(int argc, char** argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    DWORD mode = 0;
    if (GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode))
        SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), mode | 0x0004);   // ANSI colours
#endif

    // Single pass: each option declares how many values it consumes, so values
    // are never mistaken for a fractal name.
    FractalType type = FractalType::Mandelbrot;
    Params p = defaultParams(type);
    int w = 0, h = 0, threads = 0;
    const char* ppmPath = nullptr;

    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];

        if (a == "-h" || a == "--help") {
            usage();
            return 0;
        }

        if (a == "--size") {
            if (i + 1 >= argc || std::sscanf(argv[++i], "%dx%d", &w, &h) != 2) {
                std::fprintf(stderr, "bad --size (expected WxH)\n");
                return 2;
            }
        } else if (a == "--iter") {
            p.maxIter = std::atoi(needVal(i, argc, argv, "--iter")); ++i;
        } else if (a == "--palette") {
            p.palette = std::atoi(needVal(i, argc, argv, "--palette")); ++i;
        } else if (a == "--threads") {
            threads = std::atoi(needVal(i, argc, argv, "--threads")); ++i;
        } else if (a == "--scale") {
            p.scale = std::atof(needVal(i, argc, argv, "--scale")); ++i;
        } else if (a == "--center") {
            if (i + 2 >= argc) { std::fprintf(stderr, "missing X/Y for --center\n"); return 2; }
            p.cx = std::atof(argv[i + 1]);
            p.cy = std::atof(argv[i + 2]);
            i += 2;
        } else if (a == "--julia") {
            if (i + 2 >= argc) { std::fprintf(stderr, "missing R/I for --julia\n"); return 2; }
            p.jr = std::atof(argv[i + 1]);
            p.ji = std::atof(argv[i + 2]);
            i += 2;
        } else if (a == "--ppm") {
            ppmPath = needVal(i, argc, argv, "--ppm"); ++i;
        } else if (a[0] == '-') {
            std::fprintf(stderr, "unknown option %.*s\n", int(a.size()), a.data());
            usage();
            return 2;
        } else {
            // Bare positional: the fractal type.
            if (!fractalFromName(argv[i], type)) {
                std::fprintf(stderr, "unknown fractal type '%s'\n", argv[i]);
                usage();
                return 2;
            }
            p = defaultParams(type);   // refresh defaults if set late
        }
    }

    if (p.maxIter < 1)     p.maxIter = 1;
    if (p.scale   <= 0.0)  p.scale = 3.5;

    if (w <= 0 || h <= 0) {
        if (ppmPath) {
            w = 1280; h = 800;
        } else {
            int c = 80, r = 24;
            termSize(c, r);
            w = c;
            h = 2 * std::max(1, r - 1);
        }
    }

    std::vector<std::uint32_t> img(std::size_t(w) * h);
    renderFractal(p, w, h, img.data(), threads);

    if (ppmPath) {
        FILE* f = std::fopen(ppmPath, "wb");
        if (!f) { std::perror(ppmPath); return 1; }
        std::fprintf(f, "P6\n%d %d\n255\n", w, h);
        for (const std::uint32_t c : img) {
            const unsigned char rgb[3] = {
                static_cast<unsigned char>(c >> 16),
                static_cast<unsigned char>(c >> 8),
                static_cast<unsigned char>(c)
            };
            std::fwrite(rgb, 1, 3, f);
        }
        std::fclose(f);
        std::fprintf(stderr, "wrote %s (%dx%d) %s\n", ppmPath, w, h, fractalName(p.type));
        return 0;
    }

    std::string out;
    out.reserve(std::size_t(w) * 24);
    for (int y = 0; y < h; y += 2) {
        const std::uint32_t* topRow = img.data() + std::size_t(y) * w;
        const std::uint32_t* botRow = img.data() + std::size_t(std::min(y + 1, h - 1)) * w;
        for (int x = 0; x < w; ++x)
            appendHalfBlock(out, topRow[x], botRow[x]);
        out += "\x1b[0m\n";
    }
    std::fwrite(out.data(), 1, out.size(), stdout);
    return 0;
}
