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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/plane.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const int32 kMaxClipVertices = 100;
static const int32 kClipPlaneCount = 6;
static const int32 kClipBits[kClipPlaneCount] = { 1, 2, 4, 8, 0x20, 0x10 };
static const int32 kClipPlanes[kClipPlaneCount] = { 2, 3, 4, 5, 0, 1 };

int32 Gk3Engine::clipPolygon(GVertex *vertices, int32 count, uint32 clipFlags, int32 interpolate) {
	SoftRasterState *raster = g_engine->getRasterState();

	if (clipFlags == 63)
		clipFlags = getClipFlags(&vertices[0].x, count, (int32)sizeof(GVertex));

	if (!clipFlags)
		return count;

	if (clipFlags == 255)
		return 0;

	if (count > kMaxClipVertices) {
		warning("Gk3Engine::clipPolygon(): polygon with %d vertices", count);
		return 0;
	}

	if (!raster->frustumPlanes) {
		warning("Gk3Engine::clipPolygon(): the view has not been set up");
		return 0;
	}

	GVertex bufferA[kMaxClipVertices];
	GVertex bufferB[kMaxClipVertices];

	memcpy(bufferA, vertices, sizeof(GVertex) * count);

	GVertex *source = bufferA;
	int32 result = count;

	for (int32 i = 0; i < kClipPlaneCount; i++) {
		if ((clipFlags & kClipBits[i]) == 0)
			continue;

		uint32 remaining = clipFlags & ~kClipBits[i];
		GVertex *destination = vertices;

		if (remaining != 0)
			destination = (source == bufferA) ? bufferB : bufferA;

		result = clipPolygonToPlane(destination, source, result, &raster->frustumPlanes[kClipPlanes[i]], interpolate);
		if (result < 2)
			return 0;

		clipFlags = remaining;
		source = destination;
	}

	return result;
}

int32 Gk3Engine::clipPolygonToPlane(GVertex *destination, const GVertex *source, int32 count, const Plane *plane, int32 interpolate) {
	if (count <= 0)
		return 0;

	float limit = -plane->distance;
	float currentDistance = source[0].z * plane->normal.z + source[0].y * plane->normal.y + source[0].x * plane->normal.x;
	bool currentInside = currentDistance >= limit;
	int32 outCount = 0;

	for (int32 i = 0; i < count; i++) {
		const GVertex *current = &source[i];
		const GVertex *next = &source[(i + 1) % count];

		if (currentInside) {
			destination[outCount] = *current;
			outCount++;
		}

		float nextDistance = next->y * plane->normal.y + plane->normal.z * next->z + next->x * plane->normal.x;
		bool nextInside = nextDistance >= limit;
		if (currentInside != nextInside) {
			float t = (limit - currentDistance) / (nextDistance - currentDistance);
			GVertex *out = &destination[outCount];
			float deltaX = next->x - current->x;
			float deltaY = next->y - current->y;
			float deltaZ = next->z - current->z;

			out->x = deltaX * t + current->x;
			out->y = deltaY * t + current->y;
			out->z = deltaZ * t + current->z;

			if ((interpolate & 1) != 0) {
				out->u = (next->u - current->u) * t + current->u;
				out->v = (next->v - current->v) * t + current->v;
			}

			if ((interpolate & 2) != 0) {
				out->u2 = (next->u2 - current->u2) * t + current->u2;
				out->v2 = (next->v2 - current->v2) * t + current->v2;
			}

			if ((interpolate & 4) != 0) {
				int32 nextRed = (next->color >> 16) & 0xFF;
				int32 currentRed = (current->color >> 16) & 0xFF;
				int32 nextGreen = (next->color >> 8) & 0xFF;
				int32 currentGreen = (current->color >> 8) & 0xFF;
				int32 nextBlue = next->color & 0xFF;
				int32 currentBlue = current->color & 0xFF;
				int32 nextAlpha = (next->color >> 24) & 0xFF;
				int32 currentAlpha = (current->color >> 24) & 0xFF;
				uint32 red = (uint8)(int64)((double)(nextRed - currentRed) * t + (double)currentRed);
				uint32 green = (uint8)(int64)((double)(nextGreen - currentGreen) * t + (double)currentGreen);
				uint32 blue = (uint8)(int64)((double)(nextBlue - currentBlue) * t + (double)currentBlue);
				uint32 alpha = (uint8)(int64)((double)(nextAlpha - currentAlpha) * t + (double)currentAlpha);

				out->color = blue | (green << 8) | (red << 16) | (alpha << 24);
			}

			if ((interpolate & 8) != 0)
				out->color = current->color;

			outCount++;
		}

		currentDistance = nextDistance;
		currentInside = nextInside;
	}

	return outCount;
}

