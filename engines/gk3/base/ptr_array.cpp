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

#include "gk3/base/ptr_array.h"

namespace Gk3 {

PtrArray::PtrArray(int32 growStep) {
	_growStep = growStep >= 1 ? growStep : 1;
	_count = 0;
	_capacity = 0;
	_items = nullptr;
	_ownsItems = false;
}

PtrArray::~PtrArray() {
	removeAll();
}

void PtrArray::deleteAll() {
	if (_items) {
		for (int32 i = 0; i < _count; i++)
			deleteItem(_items[i]);
	}

	removeAll();
}

void PtrArray::removeAll() {
	delete[] _items;
	_items = nullptr;
	_capacity = 0;
	_count = 0;
}

int32 PtrArray::add(void *item) {
	if (_count >= _capacity)
		grow(_growStep);

	_items[_count] = item;
	return _count++;
}

void PtrArray::appendArray(const PtrArray *other) {
	int32 otherCount = other->_count;
	if (otherCount) {
		grow(otherCount);
		memcpy(&_items[_count], other->_items, otherCount * sizeof(void *));
		_count += otherCount;
	}
}

void PtrArray::ensureCapacity(int32 capacity) {
	if (capacity > _capacity)
		grow(capacity - _capacity);
}

void PtrArray::removeElement(void *item) {
	int32 index = indexOf(item);
	if (index >= 0)
		removeAt(index);
}

void PtrArray::removeAt(int32 index) {
	if (index >= 0 && index < _count) {
		memmove(&_items[index], &_items[index + 1], (_count - index - 1) * sizeof(void *));
		_count--;
	}
}

void PtrArray::grow(int32 amount) {
	_capacity += amount;

	void **items = new void *[_capacity];

	memset(&items[_count], 0, (_capacity - _count) * sizeof(void *));

	if (_count)
		memcpy(items, _items, _count * sizeof(void *));

	delete[] _items;
	_items = items;
}

int32 PtrArray::indexOf(void *item) const {
	for (int32 i = 0; i < _count; i++) {
		if (_items[i] == item)
			return i;
	}

	return -1;
}

void PtrArray::setAtGrow(int32 index, void *item) {
	if (index < 0) {
		warning("PtrArray::setAtGrow(): negative index %d", index);
		return;
	}

	if (index >= _capacity)
		grow(index + _growStep - _capacity);

	_items[index] = item;

	if (index >= _count)
		_count = index + 1;
}

void **PtrArray::elementAt(int32 index) {
	return &_items[index];
}

} // End of namespace Gk3
