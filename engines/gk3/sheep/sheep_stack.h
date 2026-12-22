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

#ifndef GK3_SHEEP_SHEEP_STACK_H
#define GK3_SHEEP_SHEEP_STACK_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/sheep/sheep_value.h"

namespace Gk3 {

class SheepStack {
public:
	explicit SheepStack(int32 count);

	void push(SheepValue value);
	SheepValue pop();
	void drop();
	void popCount(int32 count);

	SheepValue *getAt(int32 depth);
	SheepValue *getTop() { return getAt(0); }
	int32 getTopIndex() const { return _top; }
	int32 getSize() const { return (int32)_values.size(); }
	void reset() { _top = -1; }

	void logPush(int32 value) const;
	void logDrop() const;
	void logPopCount(int32 count) const;
	void logPop() const;

private:
	Common::Array<SheepValue> _values;
	int32 _top;
	SheepValue _guardSlot;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_SHEEP_STACK_H
