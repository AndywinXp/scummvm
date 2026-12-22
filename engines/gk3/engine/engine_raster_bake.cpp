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
#include "gk3/base/vec2.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/soft_bake_state.h"
#include "gk3/graphics/soft_light_tables.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

void Gk3Engine::bakeCacheLevelLightmapped(GSceneSWCacheLevel *entry, GSurface *lightMap, GTexture *texture, int level, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	Point size;

	bake->bakeLightWidth = lightMap->getWidth();
	bake->bakeLightHeight = lightMap->getHeight();
	bake->bakeLightPitch = lightMap->getPitch() >> 1;
	texture->getMipSize(&size, level);
	bake->bakeTextureWidth = size.x;
	bake->bakeTextureHeight = size.y;
	bake->bakeTexturePitch = texture->getMipPitch(level) >> 1;

	const uint16 *lightBits = (const uint16 *)lightMap->lock(1);
	const uint16 *textureBits = (const uint16 *)texture->lockMipBits(level);

	modulateTextureByLightmap(entry, textureBits, lightBits, uvOrigin);
	lightMap->unlock();
	texture->unlockMipBits(level);
}

void Gk3Engine::modulateTextureByLightmap(GSceneSWCacheLevel *dest, const uint16 *textureBits, const uint16 *lightBits, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;

	if (bake->bakeLightWidth <= 0 || bake->bakeLightHeight <= 0) {
		warning("Gk3Engine::modulateTextureByLightmap(): empty light map");
		return;
	}

	int32 cellWidth = (int32)(((int64)dest->width << 16) / bake->bakeLightWidth);
	int32 cellHeight = (int32)(((int64)dest->height << 16) / bake->bakeLightHeight);

	bake->bakeCellWidth = cellWidth;
	bake->bakeCellHeight = cellHeight;

	if (cellWidth == 0 || ((cellWidth - 1) & cellWidth) != 0 || cellHeight == 0 || ((cellHeight - 1) & cellHeight) != 0 || cellWidth < 0x10000 || cellHeight < 0x10000) {
		modulateTextureByLightmapBilinear(dest, textureBits, lightBits, uvOrigin);
		return;
	}

	bake->bakeTextureBits = textureBits;
	bake->bakeDestWidth = dest->width;
	bake->bakeDestHeight = dest->height;
	bake->bakeCellWidth = cellWidth >> 16;
	bake->bakeCellHeight = cellHeight >> 16;
	bake->bakeCellWidthLog2 = highestSetBit((uint32)bake->bakeCellWidth);
	bake->bakeCellHeightLog2 = highestSetBit((uint32)bake->bakeCellHeight);

	int32 startU = floatToInt32((float)bake->bakeTextureWidth * uvOrigin->x);
	int32 textureV = floatToInt32((float)bake->bakeTextureHeight * uvOrigin->y);
	uint16 *pixels = dest->pixels;

	bake->bakeTextureMaskU = bake->bakeTextureWidth - 1;
	bake->bakeTextureMaskV = bake->bakeTextureHeight - 1;

	for (int32 row = 0; row < bake->bakeLightHeight; row++) {
		int32 textureU = startU;

		bake->bakeLightRow = lightBits + bake->bakeLightPitch * row;
		bake->bakeLastRow = (row + 1 == bake->bakeLightHeight) ? 1 : 0;

		for (int32 column = 0; column < bake->bakeLightWidth; column++) {
			bake->bakeLastColumn = (column + 1 == bake->bakeLightWidth) ? 1 : 0;
			bakeLightmapCell(pixels, textureU, textureV);
			textureU += bake->bakeCellWidth;
			pixels += bake->bakeCellWidth;
			bake->bakeLightRow++;
		}

		textureV += bake->bakeCellHeight;
		pixels += bake->bakeDestWidth * (bake->bakeCellHeight - 1);
	}
}

