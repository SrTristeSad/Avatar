// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * Copyright (c) 2011 Silvio Heinrich <plassy@web.de>
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as
 * published by the Free Software Foundation; either version 2.1 of
 * the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * Adapted for Avatar Studio: standalone normalized float operations,
 * without Qt or KoColorSpaceMaths templates. See COPYING.LIB.
 * Source: Krita v4.4.8, ec5bae0dad3ccad0c398459126203a87d965c5e0
 * libs/pigment/compositeops/KoCompositeOpFunctions.h
 */
#pragma once
#include <algorithm>
#include <cmath>
namespace avatar::krita {
inline float cfAddition(float src, float dst) { return std::min(1.0f, src + dst); }
inline float cfMultiply(float src, float dst) { return src * dst; }
inline float cfScreen(float src, float dst) { return src + dst - src * dst; }
inline float cfHardLight(float src, float dst) {
    if (src > 0.5f) return cfScreen(src * 2.0f - 1.0f, dst);
    return cfMultiply(src * 2.0f, dst);
}
inline float cfOverlay(float src, float dst) { return cfHardLight(dst, src); }
inline float cfSoftLight(float src, float dst) {
    if (src > 0.5f)
        return dst + (2.0f * src - 1.0f) * (std::sqrt(dst) - dst);
    return dst - (1.0f - 2.0f * src) * dst * (1.0f - dst);
}
}
