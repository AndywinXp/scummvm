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
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/soft_light_tables.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const int32 kMaxTriangleVertices = 12;
static const float kFixedScale = 65536.0f;
static const float kRoundingBias = 0.5f;
static const float kMinTriangleArea = 0.001f;
static const float kMinEdgeHeight = 0.000001f;
static const float kMipTexelDensity = 0.7f;

void Gk3Engine::drawAffineTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors) {
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();
	GTexture *texture = state->currentTexture;

	raster->statTrianglesSubmitted += faceCount;
	texture->lockMipBits(0);

	if (clipFlags) {
		for (int32 i = 0; i < faceCount; i++) {
			GVertex clipped[kMaxTriangleVertices];

			clipped[0] = vertices[faces[4 * i]];
			clipped[1] = vertices[faces[4 * i + 1]];
			clipped[2] = vertices[faces[4 * i + 2]];

			int32 clippedCount = clipPolygon(clipped, 3, clipFlags, 1);
			if (clippedCount >= 3) {
				projectAffineVertices(clipped, clippedCount);
				selectAffineTriangleMipLevel(&clipped[0], &clipped[1], &clipped[2]);
				setupAffineTexelAddressing();
				raster->softTextureBits = (const uint16 *)texture->lockMipBits(state->softMipLevel);

				if ((texture->getSurface(0)->getFlags() & 1) != 0)
					prepareAffineRowsColorKey(faceColors[i]);
				else
					prepareAffineRowsOpaque(faceColors[i]);

				scaleTexCoordsToTexels(clipped, clippedCount);

				for (int32 k = 1; k < clippedCount - 1; k++)
					drawAffineTriangle(&clipped[0], &clipped[k], &clipped[k + 1]);

				texture->unlockMipBits(state->softMipLevel);
			}
		}
	} else {
		projectAffineVertices(vertices, vertexCount);

		for (int32 i = 0; i < faceCount; i++) {
			GVertex corners[3];

			corners[0] = vertices[faces[4 * i]];
			corners[1] = vertices[faces[4 * i + 1]];
			corners[2] = vertices[faces[4 * i + 2]];
			selectAffineTriangleMipLevel(&corners[0], &corners[1], &corners[2]);
			setupAffineTexelAddressing();
			raster->softTextureBits = (const uint16 *)texture->lockMipBits(state->softMipLevel);

			if ((texture->getSurface(0)->getFlags() & 1) != 0)
				prepareAffineRowsColorKey(faceColors[i]);
			else
				prepareAffineRowsOpaque(faceColors[i]);

			scaleTexCoordsToTexels(corners, 3);
			drawAffineTriangle(&corners[0], &corners[1], &corners[2]);
			texture->unlockMipBits(state->softMipLevel);
		}
	}

	texture->unlockMipBits(0);
}

void Gk3Engine::setupAffineTexelAddressing() {
	SoftRasterState *raster = g_engine->getRasterState();
	int32 heightBits = highestSetBit(raster->softTextureHeight);
	if (!heightBits)
		heightBits = 1;

	raster->affineVShift = 16 - heightBits;
	raster->affineUShift = 16 - raster->softTextureWidthLog2 - heightBits;
	if (raster->affineUShift < 0 || raster->affineVShift < 0)
		warning("Gk3Engine::setupAffineTexelAddressing(): texture of %d by %d texels is too large", raster->softTextureWidth, raster->softTextureHeight);

	raster->affineVMask = (uint32)raster->softTextureMaskV << (16 - heightBits + 16);
	raster->affineUMask = 0xFFFFFFFFu >> heightBits;
	raster->affineTexIndexShift = 32 - raster->softTextureWidthLog2 - heightBits;
}