void Gk3Engine::bakeLightmapCell(uint16 *destRow, int32 u, int32 v) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	int32 nextColumn = bake->bakeLastColumn == 0 ? 1 : 0;
	int32 rowDelta = bake->bakeLastRow == 0 ? bake->bakeLightPitch : 0;
	const uint16 *lightRow = bake->bakeLightRow;
	uint32 current = lightRow[0];
	uint32 right = lightRow[nextColumn];
	uint32 below = lightRow[rowDelta];
	uint32 belowRight = lightRow[rowDelta + nextColumn];

	if (current == right && right == below && below == belowRight) {
		if (current == 0x07E0)
			return;

		bake->bakeBlue = (int32)((current & 0x1F) << 7);
		bake->bakeRed = (int32)((current >> 4) & 0xF80);
		bake->bakeGreen = (int32)(2 * (current & 0x7E0));

		for (int32 row = 0; row < bake->bakeCellHeight; row++) {
			int32 textureRow = bake->bakeTextureMaskV & v;

			bake->bakeTextureRow = bake->bakeTextureBits + bake->bakeTexturePitch * textureRow;
			bake->bakeU = u;
			bakeFlatLightRow(destRow, bake->bakeCellWidth);
			v = textureRow + 1;
			destRow += bake->bakeDestWidth;
		}

		return;
	}

	int32 blue0 = (int32)((current & 0x1F) << 7);
	int32 green1 = (int32)(2 * (right & 0x7E0));
	int32 blue1 = (int32)((right & 0x1F) << 7);
	int32 red0 = (int32)((current >> 4) & 0xF80);
	int32 green0 = (int32)(2 * (current & 0x7E0));
	int32 red1 = (int32)((right >> 4) & 0xF80);
	int32 leftRedStep = ((int32)((below >> 4) & 0xF80) - red0) >> bake->bakeCellHeightLog2;
	int32 leftGreenStep = ((int32)(2 * (below & 0x7E0)) - green0) >> bake->bakeCellHeightLog2;
	int32 leftBlueStep = ((int32)((below & 0x1F) << 7) - blue0) >> bake->bakeCellHeightLog2;
	int32 rightRedStep = ((int32)((belowRight >> 4) & 0xF80) - red1) >> bake->bakeCellHeightLog2;
	int32 rightGreenStep = ((int32)(2 * (belowRight & 0x7E0)) - green1) >> bake->bakeCellHeightLog2;
	int32 rightBlueStep = ((int32)((belowRight & 0x1F) << 7) - blue1) >> bake->bakeCellHeightLog2;

	for (int32 row = 0; row < bake->bakeCellHeight; row++) {
		int32 textureRow = bake->bakeTextureMaskV & v;

		bake->bakeRed = red0;
		bake->bakeGreen = green0;
		bake->bakeRedStep = (red1 - red0) >> bake->bakeCellWidthLog2;
		bake->bakeGreenStep = (green1 - green0) >> bake->bakeCellWidthLog2;
		bake->bakeBlue = blue0;
		bake->bakeBlueStep = (blue1 - blue0) >> bake->bakeCellWidthLog2;
		bake->bakeTextureRow = bake->bakeTextureBits + bake->bakeTexturePitch * textureRow;
		bake->bakeU = u;
		bakeGradientLightRow(destRow);
		red0 += leftRedStep;
		green0 += leftGreenStep;
		blue0 += leftBlueStep;
		red1 += rightRedStep;
		green1 += rightGreenStep;
		blue1 += rightBlueStep;
		v = textureRow + 1;
		destRow += bake->bakeDestWidth;
	}
}

void Gk3Engine::bakeFlatLightRow(uint16 *destRow, int32 count) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	const uint32 *blueRow = lightTables->getBlueTable() + 64 * ((uint32)bake->bakeBlue >> 6);
	const uint32 *redRow = lightTables->getRedTable() + 64 * ((uint32)bake->bakeRed >> 6);
	const uint32 *greenRow = lightTables->getGreenTable() + 64 * ((uint32)bake->bakeGreen >> 6);

	for (; count > 0; count--) {
		uint32 texel = bake->bakeTextureRow[bake->bakeU & bake->bakeTextureMaskU];

		*destRow = (uint16)(greenRow[(texel >> 5) & 0x3F] | redRow[(texel >> 10) & 0x3E] | blueRow[2 * (texel & 0x1F)]);
		destRow++;
		bake->bakeU++;
	}
}

