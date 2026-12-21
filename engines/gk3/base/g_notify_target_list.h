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

#ifndef GK3_BASE_G_NOTIFY_TARGET_LIST_H
#define GK3_BASE_G_NOTIFY_TARGET_LIST_H

#include "common/array.h"
#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class GNotifyTarget;
class Persist;

class GNotifyTargetList {
public:
	GNotifyTargetList();
	virtual ~GNotifyTargetList();

	int registerTarget(GNotifyTarget *target);
	void unregisterTarget(GNotifyTarget *target);
	bool isValidHandle(int handle) const;
	void deliver(int handle, int code);

	static GNotifyTargetList *getInstance();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(void *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();
	static void registerGlobalInstance();
	static void unregisterGlobalInstance();

private:
	Common::Array<GNotifyTarget *> _slots;
	Common::Array<int32> _freeSlots;
};

} // End of namespace Gk3

#endif // GK3_BASE_G_NOTIFY_TARGET_LIST_H
