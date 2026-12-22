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

#ifndef GK3_GRAPHICS_SOFT_BAKE_STATE_H
#define GK3_GRAPHICS_SOFT_BAKE_STATE_H

#include "common/scummsys.h"

namespace Gk3 {

struct SoftBakeState {
	SoftBakeState() : bakeU(0), bakeBlueStep(0), bakeGreenStep(0), bakeRedStep(0), bakeBlue(0), bakeGreen(0), bakeRed(0), bakeLastColumn(0), bakeLastRow(0),
		bakeTextureRow(nullptr), bakeLightRow(nullptr), bakeTextureBits(nullptr), bakeTextureMaskV(0), bakeTextureMaskU(0), bakeLightPitch(0), bakeTexturePitch(0),
		bakeTextureHeight(0), bakeTextureWidth(0), bakeDestHeight(0), bakeDestWidth(0), bakeLightHeight(0), bakeLightWidth(0),
		bakeCellHeightLog2(0), bakeCellHeight(0), bakeCellWidthLog2(0), bakeCellWidth(0) {
	}

	int32 bakeU;
	int32 bakeBlueStep;
	int32 bakeGreenStep;
	int32 bakeRedStep;
	int32 bakeBlue;
	int32 bakeGreen;
	int32 bakeRed;
	int32 bakeLastColumn;
	int32 bakeLastRow;
	const uint16 *bakeTextureRow;
	const uint16 *bakeLightRow;
	const uint16 *bakeTextureBits;
	int32 bakeTextureMaskV;
	int32 bakeTextureMaskU;
	int32 bakeLightPitch;
	int32 bakeTexturePitch;
	int32 bakeTextureHeight;
	int32 bakeTextureWidth;
	int32 bakeDestHeight;
	int32 bakeDestWidth;
	int32 bakeLightHeight;
	int32 bakeLightWidth;
	int32 bakeCellHeightLog2;
	int32 bakeCellHeight;
	int32 bakeCellWidthLog2;
	int32 bakeCellWidth;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_SOFT_BAKE_STATE_H
