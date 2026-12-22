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
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/soft_light_tables.h"
#include "gk3/graphics/soft_multiply_tables.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

static const int32 kMaxTriangleVertices = 12;
static const float kFixedPointScale = 65536.0f;
static const float kMinTriangleArea = 0.001f;
static const float kMinEdgeHeight = 0.000001f;
static const float kMipTexelDensity = 0.7f;

void Gk3Engine::drawPerspectiveTriangles(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors, bool translucent) {
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();
	GTexture *texture = state->currentTexture;

	texture->lockMipBits(0);

	if (translucent) {
		buildSpanLoopShadow();
		raster->scanlineMode = kScanlineModeBlended;
	} else {
		raster->scanlineMode = kScanlineModeTextured;
	}

	raster->statTrianglesSubmitted += faceCount;

	if (clipFlags) {
		for (int32 i = 0; i < faceCount; i++) {
			GVertex clipped[kMaxTriangleVertices];

			clipped[0] = vertices[faces[4 * i]];
			clipped[1] = vertices[faces[4 * i + 1]];
			clipped[2] = vertices[faces[4 * i + 2]];

			int32 clippedCount = clipPolygon(clipped, 3, clipFlags, 1);
			if (clippedCount >= 3) {
				projectPerspectiveVertices(clipped, clippedCount);
				selectTriangleMipLevel(&clipped[0], &clipped[1], &clipped[2]);

				if (!translucent) {
					GSurface *surface = texture->getSurface(0);
					if (surface->getFormat() == 3) {
						if ((surface->getFlags() & 1) != 0)
							buildSpanLoopLitColorKey(faceColors[i]);
						else
							buildSpanLoopLit(faceColors[i]);
					} else if (surface->getFormat() == 0) {
						if ((surface->getFlags() & 1) != 0)
							buildSpanLoopColorKey();
						else
							buildSpanLoopOpaque();
					}
				}

				premultiplyTexCoords(clipped, clippedCount);
				raster->softTextureBits = (const uint16 *)texture->lockMipBits(state->softMipLevel);

				for (int32 k = 1; k < clippedCount - 1; k++)
					drawTexturedTriangle(&clipped[0], &clipped[k], &clipped[k + 1]);

				texture->unlockMipBits(state->softMipLevel);
			}
		}
	} else {
		raster->softTextureBits = nullptr;
		projectPerspectiveVertices(vertices, vertexCount);

		for (int32 i = 0; i < faceCount; i++) {
			GVertex corners[3];

			corners[0] = vertices[faces[4 * i]];
			corners[1] = vertices[faces[4 * i + 1]];
			corners[2] = vertices[faces[4 * i + 2]];
			selectTriangleMipLevel(&corners[0], &corners[1], &corners[2]);

			if (!translucent) {
				GSurface *surface = texture->getSurface(0);
				if (surface->getFormat() == 3) {
					if ((surface->getFlags() & 1) != 0)
						buildSpanLoopLitColorKey(faceColors[i]);
					else
						buildSpanLoopLit(faceColors[i]);
				} else if (surface->getFormat() == 0) {
					if ((surface->getFlags() & 1) != 0)
						buildSpanLoopColorKey();
					else
						buildSpanLoopOpaque();
				}
			}

			raster->softTextureBits = (const uint16 *)texture->lockMipBits(state->softMipLevel);
			premultiplyTexCoords(corners, 3);
			drawTexturedTriangle(&corners[0], &corners[1], &corners[2]);
			texture->unlockMipBits(state->softMipLevel);
		}
	}

	texture->unlockMipBits(0);
}

