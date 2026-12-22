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
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const float kFixedPointScale = 65536.0f;
static const float kMinEdgeHeight = 0.000001f;

void Gk3Engine::drawShadowQuad(const Vec3 *corner0, const Vec3 *corner1) {
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();
	GVertex quad[4];

	memset(quad, 0, sizeof(quad));

	Vec3 corner;

	state->viewMatrix.transformPoints(&quad[0].x, &corner0->x, 1, 12);

	corner.x = corner1->x;
	corner.y = corner0->y;
	corner.z = corner0->z;
	state->viewMatrix.transformPoints(&quad[1].x, &corner.x, 1, 12);
	state->viewMatrix.transformPoints(&quad[2].x, &corner1->x, 1, 12);

	corner.x = corner0->x;
	corner.y = corner1->y;
	corner.z = corner1->z;
	state->viewMatrix.transformPoints(&quad[3].x, &corner.x, 1, 12);

	quad[0].u = raster->shadowUvMin;
	quad[0].v = raster->shadowUvMin;
	quad[1].u = raster->shadowUvMax;
	quad[1].v = raster->shadowUvMin;
	quad[2].u = raster->shadowUvMax;
	quad[2].v = raster->shadowUvMax;
	quad[3].u = raster->shadowUvMin;
	quad[3].v = raster->shadowUvMax;
	g_engine->resetDrawnExtents();

	uint16 faces[4];
	uint32 faceColor = 0xFFFFFFFF;

	faces[0] = 0;
	faces[1] = 1;
	faces[2] = 2;
	faces[3] = 0;

	for (int32 i = 0; i < 2; i++) {
		GVertex triangle[3];

		triangle[0] = quad[0];
		triangle[1] = quad[i + 1];
		triangle[2] = quad[i + 2];

		if (g_engine->isHardwareRenderer())
			drawFacesHardware(triangle, 3, faces, 1, 0x3F, &faceColor, true);
		else
			drawPerspectiveTriangles(triangle, 3, faces, 1, 0x3F, &faceColor, true);
	}
}

void Gk3Engine::fillShadowTriangle(GVertex *first, GVertex *second, GVertex *third) {
	SoftRasterState *raster = g_engine->getRasterState();
	GVertex *a = first;
	GVertex *b = second;
	GVertex *c = third;

	if ((third->y - first->y) * (second->x - first->x) - (second->y - first->y) * (third->x - first->x) < 0.001f)
		return;

	raster->statTrianglesDrawn++;

	while (true) {
		int32 topRow = floatBitsToInt(a->v2);
		if (topRow <= floatBitsToInt(b->v2) && topRow <= floatBitsToInt(c->v2))
			break;

		GVertex *rotated = a;

		a = b;
		b = c;
		c = rotated;
	}

	int32 topRow = floatBitsToInt(a->v2);
	int32 rowB = floatBitsToInt(b->v2);
	int32 rowC = floatBitsToInt(c->v2);
	if (topRow >= rowB && topRow >= rowC)
		return;

	float leftHeight = c->y - a->y;
	if (leftHeight > kMinEdgeHeight) {
		float slope = (c->x - a->x) * (1.0f / leftHeight) * kFixedPointScale;

		raster->shadowLeftEdgeSlope = floatToInt32(slope);
		raster->shadowLeftEdgeX = floatBitsToInt(a->u2);
	}

	float rightHeight = b->y - a->y;
	if (rightHeight > kMinEdgeHeight) {
		float slope = (b->x - a->x) / rightHeight * kFixedPointScale;

		raster->shadowRightEdgeSlope = floatToInt32(slope);
		raster->shadowRightEdgeX = floatBitsToInt(a->u2);
	}

	if (rowB >= rowC) {
		if (rowB > topRow) {
			fillShadowRows(topRow, rowC);

			float lowerHeight = b->y - c->y;
			if (lowerHeight > kMinEdgeHeight) {
				float slope = (b->x - c->x) * (1.0f / lowerHeight) * kFixedPointScale;

				raster->shadowLeftEdgeSlope = floatToInt32(slope);
				raster->shadowLeftEdgeX = floatBitsToInt(c->u2);
			}

			fillShadowRows(rowC, rowB);
		}
	} else {
		fillShadowRows(topRow, rowB);

		float lowerHeight = c->y - b->y;
		if (lowerHeight > kMinEdgeHeight) {
			float slope = (c->x - b->x) / lowerHeight * kFixedPointScale;

			raster->shadowRightEdgeSlope = floatToInt32(slope);
			raster->shadowRightEdgeX = floatBitsToInt(b->u2);
		}

		fillShadowRows(rowB, rowC);
	}
}

void Gk3Engine::fillShadowRows(int32 firstRow, int32 endRow) {
	SoftRasterState *raster = g_engine->getRasterState();
	uint32 index = (uint32)raster->softRowOffsets[firstRow] >> 1;

	for (int32 row = firstRow; row < endRow; row++) {
		int32 count = (raster->shadowRightEdgeX >> 16) - (raster->shadowLeftEdgeX >> 16);
		if (count > 0)
			fillWords16(&raster->softBackBufferBits[index + (raster->shadowLeftEdgeX >> 16)], raster->softFlatColor, count);

		raster->shadowLeftEdgeX += raster->shadowLeftEdgeSlope;
		index += raster->softRowPitchPixels;
		raster->shadowRightEdgeX += raster->shadowRightEdgeSlope;
	}
}

Vec2 *Gk3Engine::minPoint2(Vec2 *out, const Vec2 *first, const Vec2 *second) {
	const float *y = &second->y;
	const float *x = &second->x;

	if (second->y >= first->y)
		y = &first->y;

	if (second->x >= first->x)
		x = &first->x;

	float resultX = *x;
	float resultY = *y;

	out->x = resultX;
	out->y = resultY;
	return out;
}

Vec2 *Gk3Engine::maxPoint2(Vec2 *out, const Vec2 *first, const Vec2 *second) {
	const float *y = &second->y;
	const float *x = &second->x;

	if (first->y >= second->y)
		y = &first->y;

	if (first->x >= second->x)
		x = &first->x;

	float resultX = *x;
	float resultY = *y;

	out->x = resultX;
	out->y = resultY;
	return out;
}

} // End of namespace Gk3
