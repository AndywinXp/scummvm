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

#include "gk3/game/character_data.h"

namespace Gk3 {

CharacterData::CharacterData() : hipAxesMeshIndex(0), hipAxesGroupIndex(0), hipAxesPointIndex(0), lShoeAxesMeshIndex(0), lShoeAxesGroupIndex(0), lShoeAxesPointIndex(0), rShoeAxesMeshIndex(0), rShoeAxesGroupIndex(0), rShoeAxesPointIndex(0), headMeshIndex(-1), walkerHeight(0.0f), shoeThickness(0.0f), soundMinDistance(0.0f), soundMaxDistance(0.0f), startTurnRightFrame(0), blinkMin(0), blinkMore(0), blinkMax(0), mouthCoordinate(0, 0), eyeCoordinate(0, 0) {
	headFov = Vec4::zero;
	headComfortableFov = Vec4::zero;
}

} // End of namespace Gk3
