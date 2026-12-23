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
#include "gk3/base/safe_ptr_list.h"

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

SafePtrList::SafePtrList(int32 growBy) {
	_items = nullptr;
	_count = 0;
	_capacity = 0;
	_lockCount = 0;
	_pendingRemovals = 0;
	_growBy = growBy;
}

SafePtrList::~SafePtrList() {
	delete[] _items;
}

void SafePtrList::setSize(int32 size) {
	if (size < 0) {
		warning("SafePtrList::setSize(): negative size %d", size);
		return;
	}

	if (_capacity < size) {
		_capacity = size;

		void **items = new void *[size];

		if (_items)
			memcpy(items, _items, _count * sizeof(void *));

		delete[] _items;
		_items = items;
	}

	_count = size;
}

void SafePtrList::makeGap(int32 position) {
	if (_capacity < _count + 1) {
		_capacity += _growBy;

		if (_capacity < _count + 1) {
			warning("SafePtrList::makeGap(): grow step %d is too small", _growBy);
			_capacity = _count + 1;
		}

		void **items = new void *[_capacity];

		if (_items) {
			memcpy(items, _items, position * sizeof(void *));
			memcpy(&items[position + 1], &_items[position], (_count - position) * sizeof(void *));
		}

		delete[] _items;
		_items = items;
	} else {
		memmove(&_items[position + 1], &_items[position], (_count - position) * sizeof(void *));
	}
}

void SafePtrList::insertFront(void *item) {
	makeGap(0);
	_items[0] = item;
	_count++;
}

int32 SafePtrList::append(void *item) {
	makeGap(_count);
	_items[_count] = item;
	return _count++;
}

void SafePtrList::insertAfter(void *reference, void *item) {
	int32 index = indexOf(reference);
	if (index == _count - 1) {
		append(item);
		return;
	}

	makeGap(index + 1);
	_items[index + 1] = item;
	_count++;
}

void SafePtrList::insertBefore(void *reference, void *item) {
	int32 index = indexOf(reference);
	if (index == 0) {
		insertFront(item);
		return;
	}

	if (index < 0) {
		warning("SafePtrList::insertBefore(): reference not in the list");
		return;
	}

	makeGap(index);
	_items[index] = item;
	_count++;
}

void SafePtrList::remove(void *item) {
	int32 index = indexOf(item);
	if (index == -1)
		return;

	if (_count == 1) {
		delete[] _items;
		_items = nullptr;
		_capacity = 0;
	} else if (index != _count - 1) {
		memmove(&_items[index], &_items[index + 1], (_count - index - 1) * sizeof(void *));
	}

	_count--;
}

void SafePtrList::removeSafe(void *item) {
	for (Common::List<Op>::iterator it = _opQueue.begin(); it != _opQueue.end(); ++it) {
		if (it->item == item) {
			_opQueue.erase(it);
			return;
		}
	}

	_pendingRemovals++;

	int32 index = indexOf(item);
	if (index != -1)
		_items[index] = nullptr;
}

int32 SafePtrList::indexOf(void *item) const {
	for (int32 i = 0; i < _count; i++) {
		if (_items[i] == item)
			return i;
	}

	return -1;
}

void SafePtrList::insertFrontSafe(void *item) {
	if (_lockCount <= 0) {
		insertFront(item);
		return;
	}

	Op op;
	op.kind = kOpInsertFront;
	op.item = item;
	op.reference = nullptr;
	_opQueue.push_front(op);
}

void SafePtrList::appendSafe(void *item) {
	if (_lockCount <= 0) {
		append(item);
		return;
	}

	Op op;
	op.kind = kOpAppend;
	op.item = item;
	op.reference = nullptr;
	_opQueue.push_front(op);
}

void SafePtrList::insertAfterSafe(void *reference, void *item) {
	if (_lockCount <= 0) {
		insertAfter(reference, item);
		return;
	}

	Op op;
	op.kind = kOpInsertAfter;
	op.item = item;
	op.reference = reference;
	_opQueue.push_front(op);
}

void SafePtrList::insertBeforeSafe(void *reference, void *item) {
	if (_lockCount <= 0) {
		insertBefore(reference, item);
		return;
	}

	Op op;
	op.kind = kOpInsertBefore;
	op.item = item;
	op.reference = reference;
	_opQueue.push_front(op);
}

void SafePtrList::flushDeferred() {
	while (_pendingRemovals > 0) {
		remove(nullptr);
		_pendingRemovals--;
	}

	if (_opQueue.empty())
		return;

	Common::List<Op>::iterator it = _opQueue.end();
	while (it != _opQueue.begin()) {
		--it;

		switch (it->kind) {
		case kOpInsertFront:
			insertFront(it->item);
			break;
		case kOpAppend:
			append(it->item);
			break;
		case kOpInsertAfter:
			insertAfter(it->reference, it->item);
			break;
		case kOpInsertBefore:
			insertBefore(it->reference, it->item);
			break;
		default:
			break;
		}
	}

	_opQueue.clear();
}

SafePtrListIterator::SafePtrListIterator(SafePtrList *list) {
	_list = list;
	_list->_lockCount++;
}

SafePtrListIterator::~SafePtrListIterator() {
	if (_list->_lockCount-- == 1)
		_list->flushDeferred();
}

} // End of namespace Gk3
