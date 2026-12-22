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
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/soft_light_tables.h"
#include "gk3/graphics/soft_multiply_tables.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const int32 kMaxTriangleVertices = 12;
static const float kFixedPointScale = 65536.0f;
static const float kRoundingBias = 0.5f;
static const float kMinTriangleArea = 0.001f;
static const float kMinEdgeHeight = 0.000001f;

void Gk3Engine::drawFlatRows(int32 yStart, int32 yEnd) {
	SoftRasterState *raster = g_engine->getRasterState();

	if (yEnd <= yStart)
		return;

	int32 rowsLeft = yEnd - yStart;
	int32 rowOffset = raster->softRowOffsets[yStart];

	while (true) {
		int32 left = raster->flatLeftX >> 16;
		int32 count = (raster->flatRightX >> 16) - left;
		if (count > 0) {
			uint32 zFixed = raster->flatLeftZ;
			int32 offset = rowOffset + 2 * left;
			int32 end = offset + 2 * count;
			uint16 color = raster->softFlatColor;

			do {
				uint32 current = zFixed;

				zFixed += raster->flatDzDx;

				uint16 depth = (uint16)(current >> 16);

				offset += 2;

				uint16 *depthPixel = (uint16 *)((byte *)raster->softDepthBufferBits + offset - 2);
				if (depth < *depthPixel) {
					*depthPixel = depth;
					*(uint16 *)((byte *)raster->softBackBufferBits + offset - 2) = color;
				}
			} while (offset < end);
		}

		raster->flatLeftX += raster->flatLeftDxDy;
		raster->flatRightX += raster->flatRightDxDy;
		rowOffset += raster->softRowPitchBytes;
		raster->flatLeftZ += raster->flatDzDy;

		if (rowsLeft <= 1)
			break;

		rowsLeft--;
	}
}

void Gk3Engine::drawFlatTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors) {
	SoftRasterState *raster = g_engine->getRasterState();
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();

	raster->statTrianglesSubmitted += faceCount;

	if (clipFlags) {
		for (int32 i = 0; i < faceCount; i++) {
			uint32 color = faceColors[i];
			GVertex clipped[kMaxTriangleVertices];

			raster->softFlatColor = (uint16)(lightTables->getGreenTable()[64 * (((color >> 8) & 0xFF) >> 2) + 63] | lightTables->getRedTable()[64 * (((color >> 16) & 0xFF) >> 2) + 63] | lightTables->getBlueTable()[64 * ((color & 0xFF) >> 2) + 63]);

			clipped[0] = vertices[faces[4 * i]];
			clipped[1] = vertices[faces[4 * i + 1]];
			clipped[2] = vertices[faces[4 * i + 2]];

			int32 clippedCount = clipPolygon(clipped, 3, clipFlags, 0);
			if (clippedCount >= 3) {
				projectFlatVertices(clipped, clippedCount);

				for (int32 k = 1; k < clippedCount - 1; k++)
					drawFlatTriangle(&clipped[0], &clipped[k], &clipped[k + 1]);
			}
		}
	} else {
		projectFlatVertices(vertices, vertexCount);

		for (int32 i = 0; i < faceCount; i++) {
			uint32 color = faceColors[i];

			raster->softFlatColor = (uint16)(lightTables->getGreenTable()[64 * (((color >> 8) & 0xFF) >> 2) + 63] | lightTables->getRedTable()[64 * (((color >> 16) & 0xFF) >> 2) + 63] | lightTables->getBlueTable()[64 * ((color & 0xFF) >> 2) + 63]);
			drawFlatTriangle(&vertices[faces[4 * i]], &vertices[faces[4 * i + 1]], &vertices[faces[4 * i + 2]]);
		}
	}
}

void Gk3Engine::projectFlatVertices(GVertex *vertices, int32 count) {
	SoftRasterState *raster = g_engine->getRasterState();

	for (int32 i = 0; i < count; i++) {
		GVertex *vertex = &vertices[i];
		float inverseZ = 1.0f / vertex->z;
		float screenX = vertex->x * raster->projHalfWidth * inverseZ + raster->projCenterX;
		float screenY = raster->projCenterY - vertex->y * raster->projHalfHeight * inverseZ;
		float depth = inverseZ * raster->projDepthBias + raster->projDepthScale;
		float roundedX = screenX + kRoundingBias;
		float roundedY = screenY + kRoundingBias;
		int32 depthFixed = floatToInt32(depth);
		int32 fixedY = floatToInt32(roundedY);
		int32 fixedX = floatToInt32(roundedX * kFixedPointScale);

		vertex->x = screenX;
		vertex->y = screenY;
		vertex->z = depth;
		vertex->rhw = Gk3Engine::intBitsToFloat((int32)((uint32)depthFixed << 16));
		vertex->v2 = Gk3Engine::intBitsToFloat(fixedY);
		vertex->u2 = Gk3Engine::intBitsToFloat(fixedX);

		int32 column = (uint32)fixedX >> 16;
		if (column < raster->softExtentsLeft)
			raster->softExtentsLeft = column;

		if (column > raster->softExtentsRight)
			raster->softExtentsRight = column;

		if (fixedY < raster->softExtentsTop)
			raster->softExtentsTop = fixedY;

		if (fixedY > raster->softExtentsBottom)
			raster->softExtentsBottom = fixedY;
	}
}