void Gk3Engine::selectAffineTriangleMipLevel(const GVertex *first, const GVertex *second, const GVertex *third) {
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();
	GTexture *texture = state->currentTexture;
	float screenArea = fabs((third->y - first->y) * (second->x - first->x) - (second->y - first->y) * (third->x - first->x));
	float uvArea = fabs((second->u - first->u) * (third->v - first->v) - (second->v - first->v) * (third->u - first->u));
	Point size;

	texture->getMipSize(&size, 0);

	int32 level = 0;
	float estimate = size.x * size.y * kMipTexelDensity * uvArea;

	state->softMipLevel = 0;

	if (texture->getMipLevelCount() > 1) {
		do {
			if (estimate <= screenArea)
				break;

			estimate = estimate * 0.25f;
			level++;
			state->softMipLevel = level;
		} while (level + 1 < texture->getMipLevelCount());
	}

	texture->getMipSize(&size, level);
	raster->softTextureWidth = size.x;
	raster->softTextureHeight = size.y;
	raster->softTextureWidthLog2 = highestSetBit(raster->softTextureWidth);
	raster->softTextureMaskU = raster->softTextureWidth - 1;
	raster->softTextureMaskV = size.y - 1;
}

void Gk3Engine::scaleTexCoordsToTexels(GVertex *vertices, int32 count) {
	SoftRasterState *raster = g_engine->getRasterState();
	float widthScale = raster->softTextureWidth * kFixedScale;
	float heightScale = raster->softTextureHeight * kFixedScale;

	for (int32 i = 0; i < count; i++) {
		float scaledU = widthScale * vertices[i].u;

		vertices[i].u = scaledU;
		vertices[i].v = heightScale * vertices[i].v;
	}
}

void Gk3Engine::drawAffineTriangle(GVertex *first, GVertex *second, GVertex *third) {
	SoftRasterState *raster = g_engine->getRasterState();
	GVertex *top = first;
	GVertex *middle = second;
	GVertex *bottom = third;
	float deltaY2 = third->y - first->y;
	float deltaY1 = second->y - first->y;
	float area = (second->x - first->x) * deltaY2 - (third->x - first->x) * deltaY1;
	if (area < kMinTriangleArea)
		return;

	float gradientU = (second->u - first->u) * deltaY2 - (third->u - first->u) * deltaY1;
	float gradientV = (second->v - first->v) * deltaY2 - (third->v - first->v) * deltaY1;
	float gradientZ = (second->z - first->z) * deltaY2 - (third->z - first->z) * deltaY1;
	float inverseArea = 1.0f / area;

	raster->statTrianglesDrawn++;

	while (true) {
		int32 topRow = floatBitsToInt(top->v2);
		if (topRow <= floatBitsToInt(middle->v2) && topRow <= floatBitsToInt(bottom->v2))
			break;

		GVertex *rotated = top;

		top = middle;
		middle = bottom;
		bottom = rotated;
	}

	raster->affineDvDx = floatToInt32(gradientV * inverseArea);
	raster->affineDuDx = floatToInt32(gradientU * inverseArea);
	raster->affineDzDx = floatToInt32(inverseArea * gradientZ * kFixedScale);

	float leftHeight = bottom->y - top->y;

	raster->affineDuDx = (int32)((uint32)raster->affineDuDx << (raster->affineUShift & 31));
	raster->affineDvDx = (int32)((uint32)raster->affineDvDx << (raster->affineVShift & 31));

	if (leftHeight > kMinEdgeHeight) {
		float inverseHeight = 1.0f / leftHeight;

		raster->affineLeftX = floatBitsToInt(top->u2);
		raster->affineLeftZ = floatBitsToInt(top->rhw);

		float stepX = (bottom->x - top->x) * (inverseHeight * kFixedScale);
		float stepV = (bottom->v - top->v) * inverseHeight;
		float stepU = (bottom->u - top->u) * inverseHeight;

		raster->affineLeftDzDy = floatToInt32((bottom->z - top->z) * (inverseHeight * kFixedScale));
		raster->affineLeftDuDy = floatToInt32(stepU);
		raster->affineLeftDvDy = floatToInt32(stepV);
		raster->affineLeftDxDy = floatToInt32(stepX);
		raster->affineLeftV = (int32)((uint32)floatToInt32(top->v) << (raster->affineVShift & 31));
		raster->affineLeftDvDy = (int32)((uint32)floatToInt32(stepV) << (raster->affineVShift & 31));
		raster->affineLeftU = (int32)((uint32)floatToInt32(top->u) << (raster->affineUShift & 31));
		raster->affineLeftDuDy = (int32)((uint32)floatToInt32(stepU) << (raster->affineUShift & 31));
	}

	float rightHeight = middle->y - top->y;
	if (rightHeight > kMinEdgeHeight) {
		float deltaX = middle->x - top->x;

		raster->affineRightX = floatBitsToInt(top->u2);
		raster->affineRightDxDy = floatToInt32(deltaX * kFixedScale / rightHeight);
	}

	int32 middleRow = floatBitsToInt(middle->v2);
	if (middleRow >= floatBitsToInt(bottom->v2)) {
		int32 topRow = floatBitsToInt(top->v2);
		if (middleRow > topRow) {
			drawAffineRows(topRow, floatBitsToInt(bottom->v2));

			float lowerHeight = middle->y - bottom->y;
			if (lowerHeight > kMinEdgeHeight) {
				float inverseHeight = 1.0f / lowerHeight;

				raster->affineLeftX = floatBitsToInt(bottom->u2);
				raster->affineLeftZ = floatBitsToInt(bottom->rhw);

				float stepX = (middle->x - bottom->x) * (inverseHeight * kFixedScale);
				float stepV = (middle->v - bottom->v) * inverseHeight;
				float stepU = (middle->u - bottom->u) * inverseHeight;

				raster->affineLeftDzDy = floatToInt32((middle->z - bottom->z) * (inverseHeight * kFixedScale));
				raster->affineLeftDuDy = floatToInt32(stepU);
				raster->affineLeftDvDy = floatToInt32(stepV);
				raster->affineLeftDxDy = floatToInt32(stepX);
				raster->affineLeftV = (int32)((uint32)floatToInt32(bottom->v) << (raster->affineVShift & 31));
				raster->affineLeftDvDy = (int32)((uint32)floatToInt32(stepV) << (raster->affineVShift & 31));
				raster->affineLeftU = (int32)((uint32)floatToInt32(bottom->u) << (raster->affineUShift & 31));
				raster->affineLeftDuDy = (int32)((uint32)floatToInt32(stepU) << (raster->affineUShift & 31));
			}

			drawAffineRows(floatBitsToInt(bottom->v2), middleRow);
		}
	} else {
		drawAffineRows(floatBitsToInt(top->v2), middleRow);

		float lowerHeight = bottom->y - middle->y;
		if (lowerHeight > kMinEdgeHeight) {
			float deltaX = bottom->x - middle->x;

			raster->affineRightX = floatBitsToInt(middle->u2);
			raster->affineRightDxDy = floatToInt32(deltaX * kFixedScale / lowerHeight);
		}

		drawAffineRows(middleRow, floatBitsToInt(bottom->v2));
	}
}

