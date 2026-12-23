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

#ifndef GK3_GAME_GENERIC_WAITER_H
#define GK3_GAME_GENERIC_WAITER_H

#include "common/scummsys.h"

#include "gk3/base/broadcast_target.h"
#include "gk3/base/g_notify_target.h"

namespace Gk3 {

class ClassInfo;
class GenericWaiterAction;
class Persist;

class GenericWaiter : public BroadcastTarget, public GNotifyTarget {
public:
	GenericWaiter();
	explicit GenericWaiter(int dynamicCtor);
	~GenericWaiter() override;

	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	void wait(GenericWaiterAction *action);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GenericWaiter *object, Persist *persist, int version);
	static GenericWaiter *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	bool tryExecute();

	uint32 _state;
	GenericWaiterAction *_action;
};

} // End of namespace Gk3

#endif // GK3_GAME_GENERIC_WAITER_H
