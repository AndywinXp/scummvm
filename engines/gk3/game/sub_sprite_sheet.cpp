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
#include "gk3/base/rect.h"
#include "gk3/game/sub_sprite_sheet.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"

namespace Gk3 {

SubSpriteSheet::SubSpriteSheet() : _sourceSprite(0), _columns(0), _rows(0), _cellWidth(0), _cellHeight(0) {
}

SubSpriteSheet::SubSpriteSheet(int sourceSprite, const Point *grid, bool upsample, int flags) : _sourceSprite(sourceSprite), _columns(grid->x), _rows(grid->y), _cellWidth(0), _cellHeight(0) {
	_sheetSprite.assign(0);

	int32 columns = _columns;
	const Point *spriteSize = g_engine->getSpriteSize(_sourceSprite);
	int32 sourceWidth = spriteSize->x;
	int32 sourceHeight = spriteSize->y;

	if (columns == 1) {
		_cellWidth = sourceWidth - 1;
		_cellHeight = sourceHeight - 1;
		_sheetSprite.create("SubSprite", _cellWidth, _cellHeight, flags);

		Rect sourceRect(1, 1, _cellWidth + 1, _cellHeight + 1);
		Point origin(0, 0);

		g_engine->blitSprite(_sheetSprite.getHandle(), _sourceSprite, &origin, &sourceRect, nullptr);
		return;
	}

	GAutoSprite upsampled;
	int32 workWidth = sourceWidth;
	int32 workHeight = sourceHeight;
	int workSprite = _sourceSprite;

	upsampled.assign(0);
	_cellWidth = sourceWidth;
	_cellHeight = sourceHeight;

	if (upsample) {
		workWidth = sourceWidth * _columns;
		workHeight = sourceHeight * _rows;
		upsampled.create("SubSprite", workWidth, workHeight, flags);

		GSurface *source = g_engine->getSpriteObject(_sourceSprite)->getSurface();
		GSurface *destination = g_engine->getSpriteObject(upsampled.getHandle())->getSurface();
		Rect destinationRect(0, 0, workWidth, workHeight);
		Rect sourceRect(0, 0, sourceWidth, sourceHeight);

		destination->stretchBlit(source, &destinationRect, &sourceRect);
		workSprite = upsampled.getHandle();
	} else {
		_cellWidth /= _columns;
		_cellHeight /= _rows;
	}

	Point regionSize(workWidth - _columns, workHeight - _rows);

	_cellWidth--;
	_cellHeight--;
	_sheetSprite.create("SubSprite", regionSize.x, regionSize.y, flags);

	GSurface *workSurface = g_engine->getSpriteObject(workSprite)->getSurface();
	int32 workPitch = workSurface->getPitch();
	byte *workBits = static_cast<byte *>(workSurface->lock(0xFFFF));
	GSurface *sheetSurface = g_engine->getSpriteObject(_sheetSprite.getHandle())->getSurface();
	int32 sheetPitch = sheetSurface->getPitch();
	int32 sheetWordsPerRow = sheetPitch / 2;
	uint16 *sheetBits = static_cast<uint16 *>(sheetSurface->lock(0xFFFF));
	GAutoSprite halved;
	GSurface *halvedSurface = nullptr;
	int32 halvedPitch = 0;
	uint16 *halvedBits = nullptr;
	Point cellSize(_cellWidth, _cellHeight);
	Point doubleCellSize(2 * _cellWidth, 2 * _cellHeight);

	halved.assign(0);

	if (columns == 4) {
		halved.create("SubSprite", doubleCellSize.x, doubleCellSize.y, flags);
		halvedSurface = g_engine->getSpriteObject(halved.getHandle())->getSurface();
		halvedPitch = halvedSurface->getPitch();
		halvedBits = static_cast<uint16 *>(halvedSurface->lock(0xFFFF));
	}

	int32 rowOffset = workPitch / 2 * (_rows - 1);

	for (int32 row = 0; row < _rows; row++) {
		int32 columnOffset = _columns - 1;

		for (int32 column = 0; column < _columns; column++) {
			const uint16 *shifted = reinterpret_cast<const uint16 *>(workBits + 2 * (rowOffset + columnOffset));
			uint16 *destination = &sheetBits[column * _cellWidth + sheetWordsPerRow * row * _cellHeight];

			if (columns == 4) {
				Gk3Engine::halveImage16(halvedBits, &doubleCellSize, halvedPitch, shifted, &regionSize, workPitch, sheetSurface->getFormat());
				Gk3Engine::halveImage16(destination, &cellSize, sheetPitch, halvedBits, &doubleCellSize, halvedPitch, sheetSurface->getFormat());
			} else {
				Gk3Engine::halveImage16(destination, &cellSize, sheetPitch, shifted, &regionSize, workPitch, sheetSurface->getFormat());
			}

			columnOffset--;
		}

		rowOffset -= workPitch / 2;
	}

	workSurface->unlock();
	sheetSurface->unlock();

	if (halvedSurface)
		halvedSurface->unlock();

	halved.release();
	upsampled.release();
}

SubSpriteSheet::~SubSpriteSheet() {
	_sheetSprite.release();
}

} // End of namespace Gk3
