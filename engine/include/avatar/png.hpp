#pragma once

#include "avatar/paint.hpp"
#include <filesystem>

namespace avatar {
// Decode/encode straight-alpha RGBA8. File paths are native (Unicode on Windows).
Image decodePng(std::span<const std::uint8_t> bytes,int maxDimension=8192,std::size_t maxPixels=8192ull*8192);
std::vector<std::uint8_t> encodePng(const Image& image);
Image loadPng(const std::filesystem::path& path, int maxDimension=8192);
Brush loadImageBrush(const std::filesystem::path& path, ImageBrushMode mode, Pixel color={0,0,0,255});
void savePng(const std::filesystem::path& path, const Image& image);
}
