cmake_minimum_required(VERSION 3.21)
project(FractalExplorer VERSION 1.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(BUILD_GUI        "Build the Qt 6 GUI (needs Qt >= 6.5)" ON)
option(FRACTAL_NATIVE   "Tune for the build machine (-march=native)" OFF)
option(FRACTAL_LTO      "Enable link-time optimisation"        OFF)

find_package(Threads REQUIRED)

# Optimised engine: pure C++17, no third-party dependencies.
add_library(fractal STATIC
  src/fractal.cpp
  src/palette.cpp)
target_include_directories(fractal PUBLIC src)
target_link_libraries(fractal PUBLIC Threads::Threads)

# Compiler-specific optimisation flags for the release engine.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(fractal PRIVATE
    $<$<CONFIG:Release>:-O3 -ffast-math -fno-signed-zeros -fno-math-errno -funroll-loops -fomit-frame-pointer -pipe>
    -Wall -Wextra)
  if(FRACTAL_NATIVE)
    target_compile_options(fractal PRIVATE -march=native -mtune=native)
  endif()
  if(FRACTAL_LTO)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
  endif()
elseif(MSVC)
  target_compile_options(fractal PRIVATE
    $<$<CONFIG:Release>:/O2 /fp:fast /GL /permissive- /W4>
    /EHsc)
  if(FRACTAL_LTO)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
  endif()
endif()

# Terminal / PPM tool (Termux, Linux, macOS, Windows).
if(NOT ANDROID)
  add_executable(fractals-cli src/cli.cpp)
  target_link_libraries(fractals-cli PRIVATE fractal)
  if(MSVC)
    target_link_options(fractals-cli PRIVATE $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>)
  elseif(FRACTAL_LTO)
    target_link_options(fractals-cli PRIVATE -flto)
  endif()
endif()

# Qt Quick GUI (Android, Linux, Windows, macOS).
if(BUILD_GUI)
  find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Concurrent)
  qt_standard_project_setup(REQUIRES 6.5)
  qt_add_executable(fractals_gui src/main_gui.cpp)
  qt_add_qml_module(fractals_gui
    URI Fractals VERSION 1.0
    QML_FILES qml/Main.qml
    SOURCES src/fractalview.h src/fractalview.cpp)
  target_link_libraries(fractals_gui PRIVATE fractal
    Qt6::Quick Qt6::QuickControls2 Qt6::Concurrent)
  set_target_properties(fractals_gui PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE)
endif()
