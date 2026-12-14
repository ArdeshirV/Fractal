# Fractal Explorer — cross-platform Makefile
#   Linux / macOS / Windows-MSYS2 native, plus MinGW-w64 cross-compile to Windows.
#
# Every target builds in its own directory; nothing lands in the project root.
#
#   make              native CLI          -> build/fractals-cli
#   make windows      Windows CLI (.exe)  -> build-windows/fractals-cli.exe
#   make gui-linux    native CLI + Qt 6   -> build-cmake-linux/fractals_gui
#   make gui-windows  Windows Qt 6 (.exe) -> build-cmake-windows/fractals_gui.exe
#   make check | run | clean | help
#
# Knobs (override on the command line):
#   CXX=g++            native compiler
#   NATIVE=1           host-tuned build (-march=native); default 0 = portable
#   LTO=1              link-time optimisation
#   ARCH=i686          MinGW architecture: x86_64 (default) | i686
#   QT_PREFIX=...      native Qt root (default: from qmake6)
#   QT_WIN_PREFIX=...  Windows Qt kit root (e.g. .../Qt/6.x/mingw_64)
#   QT_HOST_PATH=...   host Qt for cross-compile tools (default: QT_PREFIX)

# ---- host platform ----------------------------------------------------------
ifeq ($(OS),Windows_NT)
  HOST_WINDOWS := 1
  EXE := .exe
else
  EXE :=
endif
ifneq (,$(findstring MINGW,$(shell uname -s 2>/dev/null)))
  HOST_WINDOWS := 1
  EXE := .exe
endif

# ---- knobs ------------------------------------------------------------------
NATIVE ?= 0
LTO    ?= 0
ARCH   ?= x86_64

# ---- sources ----------------------------------------------------------------
SRC_DIR  := src
ENGINE   := $(SRC_DIR)/fractal.cpp $(SRC_DIR)/palette.cpp
CLI_SRCS := $(ENGINE) $(SRC_DIR)/cli.cpp

# ---- shared GCC/Clang release flags -----------------------------------------
# Used by both the native and MinGW compilers; per-target adds its own extras.
GCC_CXXFLAGS := -std=c++17 -O3 -DNDEBUG -ffast-math -fno-signed-zeros \
                -fno-math-errno -funroll-loops -fomit-frame-pointer -pipe \
                -Wall -Wextra -pthread
GCC_LDFLAGS  := -pthread
# Host-tuned code is only valid for binaries that run on this machine.
ifeq ($(NATIVE),1)
  HOST_TUNE := -march=native -mtune=native
endif
ifeq ($(LTO),1)
  GCC_CXXFLAGS += -flto
  GCC_LDFLAGS  += -flto
endif

# ---- compile/link instantiation macro ---------------------------------------
# $(1) = target token (e.g. native, win); produces OBJ/BIN/CXX/CXXFLAGS/LDFLAGS
# named $(1)_OBJS etc., a pattern rule, and a link rule.
define COMPILE_TARGET
$(1)_DIR     := $$(DIR_$(1))
$(1)_OBJS    := $$(patsubst $$(SRC_DIR)/%.cpp,$$($(1)_DIR)/%.o,$$(CLI_SRCS))
$(1)_CXX     := $$(CXX_$(1))
$(1)_CXXFLAGS:= $$(CXXFLAGS_$(1))
$(1)_LDFLAGS := $$(LDFLAGS_$(1))
$(1)_BIN     := $$($(1)_DIR)/$$(BIN_$(1))

$$($(1)_DIR)/%.o: $$(SRC_DIR)/%.cpp
	@mkdir -p $$(@D)
	$$($(1)_CXX) $$($(1)_CXXFLAGS) -MMD -MP -c -o $$@ $$<

$$($(1)_BIN): $$($(1)_OBJS)
	$$($(1)_CXX) $$($(1)_CXXFLAGS) $$($(1)_LDFLAGS) -o $$@ $$^

-include $$($(1)_OBJS:.o=.d)
endef

# ---- native target ----------------------------------------------------------
CXX ?= g++
ifeq ($(HOST_WINDOWS),1)
  NATIVE_LDFLAGS_EXTRAS := -static -static-libgcc -static-libstdc++