void Gk3Engine::bakeGradientLightRow(uint16 *destRow) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	int32 u = bake->bakeU;

	for (int32 i = 0; i < bake->bakeCellWidth; i++) {
		u = u & bake->bakeTextureMaskU;

		uint32 texel = bake->bakeTextureRow[u];
		uint32 blueIndex = ((uint32)bake->bakeBlue & 0xFC0) | (2 * (texel & 0x1F));
		uint32 greenIndex = ((uint32)bake->bakeGreen & 0xFC0) | ((texel & 0x7E0) >> 5);
		uint32 redIndex = ((uint32)bake->bakeRed & 0xFC0) | ((texel & 0xF800) >> 10);

		bake->bakeBlue += bake->bakeBlueStep;
		bake->bakeGreen += bake->bakeGreenStep;
		bake->bakeRed += bake->bakeRedStep;
		u++;
		*destRow = (uint16)(lightTables->getBlueTable()[blueIndex] | lightTables->getGreenTable()[greenIndex] | lightTables->getRedTable()[redIndex]);
		destRow++;
	}
}

void Gk3Engine::modulateTextureByLightmapBilinear(GSceneSWCacheLevel *dest, const uint16 *textureBits, const uint16 *lightBits, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	int32 startU = floatToInt32((float)bake->bakeTextureWidth * uvOrigin->x);
	int32 textureV = floatToInt32((float)bake->bakeTextureHeight * uvOrigin->y);
	int32 maskU = bake->bakeTextureWidth - 1;
	int32 maskV = bake->bakeTextureHeight - 1;
	int32 destWidth = dest->width;
	int32 destHeight = dest->height;

	if (destWidth == 0 || destHeight == 0) {
		warning("Gk3Engine::modulateTextureByLightmapBilinear(): empty destination");
		return;
	}

	int32 stepX = (int32)(((int64)bake->bakeLightWidth << 16) / destWidth);
	int32 stepY = (int32)(((int64)bake->bakeLightHeight << 16) / destHeight);
	uint16 *pixels = dest->pixels;
	int32 lightY = -32768;

	for (int32 row = 0; row < destHeight; row++) {
		int32 textureRow = textureV & maskV;
		const uint16 *textureRowBits = textureBits + bake->bakeTexturePitch * textureRow;
		int32 firstRow = lightY >> 16;
		int32 secondRow = firstRow + 1;

		if (firstRow < 0)
			firstRow = 0;

		if (secondRow > bake->bakeLightHeight - 1)
			secondRow = bake->bakeLightHeight - 1;

		int32 fractionY = lightY & 0xFFFF;
		int32 inverseFractionY = 0x10000 - fractionY;
		const uint16 *lightRowFirst = lightBits + bake->bakeLightPitch * firstRow;
		const uint16 *lightRowSecond = lightBits + bake->bakeLightPitch * secondRow;
		int32 lightX = -32768;
		int32 textureU = startU;

		for (int32 column = 0; column < destWidth; column++) {
			int32 maskedU = textureU & maskU;
			uint32 texel = textureRowBits[maskedU];
			int32 firstColumn = lightX >> 16;
			int32 secondColumn = firstColumn + 1;

			if (firstColumn < 0)
				firstColumn = 0;

			if (secondColumn > bake->bakeLightWidth - 1)
				secondColumn = bake->bakeLightWidth - 1;

			int32 fractionX = lightX & 0xFFFF;
			int32 inverseFractionX = 0x10000 - fractionX;
			uint32 c00 = lightRowFirst[firstColumn];
			uint32 c01 = lightRowFirst[secondColumn];
			uint32 c10 = lightRowSecond[firstColumn];
			uint32 c11 = lightRowSecond[secondColumn];
			int32 lightRed;
			int32 lightGreen;
			int32 lightBlue;

			if (c00 == c01 && c01 == c10 && c10 == c11) {
				lightRed = (int32)((c00 >> 10) & 0x3E);
				lightGreen = (int32)((c00 >> 5) & 0x3F);
				lightBlue = (int32)((c00 & 0x1F) << 1);
			} else {
				int32 topRed;
				int32 topGreen;
				int32 topBlue;
				int32 bottomRed;
				int32 bottomGreen;
				int32 bottomBlue;

				if (c00 != c01) {
					topRed = (int32)((((c00 >> 10) & 0x3E) * inverseFractionX + ((c01 >> 10) & 0x3E) * fractionX) >> 16);
					topGreen = (int32)((((c00 >> 5) & 0x3F) * inverseFractionX + ((c01 >> 5) & 0x3F) * fractionX) >> 16);
					topBlue = (int32)(((((c00 & 0x1F) << 1) * inverseFractionX) + (((c01 & 0x1F) << 1) * fractionX)) >> 16);
				} else {
					topRed = (int32)((c00 >> 10) & 0x3E);
					topGreen = (int32)((c00 >> 5) & 0x3F);
					topBlue = (int32)((c00 & 0x1F) << 1);
				}

				if (c10 != c11) {
					bottomRed = (int32)((((c10 >> 10) & 0x3E) * inverseFractionX + ((c11 >> 10) & 0x3E) * fractionX) >> 16);
					bottomGreen = (int32)((((c10 >> 5) & 0x3F) * inverseFractionX + ((c11 >> 5) & 0x3F) * fractionX) >> 16);
					bottomBlue = (int32)(((((c10 & 0x1F) << 1) * inverseFractionX) + (((c11 & 0x1F) << 1) * fractionX)) >> 16);
				} else {
					bottomRed = (int32)((c10 >> 10) & 0x3E);
					bottomGreen = (int32)((c10 >> 5) & 0x3F);
					bottomBlue = (int32)((c10 & 0x1F) << 1);
				}

				lightRed = (bottomRed * fractionY + topRed * inverseFractionY) >> 16;
				lightGreen = (bottomGreen * fractionY + topGreen * inverseFractionY) >> 16;
				lightBlue = (bottomBlue * fractionY + topBlue * inverseFractionY) >> 16;
			}

			uint32 greenIndex = ((texel >> 5) & 0x3F) + ((uint32)lightGreen << 6);
			uint32 redIndex = ((texel >> 10) & 0x3E) + ((uint32)lightRed << 6);
			uint32 blueIndex = 2 * ((texel & 0x1F) + ((uint32)lightBlue << 5));

			*pixels = (uint16)(lightTables->getGreenTable()[greenIndex] | lightTables->getRedTable()[redIndex] | lightTables->getBlueTable()[blueIndex]);
			pixels++;
			lightX += stepX;
			textureU = maskedU + 1;
		}

		textureV = textureRow + 1;
		lightY += stepY;
	}
}

