# 🚀 Fractal Explorer v1.1 — Release Notes

## About the Project

Fractal Explorer is a high-performance, cross-platform fractal viewer written in modern C++17.
It renders Mandelbrot, Julia, Burning Ship, Tricorn, Multibrot (z³) and Newton (z³−1) fractals.
Interactive zoom and pan let you explore infinite mathematical beauty in real time.
Two front-ends are provided: a Qt 6 Quick GUI and a dependency-free terminal/PPM CLI.
Self-contained installers are shipped for Linux, Windows and Android.

## What's New in v1.1

### ✨ Refactoring & Optimization
- 🧩 Engine split into `fractal.{h,cpp}` + `palette.{h,cpp}` (palette LUT replaces per-pixel cos calls)
- ⚡ Templated branch-free escape kernels with Mandelbrot interior bulb rejection
- 🧵 Work-stealing row scheduler with chunked atomics
- 🖥️ FractalView double-buffered, HiDPI-aware, off-GUI-thread rendering
- 🐛 Fixed CLI argument parsing (single-pass, arity-aware)

### 🛠️ Build System
- 📦 Cross-platform `Makefile`: native, Windows (MinGW), `gui-linux`, `gui-windows`, `gui-android`
- 🏗️ All artifacts under `build/` (no project-root pollution)
- ⚙️ Optimized flags: `-O3 -ffast-math -funroll-loops -march=native -pthread`
- 📱 Android APK build via Qt android kit

### 📦 Packaging & Distribution
- 🐧 Linux: `.deb` + `.tar.gz` (self-contained, bundled Qt libs)
- 🪟 Windows: NSIS `.exe` installer + `.zip`
- 🤖 Android: `.apk`
- 📟 Termux (arm64): `.tar.gz` standalone CLI (static C++ runtime)
- 🗂️ Per-platform subdirectories under `dist/`

### 📖 Documentation
- 🎨 Modern README with badges, tables and emoji
- 📝 This release notes file

### 🩹 Fixes
- 🪟 Windows crash on startup: cross-built binaries no longer use host-only `-march=native` (AVX2/FMA); they now target baseline x86-64 for wide compatibility
- 🖼️ Windows GUI now deploys QML imports (no more blank/instant-exit window)
- 🪟 GUI starts maximized and renders at full device resolution

### 🔢 Version
- Bumped minor version: **1.0 → 1.1**
