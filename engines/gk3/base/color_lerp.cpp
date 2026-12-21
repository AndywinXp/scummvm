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

#include "gk3/base/color_lerp.h"

namespace Gk3 {

ColorLerp::ColorLerp(uint32 startRgb, uint32 endRgb, int32 steps) {
	uint8 start = startRgb & 0xFF;
	uint8 end = endRgb & 0xFF;

	_lowByteLerp = ByteLerp(&start, &end, steps);
	end = (endRgb >> 8) & 0xFF;
	start = (startRgb >> 8) & 0xFF;
	_midByteLerp = ByteLerp(&start, &end, steps);
	start = (startRgb >> 16) & 0xFF;
	end = (endRgb >> 16) & 0xFF;
	_highByteLerp = ByteLerp(&start, &end, steps);
}

uint32 ColorLerp::nextColor() {
	int32 lowIndex = _lowByteLerp._index++;
	uint8 mid = _midByteLerp.valueAt(_midByteLerp._index++);
	uint8 high = _highByteLerp.valueAt(_highByteLerp._index++);
	uint8 low = _lowByteLerp.valueAt(lowIndex);
	return (high << 16) | (mid << 8) | low;
}

} // End of namespace Gk3