void Gk3Engine::bakeCacheLevelSolidLight(GSceneSWCacheLevel *entry, GTexture *texture, int level, const Vec2 *uvOrigin, uint32 color) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	Point size;

	texture->getMipSize(&size, level);
	bake->bakeTextureWidth = size.x;
	bake->bakeTextureHeight = size.y;
	bake->bakeTexturePitch = texture->getMipPitch(level) >> 1;

	const uint16 *textureBits = (const uint16 *)texture->lockMipBits(level);

	modulateTextureBySolidLight(entry, textureBits, uvOrigin, color);
	texture->unlockMipBits(level);
}

void Gk3Engine::modulateTextureBySolidLight(GSceneSWCacheLevel *dest, const uint16 *textureBits, const Vec2 *uvOrigin, uint32 color) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;

	bake->bakeBlue = (int32)(((color >> 16) & 0xFC) << 4);
	bake->bakeRed = (int32)((color & 0xFC) << 4);
	bake->bakeGreen = (int32)(((color >> 8) & 0xFC) << 4);

	int32 startU = floatToInt32((float)bake->bakeTextureWidth * uvOrigin->x);
	int32 textureV = floatToInt32((float)bake->bakeTextureHeight * uvOrigin->y);
	uint16 *destRow = dest->pixels;

	bake->bakeTextureMaskU = bake->bakeTextureWidth - 1;
	bake->bakeTextureMaskV = bake->bakeTextureHeight - 1;

	for (int32 row = 0; row < dest->height; row++) {
		bake->bakeU = startU;
		bake->bakeTextureRow = textureBits + bake->bakeTexturePitch * (bake->bakeTextureMaskV & textureV);
		bakeFlatLightRow(destRow, dest->width);
		destRow += dest->width;
		textureV++;
	}
}

void Gk3Engine::bakeCacheLevelUnlit(GSceneSWCacheLevel *entry, GTexture *texture, int level, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	Point size;

	texture->getMipSize(&size, level);
	bake->bakeTextureWidth = size.x;
	bake->bakeTextureHeight = size.y;
	bake->bakeTexturePitch = texture->getMipPitch(level) >> 1;

	const uint16 *textureBits = (const uint16 *)texture->lockMipBits(level);

	convertTextureUnlit(entry, textureBits, uvOrigin);
	texture->unlockMipBits(level);
}

