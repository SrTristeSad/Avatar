#pragma once
#include "avatar/paint.hpp"
#include <cstdint>

namespace avatar::detail {
// Map a destination pixel's center to the nearest native texel. Both grids
// use full canvas coordinates so cropped preview pieces stay aligned.
inline int nativeCoordinate(int p,int destination,int source) noexcept{
    return static_cast<int>((static_cast<std::int64_t>(2*p+1)*source)/(2*destination));
}
inline Rect scaledBounds(Rect r,int source,int destination) noexcept{
    auto floor=[&](int p){return static_cast<int>(static_cast<std::int64_t>(p)*destination/source);};
    auto ceil=[&](int p){return static_cast<int>((static_cast<std::int64_t>(p)*destination+source-1)/source);};
    return {floor(r.x0),floor(r.y0),ceil(r.x1),ceil(r.y1)};
}
}
