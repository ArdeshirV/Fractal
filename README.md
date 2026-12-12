# 🌀 Fractal Explorer

> A high-performance, cross-platform fractal viewer written in modern C++17.
> Explore Mandelbrot, Julia, Burning Ship, Tricorn, Multibrot (z³) and Newton (z³−1)
> with smooth coloring, four palettes and interactive zoom.

![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20Android-blue)
![C++17](https://img.shields.io/badge/C%2B%2B-17-orange)
![Qt 6](https://img.shields.io/badge/Qt-6.5%2B-green)
![License](https://img.shields.io/badge/license-GPLv3-blue)

---

## ✨ Features

- 🎨 **6 fractals** — Mandelbrot, Julia (5 presets), Burning Ship, Tricorn, Multibrot (z³), Newton (z³−1)
- 🌈 **4 palettes** — Classic, Rainbow, Fire, Mono
- 🔍 **Smooth escape-time coloring** with automatic iteration boost as you zoom
- 🖱️ **Interactive** — drag to pan, wheel/pinch/double-tap to zoom
- ⚡ **Optimized engine** — templated branch-free kernels, palette LUT, work-stealing row scheduler, Mandelbrot bulb rejection
- 🖥️ **Two front-ends** — Qt 6 Quick GUI and a dependency-free terminal/PPM CLI
- 📱 **Android** support via Qt
- 📦 **Self-contained installers** — Linux (.deb/.tar.gz), Windows (.exe/.zip), Android (.apk)

---

## 🚀 Quick Start

### CLI (no Qt needed)
```bash
make
./build/native/fractals-cli                      # Mandelbrot sized to your screen
./build/native/fractals-cli julia --palette 2
./build/native/fractals-cli mandelbrot --center -0.745 0.113 --scale 0.01 --iter 400
./build/native/fractals-cli newton --ppm newton.ppm
```

### GUI (Qt ≥ 6.5)
```bash
make gui-linux
./build/cmake-linux/fractals_gui
```
Shortcuts: `Esc` quit · `F11` toggle fullscreen.

---

## 🛠️ Build

All artifacts land under `build/` — nothing pollutes the project root.

| Target | Output | Description |
|---|---|---|
| `make` | `build/native/fractals-cli` | Optimized native CLI |
| `make windows` | `build/windows/fractals-cli.exe` | Windows CLI (MinGW, static) |
| `make gui-linux` | `build/cmake-linux/fractals_gui` | Qt 6 GUI (native) |
| `make gui-windows` | `build/cmake-windows/fractals_gui.exe` | Qt 6 GUI (MinGW cross) |
| `make gui-android` | `build/cmake-android/...apk` | Android APK |
| `make all` | `dist/*` | Build & package everything |
| `make dist` | `dist/<platform>/` | Self-contained bundles |
| `make installer` | `dist/*installer*` | Installers (.deb, .exe, .apk, archives) |
| `make check` | — | Build + render test PPM |
| `make clean` | — | Remove all build dirs |

Knobs: `NATIVE=0/1`, `LTO=0/1`, `ARCH=x86_64|i686`, `QT_PREFIX=...`, `QT_WIN_PREFIX=...`.

---

## 📦 Installers

| Platform | File |
|---|---|
| 🐧 Linux | `dist/fractals-linux-amd64.deb`, `dist/fractals-linux-amd64.tar.gz` |
| 🪟 Windows | `dist/fractals-windows-amd64-installer.exe`, `dist/fractals-windows-amd64.zip` |
| 🤖 Android | `dist/fractals-android-arm64.apk` |
| 📟 Termux (arm64) | `dist/fractals-termux-arm64.tar.gz` |

---

## 📟 Termux (Android terminal)

```bash
pkg install -y tar
tar xzf fractals-termux-arm64.tar.gz
./fractals-cli mandelbrot --palette 2
```
Static C++ runtime — needs only `libc`/`libm`/`libdl` from Termux.

## 🧠 Engine Notes

- Per-fractal kernels are **templated on `FractalType`** so the inner loop is branch-free and vectorizable.
- **Mandelbrot interior tests** reject the main cardioid and period-2 bulb analytically.
- **Palette LUT** (4096 entries) replaces three `cos` calls per pixel with one lookup.
- **Work-stealing row scheduler** with chunked atomics.
- **Newton** kernel uses plain doubles (no `std::complex`).
- `FractalView` renders off the GUI thread into a double-buffered `QImage` sized to the window's device pixel ratio.

---

## 📄 License

GPLv3 — see [LICENSE](LICENSE).
