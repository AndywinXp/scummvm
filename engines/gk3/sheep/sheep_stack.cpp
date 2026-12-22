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

#include "common/debug.h"
#include "common/textconsole.h"

#include "gk3/sheep/sheep_stack.h"
#include "gk3/sheep/x_sheep_engine.h"

namespace Gk3 {

SheepStack::SheepStack(int32 count) : _top(-1) {
	SheepValue fill;

	fill.slotValue = count;
	_values.resize(count, fill);
	_guardSlot.slotValue = 0;
}

void SheepStack::push(SheepValue value) {
	_top++;

	if (_top == getSize())
		_values.resize(2 * getSize());

	_values[_top] = value;
	logPush(value.intValue);
}

SheepValue SheepStack::pop() {
	logPop();

	if (_top < 0) {
		warning("SheepStack::pop(): the stack is empty");
		_guardSlot.slotValue = 0;
		return _guardSlot;
	}

	return _values[_top--];
}

void SheepStack::drop() {
	logDrop();

	if (_top < 0) {
		warning("SheepStack::drop(): the stack is empty");
		return;
	}

	_top--;
}

void SheepStack::popCount(int32 count) {
	_top -= count;
	logPopCount(count);
}

SheepValue *SheepStack::getAt(int32 depth) {
	int32 index = _top - depth;
	if (depth < 0 || index < 0 || index >= getSize()) {
		warning("SheepStack::getAt(): depth %d is outside the stack (top %d)", depth, _top);
		_guardSlot.slotValue = 0;
		return &_guardSlot;
	}

	return &_values[index];
}

void SheepStack::logPush(int32 value) const {
	if (!XSheepEngine::isDebugFlagSet(30))
		return;

	debug("stack push: 0x%X, top = %d, size = %d", (uint)value, _top, getSize());
}

void SheepStack::logDrop() const {
	if (!XSheepEngine::isDebugFlagSet(30))
		return;

	int32 value = _top >= 0 ? _values[_top].intValue : 0;

	debug("stack pop: 0x%X, top = %d, size = %d", (uint)value, _top - 1, getSize());
}

void SheepStack::logPopCount(int32 count) const {
	if (!XSheepEngine::isDebugFlagSet(30))
		return;

	debug("stack pop %d items: top = %d, size = %d", count, _top, getSize());
}

void SheepStack::logPop() const {
	if (!XSheepEngine::isDebugFlagSet(30))
		return;

	int32 value = _top >= 0 ? _values[_top].intValue : 0;

	debug("stack pop: 0x%X, top = %d, size = %d", (uint)value, _top - 1, getSize());
}

} // End of namespace Gk3
