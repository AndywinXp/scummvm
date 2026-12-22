/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef GK3_GRAPHICS_MODEL_DRAW_STATE_H
#define GK3_GRAPHICS_MODEL_DRAW_STATE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/g_vertex.h"

namespace Gk3 {

class GTexture;

struct ModelDrawState {
	ModelDrawState() : curModelShadeMode(0), meshLightingMode(0), modelLightColor(), modelAmbientRange(0.0f), meshBaseColor(), lightRayDirection(), lighting2x(false), wireframeColor(0), lodDistance(0.0f), lodLevel(0.0f), softMipLevel(0), currentTexture(nullptr), viewMatrix(), nearClipZ(0.0f) {}

	int32 curModelShadeMode;
	int32 meshLightingMode;
	Vec3 modelLightColor;
	float modelAmbientRange;
	Vec3 meshBaseColor;
	Vec3 lightRayDirection;
	bool lighting2x;
	uint32 wireframeColor;
	float lodDistance;
	float lodLevel;
	int32 softMipLevel;
	GTexture *currentTexture;
	Matrix4x3 viewMatrix;
	float nearClipZ;
	Common::Array<GVertex> scratchVertices;
	Common::Array<uint32> scratchColors;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_MODEL_DRAW_STATE_H
