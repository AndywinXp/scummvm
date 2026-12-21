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

#include "gk3/base/byte_lerp.h"

namespace Gk3 {

ByteLerp::ByteLerp(const uint8 *start, const uint8 *end, int32 steps) {
	_index = 0;
	_steps = steps;
	_startValue = *start;
	_endValue = *end;

	if (_endValue == _startValue) {
		_stepDelta = 0.0f;
	} else {
		if (steps == 0)
			warning("ByteLerp::ByteLerp(): zero steps");

		_stepDelta = (float)(_endValue - _startValue) / steps;
	}
}

uint8 ByteLerp::valueAt(int32 index) const {
	if (index == _steps - 1)
		return _endValue;

	if (_stepDelta == 0.0f)
		return _startValue;

	float value = index * _stepDelta + _startValue;
	if (!(value > -9.2e18 && value < 9.2e18)) {
		warning("ByteLerp::valueAt(): value out of range");
		return 0;
	}

	return (uint8)(int64)value;
}

} // End of namespace Gk3