int32 Gk3Engine::getClipFlags(const float *points, int32 count, int32 stride) {
	ModelDrawState *state = g_engine->getModelDrawState();
	SoftRasterState *raster = g_engine->getRasterState();
	int32 combined = 0;
	int32 common = 255;
	const byte *bytes = (const byte *)points;

	if (count <= 0)
		return 255;

	for (int32 i = 0; i < count; i++) {
		const float *point = (const float *)(bytes + i * stride);
		float z = point[2];
		float negativeZ = -z;
		int32 flags = 0;

		if (point[0] > z)
			flags = 2;

		if (negativeZ > point[0])
			flags |= 1;

		if (point[1] > z)
			flags |= 4;

		if (negativeZ > point[1])
			flags |= 8;

		if (z < state->nearClipZ)
			flags |= 0x20;

		if (z > raster->farClipZ)
			flags |= 0x10;

		combined |= flags;
		common &= flags;
	}

	if (common)
		return 255;

	return combined;
}

int32 Gk3Engine::getClipFlagsIndexed(const Vec3 *points, const uint16 *indices, int32 count) {
	ModelDrawState *state = g_engine->getModelDrawState();
	SoftRasterState *raster = g_engine->getRasterState();
	int32 combined = 0;
	int32 common = 255;

	if (count <= 0)
		return 255;

	for (int32 i = 0; i < count; i++) {
		const Vec3 *point = &points[indices[i]];
		float z = point->z;
		float negativeZ = -z;
		int32 flags = 0;

		if (point->x > z)
			flags = 2;

		if (negativeZ > point->x)
			flags |= 1;

		if (point->y > z)
			flags |= 4;

		if (negativeZ > point->y)
			flags |= 8;

		if (z < state->nearClipZ)
			flags |= 0x20;

		if (z > raster->farClipZ)
			flags |= 0x10;

		common &= flags;
		combined |= flags;
	}

	if (common)
		return 255;

	return combined;
}

void Gk3Engine::resetDrawnExtents() {
	SoftRasterState *raster = g_engine->getRasterState();

	raster->softExtentsLeft = 0x7FFF;
	raster->softExtentsTop = 0x7FFF;
	raster->softExtentsRight = -32767;
	raster->softExtentsBottom = -32767;
}

void Gk3Engine::zeroSoftExtents() {
	SoftRasterState *raster = g_engine->getRasterState();

	raster->softExtentsBottom = 0;
	raster->softExtentsRight = 0;
	raster->softExtentsTop = 0;
	raster->softExtentsLeft = 0;
}

Rect Gk3Engine::getDrawnExtents() {
	SoftRasterState *raster = g_engine->getRasterState();
	return Rect(raster->softExtentsLeft, raster->softExtentsTop, raster->softExtentsRight, raster->softExtentsBottom);
}

bool Gk3Engine::getDefaultIncrementalRendering() {
	if (g_engine->isSoftwareRenderer())
		return true;

	return (g_engine->getDisplayFlags() & 1) != 0;
}

} // End of namespace Gk3