endif
# MSVC is handled via CMake; the Makefile CLI path targets GCC/Clang.
DIR_native      := build/native
CXX_native      := $(CXX)
CXXFLAGS_native := $(GCC_CXXFLAGS) $(HOST_TUNE)
LDFLAGS_native  := $(GCC_LDFLAGS) $(NATIVE_LDFLAGS_EXTRAS)
BIN_native      := fractals-cli$(EXE)
$(eval $(call COMPILE_TARGET,native))

# ---- Windows cross-compile target (MinGW-w64) -------------------------------
MINGW_PREFIX := $(if $(filter i686,$(ARCH)),i686-w64-mingw32,x86_64-w64-mingw32)
# Prefer the posix-threads compiler when present: Qt's MinGW kits are built
# against posix threads, so the win32-threads g++ mismatches at link time.
MINGW_CXX := $(firstword $(wildcard /usr/bin/$(MINGW_PREFIX)-g++-posix) $(MINGW_PREFIX)-g++-posix)
MINGW_CC  := $(firstword $(wildcard /usr/bin/$(MINGW_PREFIX)-gcc-posix) $(MINGW_PREFIX)-gcc-posix)
DIR_win       := build/windows
CXX_win       := $(MINGW_CXX)
CXXFLAGS_win  := $(GCC_CXXFLAGS)   # cross build: baseline x86-64 only
LDFLAGS_win   := $(GCC_LDFLAGS) -static -static-libgcc -static-libstdc++ -lpthread
BIN_win       := fractals-cli.exe
$(eval $(call COMPILE_TARGET,win))

# ---- Qt GUI (CMake) ---------------------------------------------------------
QT_PREFIX     ?= $(firstword $(wildcard /home/*/Documents/Apps/Qt/6.12/6.12.0/gcc_64 /home/*/Documents/Apps/Qt/*/gcc_64) $(shell qmake6 -query QT_INSTALL_PREFIX 2>/dev/null))
QT_HOST_PATH  ?= $(firstword $(wildcard /home/*/Documents/Apps/Qt/aqt-host/*/gcc_64) $(QT_PREFIX))
GUI_LINUX_DIR := build/cmake-linux

QT_WIN_PREFIX ?= $(firstword $(wildcard \
  /home/*/Documents/Apps/Qt/*/mingw_64 \
  /home/*/Documents/Apps/Qt/aqt-win/*/mingw_64 \
  /opt/Qt/*/mingw_64 \
  /usr/local/Qt/*/mingw_64 \
  $(HOME)/Qt/*/mingw_64))
GUI_WIN_DIR  := build/cmake-windows
WIN_TOOLCHAIN := $(GUI_WIN_DIR)/mingw-toolchain.cmake

# Common CMake arguments shared by both GUI targets.
CMAKE_COMMON := -DCMAKE_BUILD_TYPE=Release \
                -DFRACTAL_NATIVE=$(NATIVE) \
                -DFRACTAL_LTO=$(LTO) \
                -DBUILD_GUI=ON

# ---- targets ----------------------------------------------------------------
.PHONY: all native windows win gui gui-linux gui-windows gui-android run run-gui check clean help dist dist-linux dist-windows dist-android dist-termux installer installer-linux installer-windows installer-android installer-deb installer-exe

all: dist
	@echo "All platforms built and packaged in dist/"
	@echo "  make windows | gui-linux | gui-windows | run | check | help"

native : $(native_BIN)
windows win: $(win_BIN)

gui: gui-linux

gui-linux:
ifeq ($(QT_PREFIX),)
	@echo "Qt 6 not found. Install Qt >= 6.5, or set QT_PREFIX=/path/to/Qt/6.x/gcc_64" >&2
	@exit 1
endif
	@# Prepend the Qt lib dir so host tools (moc/qmlimportscanner) load their
	@# own Qt instead of any older system Qt on the loader path.
	@export LD_LIBRARY_PATH="$(QT_PREFIX)/lib:$${LD_LIBRARY_PATH:-}"; \
	cmake -S . -B $(GUI_LINUX_DIR) $(CMAKE_COMMON) \
	  -DCMAKE_PREFIX_PATH=$(QT_PREFIX) -DQT_HOST_PATH=$(QT_HOST_PATH) \
	  -DCMAKE_BUILD_RPATH=$(QT_PREFIX)/lib \
	  -DCMAKE_INSTALL_RPATH=$(QT_PREFIX)/lib; \
	cmake --build $(GUI_LINUX_DIR) --config Release --parallel
	@echo "Linux GUI -> $(GUI_LINUX_DIR)/fractals_gui  (run: make run-gui)"

