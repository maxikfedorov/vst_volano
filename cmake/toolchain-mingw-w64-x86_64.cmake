# VolanteClone - MinGW-w64 cross-compilation toolchain (WSL2 -> Windows x64).
#
# IMPORTANT (Iteration 1A findings):
#   * JUCE 8.x explicitly rejects MinGW, so the project is pinned to JUCE 7.0.12,
#     which still supports the JUCE_MINGW code path.
#   * The POSIX-threads MinGW flavour is required (std::mutex/std::thread).
#     Ubuntu's default update-alternatives points to the win32 flavour, which
#     cannot compile JUCE.  We call the *-posix binaries explicitly.
#   * -static removes libstdc++-6.dll / libgcc_s_seh-1.dll / libwinpthread-1.dll
#     dependencies, so the .vst3 works in Ableton without shipping MinGW DLLs.
#   * The case shim fixes VST3 SDK's <Windows.h> on a case-sensitive filesystem.
#   * VST3_AUTO_MANIFEST must be FALSE when cross-compiling (the helper tool is a
#     Windows .exe and cannot be executed natively on Linux).

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc-posix)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++-posix)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)

set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(CMAKE_CXX_FLAGS_INIT "-I${CMAKE_CURRENT_LIST_DIR}/mingw-case-shim -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00")
set(CMAKE_C_FLAGS_INIT "-I${CMAKE_CURRENT_LIST_DIR}/mingw-case-shim -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00")

set(CMAKE_EXE_LINKER_FLAGS_INIT "-static")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-static")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "-static")
