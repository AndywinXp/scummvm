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

#ifndef GK3_GAME_SREP_RTTI_BASE_H
#define GK3_GAME_SREP_RTTI_BASE_H

#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class SRepRttiBase {
public:
	typedef void (*DestroyPointeeFunction)(void *pointee);

	SRepRttiBase();
	SRepRttiBase(void *pointee, DestroyPointeeFunction destroyPointee, const char *className);
	~SRepRttiBase();

	void addRef() { _refCount++; }
	void release();
	int getRefCount() const { return _refCount; }
	void *getPointee() const { return _pointee; }
	void setDestroyPointee(DestroyPointeeFunction destroyPointee);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SRepRttiBase *object, Persist *persist, int version);
	static SRepRttiBase *createInstance();
	static ClassInfo *initClassInfo();

private:
	SRepRttiBase(const SRepRttiBase &other);
	SRepRttiBase &operator=(const SRepRttiBase &other);

	void registerBlock();
	void unregisterBlock();

	int32 _refCount;
	ClassInfo *_runtimeClass;
	void *_pointee;
	DestroyPointeeFunction _destroyPointee;
	bool _registered;
};

} // End of namespace Gk3

#endif // GK3_GAME_SREP_RTTI_BASE_H
