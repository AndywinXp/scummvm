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

#include "gk3/graphics/blinker.h"

namespace Gk3 {

Blinker::Blinker(int32 period) : _period(period), _elapsed(0), _state(false), _drawing(false) {
}

Blinker::~Blinker() {
}

void Blinker::update(int32 elapsed) {
	_elapsed += elapsed;

	if (_period <= 0 && _elapsed > _period) {
		warning("Blinker::update(): the period %d never lets the elapsed time run out", _period);
		return;
	}

	while (_elapsed > _period) {
		_elapsed -= _period;
		fireDraw();
		_state = !_state;
	}
}

void Blinker::setState(bool state) {
	_state = state;
	fireDraw();
}

void Blinker::fireDraw() {
	if (_drawing)
		return;

	_drawing = true;
	draw(_state);
	_drawing = false;
}

} // End of namespace Gk3
