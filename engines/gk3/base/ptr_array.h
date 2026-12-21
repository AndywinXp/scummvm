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

#ifndef GK3_BASE_PTR_ARRAY_H
#define GK3_BASE_PTR_ARRAY_H

#include "common/scummsys.h"

namespace Gk3 {

class PtrArray {
public:
	explicit PtrArray(int32 growStep);
	virtual ~PtrArray();

	virtual void deleteItem(void *item) = 0;

	void deleteAll();
	void removeAll();
	int32 add(void *item);
	void appendArray(const PtrArray *other);
	void ensureCapacity(int32 capacity);
	void removeElement(void *item);
	void removeAt(int32 index);
	int32 indexOf(void *item) const;
	void setAtGrow(int32 index, void *item);
	void **elementAt(int32 index);

	int32 getCount() const { return _count; }
	bool getOwnsItems() const { return _ownsItems; }
	void setOwnsItems(bool ownsItems) { _ownsItems = ownsItems; }

private:
	friend class Persist;

	void grow(int32 amount);

	void **_items;
	int32 _count;
	int32 _capacity;
	int32 _growStep;
	bool _ownsItems;
};

} // End of namespace Gk3

#endif // GK3_BASE_PTR_ARRAY_H