void Gk3Engine::convertTextureUnlit(GSceneSWCacheLevel *dest, const uint16 *textureBits, const Vec2 *uvOrigin) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	int32 startU = floatToInt32((float)bake->bakeTextureWidth * uvOrigin->x);
	int32 textureV = floatToInt32((float)bake->bakeTextureHeight * uvOrigin->y);
	int32 maskU = bake->bakeTextureWidth - 1;
	int32 maskV = bake->bakeTextureHeight - 1;
	int32 fullLightOffset = lightTables->getFullLightRow() * 64;
	uint16 *pixels = dest->pixels;

	for (int32 row = 0; row < dest->height; row++) {
		int32 textureRow = textureV & maskV;
		const uint16 *textureRowBits = textureBits + bake->bakeTexturePitch * textureRow;
		int32 textureU = startU;

		for (int32 column = 0; column < dest->width; column++) {
			textureU = textureU & maskU;

			uint32 texel = textureRowBits[textureU];

			*pixels = (uint16)(lightTables->getGreenTable()[fullLightOffset + ((texel >> 5) & 0x3F)] | lightTables->getRedTable()[fullLightOffset + ((texel >> 10) & 0x3E)] | lightTables->getBlueTable()[fullLightOffset + 2 * (texel & 0x1F)]);
			pixels++;
			textureU++;
		}

		textureV = textureRow + 1;
	}
}

void Gk3Engine::resampleBitsUnlit(GSceneSWCacheLevel *dest, const uint16 *sourceBits) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	const SoftLightTables *lightTables = g_engine->getSoftLightTables();
	int32 destWidth = dest->width;
	int32 destHeight = dest->height;

	if (destWidth == 0 || destHeight == 0) {
		warning("Gk3Engine::resampleBitsUnlit(): empty destination");
		return;
	}

	int32 stepX = (int32)(((int64)bake->bakeTextureWidth << 16) / destWidth);
	int32 stepY = (int32)(((int64)bake->bakeTextureHeight << 16) / destHeight);
	int32 fullLightOffset = lightTables->getFullLightRow() * 64;
	uint16 *pixels = dest->pixels;
	int32 sourceY = 0;

	for (int32 row = 0; row < destHeight; row++) {
		const uint16 *sourceRow = sourceBits + (sourceY >> 16) * bake->bakeTexturePitch;
		int32 sourceX = 0;

		for (int32 column = 0; column < destWidth; column++) {
			uint32 texel = sourceRow[sourceX >> 16];

			*pixels = (uint16)(lightTables->getBlueTable()[fullLightOffset + 2 * (texel & 0x1F)] | lightTables->getRedTable()[fullLightOffset + ((texel >> 10) & 0x3E)] | lightTables->getGreenTable()[fullLightOffset + ((texel >> 5) & 0x3F)]);
			pixels++;
			sourceX += stepX;
		}

		sourceY += stepY;
	}
}

void Gk3Engine::resampleTextureMipUnlit(GSceneSWCacheLevel *entry, GTexture *texture, int level) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;
	Point size;

	texture->getMipSize(&size, level);
	bake->bakeTextureWidth = size.x;
	bake->bakeTextureHeight = size.y;
	bake->bakeTexturePitch = texture->getMipPitch(level) >> 1;

	const uint16 *sourceBits = (const uint16 *)texture->lockMipBits(level);

	resampleBitsUnlit(entry, sourceBits);
	texture->unlockMipBits(level);
}

void Gk3Engine::resampleSurfaceUnlit(GSceneSWCacheLevel *entry, GSurface *surface) {
	SoftBakeState *bake = &g_engine->getRasterState()->bake;

	bake->bakeTextureWidth = surface->getWidth();
	bake->bakeTextureHeight = surface->getHeight();
	bake->bakeTexturePitch = surface->getPitch() >> 1;

	const uint16 *sourceBits = (const uint16 *)surface->lock(1);

	resampleBitsUnlit(entry, sourceBits);
	surface->unlock();
}

} // End of namespace Gk3