void Gk3Engine::projectPerspectiveVertices(GVertex *vertices, int32 count) {
	SoftRasterState *raster = g_engine->getRasterState();

	for (int32 i = 0; i < count; i++) {
		GVertex *vertex = &vertices[i];
		float inverseZ = 1.0f / vertex->z;

		vertex->rhw = inverseZ;

		float screenX = vertex->x * raster->projHalfWidth * inverseZ + raster->projCenterX;
		float screenY = raster->projCenterY - vertex->y * raster->projHalfHeight * inverseZ;
		float depth = inverseZ * raster->projDepthBias + raster->projDepthScale;
		float scaledX = screenX * 65536.0f;
		float biasedY = screenY + 0.5f;

		vertex->x = screenX;
		vertex->y = screenY;
		vertex->z = depth;

		int32 fixedX = floatToInt32(scaledX);
		int32 fixedY = floatToInt32(biasedY);

		vertex->u2 = intBitsToFloat(fixedX);
		vertex->v2 = intBitsToFloat(fixedY);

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

void Gk3Engine::premultiplyTexCoords(GVertex *vertices, int32 count) {
	SoftRasterState *raster = g_engine->getRasterState();
	float width = raster->softTextureWidth;
	float height = raster->softTextureHeight;

	for (int32 i = 0; i < count; i++) {
		GVertex *vertex = &vertices[i];
		float scale = width * vertex->rhw;

		vertex->u = scale * vertex->u;
		vertex->v = vertex->v * vertex->rhw * height;
	}
}

void Gk3Engine::selectTriangleMipLevel(const GVertex *first, const GVertex *second, const GVertex *third) {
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

void Gk3Engine::drawTexturedTriangle(GVertex *first, GVertex *second, GVertex *third) {
	SoftRasterState *raster = g_engine->getRasterState();
	GVertex *top = first;
	GVertex *middle = second;
	GVertex *bottom = third;
	float deltaY2 = third->y - first->y;
	float deltaY1 = second->y - first->y;
	float area = (second->x - first->x) * deltaY2 - (third->x - first->x) * deltaY1;
	if (area < kMinTriangleArea)
		return;

	raster->statTrianglesDrawn++;

	float inverseArea = 1.0f / area;
	float depthStep = ((second->z - first->z) * deltaY2 - (third->z - first->z) * deltaY1) * inverseArea * kFixedPointScale;
	float perEight = inverseArea * 8.0f;

	raster->spanDzDx = floatToInt32(depthStep);
	raster->spanDuOverZDx8 = ((second->u - first->u) * deltaY2 - (third->u - first->u) * deltaY1) * perEight;
	raster->spanDvOverZDx8 = ((second->v - first->v) * deltaY2 - (third->v - first->v) * deltaY1) * perEight;
	raster->spanDrhwDx8 = ((second->rhw - first->rhw) * deltaY2 - (third->rhw - first->rhw) * deltaY1) * perEight;

	while (true) {
		int32 topRow = floatBitsToInt(top->v2);
		if (topRow <= floatBitsToInt(middle->v2) && topRow <= floatBitsToInt(bottom->v2))
			break;

		GVertex *rotated = top;

		top = middle;
		middle = bottom;
		bottom = rotated;
	}

	float leftHeight = bottom->y - top->y;
	if (leftHeight > kMinEdgeHeight) {
		float inverseHeight = 1.0f / leftHeight;
		float stepX = (bottom->x - top->x) * inverseHeight * kFixedPointScale;

		raster->leftEdgeDxDy = floatToInt32(stepX);
		raster->leftEdgeDzDy = (bottom->z - top->z) * inverseHeight;
		raster->leftEdgeX = floatBitsToInt(top->u2);
		raster->leftEdgeZ = top->z;
		raster->leftEdgeDuOverZDy = (bottom->u - top->u) * inverseHeight;
		raster->leftEdgeDvOverZDy = (bottom->v - top->v) * inverseHeight;
		raster->leftEdgeDrhwDy = (bottom->rhw - top->rhw) * inverseHeight;
		raster->leftEdgeUOverZ = top->u;
		raster->leftEdgeVOverZ = top->v;
		raster->leftEdgeRhw = top->rhw;

		float offset = floatBitsToInt(top->v2) - top->y + 0.5f;
		float deltaX = floatToInt32(stepX) * offset;

		raster->leftEdgeX += floatToInt32(deltaX);
		raster->leftEdgeZ = raster->leftEdgeDzDy * offset + raster->leftEdgeZ;
		raster->leftEdgeRhw = raster->leftEdgeDrhwDy * offset + raster->leftEdgeRhw;
		raster->leftEdgeUOverZ = raster->leftEdgeDuOverZDy * offset + raster->leftEdgeUOverZ;
		raster->leftEdgeVOverZ = raster->leftEdgeDvOverZDy * offset + raster->leftEdgeVOverZ;
	}

	float rightHeight = middle->y - top->y;
	if (rightHeight > kMinEdgeHeight) {
		float stepX = (middle->x - top->x) / rightHeight * kFixedPointScale;

		raster->rightEdgeDxDy = floatToInt32(stepX);
		raster->rightEdgeX = floatBitsToInt(top->u2);

		float deltaX = (floatBitsToInt(top->v2) - top->y + 0.5f) * floatToInt32(stepX);

		raster->rightEdgeX += floatToInt32(deltaX);
	}

	int32 middleRow = floatBitsToInt(middle->v2);
	if (middleRow >= floatBitsToInt(bottom->v2)) {
		drawScanlines(floatBitsToInt(top->v2), floatBitsToInt(bottom->v2));

		float lowerHeight = middle->y - bottom->y;
		if (lowerHeight > kMinEdgeHeight) {
			float inverseHeight = 1.0f / lowerHeight;
			float stepX = (middle->x - bottom->x) * inverseHeight * kFixedPointScale;

			raster->leftEdgeDxDy = floatToInt32(stepX);
			raster->leftEdgeX = floatBitsToInt(bottom->u2);
			raster->leftEdgeDzDy = (middle->z - bottom->z) * inverseHeight;
			raster->leftEdgeZ = bottom->z;
			raster->leftEdgeDuOverZDy = (middle->u - bottom->u) * inverseHeight;
			raster->leftEdgeDvOverZDy = (middle->v - bottom->v) * inverseHeight;
			raster->leftEdgeDrhwDy = (middle->rhw - bottom->rhw) * inverseHeight;
			raster->leftEdgeUOverZ = bottom->u;
			raster->leftEdgeVOverZ = bottom->v;
			raster->leftEdgeRhw = bottom->rhw;

			float offset = floatBitsToInt(bottom->v2) - bottom->y + 0.5f;
			float deltaX = floatToInt32(stepX) * offset;

			raster->leftEdgeX += floatToInt32(deltaX);
			raster->leftEdgeZ = raster->leftEdgeDzDy * offset + raster->leftEdgeZ;
			raster->leftEdgeRhw = raster->leftEdgeDrhwDy * offset + raster->leftEdgeRhw;
			raster->leftEdgeUOverZ = raster->leftEdgeDuOverZDy * offset + raster->leftEdgeUOverZ;
			raster->leftEdgeVOverZ = raster->leftEdgeDvOverZDy * offset + raster->leftEdgeVOverZ;
		}

		drawScanlines(floatBitsToInt(bottom->v2), middleRow);
	} else {
		drawScanlines(floatBitsToInt(top->v2), middleRow);

		float lowerHeight = bottom->y - middle->y;
		if (lowerHeight > kMinEdgeHeight) {
			float stepX = (bottom->x - middle->x) / lowerHeight * kFixedPointScale;

			raster->rightEdgeDxDy = floatToInt32(stepX);
			raster->rightEdgeX = floatBitsToInt(middle->u2);

			float deltaX = (floatBitsToInt(middle->v2) - middle->y + 0.5f) * floatToInt32(stepX);

			raster->rightEdgeX += floatToInt32(deltaX);
		}

		drawScanlines(middleRow, floatBitsToInt(bottom->v2));
	}
}

void Gk3Engine::drawScanlines(int32 yStart, int32 yEnd) {
	SoftRasterState *raster = g_engine->getRasterState();

	if (raster->scanlineMode == kScanlineModeBlended)
		drawBlendedRows(yStart, yEnd);
	else
		drawTexturedRows(yStart, yEnd);
}

void Gk3Engine::drawTexturedRows(int32 yStart, int32 yEnd) {
	SoftRasterState *raster = g_engine->getRasterState();
	int32 rowOffset = raster->softRowOffsets[yStart];
	uint32 row = yStart;
	float uOverZ = raster->leftEdgeUOverZ;
	float vOverZ = raster->leftEdgeVOverZ;
	float rhw = raster->leftEdgeRhw;

	while (row < (uint32)yEnd) {
		int32 left = (raster->leftEdgeX + 0x7FFF) >> 16;
		int32 right = (raster->rightEdgeX + 0x7FFF) >> 16;
		int32 offset = rowOffset + left * 2;
		int32 pixelsLeft = right - left;

		row++;
		raster->spanFrame = (uint16 *)((byte *)raster->softBackBufferBits + offset);
		raster->spanDepth = (uint16 *)((byte *)raster->softDepthBufferBits + offset);

		if (pixelsLeft <= 0) {
			raster->leftEdgeX += raster->leftEdgeDxDy;
			raster->rightEdgeX += raster->rightEdgeDxDy;
			rowOffset += raster->softRowPitchBytes;
		} else {
			raster->spanZFixed = (uint32)floatToInt32(raster->leftEdgeZ) << 16;

			float chunkU = uOverZ;
			float chunkV = vOverZ;
			float chunkRhw = rhw;
			float scale = 65536.0f / chunkRhw;

			raster->softTexU = floatToInt32(scale * chunkU);
			raster->softTexV = floatToInt32(scale * chunkV);
			chunkRhw = chunkRhw + raster->spanDrhwDx8;
			scale = 65536.0f / chunkRhw;
			raster->leftEdgeX += raster->leftEdgeDxDy;
			raster->rightEdgeX += raster->rightEdgeDxDy;
			rowOffset += raster->softRowPitchBytes;

			do {
				chunkU = chunkU + raster->spanDuOverZDx8;
				chunkV = chunkV + raster->spanDvOverZDx8;

				int32 nextU = floatToInt32(scale * chunkU);
				int32 nextV = floatToInt32(scale * chunkV);
				int32 count = pixelsLeft;

				raster->spanDuDx = (nextU - raster->softTexU) >> 3;
				raster->spanDvDx = (nextV - raster->softTexV) >> 3;

				if ((uint32)pixelsLeft > 8) {
					count = 8;
					chunkRhw = chunkRhw + raster->spanDrhwDx8;
					scale = 65536.0f / chunkRhw;
				}

				pixelsLeft -= count;
				drawSpanPixels(count);
			} while (pixelsLeft > 0);
		}

		raster->leftEdgeZ = raster->leftEdgeZ + raster->leftEdgeDzDy;
		rhw = rhw + raster->leftEdgeDrhwDy;
		vOverZ = vOverZ + raster->leftEdgeDvOverZDy;
		uOverZ = uOverZ + raster->leftEdgeDuOverZDy;
	}

	raster->leftEdgeRhw = rhw;
	raster->leftEdgeVOverZ = vOverZ;
	raster->leftEdgeUOverZ = uOverZ;
}

void Gk3Engine::drawBlendedRows(int32 yStart, int32 yEnd) {
	SoftRasterState *raster = g_engine->getRasterState();
	const SoftMultiplyTables *multiplyTables = g_engine->getSoftMultiplyTables();
	const PixelFormatInfo *format = getPixelFormat(0);
	int32 shiftRed = format->red.shift - format->red.loss + 3;
	int32 shiftBlue = format->blue.shift - format->blue.loss + 3;
	int32 shiftGreen = format->green.shift - format->green.loss + 3;
	uint32 rowIndex = (uint32)raster->softRowOffsets[yStart] >> 1;

	if (yStart >= yEnd)
		return;

	int32 rowsLeft = yEnd - yStart;

	do {
		int32 count = (raster->rightEdgeX >> 16) - (raster->leftEdgeX >> 16);
		if (count > 0) {
			uint32 index = rowIndex + (raster->leftEdgeX >> 16);
			uint16 *frame = &raster->softBackBufferBits[index];
			uint16 *depth = &raster->softDepthBufferBits[index];
			float vOverZ = raster->leftEdgeVOverZ;
			float uOverZ = raster->leftEdgeUOverZ;
			float scale = kFixedPointScale / raster->leftEdgeRhw;
			int32 texU;
			int32 texV;

			raster->spanZFixed = (uint32)(uint16)(int64)raster->leftEdgeZ << 16;
			texU = floatToInt32(raster->leftEdgeUOverZ * scale);
			texV = floatToInt32(scale * raster->leftEdgeVOverZ);

			float chunkRhw = raster->spanDrhwDx8 + raster->leftEdgeRhw;
			float nextScale = kFixedPointScale / chunkRhw;
			int32 pixelsLeft = count;

			do {
				uOverZ = raster->spanDuOverZDx8 + uOverZ;
				vOverZ = raster->spanDvOverZDx8 + vOverZ;

				int32 nextU = floatToInt32(nextScale * uOverZ);
				int32 nextV = floatToInt32(nextScale * vOverZ);

				chunkRhw = raster->spanDrhwDx8 + chunkRhw;

				int32 stepU = (nextU - texU) >> 3;
				int32 stepV = (nextV - texV) >> 3;

				nextScale = kFixedPointScale / chunkRhw;

				int32 chunk = pixelsLeft <= 8 ? pixelsLeft : 8;
				for (int32 i = 0; i < chunk; i++) {
					uint16 zValue = (uint16)(raster->spanZFixed >> 16);
					if (zValue < *depth) {
						uint32 texel = raster->softTextureBits[(raster->softTextureMaskU & (texU >> 16)) + raster->softTextureWidth * (raster->softTextureMaskV & (texV >> 16))];
						if (texel != raster->softColorKey) {
							uint32 destination = *frame;

							*frame = (uint16)(multiplyTables->getBlueTable()[32 * (texel & 0x1F) + ((destination >> shiftBlue) & 0x1F)] | multiplyTables->getRedTable()[32 * (texel >> 11) + ((destination >> shiftRed) & 0x1F)] | multiplyTables->getGreenTable()[32 * ((texel >> 6) & 0x1F) + ((destination >> shiftGreen) & 0x1F)]);
						}
					}

					depth++;
					texU += stepU;
					texV += stepV;
					frame++;
					raster->spanZFixed += raster->spanDzDx;
				}

				pixelsLeft -= chunk;
			} while (pixelsLeft > 0);
		}

		raster->leftEdgeUOverZ = raster->leftEdgeDuOverZDy + raster->leftEdgeUOverZ;
		rowIndex += raster->softRowPitchPixels;
		raster->leftEdgeX += raster->leftEdgeDxDy;
		raster->rightEdgeX += raster->rightEdgeDxDy;
		raster->leftEdgeVOverZ = raster->leftEdgeDvOverZDy + raster->leftEdgeVOverZ;
		rowsLeft--;
		raster->leftEdgeRhw = raster->leftEdgeDrhwDy + raster->leftEdgeRhw;
		raster->leftEdgeZ = raster->leftEdgeDzDy + raster->leftEdgeZ;
	} while (rowsLeft != 0);
}

void Gk3Engine::drawSpanPixels(int32 count) {
	SoftRasterState *raster = g_engine->getRasterState();
	uint32 zFixed = raster->spanZFixed;
	uint16 *frame = raster->spanFrame;
	uint16 *depth = raster->spanDepth;
	const uint16 *texture = raster->softTextureBits;
	uint32 maskU = raster->softTextureMaskU;
	uint32 maskV = raster->softTextureMaskV;
	int32 widthLog2 = raster->softTextureWidthLog2;

	for (int32 i = 0; i < count; i++) {
		uint16 zValue = (uint16)(zFixed >> 16);

		zFixed += raster->spanDzDx;

		if (zValue < *depth) {
			uint32 index = (((uint32)raster->softTexU >> 16) & maskU) | ((((uint32)raster->softTexV >> 16) & maskV) << widthLog2);
			uint32 texel = texture[index];

			switch (raster->spanMode) {
			case kSpanModeLit:
				*depth = zValue;
				*frame = (uint16)(raster->tintRowBlue[(texel & 0x1F) * 2] | raster->tintRowRed[(texel >> 11) * 2] | raster->tintRowGreen[(texel >> 5) & 0x3F]);
				break;
			case kSpanModeLitColorKey:
				if (texel != 0xF81F) {
					*depth = zValue;
					*frame = (uint16)(raster->tintRowBlue[(texel & 0x1F) * 2] | raster->tintRowRed[(texel >> 11) * 2] | raster->tintRowGreen[(texel >> 5) & 0x3F]);
				}

				break;
			case kSpanModeOpaque:
				*depth = zValue;
				*frame = (uint16)texel;
				break;
			case kSpanModeColorKey:
				if (texel != raster->magentaColorKeyPixel) {
					*depth = zValue;
					*frame = (uint16)texel;
				}

				break;
			case kSpanModeShadow:
				warning("Gk3Engine::drawSpanPixels(): shadow span mode is not supported");
				break;
			default:
				break;
			}
		}

		raster->softTexU += raster->spanDuDx;
		raster->softTexV += raster->spanDvDx;
		frame++;
		depth++;
	}

	raster->spanZFixed = zFixed;
	raster->spanFrame = frame;
	raster->spanDepth = depth;
}

void Gk3Engine::buildSpanLoopLit(uint32 color) {
	SoftRasterState *raster = g_engine->getRasterState();
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();

	raster->spanMode = kSpanModeLit;
	raster->tintRowRed = lightTables->getRedTable() + 64 * (((color >> 16) & 0xFF) >> 2);
	raster->tintRowGreen = lightTables->getGreenTable() + 64 * (((color >> 8) & 0xFF) >> 2);
	raster->tintRowBlue = lightTables->getBlueTable() + 64 * ((color & 0xFF) >> 2);
}

void Gk3Engine::buildSpanLoopLitColorKey(uint32 color) {
	SoftRasterState *raster = g_engine->getRasterState();
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();

	raster->spanMode = kSpanModeLitColorKey;
	raster->tintRowRed = lightTables->getRedTable() + 64 * (((color >> 16) & 0xFF) >> 2);
	raster->tintRowGreen = lightTables->getGreenTable() + 64 * (((color >> 8) & 0xFF) >> 2);
	raster->tintRowBlue = lightTables->getBlueTable() + 64 * ((color & 0xFF) >> 2);
}

void Gk3Engine::buildSpanLoopOpaque() {
	SoftRasterState *raster = g_engine->getRasterState();

	raster->spanMode = kSpanModeOpaque;
}

void Gk3Engine::buildSpanLoopColorKey() {
	SoftRasterState *raster = g_engine->getRasterState();
	const PixelFormatInfo *format = getPixelFormat(0);

	raster->spanMode = kSpanModeColorKey;
	raster->magentaColorKeyPixel = (uint16)(((0xF800F8u & 0xFF0000) >> (format->blue.loss + 16) << format->blue.shift) | ((0xF800F8u & 0xFF00) >> (format->green.loss + 8) << format->green.shift) | ((0xF800F8u & 0xFF) >> format->red.loss << format->red.shift));
}

void Gk3Engine::buildSpanLoopShadow() {
	SoftRasterState *raster = g_engine->getRasterState();

	raster->spanMode = kSpanModeShadow;
}

} // End of namespace Gk3