gui-windows:
ifeq ($(QT_WIN_PREFIX),)
	@echo "No Windows Qt kit found." >&2
	@echo "Install Qt >= 6.5 with the MinGW 64-bit component (Qt/6.x/mingw_64)," >&2
	@echo "then: make gui-windows QT_WIN_PREFIX=/path/to/Qt/6.x/mingw_64 \\" >&2
	@echo "                 QT_HOST_PATH=/path/to/Qt/6.x/gcc_64" >&2
	@exit 1
endif
	@mkdir -p $(GUI_WIN_DIR)
	@printf '%s\n' \
	  '# Auto-generated MinGW toolchain for $(MINGW_PREFIX)' \
	  'set(CMAKE_SYSTEM_NAME Windows)' \
	  'set(CMAKE_SYSTEM_PROCESSOR $(ARCH))' \
	  'set(CMAKE_C_COMPILER   $(MINGW_CC))' \
	  'set(CMAKE_CXX_COMPILER $(MINGW_CXX))' \
	  'set(CMAKE_RC_COMPILER  $(MINGW_PREFIX)-windres)' \
	  'set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)' \
	  'set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)' \
	  'set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)' \
	  'set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)' > $(WIN_TOOLCHAIN)
	@env -u CPATH -u C_INCLUDE_PATH -u CPLUS_INCLUDE_PATH \
	  LD_LIBRARY_PATH="$(QT_HOST_PATH)/lib:$${LD_LIBRARY_PATH:-}" \
	cmake -S . -B $(GUI_WIN_DIR) $(CMAKE_COMMON) -DFRACTAL_NATIVE=OFF \
	  -DCMAKE_TOOLCHAIN_FILE=$(WIN_TOOLCHAIN) \
	  -DCMAKE_PREFIX_PATH=$(QT_WIN_PREFIX) \
	  -DQT_HOST_PATH=$(QT_HOST_PATH) \
	  -DCMAKE_C_FLAGS="-U__linux__" \
	  -DCMAKE_CXX_FLAGS="-U__linux__"; \
	sed -i 's|-isystem /usr/include ||g' $(GUI_WIN_DIR)/CMakeFiles/fractals_gui.dir/includes_CXX.rsp; \
	env -u CPATH -u C_INCLUDE_PATH -u CPLUS_INCLUDE_PATH \
	  LD_LIBRARY_PATH="$(QT_HOST_PATH)/lib:$${LD_LIBRARY_PATH:-}" \
	cmake --build $(GUI_WIN_DIR) --config Release --parallel
	@echo "Windows GUI -> $(GUI_WIN_DIR)/fractals_gui.exe"

# ---- Android (Qt) -----------------------------------------------------------
ANDROID_SDK ?= /home/asohishn/Documents/Apps/Android/Sdk
ANDROID_NDK ?= /home/asohishn/Documents/Apps/Android/ndk
GUI_ANDROID_DIR := build/cmake-android

gui-android:
	rm -rf $(GUI_ANDROID_DIR)
	LD_LIBRARY_PATH="/home/asohishn/Documents/Apps/Qt/6.12/6.12.0/gcc_64/lib:$$LD_LIBRARY_PATH" \
	  /home/asohishn/Documents/Apps/Qt/6.12/6.12.0/android_arm64_v8a/bin/qt-cmake \
	    -S . -B $(GUI_ANDROID_DIR) -DCMAKE_BUILD_TYPE=Release \
	    -DANDROID_SDK_ROOT=$(ANDROID_SDK) -DANDROID_NDK_ROOT=$(ANDROID_NDK)
	LD_LIBRARY_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.0/gcc_64/lib:$$LD_LIBRARY_PATH cmake --build $(GUI_ANDROID_DIR) --target apk
	@echo "Android APK -> $(GUI_ANDROID_DIR)/android-build/fractals_gui.apk"

