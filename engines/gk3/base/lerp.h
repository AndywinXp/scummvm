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

#ifndef GK3_BASE_LERP_H
#define GK3_BASE_LERP_H

#include "common/scummsys.h"

namespace Gk3 {

class ByteLerp {
public:
	ByteLerp() {}
	ByteLerp(const uint8 *start, const uint8 *end, int32 steps);

	uint8 valueAt(int32 index) const;

private:
	friend class ColorLerp;

	int32 _index = 0;
	int32 _steps = 0;
	uint8 _startValue = 0;
	uint8 _endValue = 0;
	float _stepDelta = 0.0f;
};

class ColorLerp {
public:
	ColorLerp(uint32 startRgb, uint32 endRgb, int32 steps);

	uint32 nextColor();

private:
	ByteLerp _lowByteLerp;
	ByteLerp _midByteLerp;
	ByteLerp _highByteLerp;
};

} // End of namespace Gk3

#endif // GK3_BASE_LERP_H
