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

#ifndef GK3_GAME_GENERIC_WARPER_H
#define GK3_GAME_GENERIC_WARPER_H

#include "common/scummsys.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/game/generic_waiter_action.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class GenericWarper : public GenericWaiterAction, public GNotifyTarget {
public:
	GenericWarper(int location, int timeBlock, bool force, const Notify *notify);
	explicit GenericWarper(int dynamicCtor);
	~GenericWarper() override;

	void execute(const Notify *notify) override;
	void onNotifyTarget(int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GenericWarper *object, Persist *persist, int version);
	static GenericWarper *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	int _location;
	int _timeBlock;
	bool _force;
	Notify _notify;
	Notify _waitNotify;
};

} // End of namespace Gk3

#endif // GK3_GAME_GENERIC_WARPER_H