void Gk3Engine::drawFlatTriangle(GVertex *first, GVertex *second, GVertex *third) {
	SoftRasterState *raster = g_engine->getRasterState();
	GVertex *a = first;
	GVertex *b = second;
	GVertex *c = third;
	float deltaY2 = c->y - a->y;
	float deltaY1 = b->y - a->y;
	float area = (b->x - a->x) * deltaY2 - (c->x - a->x) * deltaY1;
	if (area < kMinTriangleArea)
		return;

	float depthGradient = (b->z - a->z) * deltaY2 - (c->z - a->z) * deltaY1;
	float inverseArea = kFixedPointScale / area;

	raster->statTrianglesDrawn++;

	while (true) {
		int32 topY = Gk3Engine::floatBitsToInt(a->v2);
		if (topY <= Gk3Engine::floatBitsToInt(b->v2) && topY <= Gk3Engine::floatBitsToInt(c->v2))
			break;

		GVertex *rotated = a;

		a = b;
		b = c;
		c = rotated;
	}

	raster->flatDzDx = floatToInt32(inverseArea * depthGradient);

	float leftHeight = c->y - a->y;
	if (leftHeight > kMinEdgeHeight) {
		float scale = kFixedPointScale / leftHeight;

		raster->flatLeftX = Gk3Engine::floatBitsToInt(a->u2);
		raster->flatLeftZ = Gk3Engine::floatBitsToInt(a->rhw);

		float depthStep = (c->z - a->z) * scale;

		raster->flatLeftDxDy = floatToInt32((c->x - a->x) * scale);
		raster->flatDzDy = floatToInt32(depthStep);
	}

	float rightHeight = b->y - a->y;
	if (rightHeight > kMinEdgeHeight) {
		float deltaX = b->x - a->x;

		raster->flatRightX = Gk3Engine::floatBitsToInt(a->u2);
		raster->flatRightDxDy = floatToInt32(deltaX * kFixedPointScale / rightHeight);
	}

	int32 rowB = Gk3Engine::floatBitsToInt(b->v2);
	int32 rowC = Gk3Engine::floatBitsToInt(c->v2);
	if (rowB >= rowC) {
		int32 rowA = Gk3Engine::floatBitsToInt(a->v2);
		if (rowB > rowA) {
			drawFlatRows(rowA, rowC);

			float lowerHeight = b->y - c->y;
			if (lowerHeight > kMinEdgeHeight) {
				float scale = kFixedPointScale / lowerHeight;

				raster->flatLeftX = Gk3Engine::floatBitsToInt(c->u2);
				raster->flatLeftZ = Gk3Engine::floatBitsToInt(c->rhw);

				float depthStep = (b->z - c->z) * scale;

				raster->flatLeftDxDy = floatToInt32((b->x - c->x) * scale);
				raster->flatDzDy = floatToInt32(depthStep);
			}

			drawFlatRows(rowC, rowB);
		}
	} else {
		drawFlatRows(Gk3Engine::floatBitsToInt(a->v2), rowB);

		float lowerHeight = c->y - b->y;
		if (lowerHeight > kMinEdgeHeight) {
			float deltaX = c->x - b->x;

			raster->flatRightX = Gk3Engine::floatBitsToInt(b->u2);
			raster->flatRightDxDy = floatToInt32(deltaX * kFixedPointScale / lowerHeight);
		}

		drawFlatRows(rowB, rowC);
	}
}