void Gk3Engine::drawAffineRows(int32 yStart, int32 yEnd) {
	SoftRasterState *raster = g_engine->getRasterState();

	if (raster->affineRowsMode == kAffineRowsModeColorKey)
		drawAffineRowsColorKey(yStart, yEnd);
	else
		drawAffineRowsOpaque(yStart, yEnd);
}

void Gk3Engine::prepareAffineRowsOpaque(uint32 color) {
	SoftRasterState *raster = g_engine->getRasterState();
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();

	raster->affineRowsMode = kAffineRowsModeOpaque;
	raster->affineLightRedRow = lightTables->getRedTable() + 64 * (((color >> 16) & 0xFF) >> 2);
	raster->affineLightGreenRow = lightTables->getGreenTable() + 64 * (((color >> 8) & 0xFF) >> 2);
	raster->affineLightBlueRow = lightTables->getBlueTable() + 64 * ((color & 0xFF) >> 2);
}

void Gk3Engine::prepareAffineRowsColorKey(uint32 color) {
	SoftRasterState *raster = g_engine->getRasterState();
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();

	raster->affineRowsMode = kAffineRowsModeColorKey;
	raster->affineLightRedRow = lightTables->getRedTable() + 64 * (((color >> 16) & 0xFF) >> 2);
	raster->affineLightGreenRow = lightTables->getGreenTable() + 64 * (((color >> 8) & 0xFF) >> 2);
	raster->affineLightBlueRow = lightTables->getBlueTable() + 64 * ((color & 0xFF) >> 2);
}

