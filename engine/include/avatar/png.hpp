#pragma once

#include "avatar/paint.hpp"
#include <filesystem>

namespace avatar {
// Decode/encode straight-alpha RGBA8. File paths are native (Unicode on Windows).
Image loadPng(const std::filesystem::path& path, int maxDimension=8192);
Brush loadImageBrush(const std::filesystem::path& path, ImageBrushMode mode, Pixel color={0,0,0,255});
void savePng(const std::filesystem::path& path, const Image& image);
}
