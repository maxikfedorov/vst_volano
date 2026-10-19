/*
    Case-sensitivity shim for cross-compiling the Steinberg VST3 SDK on Linux.

    The SDK sources contain `#include <Windows.h>` (capital W).  Windows and
    MinGW on Windows resolve this case-insensitively, Linux does not.  This
    header is found first via -I<this directory> and forwards to the real
    MinGW header.
*/
#pragma once
#include <windows.h>
