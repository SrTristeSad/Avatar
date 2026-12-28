#pragma once

#include "avatar/paint.hpp"
#include <filesystem>

namespace avatar {
// Decode/encode straight-alpha RGBA8. File paths are native (Unicode on Windows).
Image loadPng(const std::filesystem::path& path);
void savePng(const std::filesystem::path& path, const Image& image);
}