dist-android: gui-android
	@mkdir -p $(DIST_DIR)/android
	@cp $(GUI_ANDROID_DIR)/android-build/fractals_gui.apk $(DIST_DIR)/android/ 2>/dev/null || \
	  cp $(GUI_ANDROID_DIR)/android-build/build/outputs/apk/release/*.apk $(DIST_DIR)/android/
	@echo "Android dist -> $(DIST_DIR)/android/"


run: $(native_BIN)
	./$(native_BIN)

run-gui: gui-linux
	@export LD_LIBRARY_PATH="$(QT_PREFIX)/lib:$${LD_LIBRARY_PATH:-}"; \
	./$(GUI_LINUX_DIR)/fractals_gui

check: $(native_BIN)
	./$(native_BIN) mandelbrot --size 80x48 --ppm /tmp/fractal-check.ppm
	@stat -c '%s bytes' /tmp/fractal-check.ppm 2>/dev/null || stat -f '%z bytes' /tmp/fractal-check.ppm
	@echo "OK: rendered 80x48 Mandelbrot PPM"

# ---- installers (self-contained archives) -----------------------------------
installer: installer-linux installer-windows installer-android installer-deb installer-exe

installer-linux: dist-linux
	@cd dist && tar czf fractals-linux-amd64.tar.gz linux
	@echo "Linux installer -> dist/fractals-linux-amd64.tar.gz"

installer-windows: dist-windows
	@cd dist && zip -qr fractals-windows-amd64.zip windows
	@echo "Windows installer -> dist/fractals-windows-amd64.zip"

installer-android: dist-android
	@cp dist/android/fractals_gui.apk dist/fractals-android-arm64.apk 2>/dev/null; \
	  echo "Android installer -> dist/fractals-android-arm64.apk"


installer-deb: dist-linux
	@rm -rf /tmp/fractals-deb
	@mkdir -p /tmp/fractals-deb/DEBIAN /tmp/fractals-deb/opt/fractals /tmp/fractals-deb/usr/bin
	@cp -a dist/linux/. /tmp/fractals-deb/opt/fractals/
	@ln -sf /opt/fractals/fractals-cli /tmp/fractals-deb/usr/bin/fractals-cli
	@ln -sf /opt/fractals/fractals_gui /tmp/fractals-deb/usr/bin/fractals_gui
	@printf 'Package: fractals\nVersion: 1.0\nSection: graphics\nPriority: optional\nArchitecture: amd64\nMaintainer: Fractal Explorer\nDescription: Fractal Explorer (Mandelbrot, Julia, Burning Ship, Tricorn, Multibrot, Newton)\n' > /tmp/fractals-deb/DEBIAN/control
	@dpkg-deb --root-owner-group --build /tmp/fractals-deb dist/fractals-linux-amd64.deb >/dev/null
	@echo "Linux deb installer -> dist/fractals-linux-amd64.deb"

installer-exe: dist-windows
	@rm -rf /tmp/windist
	@cp -r $(DIST_DIR)/windows /tmp/windist
	@wine /tmp/nsis/nsis-3.08/makensis.exe "Z:\\tmp\\nsis-installer\\installer.nsi" >/dev/null 2>&1
	@cp /home/asohishn/.wine/drive_c/fractals-windows-amd64-installer.exe $(DIST_DIR)/ 2>/dev/null
	@echo "Windows exe installer -> $(DIST_DIR)/fractals-windows-amd64-installer.exe"

# ---- Termux arm64 (Android NDK, static libc++) -------------------------------
ANDROID_API ?= 24
NDK_CXX := $(ANDROID_NDK)/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android$(ANDROID_API)-clang++

dist-termux:
	@mkdir -p build/termux
	$(NDK_CXX) -std=c++17 -O3 -DNDEBUG -ffast-math -fno-signed-zeros \
	  -fno-math-errno -funroll-loops -fomit-frame-pointer -Wall -Wextra \
	  -pthread -static-libstdc++ \
	  src/fractal.cpp src/palette.cpp src/cli.cpp -o build/termux/fractals-cli
	@mkdir -p $(DIST_DIR)/termux
	@cp build/termux/fractals-cli $(DIST_DIR)/termux/
	@tar czf $(DIST_DIR)/fractals-termux-arm64.tar.gz -C $(DIST_DIR)/termux fractals-cli
	@echo "Termux arm64 -> $(DIST_DIR)/fractals-termux-arm64.tar.gz"


clean:
	$(RM) -r build /tmp/fractal-check.ppm

# ---- dist packaging (standalone, all deps bundled) ---------------------------
DIST_DIR := dist

dist: dist-linux dist-windows dist-android dist-termux

dist-linux: gui-linux
	@rm -rf $(DIST_DIR)/linux
	@mkdir -p $(DIST_DIR)/linux
	@cp $(GUI_LINUX_DIR)/fractals_gui $(DIST_DIR)/linux/
	@cp $(GUI_LINUX_DIR)/fractals-cli $(DIST_DIR)/linux/
	@# bundle Qt libs referenced by the binaries
	@for lib in $(shell ldd $(GUI_LINUX_DIR)/fractals_gui | grep -oE '/[^ ]*libQt6[^ ]*\.so[^ ]*'); do cp -L $$lib $(DIST_DIR)/linux/ 2>/dev/null; done
	@for lib in $(shell ldd $(GUI_LINUX_DIR)/fractals-cli | grep -oE '/[^ ]*libQt6[^ ]*\.so[^ ]*'); do cp -L $$lib $(DIST_DIR)/linux/ 2>/dev/null; done
	@# bundle compiler runtime libs too
	@for lib in libstdc++.so.6 libgcc_s.so.1 libmvec.so.1; do \
	  p=$$(ldconfig -p 2>/dev/null | awk -v l=$$lib '$$1==l{print $$4; exit}'); \
	  [ -n "$$p" ] && cp -L "$$p" $(DIST_DIR)/linux/ 2>/dev/null; \
	done
	@# fix RPATH to look next to the binary
	@for b in $(DIST_DIR)/linux/fractals_gui $(DIST_DIR)/linux/fractals-cli; do \
	  if command -v patchelf >/dev/null 2>&1; then patchelf --set-rpath '$$ORIGIN' $$b; fi; \
	done
	@echo "Linux dist -> $(DIST_DIR)/linux/"

dist-windows: gui-windows windows
	@rm -rf $(DIST_DIR)/windows
	@mkdir -p $(DIST_DIR)/windows
	@cp $(DIR_win)/fractals-cli.exe $(DIST_DIR)/windows/
	@cp $(GUI_WIN_DIR)/fractals_gui.exe $(DIST_DIR)/windows/
	@# windeployqt copies Qt DLLs, plugins, QML imports, translations
	@WINEPATH="Z:\\$(subst /,\\,$(QT_WIN_PREFIX))\\bin" \
	  wine "$(QT_WIN_PREFIX)/bin/windeployqt.exe" \
	  --release --no-translations --no-compiler-runtime \
	  --qmldir "Z:\\$(subst /,\\,$(CURDIR))\\qml" \
	  "$(DIST_DIR)/windows/fractals_gui.exe" 2>&1 | tail -3
	@# copy MinGW runtime DLLs needed by Qt's shared libs
	@for dll in libgcc_s_seh-1.dll libwinpthread-1.dll libstdc++-6.dll; do \
	  src="$(QT_WIN_PREFIX)/bin/$$dll"; \
	  [ -f "$$src" ] && cp "$$src" $(DIST_DIR)/windows/ 2>/dev/null; \
	done
	@echo "Windows dist -> $(DIST_DIR)/windows/"


help:
	@echo "Targets: all native windows gui gui-linux gui-windows run run-gui check clean help"
	@echo "Build dirs:"
	@echo "  $(native_DIR)/        native CLI"
	@echo "  $(win_DIR)/           Windows CLI"
	@echo "  $(GUI_LINUX_DIR)/     Linux Qt GUI"
	@echo "  $(GUI_WIN_DIR)/       Windows Qt GUI"
	@echo "Knobs: NATIVE=$(NATIVE)  LTO=$(LTO)  ARCH=$(ARCH)  CXX=$(CXX)"
	@echo "  QT_PREFIX     = $(QT_PREFIX)"
	@echo "  QT_WIN_PREFIX = $(if $(QT_WIN_PREFIX),$(QT_WIN_PREFIX),<not found>)"
	@echo "  QT_HOST_PATH  = $(QT_HOST_PATH)"
