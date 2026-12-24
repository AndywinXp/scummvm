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

#ifndef GK3_GAME_SUB_SPRITE_SHEET_H
#define GK3_GAME_SUB_SPRITE_SHEET_H

#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"
#include "gk3/graphics/g_auto_resources.h"

namespace Gk3 {

class SubSpriteSheet {
public:
	SubSpriteSheet();
	SubSpriteSheet(int sourceSprite, const Point *grid, bool upsample, int flags);
	~SubSpriteSheet();

	int getSheetSprite() const { return _sheetSprite.getHandle(); }
	int32 getColumns() const { return _columns; }
	int32 getRows() const { return _rows; }
	int32 getCellWidth() const { return _cellWidth; }
	int32 getCellHeight() const { return _cellHeight; }

private:
	int _sourceSprite;
	int32 _columns;
	int32 _rows;
	int32 _cellWidth;
	int32 _cellHeight;
	GAutoSprite _sheetSprite;
};

} // End of namespace Gk3

#endif // GK3_GAME_SUB_SPRITE_SHEET_H