void Gk3Engine::drawLines(GVertex *vertices, int32 count) {
	SoftRasterState *raster = g_engine->getRasterState();

	for (int32 i = 0; i < count - 1; i++) {
		GVertex *start = &vertices[i];
		GVertex *end = &vertices[i + 1];
		uint16 color = (uint16)packRgbPixel((start->color >> 16) & 0xFF, (start->color >> 8) & 0xFF, start->color & 0xFF);
		float deltaX = end->x - start->x;
		float deltaY = end->y - start->y;
		float deltaZ = end->z - start->z;
		GVertex *first = start;
		GVertex *second = end;

		if (fabs(deltaY) >= fabs(deltaX)) {
			if (deltaY < 0.0f) {
				first = end;
				second = start;
			}

			int32 row = (int32)(first->y + 0.5f);
			int32 endRow = (int32)(second->y + 0.5f);
			float scaledX = (first->x + 0.5f) * 65536.0f;
			int32 xFixed = (int32)scaledX;

			if (row < endRow) {
				float stepX = deltaX / deltaY * 65536.0f;
				float stepZ = deltaZ / deltaY * 65536.0f;
				int32 xStep = floatToInt32(stepX);
				int32 zStep = floatToInt32(stepZ);
				uint32 zFixed = (uint32)(int64)(first->z * 65536.0f);

				do {
					int32 column = xFixed >> 16;
					if (column >= raster->viewportLeft && column < raster->viewportRight) {
						uint32 index = column + ((uint32)raster->softRowOffsets[row] >> 1);
						uint16 depth = (uint16)(zFixed >> 16);
						if (depth < raster->softDepthBufferBits[index]) {
							raster->softDepthBufferBits[index] = depth;
							raster->softBackBufferBits[index] = color;
						}

						xFixed += xStep;
						zFixed += zStep;
					}

					row++;
				} while (row < endRow);
			}
		} else {
			if (deltaX < 0.0f) {
				first = end;
				second = start;
			}

			int32 column = (int32)(first->x + 0.5f);
			int32 endColumn = (int32)(second->x + 0.5f);
			float scaledY = (first->y + 0.5f) * 65536.0f;
			int32 yFixed = (int32)scaledY;

			if (column < endColumn) {
				float stepY = deltaY / deltaX * 65536.0f;
				float stepZ = deltaZ / deltaX * 65536.0f;
				int32 yStep = floatToInt32(stepY);
				int32 zStep = floatToInt32(stepZ);
				uint32 zFixed = (uint32)(int64)(first->z * 65536.0f);

				do {
					if (yFixed >= raster->viewportTop && (yFixed >> 16) < raster->viewportBottom) {
						uint32 index = column + ((uint32)raster->softRowOffsets[yFixed >> 16] >> 1);
						uint16 depth = (uint16)(zFixed >> 16);
						if (depth < raster->softDepthBufferBits[index]) {
							raster->softDepthBufferBits[index] = depth;
							raster->softBackBufferBits[index] = color;
						}

						yFixed += yStep;
						zFixed += zStep;
					}

					column++;
				} while (column < endColumn);
			}
		}

		float lowX = second->x;

		if (second->x >= first->x)
			lowX = first->x;

		float roundedLeft = lowX + 0.5f;
		int32 extentLeft = (int32)roundedLeft;
		if (extentLeft < raster->softExtentsLeft)
			raster->softExtentsLeft = extentLeft;

		GVertex *right = first;

		if (first->x < second->x)
			right = second;

		float roundedRight = right->x + 0.5f;
		int32 extentRight = (int32)roundedRight;
		if (raster->softExtentsRight < extentRight)
			raster->softExtentsRight = extentRight;

		float lowY = second->y;

		if (second->y >= first->y)
			lowY = first->y;

		float roundedTop = lowY + 0.5f;
		int32 extentTop = (int32)roundedTop;
		if (extentTop < raster->softExtentsTop)
			raster->softExtentsTop = extentTop;

		float highY = second->y;

		if (first->y >= second->y)
			highY = first->y;

		float roundedBottom = highY + 0.5f;
		int32 extentBottom = (int32)roundedBottom;
		if (raster->softExtentsBottom < extentBottom)
			raster->softExtentsBottom = extentBottom;
	}
}

int32 Gk3Engine::floatToInt32(double value) {
	if (!(value > -2147483649.0 && value < 2147483648.0))
		return (int32)0x80000000;

	return (int32)value;
}

int32 Gk3Engine::floatBitsToInt(float value) {
	int32 result;

	memcpy(&result, &value, sizeof(result));
	return result;
}

float Gk3Engine::intBitsToFloat(int32 value) {
	float result;

	memcpy(&result, &value, sizeof(result));
	return result;
}

uint32 Gk3Engine::packRgbPixel(uint32 red, uint32 green, uint32 blue) {
	const PixelFormatInfo *format = getPixelFormat(0);
	return (red >> format->red.loss << format->red.shift) | (green >> format->green.loss << format->green.shift) | (blue >> format->blue.loss << format->blue.shift);
}

void Gk3Engine::initBlendMasks() {
	SoftRasterState *raster = g_engine->getRasterState();
	const PixelFormatInfo *format = getPixelFormat(0);

	raster->softColorKey = 0xFFFF;
	raster->softHalveMask = ~((uint16)(0x80u >> format->red.loss << format->red.shift) | (uint16)(0x80u >> format->green.loss << format->green.shift) | (uint16)(0x80u >> format->blue.loss << format->blue.shift));
}

void Gk3Engine::endSceneSoftware() {
}

} // End of namespace Gk3