void Gk3Engine::drawAffineRowsOpaque(int32 yStart, int32 yEnd) {
	SoftRasterState *raster = g_engine->getRasterState();
	int32 rowsLeft = yEnd - yStart;
	if (rowsLeft <= 0)
		return;

	int32 rowOffset = raster->softRowOffsets[yStart];

	while (true) {
		int32 left = raster->affineLeftX >> 16;
		int32 count = (raster->affineRightX >> 16) - left;
		if (count > 0) {
			int32 offset = rowOffset + 2 * left;
			int32 end = offset + 2 * count;
			uint32 u = raster->affineLeftU;
			uint32 v = raster->affineLeftV;
			uint32 z = raster->affineLeftZ;

			do {
				uint16 zValue = (uint16)(z >> 16);
				uint16 *depth = (uint16 *)((byte *)raster->softDepthBufferBits + offset);

				z += raster->affineDzDx;

				if (zValue < *depth) {
					uint32 index = ((v & raster->affineVMask) | (u & raster->affineUMask)) >> raster->affineTexIndexShift;
					uint32 texel = raster->softTextureBits[index];

					*depth = zValue;
					*(uint16 *)((byte *)raster->softBackBufferBits + offset) = (uint16)(raster->affineLightBlueRow[(texel & 0x1F) * 2] | raster->affineLightRedRow[(texel & 0xF800) >> 10] | raster->affineLightGreenRow[(texel & 0x7E0) >> 5]);
				}

				u += raster->affineDuDx;
				v += raster->affineDvDx;
				offset += 2;
			} while (offset < end);
		}

		raster->affineLeftX += raster->affineLeftDxDy;
		raster->affineRightX += raster->affineRightDxDy;
		raster->affineLeftU += raster->affineLeftDuDy;
		raster->affineLeftV += raster->affineLeftDvDy;
		raster->affineLeftZ += raster->affineLeftDzDy;
		rowOffset += raster->softRowPitchBytes;
		rowsLeft--;

		if (rowsLeft <= 0)
			break;
	}
}

void Gk3Engine::drawAffineRowsColorKey(int32 yStart, int32 yEnd) {
	SoftRasterState *raster = g_engine->getRasterState();
	int32 rowsLeft = yEnd - yStart;
	if (rowsLeft <= 0)
		return;

	int32 rowOffset = raster->softRowOffsets[yStart];

	while (true) {
		int32 left = raster->affineLeftX >> 16;
		int32 count = (raster->affineRightX >> 16) - left;
		if (count > 0) {
			int32 offset = rowOffset + 2 * left;
			int32 end = offset + 2 * count;
			uint32 u = raster->affineLeftU;
			uint32 v = raster->affineLeftV;
			uint32 z = raster->affineLeftZ;

			do {
				uint16 zValue = (uint16)(z >> 16);
				uint16 *depth = (uint16 *)((byte *)raster->softDepthBufferBits + offset);

				z += raster->affineDzDx;

				if (zValue < *depth) {
					uint32 index = ((v & raster->affineVMask) | (u & raster->affineUMask)) >> raster->affineTexIndexShift;
					uint32 texel = raster->softTextureBits[index];
					if (texel != 0xF81F) {
						*depth = zValue;
						*(uint16 *)((byte *)raster->softBackBufferBits + offset) = (uint16)(raster->affineLightRedRow[(texel & 0xF800) >> 10] | raster->affineLightGreenRow[(texel & 0x7E0) >> 5] | raster->affineLightBlueRow[(texel & 0x1F) * 2]);
					}
				}

				u += raster->affineDuDx;
				v += raster->affineDvDx;
				offset += 2;
			} while (offset < end);
		}

		raster->affineLeftX += raster->affineLeftDxDy;
		raster->affineRightX += raster->affineRightDxDy;
		raster->affineLeftU += raster->affineLeftDuDy;
		raster->affineLeftV += raster->affineLeftDvDy;
		rowOffset += raster->softRowPitchBytes;
		raster->affineLeftZ += raster->affineLeftDzDy;
		rowsLeft--;

		if (rowsLeft <= 0)
			break;
	}
}

void Gk3Engine::projectAffineVertices(GVertex *vertices, int32 count) {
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
		int32 fixedX = floatToInt32(roundedX * kFixedScale);

		vertex->x = screenX;
		vertex->y = screenY;
		vertex->z = depth;
		vertex->rhw = intBitsToFloat((int32)((uint32)depthFixed << 16));
		vertex->v2 = intBitsToFloat(fixedY);
		vertex->u2 = intBitsToFloat(fixedX);

		int32 column = fixedX >> 16;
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

} // End of namespace Gk3
