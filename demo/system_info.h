// SPDX-License-Identifier: MIT

#pragma once

#include <filesystem>
#include <string>

// Name of the processor, empty if unknown
std::string SystemCpuName();

// Name of the graphics card the renderer runs on, empty if unknown. Call after sg_setup.
std::string SystemGpuName();

// A path the system gave as narrow text, as argv does, as a path. On Windows that text is in the code page of the system,
// and std::filesystem of MinGW reads narrow text as UTF-8: a folder with an umlaut in its name threw at the start.
std::filesystem::path SystemPath( const std::string& text );

// A path as the narrow text std::fstream and the C library open, in the code page of the system on Windows
std::string SystemText( const std::filesystem::path& path );
