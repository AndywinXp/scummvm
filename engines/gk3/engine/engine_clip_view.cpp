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

#include "gk3/gk3.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const int32 kMaxClipVertices = 100;

bool Gk3Engine::isSphereInFrustum(const Vec3 *center, float radius) {
	float depth = g_engine->getCameraFovScale() * radius + center->z;
	if (depth < 0.0f)
		return false;

	float extent = radius + depth;
	if (-center->x > extent)
		return false;

	if (extent < center->x)
		return false;

	float height = g_engine->getCameraAspectScale() * radius + depth;
	return -center->y <= height && height >= center->y;
}

uint32 Gk3Engine::getSphereClipFlags(const Vec3 *center, float radius, uint32 clipFlags) {
	ModelDrawState *state = g_engine->getModelDrawState();
	SoftRasterState *raster = g_engine->getRasterState();
	float verticalExtent = g_engine->getCameraAspectScale() * radius;
	float depthExtent = g_engine->getCameraFovScale() * radius;

	if ((clipFlags & 1) != 0) {
		if (-center->x - radius - depthExtent > center->z)
			return 255;

		if (depthExtent - center->x + radius < center->z)
			clipFlags &= 0xFFFFFFFE;
	}

	if ((clipFlags & 2) != 0) {
		if (center->x - radius - depthExtent > center->z)
			return 255;

		if (depthExtent + center->x + radius < center->z)
			clipFlags &= ~2u;
	}

	if ((clipFlags & 8) != 0) {
		if (-center->y - verticalExtent - depthExtent > center->z)
			return 255;

		if (depthExtent - center->y + verticalExtent < center->z)
			clipFlags &= ~8u;
	}

	if ((clipFlags & 4) != 0) {
		if (center->y - verticalExtent - depthExtent > center->z)
			return 255;

		if (depthExtent + center->y + verticalExtent < center->z)
			clipFlags &= ~4u;
	}

	if ((clipFlags & 0x20) != 0) {
		if (depthExtent + center->z < state->nearClipZ)
			return 255;

		if (center->z - depthExtent > state->nearClipZ)
			clipFlags &= ~0x20u;
	}

	if ((clipFlags & 0x10) != 0) {
		if (center->z - depthExtent > raster->farClipZ)
			return 255;

		if (depthExtent + center->z < raster->farClipZ)
			clipFlags &= ~0x10u;
	}

	return clipFlags;
}

void Gk3Engine::drawWireBox(const Vec3 *corners, uint32 color) {
	drawWireLine(&corners[0], &corners[3], color);
	drawWireLine(&corners[3], &corners[2], color);
	drawWireLine(&corners[2], &corners[1], color);
	drawWireLine(&corners[1], &corners[0], color);
	drawWireLine(&corners[4], &corners[7], color);
	drawWireLine(&corners[7], &corners[6], color);
	drawWireLine(&corners[6], &corners[5], color);
	drawWireLine(&corners[5], &corners[4], color);
	drawWireLine(&corners[4], &corners[0], color);
	drawWireLine(&corners[5], &corners[1], color);
	drawWireLine(&corners[7], &corners[3], color);
	drawWireLine(&corners[6], &corners[2], color);
}

void Gk3Engine::drawWireLine(const Vec3 *first, const Vec3 *second, uint32 color) {
	GVertex vertices[kMaxClipVertices];

	vertices[0].x = first->x;
	vertices[0].y = first->y;
	vertices[0].z = first->z;
	vertices[1].x = second->x;
	vertices[1].y = second->y;
	vertices[1].z = second->z;

	if (clipPolygon(vertices, 2, 63, 1) >= 2) {
		projectVertices(vertices, 2);
		vertices[0].color = color;
		vertices[1].color = color;

		if (g_engine->isHardwareRenderer())
			drawWireLineHardware(vertices, 2);
		else
			drawLines(vertices, 2);
	}
}

GTexture *Gk3Engine::getTexMgrDebugTexture(int32 width, int32 height) {
	int32 bytes = 2 * width * height;
	const char *name;

	if (bytes >= 0x20000)
		name = "TexMgr128K";
	else if (bytes >= 0x10000)
		name = "TexMgr64K";
	else if (bytes >= 0x8000)
		name = "TexMgr32K";
	else
		name = "TexMgrOther";

	int handle = loadTexture(name, 0, 1, 2);
	return getTexture(handle);
}

} // End of namespace Gk3
