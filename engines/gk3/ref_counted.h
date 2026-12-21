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

#ifndef GK3_REF_COUNTED_H
#define GK3_REF_COUNTED_H

#include "common/scummsys.h"

namespace Gk3 {

class RefCounted {
public:
	RefCounted() : _refCount(0) {}
	virtual ~RefCounted() {}

	virtual void onFirstRef() {}
	virtual void onAddRef() {}
	virtual void onRelease() {}
	virtual void onLastRelease() {}

	int addRef() {
		int previous = _refCount;
		_refCount = previous + 1;

		if (previous == 0)
			onFirstRef();

		onAddRef();
		return _refCount;
	}

	int release() {
		int previous = _refCount;
		_refCount = previous - 1;

		if (previous == 1)
			onLastRelease();

		onRelease();
		return _refCount;
	}

protected:
	int _refCount;
};

class Releasable {
public:
	virtual ~Releasable() {}

	virtual bool releaseAll() = 0;
};

} // End of namespace Gk3

#endif // GK3_REF_COUNTED_H
